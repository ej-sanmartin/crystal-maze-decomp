// Fixed-timestep simulation driver with an injectable clock.
//
// Demonstrates separating "when to update" from "how to read time": the
// platform supplies a Clock; the driver turns elapsed time into a bounded
// number of fixed updates plus an interpolation alpha for rendering. Using an
// injectable clock makes the loop deterministic under test.
#ifndef CMR_FIXED_STEP_HPP_
#define CMR_FIXED_STEP_HPP_

#include <cstdint>

namespace cmr {

class Clock {
 public:
  virtual ~Clock() = default;
  // Monotonic time in nanoseconds.
  virtual std::int64_t NowNanos() const = 0;
};

struct StepResult {
  int updates = 0;     // Number of fixed updates to run this frame.
  double alpha = 0.0;  // Leftover fraction of a step, in [0, 1).
};

class FixedStepper {
 public:
  // `step_nanos` > 0. `max_updates` bounds catch-up after a long stall
  // (the classic "spiral of death" guard).
  FixedStepper(const Clock& clock, std::int64_t step_nanos,
               int max_updates = 5);

  // Samples the clock and returns how many fixed updates are due.
  StepResult Advance();

 private:
  const Clock& clock_;
  std::int64_t step_;
  int max_updates_;
  std::int64_t last_;
  std::int64_t accumulator_ = 0;
};

}  // namespace cmr

#endif  // CMR_FIXED_STEP_HPP_
