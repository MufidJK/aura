#include "beep_player.h"

namespace {

constexpr uint32_t kShortSteps[] = {kBeepMs};
constexpr uint32_t kConfirmSteps[] = {kBeepMs, kBeepGapMs, kBeepMs};
constexpr uint32_t kErrorSteps[] = {kBeepMs, kBeepGapMs, kBeepMs, kBeepGapMs, kBeepMs};

template <typename T, uint8_t N>
constexpr uint8_t lengthOf(const T (&)[N]) {
  return N;
}

}  // namespace

bool BeepPlayer::play(BeepPattern pattern, uint32_t nowMs) {
  if (quiet_ && pattern != BeepPattern::Confirm) return false;

  switch (pattern) {
    case BeepPattern::Short:
      steps_ = kShortSteps;
      stepCount_ = lengthOf(kShortSteps);
      break;
    case BeepPattern::Confirm:
      steps_ = kConfirmSteps;
      stepCount_ = lengthOf(kConfirmSteps);
      break;
    case BeepPattern::Error:
      steps_ = kErrorSteps;
      stepCount_ = lengthOf(kErrorSteps);
      break;
  }
  startMs_ = nowMs;
  return true;
}

bool BeepPlayer::shouldSound(uint32_t nowMs) {
  if (steps_ == nullptr) return false;

  // Unsigned subtraction, so the millisecond counter wrapping around is fine.
  const uint32_t elapsedMs = nowMs - startMs_;
  uint32_t stepEndMs = 0;
  for (uint8_t i = 0; i < stepCount_; i++) {
    stepEndMs += steps_[i];
    if (elapsedMs < stepEndMs) return i % 2 == 0;
  }
  steps_ = nullptr;  // finished, and stays finished when the counter wraps
  return false;
}
