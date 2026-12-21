#include "button.h"

// All times are compared with unsigned subtraction, so that the millisecond
// counter wrapping around (every 49 days) does not break anything.

ButtonEvent Button::update(bool pressed, uint32_t nowMs) {
  if (!started_) {
    started_ = true;
    raw_ = pressed;
    stable_ = pressed;
    rawSinceMs_ = nowMs;
    if (!pressed) return ButtonEvent::None;
    stuck_ = true;
    return ButtonEvent::StuckAtStart;
  }

  if (pressed != raw_) {
    raw_ = pressed;
    rawSinceMs_ = nowMs;
  }

  if (raw_ != stable_) {
    // Waiting for the new level to stay. No long press in the meantime: the
    // button may just have been let go.
    if (nowMs - rawSinceMs_ < kButtonDebounceMs) return ButtonEvent::None;
    stable_ = raw_;

    if (stable_) {
      pressStartMs_ = rawSinceMs_;
      longPressFired_ = false;
      return ButtonEvent::Pressed;
    }
    if (stuck_) {
      // Seen released for the first time: works normally from now on. No
      // Released event, because there was no press.
      stuck_ = false;
      return ButtonEvent::None;
    }
    heldMs_ = rawSinceMs_ - pressStartMs_;
    return ButtonEvent::Released;
  }

  if (stable_ && !stuck_ && !longPressFired_ && longPressMs_ != 0 &&
      nowMs - pressStartMs_ >= longPressMs_) {
    longPressFired_ = true;
    return ButtonEvent::LongPress;
  }
  return ButtonEvent::None;
}
