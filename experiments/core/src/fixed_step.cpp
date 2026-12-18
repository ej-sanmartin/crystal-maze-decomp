#include "cmr/fixed_step.hpp"

#include <algorithm>

namespace cmr {

FixedStepper::FixedStepper(const Clock& clock, std::int64_t step_nanos,
                           int max_updates)
    : clock_(clock),
      step_(step_nanos > 0 ? step_nanos : 1),
      max_updates_(std::max(1, max_updates)),
      last_(clock.NowNanos()) {}

StepResult FixedStepper::Advance() {
  const std::int64_t now = clock_.NowNanos();
  accumulator_ += std::max<std::int64_t>(0, now - last_);
  last_ = now;
  StepResult result;
  while (accumulator_ >= step_ && result.updates < max_updates_) {
    accumulator_ -= step_;
    ++result.updates;
  }
  if (accumulator_ >= step_) {
    accumulator_ = 0;  // Drop the backlog after hitting the cap.
  }
  result.alpha = static_cast<double>(accumulator_) / static_cast<double>(step_);
  return result;
}

}  // namespace cmr
