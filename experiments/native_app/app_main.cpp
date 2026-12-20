// Native macOS launcher for a lifted guest (x86recomp runtime): opens the
// persistent log, installs crash and diagnostic hooks, stages the guest
// files and runs the guest. The bundle ships synthetic workloads only: the
// synthetic app (cmr-native) and the integrated app (cmr-native-integ, the
// same launcher built for the interop guest; `--group integrated` runs it).
// Original code; contains no recompiled application bytes.
#include <mach-o/dyld.h>
#include <sys/sysctl.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <string>
#include <vector>

#include "app_diag.h"
#include "app_log.h"
#include "runtime/runtime.h"

#ifndef CMR_BUILD_CONFIG
#define CMR_BUILD_CONFIG "unknown"
#endif
#ifndef CMR_APP_DLLS
#define CMR_APP_DLLS ""
#endif
#define CMR_BUILD_ID CMR_BUILD_CONFIG " arm64 " __DATE__
// What this executable runs: the guest EXE, the bundle directory holding its
// files and the group used when none is given.
#ifndef CMR_GUEST_EXE
#define CMR_GUEST_EXE "synth.exe"
#endif
#ifndef CMR_GUEST_SUBDIR
#define CMR_GUEST_SUBDIR "guest"
#endif
#ifndef CMR_DEFAULT_GROUP
#define CMR_DEFAULT_GROUP "demo"
#endif
#ifndef CMR_INTEG_BINARY
#define CMR_INTEG_BINARY "cmr-native-integ"
#endif

namespace fs = std::filesystem;

namespace {

const char kUsage[] =
    "usage: cmr-native [options] [guest args]\n"
    "  --group G      workload: demo (default, interactive), core, gfx, audio,\n"
    "                 cxx (32-bit MSVC C++ exceptions), all (the records\n"
    "                 suites), unimplemented, unhandled, cxxfatal;\n"
    "                 integrated: the multi-module integration app (DLL init,\n"
    "                 COM, type library, DirectDraw 1, DirectInput, DirectSound,\n"
    "                 render thread, shutdown)\n"
    "  --frames N     demo: exit after N frames (default: run until closed)\n"
    "  --diag         print the diagnostic report when the run ends\n"
    "  --preflight    bind the guest's imports, print the report and exit\n"
    "  --raw          leave stdout/stderr alone (no log redirection)\n"
    "  --log-dir DIR  where logs and crash reports go\n"
    "                 (default ~/Library/Logs/CMRNative)\n"
    "  --guest-dir D  use the guest files in D instead of the bundled ones\n"
    "  --self-test T  abort | throw: provoke a crash report\n"
    "  --version\n"
    "Environment: CMRNATIVE_TRACE=1 traces every API call;\n"
    "CMRNATIVE_SHOT_EVERY=N / _SHOT_DIR save frames as BMP.\n";

struct Options {
  std::string group = CMR_DEFAULT_GROUP, log_dir, guest_dir, self_test;
  int frames = 0;
  bool diag = false, preflight = false, raw = false;
};

// "native arm64", or why the process is not (Rosetta would translate it).
std::string ArchInfo() {
#if defined(__arm64__)
  int translated = 0;
  size_t n = sizeof translated;
  if (sysctlbyname("sysctl.proc_translated", &translated, &n, nullptr, 0) == 0 && translated)
    return "TRANSLATED by Rosetta";
  return "native arm64";
#else
  return "NOT arm64";
#endif
}

std::string Home() {
  const char* h = std::getenv("HOME");
  return h && *h ? h : "/tmp";
}

// The bundle's Resources directory (or $CMR_NATIVE_RESOURCES).
std::string ResourcesDir() {
  if (const char* e = std::getenv("CMR_NATIVE_RESOURCES")) return e;
  char buf[4096];
  uint32_t n = sizeof buf;
  if (_NSGetExecutablePath(buf, &n) != 0) return {};
  std::error_code ec;
  fs::path exe = fs::canonical(buf, ec);
  return (exe.parent_path().parent_path() / "Resources").string();
}

// Parses argv; returns false (after printing) if the process should exit.
bool Parse(int argc, char** argv, Options* o, int* rc) {
  *rc = 2;
  auto value = [&](int& i) -> const char* {
    if (i + 1 < argc) return argv[++i];
    std::fprintf(stderr, "cmr-native: %s needs a value\n", argv[i]);
    return nullptr;
  };
  for (int i = 1; i < argc; i++) {
    const std::string a = argv[i];
    const char* v = nullptr;
    if (a == "--diag") o->diag = true;
    else if (a == "--preflight") o->preflight = true;
    else if (a == "--raw") o->raw = true;
    else if (a == "--version")
      return std::printf("cmr-native %s (%s)\n", CMR_BUILD_ID, ArchInfo().c_str()), *rc = 0, false;
    else if (a == "--help" || a == "-h") return std::fputs(kUsage, stdout), *rc = 0, false;
    else if (a.rfind("-psn_", 0) == 0) continue;  // Finder's process serial number
    else if (a == "--group" && (v = value(i))) o->group = v;
    else if (a == "--frames" && (v = value(i))) o->frames = std::atoi(v);
    else if (a == "--log-dir" && (v = value(i))) o->log_dir = v;
    else if (a == "--guest-dir" && (v = value(i))) o->guest_dir = v;
    else if (a == "--self-test" && (v = value(i))) o->self_test = v;
    else {
      if (a.rfind("--", 0) != 0) continue;  // a Finder-supplied path: ignored
      std::fprintf(stderr, "cmr-native: bad option %s\n%s", a.c_str(), kUsage);
      return false;
    }
  }
  return true;
}

// Copies the bundled guest files to a writable directory (the guest writes
// next to its EXE) and returns it; empty on failure.
std::string StageGuest(const std::string& source, std::string* error) {
  std::error_code ec;
  const fs::path dest =
      fs::path(Home()) / "Library/Application Support/cmrnative" / CMR_GUEST_SUBDIR;
  fs::create_directories(dest, ec);
  for (const auto& e : fs::directory_iterator(source, ec)) {
    if (!e.is_regular_file()) continue;
    const fs::path to = dest / e.path().filename();
    if (fs::exists(to) && fs::file_size(to) == e.file_size() &&
        fs::last_write_time(to) >= e.last_write_time())
      continue;
    fs::copy_file(e.path(), to, fs::copy_options::overwrite_existing, ec);
    if (ec) {
      *error = "cannot copy " + e.path().string() + ": " + ec.message();
      return {};
    }
  }
  if (!fs::exists(dest / CMR_GUEST_EXE)) {
    *error = "no " CMR_GUEST_EXE " in " + source;
    return {};
  }
  return dest.string();
}

std::vector<std::string> SplitDlls(const std::string& s) {
  std::vector<std::string> out;
  for (size_t pos = 0; pos < s.size();) {
    size_t comma = s.find(',', pos);
    if (comma == std::string::npos) comma = s.size();
    if (comma > pos) out.push_back(s.substr(pos, comma - pos));
    pos = comma + 1;
  }
  return out;
}

// `--group integrated` is a different guest, so a different executable:
// replaces this process with the sibling, the group renamed to its own.
// Returns only if the sibling cannot be started.
void RunIntegrated(int argc, char** argv) {
  char buf[4096];
  uint32_t n = sizeof buf;
  if (_NSGetExecutablePath(buf, &n) != 0) return;
  std::error_code ec;
  const std::string sibling =
      (fs::canonical(buf, ec).parent_path() / CMR_INTEG_BINARY).string();
  std::vector<char*> args{const_cast<char*>(sibling.c_str())};
  static const char kGroup[] = "integ";
  for (int i = 1; i < argc; i++)
    args.push_back(std::string(argv[i]) == "integrated" ? const_cast<char*>(kGroup) : argv[i]);
  args.push_back(nullptr);
  execv(sibling.c_str(), args.data());
  std::fprintf(stderr, "cmr-native: cannot start %s\n", sibling.c_str());
}

}  // namespace

int main(int argc, char** argv) {
  Options opt;
  int rc = 0;
  if (!Parse(argc, argv, &opt, &rc)) return rc;
  if (opt.group == "integrated") {
    RunIntegrated(argc, argv);
    return 1;
  }

  const std::string logs = opt.log_dir.empty() ? Home() + "/Library/Logs/CMRNative" : opt.log_dir;
  const bool logged = cmr::LogOpen(logs, opt.raw);
  cmr::DiagOptions dopt;
  dopt.build = CMR_BUILD_ID;
  dopt.state_dir = logged ? logs : "";
  dopt.print_report = opt.diag;
  dopt.preflight_only = opt.preflight;
  dopt.repro = std::string("cmr-native");
  for (int i = 1; i < argc; i++) dopt.repro += std::string(" ") + argv[i];
  const std::string res = ResourcesDir();
  const bool have_compat = cmr::LoadCompat(res, &dopt.compat);
  cmr::DiagInstall(std::move(dopt));
  cmr::CrashInfo ci;
  ci.build = CMR_BUILD_ID;
  ci.last_stage = cmr::DiagLastStage;
  ci.failure = [] { return cmr::FailureText(cmr::DiagLastStage()); };
  ci.on_crash = [](const char* reason) { cmr::DiagFinish("crashed", reason); };
  cmr::InstallCrashHandlers(ci);
  cmr::DiagStage("app.start", opt.group.c_str());
  cmr::Logf("cmr-native %s (%s), group %s, resources %s%s", CMR_BUILD_ID, ArchInfo().c_str(),
            opt.group.c_str(), res.c_str(), have_compat ? "" : " (no compat data)");
  if (logged) cmr::DiagStage("app.logging", cmr::LogPath().c_str());
  else std::fprintf(stderr, "cmr-native: cannot open a log in %s\n", logs.c_str());

  if (opt.self_test == "abort") std::abort();
  if (opt.self_test == "throw") throw std::runtime_error("self-test exception");

  std::string error;
  const std::string guest = StageGuest(opt.guest_dir.empty() ? res + "/" CMR_GUEST_SUBDIR
                                                             : opt.guest_dir,
                                       &error);
  if (guest.empty()) {
    cmr::DiagFinish("fatal", error);
    std::fprintf(stderr, "cmr-native: %s\n", error.c_str());
    return 1;
  }
  cmr::DiagStage("app.guest", guest.c_str());

  // "all" runs every records group of the synthetic app: no argument.
  std::string args = opt.group == "all" ? "" : opt.group;
  if (opt.frames > 0) args += " frames=" + std::to_string(opt.frames);
  recomp::GameConfig cfg;
  cfg.id = "cmrnative";
  cfg.guest_dir = "C:\\App";
  cfg.exe_name = CMR_GUEST_EXE;
  cfg.fullscreen = recomp::GameConfig::Fullscreen::Window;
  for (const auto& dll : SplitDlls(CMR_APP_DLLS)) cfg.lifted_dlls.push_back({dll, 0});
  const int code = recomp::RunProcess(cfg, guest + "/" CMR_GUEST_EXE, guest, args);
  cmr::DiagFinish("exited", "entry point returned " + std::to_string(code));
  return code;
}
