#include "screen_power.h"

void ScreenPower::update(uint32_t nowMs, bool lightOk, float lux) {
  // Ended here, so a wake-up cannot come back to life when the counter wraps.
  if (wakeActive_ && nowMs - wakeStartMs_ >= kScreenWakeMs) wakeActive_ = false;

  if (!lightOk) {
    // Fail safe: no light value means "not dark".
    dark_ = false;
    belowActive_ = false;
    return;
  }

  if (dark_) {
    if (lux > kScreenOnAboveLux) {
      dark_ = false;
      belowActive_ = false;
    }
    return;
  }

  if (lux < kScreenOffBelowLux) {
    if (!belowActive_) {
      belowActive_ = true;
      belowSinceMs_ = nowMs;
    } else if (nowMs - belowSinceMs_ >= kScreenDarkHoldMs) {
      dark_ = true;
      belowActive_ = false;
    }
  } else {
    belowActive_ = false;
  }
}

void ScreenPower::wake(uint32_t nowMs) {
  wakeActive_ = true;
  wakeStartMs_ = nowMs;
}
