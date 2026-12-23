// The text diagnostic report. Original code.
#include <dlfcn.h>
#include <mach-o/dyld.h>

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <array>
#include <cstring>
#include <map>
#include <set>

#include "app_diag_state.h"
#include "app_log.h"
#include "runtime/diag.h"

namespace cmr {
namespace {

std::string Fmt(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
std::string Fmt(const char* fmt, ...) {
  char buf[1024];
  va_list ap;
  va_start(ap, fmt);
  std::vsnprintf(buf, sizeof buf, fmt, ap);
  va_end(ap);
  return buf;
}

// The initialization stages in the order the runtime reaches them.
struct StageDoc {
  const char* name;
  const char* what;
  bool optional;  // depends on the workload (graphics, audio)
};
const StageDoc kStages[] = {
    {"app.start", "application started, arguments parsed", false},
    {"app.logging", "persistent log opened", false},
    {"app.guest", "guest files staged", false},
    {"runtime.start", "runtime entered", false},
    {"runtime.arena", "4 GiB guest address space reserved", false},
    {"runtime.image", "guest EXE mapped, imports bound", false},
    {"runtime.module", "lifted DLLs mapped", true},
    {"runtime.dispatch", "dispatch and kernel32 state ready", false},
    {"runtime.entry", "guest main thread created", false},
    {"guest.entry", "DLLs initialised, guest entry point called", false},
    {"window.created", "host window created for a guest window", true},
    {"gfx.device", "graphics device (SDL_GPU) created", true},
    {"gfx.backbuffer", "back buffer and presentation ready", true},
    {"audio.device", "audio output device opened", true},
    {"guest.exit", "guest called ExitProcess", false},
};

void Section(std::string* o, const char* title) { *o += Fmt("\n-- %s\n", title); }

bool Reached(const DiagState& s, const char* name, const StageRec** out = nullptr) {
  for (const StageRec& r : s.stages)
    if (r.name == name) {
      if (out) *out = &r;
      return true;
    }
  return false;
}

void Stages(std::string* o, const DiagState& s) {
  Section(o, "initialization stages (demonstrated by this run)");
  for (const StageDoc& d : kStages) {
    const StageRec* r = nullptr;
    const bool ok = Reached(s, d.name, &r);
    *o += Fmt("  [%s] %-17s %s%s%s\n", ok ? "x" : (d.optional ? "-" : " "), d.name, d.what,
              ok && !r->detail.empty() ? ": " : "", ok ? r->detail.c_str() : "");
  }
  const char* last = "(none)";
  for (const StageRec& r : s.stages)
    if (r.name != "guest.exception") last = r.name.c_str();
  *o += Fmt("  last completed stage: %s\n", last);
  *o += "  ([-] = not reached, expected only if the workload does not use it)\n";
}

void Modules(std::string* o, const DiagState& s) {
  Section(o, "loaded guest modules and linked runtime libraries");
  for (const StageRec& r : s.stages)
    if (r.name == "runtime.image" || r.name == "runtime.module")
      for (const std::string& d : r.details)
        *o += Fmt("  guest   %s (mapped at start-up)\n", d.c_str());
  for (const StageRec& r : s.stages)
    if (r.name == "module.load")
      for (const std::string& d : r.details) *o += Fmt("  loaded  %s (LoadLibrary)\n", d.c_str());
  std::set<std::string> libs;
  for (uint32_t i = 0; i < _dyld_image_count(); i++) {
    std::string n = _dyld_get_image_name(i);
    size_t p = n.rfind("/librecomp_");
    if (p != std::string::npos) libs.insert(n.substr(p + 1));
  }
  for (const std::string& l : libs) *o += Fmt("  runtime %s\n", l.c_str());
  for (const StageRec& r : s.stages)
    if (r.name == "guest.exception")
      *o += Fmt("  guest exceptions dispatched: %llu (first: %s)\n", (unsigned long long)r.count,
                r.detail.c_str());
}

// Imports of the guest (DLL exports) and the COM methods the runtime
// published to it ("IDirectDraw7::Blt": vtable entries, reachable only
// through an object the guest created).
void Imports(std::string* o, const DiagState& s) {
  const auto imps = recomp::diag::Imports();
  struct Row {
    std::string dll, name, status;
    uint64_t calls;
  };
  std::vector<Row> missing, placeholder, partial;
  std::map<std::string, std::array<uint64_t, 3>> per_dll;  // bound, exercised, total
  std::map<std::string, std::vector<std::string>> com_missing;  // interface -> methods
  std::map<std::string, std::array<uint64_t, 3>> com_per_iface;
  for (const auto& i : imps) {
    Row r{i.dll, i.name, i.has_handler ? HleStatus(i.dll, i.name) : "none", i.calls};
    const size_t colons = i.name.find("::");
    const bool com = colons != std::string::npos;
    auto& c = com ? com_per_iface[i.name.substr(0, colons)] : per_dll[i.dll];
    c[2]++;
    if (i.has_handler) c[0]++;
    if (i.has_handler && i.calls && r.status == "implemented") c[1]++;
    if (!i.has_handler && com) com_missing[i.name.substr(0, colons)].push_back(i.name.substr(colons + 2));
    else if (!i.has_handler) missing.push_back(r);
    else if (r.status == "stub") placeholder.push_back(r);
    else if (r.status == "partial" || r.status == "declared") partial.push_back(r);
  }
  Section(o, "compatibility implementations for the guest's imports");
  *o += Fmt("  %-24s %7s %9s %10s\n", "dll / COM interface", "entries", "handler", "exercised");
  for (const auto& [dll, c] : per_dll)
    *o += Fmt("  %-24s %7llu %9llu %10llu\n", dll.c_str(), (unsigned long long)c[2],
              (unsigned long long)c[0], (unsigned long long)c[1]);
  for (const auto& [iface, c] : com_per_iface)
    *o += Fmt("  %-24s %7llu %9llu %10llu\n", iface.c_str(), (unsigned long long)c[2],
              (unsigned long long)c[0], (unsigned long long)c[1]);
  *o += "  handler = an HLE entry exists; exercised = called at least once by this run\n"
        "  and classified 'implemented' by the HLE source scan (hle.tsv).\n";
  Section(o, "imports without a handler (fatal only if called; a count of 0 is not a startup blocker)");
  for (const Row& r : missing)
    *o += Fmt("  NO HANDLER  %s!%s  (called %llu times in this run)\n", r.dll.c_str(), r.name.c_str(),
              (unsigned long long)r.calls);
  for (const auto& [iface, names] : com_missing) {
    *o += Fmt("  NO HANDLER  COM %s methods:", iface.c_str());
    for (const std::string& n : names) *o += " " + n;
    *o += "\n";
  }
  if (missing.empty() && com_missing.empty()) *o += "  none among the bound imports\n";
  Section(o, "placeholders and partial implementations (not counted as working)");
  for (const Row& r : placeholder)
    *o += Fmt("  STUB     %s!%s  returns a constant; called %llu times\n", r.dll.c_str(),
              r.name.c_str(), (unsigned long long)r.calls);
  for (const Row& r : partial)
    *o += Fmt("  PARTIAL  %s!%s  (%s); called %llu times\n", r.dll.c_str(), r.name.c_str(),
              r.status.c_str(), (unsigned long long)r.calls);
  if (placeholder.empty() && partial.empty()) *o += "  none among the bound imports\n";
  (void)s;
}

void Warnings(std::string* o, const DiagState& s) {
  Section(o, "unsupported functionality reported by the runtime");
  size_t n = 0;
  for (const std::string& w : s.warnings)
    if (IsUnsupported(w)) *o += Fmt("  %s\n", w.c_str()), n++;
  if (!n) *o += "  none\n";
  Section(o, "other runtime warnings");
  n = 0;
  for (const std::string& w : s.warnings)
    if (!IsUnsupported(w)) *o += Fmt("  %s\n", w.c_str()), n++;
  if (!n) *o += "  none\n";
  if (s.warnings_dropped) *o += Fmt("  (%llu more not kept)\n", (unsigned long long)s.warnings_dropped);
}

void GraphicsAudio(std::string* o, const DiagState& s) {
  Section(o, "graphics and audio");
  const StageRec* r = nullptr;
  for (const char* st : {"window.created", "gfx.device", "gfx.backbuffer", "audio.device"})
    *o += Reached(s, st, &r) ? Fmt("  %-15s ok: %s\n", st, r->detail.c_str())
                             : Fmt("  %-15s not reached\n", st);
}

void Census(std::string* o, const DiagState& s) {
  const CompatData& c = s.opts.compat;
  Section(o, "known requirements of the commercial game (census: static, NOT demonstrated)");
  if (c.census.empty()) {
    *o += "  census data not bundled\n";
    return;
  }
  std::map<std::string, std::map<std::string, int>> n;  // priority -> status -> count
  for (const auto& r : c.census) {
    std::string st = r.status;
    const std::string scan = HleStatus(r.dll, r.name);
    if (scan != "unknown") st = "hle-" + scan;  // the runtime's own entry wins
    n[r.priority][st]++;
  }
  for (const auto& [prio, m] : n) {
    *o += Fmt("  %s:", prio.c_str());
    for (const auto& [st, k] : m) *o += Fmt(" %s=%d", st.c_str(), k);
    *o += "\n";
  }
  *o += "  hle-implemented means an entry exists, not that the game works with it.\n";
  int shown = 0;
  *o += "  first statically imported entries without a full handler (reachability unproven):\n";
  for (const auto& r : c.census) {
    const std::string scan = HleStatus(r.dll, r.name);
    if (r.priority != "P0" || scan == "implemented") continue;
    if (shown++ < 12) *o += Fmt("    %s!%s [%s]\n", r.dll.c_str(), r.name.c_str(),
                                scan == "unknown" ? r.status.c_str() : scan.c_str());
  }
}

}  // namespace

std::string DiagReport(const char* state, const std::string& why) {
  DiagState& s = State();
  std::lock_guard<std::mutex> l(s.mu);
  std::string o = Fmt("== CMR Native diagnostic report ==\nbuild: %s\nstate: %s\n",
                      s.opts.build.c_str(), state);
  o += Fmt("reason: %s\nuptime: %.3f s\nlog: %s\n", why.c_str(), Uptime(), LogPath().c_str());
  Stages(&o, s);
  Modules(&o, s);
  Imports(&o, s);
  Warnings(&o, s);
  GraphicsAudio(&o, s);
  Section(&o, "termination");
  o += Fmt("  state: %s\n  reason: %s\n", state, why.c_str());
  if (!s.fatal.empty()) o += Fmt("  fatal: %s\n", s.fatal.c_str());
  const char* last = "(none)";
  for (const StageRec& r : s.stages)
    if (r.name != "guest.exception") last = r.name.c_str();
  const std::string failure = FailureText(last);
  if (!failure.empty()) o += "  failure record:\n" + failure;
  if (!s.opts.repro.empty()) o += Fmt("  reproduce: %s\n", s.opts.repro.c_str());
  const Metrics m = CollectMetrics();
  Section(&o, "performance (secondary)");
  o += Fmt("  frames presented: %llu", (unsigned long long)m.frames);
  if (m.frames > 1)
    o += Fmt("  frame time avg %.2f ms, p95 %.2f ms, max %.2f ms", m.avg_ms, m.p95_ms, m.max_ms);
  o += Fmt("\n  resident memory: %.1f MB (peak %.1f MB)\n", m.rss_mb, m.peak_rss_mb);
  Census(&o, s);
  return o;
}

}  // namespace cmr
