// Runtime hooks, persisted run state and metrics. Original code.
#include "app_diag.h"

#include <mach/mach.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>

#include "app_diag_state.h"
#include "app_log.h"
#include "runtime/log.h"

namespace cmr {
namespace {



using Clock = std::chrono::steady_clock;

std::mutex g_frame_mu;
std::vector<double> g_deltas;  // ms between presented frames (last 4096)
uint64_t g_frames = 0;
Clock::time_point g_last_frame;
void (*g_prev_fatal)(const char*) = nullptr;

std::string Json(const std::string& s) {
  std::string o = "\"";
  for (unsigned char c : s) {
    if (c == '"' || c == '\\') o += std::string("\\") + char(c);
    else if (c < 0x20) o += ' ';
    else o += char(c);
  }
  return o + "\"";
}

// The failure record as a JSON object ("null" if none).
std::string FailureJson() {
  recomp::diag::Failure f;
  if (!recomp::diag::GetFailure(&f)) return "null";
  std::ostringstream o;
  char ra[24], lr[24];
  std::snprintf(ra, sizeof ra, "%08llx", (unsigned long long)f.return_address);
  std::snprintf(lr, sizeof lr, "%08llx", (unsigned long long)f.last_ok_return);
  o << "{\"class\": " << Json(f.klass) << ", \"dll\": " << Json(f.dll)
    << ", \"function\": " << Json(f.function) << ", \"module\": " << Json(f.module)
    << ", \"return_address\": " << Json(ra) << ", \"last_ok\": " << Json(f.last_ok)
    << ", \"last_ok_return\": " << Json(lr) << ", \"detail\": " << Json(f.detail) << "}";
  return o.str();
}

// The newest stage that marks initialization progress (s.mu is held).
std::string LastStageLocked(const DiagState& s) {
  std::string last = "(none)";
  for (const StageRec& r : s.stages)
    if (r.name != "guest.exception") last = r.name;
  return last;
}

// Writes the machine-readable state of the run (replaced atomically).
void WriteState(DiagState& s, const char* state, const std::string& why) {
  if (s.opts.state_dir.empty()) return;
  std::ostringstream o;
  const Metrics m = CollectMetrics();
  o << "{\n \"state\": " << Json(state) << ",\n \"why\": " << Json(why)
    << ",\n \"build\": " << Json(s.opts.build) << ",\n \"pid\": " << getpid()
    << ",\n \"uptime_s\": " << Uptime() << ",\n \"last_stage\": " << Json(LastStageLocked(s))
    << ",\n \"log\": " << Json(LogPath()) << ",\n \"repro\": " << Json(s.opts.repro)
    << ",\n \"failure\": " << FailureJson() << ",\n \"stages\": [";
  for (size_t i = 0; i < s.stages.size(); i++) {
    const StageRec& r = s.stages[i];
    o << (i ? ",\n  " : "\n  ") << "{\"name\": " << Json(r.name)
      << ", \"detail\": " << Json(r.detail) << ", \"t\": " << r.first
      << ", \"count\": " << r.count << "}";
  }
  o << "],\n \"warnings\": " << s.warnings.size() << ",\n \"frames\": " << m.frames
    << ",\n \"rss_mb\": " << m.rss_mb << "\n}\n";
  const std::string path = s.opts.state_dir + "/last-run.json";
  const std::string tmp = path + ".tmp";
  std::ofstream(tmp) << o.str();
  std::rename(tmp.c_str(), path.c_str());
}

void OnStage(const char* name, const char* detail) {
  DiagState& s = State();
  bool first = false;
  {
    std::lock_guard<std::mutex> l(s.mu);
    auto it = std::find_if(s.stages.begin(), s.stages.end(),
                           [&](const StageRec& r) { return r.name == name; });
    if (it == s.stages.end()) {
      s.stages.push_back({name, detail ? detail : "", {}, Uptime(), 0});
      it = s.stages.end() - 1;
      first = true;
    }
    it->count++;
    if (detail && it->details.size() < 32 &&
        std::find(it->details.begin(), it->details.end(), detail) == it->details.end())
      it->details.push_back(detail);
    if (first && strcmp(name, "guest.exception") != 0) WriteState(s, "running", "");
    if (strcmp(name, "guest.exception") == 0 && it->count <= 3) {
      first = true;  // log the first few
    }
  }
  if (first) Logf("stage %s %s", name, detail ? detail : "");
  if (strcmp(name, "runtime.dispatch") == 0 && s.opts.preflight_only) {
    DiagFinish("preflight", "--preflight: stopped before the guest entry point");
    std::_Exit(0);
  }
  if (strcmp(name, "guest.exit") == 0)
    DiagFinish("exited", std::string("ExitProcess(") + (detail ? detail : "?") + ")");
}

void OnWarn(const char* msg) {
  DiagState& s = State();
  std::lock_guard<std::mutex> l(s.mu);
  if (s.warnings.size() >= 200) {
    s.warnings_dropped++;
    return;
  }
  std::string w = msg;
  while (!w.empty() && w.back() == '\n') w.pop_back();
  s.warnings.push_back(w);
}

void OnFrame() {
  const auto now = Clock::now();
  std::lock_guard<std::mutex> l(g_frame_mu);
  if (g_frames++) {
    if (g_deltas.size() >= 4096) g_deltas.erase(g_deltas.begin(), g_deltas.begin() + 2048);
    g_deltas.push_back(std::chrono::duration<double, std::milli>(now - g_last_frame).count());
  }
  g_last_frame = now;
}

[[noreturn]] void OnFatal(const char* msg) {
  DiagFinish("fatal", msg);
  WriteCrashReport("fatal", msg);
  LogFlush();
  if (g_prev_fatal) g_prev_fatal(msg);
  std::_Exit(3);
}

}  // namespace

DiagState& State() {
  static DiagState s;
  return s;
}

bool LoadCompat(const std::string& dir, CompatData* out) {
  std::ifstream h(dir + "/hle.tsv"), c(dir + "/census.tsv");
  if (!h || !c) return false;
  std::string line;
  while (std::getline(h, line)) {
    std::istringstream f(line);
    std::string dll, name, status;
    if (std::getline(f, dll, '\t') && std::getline(f, name, '\t') && std::getline(f, status))
      out->hle[dll + "!" + name] = status;
  }
  while (std::getline(c, line)) {
    std::istringstream f(line);
    CompatData::Req r;
    if (std::getline(f, r.priority, '\t') && std::getline(f, r.dll, '\t') &&
        std::getline(f, r.name, '\t') && std::getline(f, r.status, '\t') &&
        std::getline(f, r.category))
      out->census.push_back(r);
  }
  return out->loaded = !out->hle.empty();
}

std::string HleStatus(const std::string& dll, const std::string& name) {
  auto it = State().opts.compat.hle.find(dll + "!" + name);
  return it == State().opts.compat.hle.end() ? "unknown" : it->second;
}

bool IsUnsupported(const std::string& w) {
  for (const char* k : {"not supported", "not provided", "not implemented", "unsupported",
                        "cannot ", "failed"})
    if (w.find(k) != std::string::npos) return true;
  return false;
}

Metrics CollectMetrics() {
  Metrics m;
  {
    std::lock_guard<std::mutex> l(g_frame_mu);
    m.frames = g_frames;
    if (!g_deltas.empty()) {
      std::vector<double> d = g_deltas;
      std::sort(d.begin(), d.end());
      double sum = 0;
      for (double v : d) sum += v;
      m.avg_ms = sum / double(d.size());
      m.p95_ms = d[size_t(double(d.size() - 1) * 0.95)];
      m.max_ms = d.back();
    }
  }
  mach_task_basic_info info{};
  mach_msg_type_number_t n = MACH_TASK_BASIC_INFO_COUNT;
  if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, task_info_t(&info), &n) == KERN_SUCCESS) {
    m.rss_mb = double(info.resident_size) / 1048576.0;
    m.peak_rss_mb = double(info.resident_size_max) / 1048576.0;
  }
  return m;
}

void DiagInstall(DiagOptions opts) {
  State().opts = std::move(opts);
  recomp::diag::g_stage_hook = OnStage;
  recomp::diag::g_warn_hook = OnWarn;
  recomp::diag::g_frame_hook = OnFrame;
  g_prev_fatal = recomp::g_fatal_report;
  recomp::g_fatal_report = OnFatal;
}

void DiagStage(const char* name, const char* detail) { OnStage(name, detail); }

std::string FailureText(const char* stage) {
  recomp::diag::Failure f;
  if (!recomp::diag::GetFailure(&f)) return {};
  char buf[1024];
  std::snprintf(buf, sizeof buf,
                "  class: %s\n  stage: %s\n  module: %s\n  function: %s!%s\n"
                "  return address: %08llx\n  last successful operation: %s (returned to %08llx)\n"
                "  detail: %s\n",
                f.klass.c_str(), stage, f.module.empty() ? "?" : f.module.c_str(),
                f.dll.empty() ? "-" : f.dll.c_str(), f.function.empty() ? "-" : f.function.c_str(),
                (unsigned long long)f.return_address,
                f.last_ok.empty() ? "(none)" : f.last_ok.c_str(),
                (unsigned long long)f.last_ok_return, f.detail.c_str());
  return buf;
}

const char* DiagLastStage() {
  static thread_local char buf[96];
  DiagState& s = State();
  std::unique_lock<std::mutex> l(s.mu, std::try_to_lock);
  const char* last = "(none)";
  if (l.owns_lock()) {
    for (const StageRec& r : s.stages)
      if (r.name != "guest.exception") last = r.name.c_str();
    std::snprintf(buf, sizeof buf, "%s", last);
    return buf;
  }
  return "(busy)";
}

void DiagFinish(const char* state, const std::string& why) {
  DiagState& s = State();
  {
    // try_lock: a crash may happen while this thread holds the state.
    std::unique_lock<std::mutex> l(s.mu, std::try_to_lock);
    if (!l.owns_lock() || s.finished) return;
    s.finished = true;
    if (strcmp(state, "fatal") == 0) s.fatal = why;
  }
  const std::string report = DiagReport(state, why);
  {
    std::lock_guard<std::mutex> l(s.mu);
    WriteState(s, state, why);
    if (!s.opts.state_dir.empty()) std::ofstream(s.opts.state_dir + "/last-report.txt") << report;
  }
  Logf("finish: %s (%s)", state, why.c_str());
  if (s.opts.print_report || strcmp(state, "preflight") == 0) {
    std::fputs(report.c_str(), stdout);
    std::fflush(stdout);
  }
  std::fflush(stdout);
  LogFlush();
}

}  // namespace cmr
