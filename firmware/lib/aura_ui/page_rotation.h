// Which data page the OLED shows (PRD FR-14). Plain C++ with no Arduino or library
// headers, so it can be unit-tested on a computer: the caller passes the time in
// milliseconds, and every time difference is an unsigned subtraction, so the
// millis() wrap after 49.7 days does no harm.
//
// Rules:
// - The next page comes after kPageRotateMs.
// - next() (button 2, the "page" command) shows the next page at once. That page
//   stays for kPageHoldMs, and the rotation goes on from it.
// - Stay (the setting "Pages") stops the rotation. next() still changes the page.
// - The SYSTEM page is for maintenance: the rotation skips it, except while a sensor
//   is in error. next() always reaches it.
// - While an IR code is being learned, the AC page is shown and nothing rotates.
//   Afterwards the page from before comes back.
// - While something covers the page (a notice, the menu, the setup page) or the panel
//   is off, the rotation waits. Afterwards the page gets its full kPageRotateMs.

#pragma once

#include <stdint.h>

// Requested by Faiz (hardware) after the first test on the board.
constexpr uint32_t kPageRotateMs = 5000;
// Proposed (to be confirmed by the team).
constexpr uint32_t kPageHoldMs = 15000;

// The data pages, in the order of the rotation.
constexpr uint8_t kPageRoom = 0;
constexpr uint8_t kPagePresence = 1;
constexpr uint8_t kPageRadar = 2;
constexpr uint8_t kPageAc = 3;
constexpr uint8_t kPageLightAir = 4;
constexpr uint8_t kPageNetwork = 5;
constexpr uint8_t kPageSystem = 6;
constexpr uint8_t kPageCount = 7;

struct RotationInput {
  bool covered;      // a notice, the menu, or the setup page is shown, or the panel is off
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

  void setStay(bool stay) { stay_ = stay; }
  bool stay() const { return stay_; }

  uint8_t page() const { return learning_ ? kPageAc : page_; }

 private:
  uint8_t page_ = kPageRoom;
  bool stay_ = false;
  bool learning_ = false;
  uint32_t sinceMs_ = 0;             // when the time of this page began
  uint32_t showMs_ = kPageRotateMs;  // how long this page stays
};
