#include "health.h"

#include <stdio.h>
#include <string.h>

namespace {

// A step shorter than this is not worth naming in a warning.
constexpr uint32_t kNamedStepMinUs = 1000;

}  // namespace

const char *stepName(Step step) {
  switch (step) {
    case Step::Radar:      return "radar poll";
    case Step::Ir:         return "IR send/receive";
    case Step::Buttons:    return "buttons";
    case Step::Commands:   return "serial command";
    case Step::RoomSensor: return "room sensor read";
    case Step::Light:      return "light read";
    case Step::Probe:      return "probe";
    case Step::Clock:      return "clock read";
    case Step::Net:        return "network";
    case Step::Display:    return "display redraw";
    case Step::StatusLine: return "status line";
    case Step::Count:      break;
  }
  return "?";
}

void Health::beginLoop() {
  memset(stepUs_, 0, sizeof(stepUs_));
}

void Health::addStep(Step step, uint32_t durationUs) {
  const size_t index = static_cast<size_t>(step);
  if (index >= kStepCount) return;
  // Stops at the maximum instead of wrapping back to 0.
  const uint32_t room = UINT32_MAX - stepUs_[index];
  stepUs_[index] += durationUs < room ? durationUs : room;
}

Step Health::mainStepOfLastLoop() const {
  Step main = Step::Count;
  uint32_t mainUs = kNamedStepMinUs - 1;
  for (size_t i = 0; i < kStepCount; i++) {
    if (stepUs_[i] > mainUs) {
      mainUs = stepUs_[i];
      main = static_cast<Step>(i);
    }
  }
  return main;
}

bool Health::endLoop(uint32_t durationUs, uint32_t warnAboveUs) {
  if (loopCount_ < UINT32_MAX) loopCount_++;
  lastLoopUs_ = durationUs;
  if (durationUs > longestLoopUs_) {
    longestLoopUs_ = durationUs;
    longestLoopMainStep_ = mainStepOfLastLoop();
  }
  if (durationUs > longestSinceTakeUs_) longestSinceTakeUs_ = durationUs;

  const bool slow = durationUs > warnAboveUs;
  if (slow && slowLoopCount_ < UINT32_MAX) slowLoopCount_++;
  return slow;
}

uint32_t Health::takeLongestSinceLastTakeUs() {
  const uint32_t longest = longestSinceTakeUs_;
  longestSinceTakeUs_ = 0;
  return longest;
}

void Health::describeLastLoop(char *out, size_t size) const {
  if (out == nullptr || size == 0) return;
  out[0] = '\0';
  size_t used = 0;
  for (size_t i = 0; i < kStepCount; i++) {
    if (stepUs_[i] < kNamedStepMinUs) continue;
    const int written =
        snprintf(out + used, size - used, "%s%s %u.%u ms", used > 0 ? ", " : "",
                 stepName(static_cast<Step>(i)), static_cast<unsigned>(stepUs_[i] / 1000),
                 static_cast<unsigned>(stepUs_[i] % 1000 / 100));
    if (written < 0 || static_cast<size_t>(written) >= size - used) return;  // cut short
    used += static_cast<size_t>(written);
  }
  if (used == 0) {
    snprintf(out, size, "no single step took 1 ms or more");
  }
}
