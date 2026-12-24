// Generic host for one lifted PE32 application (x86recomp runtime).
//
// Usage: <app> <guest.exe> [game_dir [args...]]
// The lifted code of the application is linked into this executable; the
// guest image is read from disk at run time (the runtime maps it at its
// preferred base). CMR_APP_ID names the per-user data directory and the
// prefix of the runtime's dev switches (<ID>_TRACE, <ID>_BACKGROUND, ...).
// Original code; does not contain any recompiled application bytes.

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>

#include "runtime/log.h"
#include "runtime/runtime.h"
#include "runtime/watchdog.h"

#ifndef CMR_APP_ID
#error "CMR_APP_ID must be defined by the build"
#endif
#ifndef CMR_APP_DLLS
#define CMR_APP_DLLS ""
#endif

namespace {

// Splits a comma-separated list of DLL file names.
std::vector<std::string> SplitDlls(const std::string& s) {
  std::vector<std::string> out;
  size_t pos = 0;
  while (pos < s.size()) {
    size_t comma = s.find(',', pos);
    if (comma == std::string::npos) comma = s.size();
    if (comma > pos) out.push_back(s.substr(pos, comma - pos));
    pos = comma + 1;
  }
  return out;
}

}  // namespace

// Runs the guest and returns its exit code.
int main(int argc, char** argv) {
  if (argc < 2) {
    std::fprintf(stderr, "usage: %s <guest.exe> [game_dir [args]]\n", argv[0]);
    return 2;
  }
  namespace fs = std::filesystem;
  const fs::path exe = fs::absolute(argv[1]);
  const std::string dir = argc > 2 ? fs::absolute(argv[2]).string()
                                   : exe.parent_path().string();
  std::string args;
  for (int i = 3; i < argc; ++i) args += (i > 3 ? " " : "") + std::string(argv[i]);

  // CMR_TRACE=1 logs every HLE import call and DllMain (dev switch).
  if (std::getenv("CMR_TRACE")) recomp::g_trace = true;

  recomp::GameConfig cfg;
  cfg.id = CMR_APP_ID;
  cfg.guest_dir = "C:\\App";
  cfg.exe_name = exe.filename().string();
  cfg.fullscreen = recomp::GameConfig::Fullscreen::Window;
  cfg.shell_documents = {"docs"};  // the interop "shellexec" group
  cfg.one_guest_thread = args.find("oneguest") != std::string::npos;
  for (const auto& dll : SplitDlls(CMR_APP_DLLS)) cfg.lifted_dlls.push_back({dll, 0});
  std::string command;
  for (int i = 0; i < argc; ++i) command += (i ? " " : "") + std::string(argv[i]);
  recomp::WatchdogSetRepro(command.c_str());
  return recomp::RunProcess(cfg, exe.string(), dir, args);
}
