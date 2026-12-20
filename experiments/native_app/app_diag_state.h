// Shared state of app_diag.cpp and app_report.cpp. Original code.
#ifndef CMR_NATIVE_APP_DIAG_STATE_H_
#define CMR_NATIVE_APP_DIAG_STATE_H_

#include <mutex>
#include <string>
#include <vector>

#include "app_diag.h"

namespace cmr {

struct StageRec {
  std::string name, detail;  // detail: of the first occurrence
  std::vector<std::string> details;  // distinct details seen (at most 32)
  double first = 0;          // seconds since start
  uint64_t count = 0;
};

struct Metrics {
  uint64_t frames = 0;
  double avg_ms = 0, p95_ms = 0, max_ms = 0;
  double rss_mb = 0, peak_rss_mb = 0;
};

struct DiagState {
  std::mutex mu;
  DiagOptions opts;
  std::vector<StageRec> stages;  // in order of first occurrence
  std::vector<std::string> warnings;
  uint64_t warnings_dropped = 0;
  std::string fatal;
  bool finished = false;
};

DiagState& State();
// Frame-time statistics and resident memory now.
Metrics CollectMetrics();
// "dll!name" lookup helper: source-scan status or "unknown".
std::string HleStatus(const std::string& dll, const std::string& name);
// True if a warning text reports unsupported functionality.
bool IsUnsupported(const std::string& warning);

}  // namespace cmr

#endif  // CMR_NATIVE_APP_DIAG_STATE_H_
