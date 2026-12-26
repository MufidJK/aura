#include "page_rotation.h"

// All times are compared with unsigned subtraction, so that the millisecond counter
// wrapping around (every 49 days) does not break anything.

void PageRotation::begin(uint32_t nowMs) {
  page_ = kPageRoom;
  sinceMs_ = nowMs;
  showMs_ = intervalMs_;
}

bool PageRotation::update(uint32_t nowMs, const RotationInput &input) {
  const uint8_t before = page();
  learning_ = input.learning;

  if (stay_ || learning_ || input.covered) {
    // Waiting. When this ends, the page gets its full time.
    sinceMs_ = nowMs;
    showMs_ = intervalMs_;
  } else if (nowMs - sinceMs_ >= showMs_) {
    page_ = (page_ + 1) % kPageCount;
    if (page_ == kPageSystem && !input.sensorError) page_ = kPageRoom;
    sinceMs_ = nowMs;
    showMs_ = intervalMs_;
  }
  return page() != before;
}

void PageRotation::next(uint32_t nowMs) {
  if (learning_) return;
  page_ = (page_ + 1) % kPageCount;
  sinceMs_ = nowMs;
  showMs_ = intervalMs_ > kPageHoldMs ? intervalMs_ : kPageHoldMs;
}

void PageRotation::setIntervalMs(uint32_t intervalMs, uint32_t nowMs) {
  if (intervalMs == intervalMs_ || intervalMs == 0) return;
  intervalMs_ = intervalMs;
  sinceMs_ = nowMs;
  showMs_ = intervalMs;
}

uint16_t PageRotation::progressPermille(uint32_t nowMs) const {
  if (stay_ || learning_) return 0;
  const uint32_t passed = nowMs - sinceMs_;
  if (passed >= showMs_) return 1000;
  return static_cast<uint16_t>(static_cast<uint64_t>(passed) * 1000 / showMs_);
}
