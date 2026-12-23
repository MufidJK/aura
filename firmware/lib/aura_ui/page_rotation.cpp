#include "page_rotation.h"

// All times are compared with unsigned subtraction, so that the millisecond counter
// wrapping around (every 49 days) does not break anything.

void PageRotation::begin(uint32_t nowMs) {
  page_ = kPageRoom;
  sinceMs_ = nowMs;
  showMs_ = kPageRotateMs;
}

bool PageRotation::update(uint32_t nowMs, const RotationInput &input) {
  const uint8_t before = page();
  learning_ = input.learning;

  if (stay_ || learning_ || input.covered) {
    // Waiting. When this ends, the page gets its full time.
    sinceMs_ = nowMs;
    showMs_ = kPageRotateMs;
  } else if (nowMs - sinceMs_ >= showMs_) {
    page_ = (page_ + 1) % kPageCount;
    if (page_ == kPageSystem && !input.sensorError) page_ = kPageRoom;
    sinceMs_ = nowMs;
    showMs_ = kPageRotateMs;
  }
  return page() != before;
}

void PageRotation::next(uint32_t nowMs) {
  if (learning_) return;
  page_ = (page_ + 1) % kPageCount;
  sinceMs_ = nowMs;
  showMs_ = kPageHoldMs;
}
