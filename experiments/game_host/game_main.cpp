// Diagnostic host for the user's own copy of the game, lifted locally by
// tools/native/cmr_game.py. Never bundled or committed with game code: the
// lifted C++ lives under local/ only. Reuses the native app's log, stage
// records and crash reports. Original code.
//
// Usage: maze [--preflight] [--log-dir D] [--data-dir D] <game dir>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "../native_app/app_diag.h"
#include "../native_app/app_log.h"
#include "runtime/runtime.h"
#include "runtime/watchdog.h"

#ifndef CMR_APP_DLLS
#define CMR_APP_DLLS ""
#endif

namespace {

// Where the game believes it is installed.
const char kGuestDir[] = "C:\\Maze";
// The WebDriver control Maze.exe creates (tools/launch/manifest.py).
const char kControlKey[] =
    "HKCR\\CLSID\\{FA13A9FA-CA9B-11D2-9780-00104B242EA3}\\InprocServer32";
// Its type library, which the control's events are dispatched through.
const char kTypeLibKey[] =
    "HKCR\\TypeLib\\{FA13AA2E-CA9B-11D2-9780-00104B242EA3}\\1.0";

// The DLLs of the build from a comma-separated list of paths relative to
// the game directory, each optionally "@hexaddress" (the lifter's --base).
std::vector<recomp::GameConfig::LiftedDll> SplitDlls(const std::string& s) {
  std::vector<recomp::GameConfig::LiftedDll> out;
  for (size_t pos = 0; pos < s.size();) {
    size_t comma = s.find(',', pos);
    if (comma == std::string::npos) comma = s.size();
    std::string name = s.substr(pos, comma - pos);
    pos = comma + 1;
    uint32_t base = 0;
    const size_t at = name.find('@');
    if (at != std::string::npos) {
      base = uint32_t(std::strtoul(name.c_str() + at + 1, nullptr, 16));
      name.resize(at);
    }
    if (!name.empty()) out.push_back({name, base});
  }
  return out;
}

// The runtime configuration: the lifted DLLs and the registry values the
// installer (and the Wine launcher's `register`) writes.
recomp::GameConfig Config() {
  recomp::GameConfig cfg;
  cfg.id = "cmrgame";
  cfg.guest_dir = kGuestDir;
  cfg.exe_name = "Maze.exe";
  cfg.lifted_dlls = SplitDlls(CMR_APP_DLLS);
  cfg.shell_documents = {"help"};  // More Help; web pages are refused
  const std::string control =
      std::string(kGuestDir) + "\\WebDriver\\webdriver.dll";
  cfg.registry.push_back({kControlKey, "", control});
  cfg.registry.push_back({kControlKey, "ThreadingModel", "Apartment"});
  cfg.registry.push_back(
      {std::string(kTypeLibKey) + "\\0\\win32", "", control});
  return cfg;
}

}  // namespace

// Runs the lifted game and returns its exit code; every end of the run is
// recorded by the diagnostics (last-run.json, crash and hang reports).
int main(int argc, char** argv) {
  std::string logs = "local/game/logs", data = "local/game/data", dir;
  cmr::DiagOptions opts;
  opts.build = "game arm64 " __DATE__;
  opts.repro = "python3 tools/native/cmr_game.py run";
  for (int i = 1; i < argc; i++) {
    const std::string a = argv[i];
    if (a == "--preflight") {
      opts.preflight_only = true;
      opts.repro += " --preflight";
    } else if (a == "--log-dir" && i + 1 < argc) {
      logs = argv[++i];
    } else if (a == "--data-dir" && i + 1 < argc) {
      data = argv[++i];
    } else {
      dir = a;
    }
  }
  if (dir.empty()) {
    std::fprintf(stderr, "usage: %s [--preflight] <game dir>\n", argv[0]);
    return 2;
  }
  const bool logged = cmr::LogOpen(logs, false);
  opts.state_dir = logged ? logs : "";
  cmr::LoadCompat(data, &opts.compat);
  recomp::WatchdogSetRepro(opts.repro.c_str());
  cmr::DiagInstall(std::move(opts));
  cmr::CrashInfo crash;
  crash.build = "game arm64 " __DATE__;
  crash.last_stage = cmr::DiagLastStage;
  crash.failure = [] { return cmr::FailureText(cmr::DiagLastStage()); };
  crash.on_crash = [](const char* why) { cmr::DiagFinish("crashed", why); };
  cmr::InstallCrashHandlers(crash);
  cmr::DiagStage("app.start", "game");
  const int code = recomp::RunProcess(Config(), dir + "/Maze.exe", dir, "");
  cmr::DiagFinish("exited", "entry point returned " + std::to_string(code));
  return code;
}
