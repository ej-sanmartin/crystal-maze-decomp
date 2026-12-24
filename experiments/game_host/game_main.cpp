// Host for the user's own copy of the game, lifted locally by
// tools/native/cmr_game.py. Game code and files are never committed: the
// lifted C++, and any app bundle holding it (tools/native/cmr_app.py), live
// under local/ only. Reuses the native app's log, stage records and crash
// reports. Original code.
//
// Usage: maze [--preflight] [--log-dir D] [--data-dir D] [<game dir>]
// Inside an app bundle the game directory, the data and the log directory
// default to Resources/game, Resources/data and ~/Library/Logs.
#include <SDL3/SDL.h>
#include <mach-o/dyld.h>
#include <sys/syslimits.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

#include "../native_app/app_diag.h"
#include "../native_app/app_log.h"
#include "runtime/log.h"
#include "runtime/runtime.h"
#include "runtime/watchdog.h"

#ifndef CMR_APP_DLLS
#define CMR_APP_DLLS ""
#endif

namespace {

namespace fs = std::filesystem;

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
  // The engine's loader and timer threads share data without locks; they
  // only ever ran on one processor (see docs/OPEN_QUESTIONS.md).
  cfg.one_guest_thread = !std::getenv("CMRGAME_PARALLEL");
  const std::string control =
      std::string(kGuestDir) + "\\WebDriver\\webdriver.dll";
  cfg.registry.push_back({kControlKey, "", control});
  cfg.registry.push_back({kControlKey, "ThreadingModel", "Apartment"});
  cfg.registry.push_back(
      {std::string(kTypeLibKey) + "\\0\\win32", "", control});
  return cfg;
}

// The Contents/Resources of the app bundle this executable is in, or empty
// when it runs from a build directory.
std::string BundleResources() {
  char buf[PATH_MAX];
  uint32_t size = sizeof buf;
  if (_NSGetExecutablePath(buf, &size) != 0) return {};
  std::error_code ec;
  const fs::path dir = fs::canonical(buf, ec).parent_path();
  if (dir.filename() != "MacOS" || dir.parent_path().filename() != "Contents")
    return {};
  return (dir.parent_path() / "Resources").string();
}

// Says why the game cannot start; an app opened from Finder has no terminal.
void ShowStartupError(const std::string& text) {
  std::fprintf(stderr, "%s\n", text.c_str());
  SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Crystal Maze", text.c_str(),
                           nullptr);
}

}  // namespace

// Runs the lifted game and returns its exit code; every end of the run is
// recorded by the diagnostics (last-run.json, crash and hang reports).
int main(int argc, char** argv) {
  std::string logs = "local/game/logs", data = "local/game/data", dir;
  const std::string bundle = BundleResources();
  if (!bundle.empty()) {
    const char* home = std::getenv("HOME");
    logs = std::string(home ? home : "/tmp") + "/Library/Logs/CrystalMaze";
    data = bundle + "/data";
    dir = bundle + "/game";
  }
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
    } else if (a.rfind("-psn_", 0) != 0) {  // Finder's process number
      dir = a;
    }
  }
  if (dir.empty()) {
    std::fprintf(stderr, "usage: %s [--preflight] <game dir>\n", argv[0]);
    return 2;
  }
  if (!fs::exists(dir + "/Maze.exe")) {
    ShowStartupError("The game files are missing: " + dir + "/Maze.exe");
    return 1;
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
  // CMRGAME_TRACE=1 logs import calls (narrow with CMRGAME_TRACE_FILTER).
  recomp::g_trace = std::getenv("CMRGAME_TRACE") != nullptr;
  const int code = recomp::RunProcess(Config(), dir + "/Maze.exe", dir, "");
  cmr::DiagFinish("exited", "entry point returned " + std::to_string(code));
  return code;
}
