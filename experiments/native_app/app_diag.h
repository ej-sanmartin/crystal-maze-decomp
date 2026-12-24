// Run-time diagnostics of the native application: start-up stages, runtime
// warnings, termination reason, frame/memory metrics and the compatibility
// data shipped in the bundle. Original code.
#ifndef CMR_NATIVE_APP_DIAG_H_
#define CMR_NATIVE_APP_DIAG_H_

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace cmr {

// Source-scan status of HLE entries ("dll!name" -> implemented / partial /
// stub / declared) and the census requirements of the commercial game
// (static knowledge: never evidence of working behaviour). Both come from
// Resources/hle.tsv and Resources/census.tsv.
struct CompatData {
  struct Req {
    std::string priority, dll, name, status, category;
  };
  std::map<std::string, std::string> hle;
  std::vector<Req> census;
  bool loaded = false;
};
bool LoadCompat(const std::string& resources_dir, CompatData* out);

struct DiagOptions {
  std::string build;      // e.g. "Release arm64"
  std::string state_dir;  // where last-run.json and last-report.txt go
  bool print_report = false;  // --diag: print the report when the run ends
  bool preflight_only = false;  // --preflight: report once the imports are bound
  std::string repro;      // command line that reproduces this run
  CompatData compat;
};

// Installs the runtime hooks (stages, warnings, frames, fatal errors).
void DiagInstall(DiagOptions opts);

// Records an application-level stage (before the runtime takes over).
void DiagStage(const char* name, const char* detail = "");

// The most recent initialization stage reached, for crash reports.
const char* DiagLastStage();

// Ends the run: writes last-run.json and last-report.txt, and prints the
// report when asked. `state` is "exited", "fatal", "crashed" or
// "preflight"; `why` the termination reason. Runs once.
void DiagFinish(const char* state, const std::string& why);

// The classified failure record of the run (runtime/diag.h), as text lines
// for reports and crash reports; empty if the runtime reported none.
std::string FailureText(const char* stage);

// Builds the text report (also used by tests through --diag).
std::string DiagReport(const char* state, const std::string& why);

}  // namespace cmr

#endif  // CMR_NATIVE_APP_DIAG_H_
