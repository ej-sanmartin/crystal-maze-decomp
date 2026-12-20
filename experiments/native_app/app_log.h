// Persistent logging and crash reports of the native application.
// Original code.
#ifndef CMR_NATIVE_APP_LOG_H_
#define CMR_NATIVE_APP_LOG_H_

#include <string>

namespace cmr {

// Opens a run log "cmr-native-<time>-<pid>.log" in `dir`, keeps the newest
// 20, and points "latest.log" at it. Unless `raw`, stdout and stderr are
// redirected into the log, and a thread mirrors it to the terminal the app
// was started from (nothing is shown for a Finder launch). Returns false
// if no log could be opened (the app then runs with plain stdio).
bool LogOpen(const std::string& dir, bool raw);

// Appends "[+seconds] message" to the log (no-op when it is not open).
void Logf(const char* fmt, ...) __attribute__((format(printf, 1, 2)));

// Copies log text not yet shown to the terminal. Safe to call from
// anywhere, including crash paths.
void LogFlush();

const std::string& LogPath();
const std::string& LogDir();

// Seconds since the process started logging.
double Uptime();

// What a crash report says besides the backtrace; set once at start-up.
struct CrashInfo {
  std::string build;  // e.g. "Release arm64 2026-12-20"
  const char* (*last_stage)() = nullptr;
  // The classified failure record as text ("" if none), for the report.
  std::string (*failure)() = nullptr;
  // Told why the process is dying, after the report is written (records
  // the state "crashed" and prints the diagnostic report).
  void (*on_crash)(const char* reason) = nullptr;
};

// Handlers for SIGABRT/SIGILL/SIGFPE/SIGTRAP, uncaught C++ exceptions and
// the runtime's crash hook: each writes a report to <log dir>/crashes.
void InstallCrashHandlers(const CrashInfo& info);

// Writes <log dir>/crashes/crash-<time>-<pid>.txt: reason, last stage, the
// guest registers, raw backtrace addresses and the loaded image table, so
// `cmr_native.py symbolicate` can resolve them with atos. Returns the path.
std::string WriteCrashReport(const char* kind, const char* reason);

}  // namespace cmr

#endif  // CMR_NATIVE_APP_LOG_H_
