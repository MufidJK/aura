// One push button: debounce, press, long press, and release. Plain C++ with no
// Arduino or library headers, so it can be unit-tested on a computer: the
// caller passes whether the pin reads pressed, and the time in milliseconds.
//
// Rules:
// - A level change counts only after it has been stable for kButtonDebounceMs.
// - Every event is reported once.
// - LongPress fires while the button is still held, so the user can be told to
//   let go.
// - A button that already reads pressed at the first update() is reported as
//   StuckAtStart and gives no Pressed or LongPress until it has been seen
//   released. A wrong leg pair or a short must not fire an action at power-on.

#pragma once

#include <stdint.h>

// ARCHITECTURE.md section 5 (ui) asks for 30 to 50 ms.
constexpr uint32_t kButtonDebounceMs = 40;

// Long press of button 2. PRD FR-13 says 5 to 10 seconds.
constexpr uint32_t kLongPressMs = 5000;

enum class ButtonEvent : uint8_t {
  None,
  Pressed,
  LongPress,
  Released,  // see heldMs() and longPressFired()
  StuckAtStart,
};

class Button {
 public:
  // longPressMs = 0: this button has no long press.
  explicit Button(uint32_t longPressMs = 0) : longPressMs_(longPressMs) {}

  // Call often with the current pin level. At most one event per call.
  ButtonEvent update(bool pressed, uint32_t nowMs);

  // For the last Released event: how long the button was down.
  uint32_t heldMs() const { return heldMs_; }
  // True if the current or last press already gave LongPress.
  bool longPressFired() const { return longPressFired_; }
  // Pressed since the start and not yet seen released.
  bool stuck() const { return stuck_; }

 private:
  const uint32_t longPressMs_;
  bool started_ = false;
  bool raw_ = false;     // last level seen
  bool stable_ = false;  // debounced level, true = pressed
  bool stuck_ = false;
  bool longPressFired_ = false;
  uint32_t rawSinceMs_ = 0;    // when raw_ last changed
  uint32_t pressStartMs_ = 0;  // when the current press began
  uint32_t heldMs_ = 0;
};
