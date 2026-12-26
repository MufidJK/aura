// Which slide the OLED shows under Features (PRD FR-14). Plain C++ with no Arduino or
// library headers, so it can be unit-tested on a computer: the caller passes the time in
// milliseconds, and every time difference is an unsigned subtraction, so the millis()
// wrap after 49.7 days does no harm.
//
// Rules:
// - The next slide comes after the slide time (setIntervalMs(), kPageRotateMs at start).
// - next() (button 2, the "page" command) shows the next slide at once. That slide stays
//   for kPageHoldMs, or for the slide time if that is longer.
// - Stay (the setting "Slides") stops the rotation. next() still changes the slide.
// - The SYSTEM slide is for maintenance: the rotation skips it, except while a sensor
//   is in error. next() always reaches it.
// - While an IR code is being learned, the AC page is shown and nothing rotates.
//   Afterwards the slide from before comes back.
// - While the slides are not shown (another screen, a notice, the setup page, the panel
//   off), the rotation waits. Afterwards the slide gets its full time.

#pragma once

#include <stdint.h>

// The slide time at start. 5 s was requested by Faiz (hardware) after the first test on
// the board.
constexpr uint32_t kPageRotateMs = 5000;
// Proposed (to be confirmed by the team).
constexpr uint32_t kPageHoldMs = 15000;

// The slides, in the order of the rotation.
constexpr uint8_t kPageRoom = 0;
constexpr uint8_t kPagePresence = 1;
constexpr uint8_t kPageRadar = 2;
constexpr uint8_t kPageAc = 3;
constexpr uint8_t kPageLightAir = 4;
constexpr uint8_t kPageNetwork = 5;
constexpr uint8_t kPageSystem = 6;
constexpr uint8_t kPageCount = 7;

struct RotationInput {
  bool covered;      // the slides are not on the screen (see above)
  bool learning;     // an IR code is being learned
  bool sensorError;  // at least one sensor is in error
};

class PageRotation {
 public:
  // The first page, with its full time from nowMs on.
  void begin(uint32_t nowMs);

  // Call on every loop. True if page() changed.
  bool update(uint32_t nowMs, const RotationInput &input);

  // The next page at once. Does nothing while a code is being learned.
  void next(uint32_t nowMs);

  // How long each slide stays. A new value restarts the time of the present slide.
  void setIntervalMs(uint32_t intervalMs, uint32_t nowMs);
  uint32_t intervalMs() const { return intervalMs_; }

  // How much of the time of this slide has passed, 0 to 1000; 0 with stay and while
  // learning.
  uint16_t progressPermille(uint32_t nowMs) const;

  void setStay(bool stay) { stay_ = stay; }
  bool stay() const { return stay_; }

  uint8_t page() const { return learning_ ? kPageAc : page_; }

 private:
  uint8_t page_ = kPageRoom;
  bool stay_ = false;
  bool learning_ = false;
  uint32_t intervalMs_ = kPageRotateMs;
  uint32_t sinceMs_ = 0;             // when the time of this slide began
  uint32_t showMs_ = kPageRotateMs;  // how long this slide stays
};
