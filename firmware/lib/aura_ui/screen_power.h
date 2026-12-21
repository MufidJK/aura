// Decides whether the OLED is on (PRD FR-14: "the screen turns off when the room
// is dark", NFR-08: no bright light at night). Plain C++ with no Arduino or
// library headers, so it can be unit-tested on a computer: the caller passes the
// time in milliseconds and the light level.
//
// Rules, all with unsigned time subtraction so that the millisecond counter
// wrapping around (every 49 days) does not break anything:
// - Dark: lux below kScreenOffBelowLux for kScreenDarkHoldMs in a row. The
//   screen goes off. It comes on again when lux is above kScreenOnAboveLux
//   (hysteresis: between the two values it keeps its state).
// - A button press wakes the screen for kScreenWakeMs, even in the dark.
// - If the light sensor is in error, the screen stays on (fail safe: the user
//   must still see the device).

#pragma once

#include <stdint.h>

// Proposed (to be confirmed by the team).
constexpr float kScreenOffBelowLux = 5.0f;
constexpr float kScreenOnAboveLux = 15.0f;
constexpr uint32_t kScreenDarkHoldMs = 10000;
constexpr uint32_t kScreenWakeMs = 30000;

class ScreenPower {
 public:
  // Call on every loop. lightOk is false when the light sensor has no usable
  // value (not found, still waiting, or in error); lux is then ignored.
  void update(uint32_t nowMs, bool lightOk, float lux);

  // Any button press, from nowMs on. A new press restarts the time.
  void wake(uint32_t nowMs);

  // The state as of the last update() or wake().
  bool screenOn() const { return !dark_ || wakeActive_; }
  // True when the room counts as dark, whatever a wake-up says.
  bool dark() const { return dark_; }

 private:
  bool dark_ = false;
  bool belowActive_ = false;  // lux has been below the limit since belowSinceMs_
  uint32_t belowSinceMs_ = 0;
  bool wakeActive_ = false;
  uint32_t wakeStartMs_ = 0;
};
