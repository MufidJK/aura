#include "cooling_recorder.h"

bool CoolingRecorder::update(uint32_t nowMs, AcPowerState power, bool tempOk, int16_t tempTenthsC,
                             CoolingSession &finished) {
  if (power == AcPowerState::Off) {
    if (!off_) {
      off_ = true;
      offLong_ = false;
      offMs_ = nowMs;
    }
    if (nowMs - offMs_ >= kCoolingOffBeforeMs) offLong_ = true;
    if (running_ && nowMs - offMs_ > kCoolingMaxPauseMs) return finish(offMs_, finished);
  } else if (power == AcPowerState::On) {
    if (off_ && (offLong_ || nowMs - offMs_ >= kCoolingOffBeforeMs)) start(nowMs);
    off_ = false;
  } else {
    const uint32_t endMs = off_ ? offMs_ : nowMs;
    off_ = false;
    if (running_) return finish(endMs, finished);
  }

  if (!running_) return false;
  sample(nowMs, tempOk, tempTenthsC);
  if (next_ < kCoolingPoints) return false;
  return finish(off_ ? offMs_ : nowMs, finished);
}

void CoolingRecorder::start(uint32_t nowMs) {
  running_ = true;
  onMs_ = nowMs;
  next_ = 0;
  for (int16_t &tenths : session_.tenthsC) tenths = kNoTemperature;
}

void CoolingRecorder::sample(uint32_t nowMs, bool tempOk, int16_t tempTenthsC) {
  const size_t due = (nowMs - onMs_) / kCoolingStepMs;
  if (due < next_) return;
  // Moments that were skipped, because nobody called for a while, stay missing.
  if (tempOk && due < kCoolingPoints) session_.tenthsC[due] = tempTenthsC;
  next_ = due + 1;
}

bool CoolingRecorder::finish(uint32_t endMs, CoolingSession &finished) {
  running_ = false;

  size_t length = 0;  // up to and including the last temperature that counts
  size_t missing = 0;
  bool ended = session_.tenthsC[0] == kNoTemperature;
  for (size_t i = 0; i < kCoolingPoints; i++) {
    if (i * kCoolingStepMs > endMs - onMs_) ended = true;
    if (!ended && session_.tenthsC[i] != kNoTemperature) {
      length = i + 1;
      missing = 0;
    } else if (++missing > kCoolingMaxMissing) {
      ended = true;
    }
  }
  if (length < kCoolingMinPoints) return false;

  for (size_t i = 0; i < kCoolingPoints; i++) {
    finished.tenthsC[i] = i < length ? session_.tenthsC[i] : kNoTemperature;
  }
  return true;
}
