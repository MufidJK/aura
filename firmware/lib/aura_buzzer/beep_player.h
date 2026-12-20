// Beep patterns (PRD FR-15). Plain C++ with no Arduino headers, so it can be
// unit-tested on a computer: the caller passes the time in milliseconds, asks
// shouldSound() on every loop, and switches the buzzer to match.
//
// Every pattern is a fixed, short list of steps, so no pattern can leave the
// buzzer on. This holds as long as the caller keeps asking.

#pragma once

#include <stdint.h>

// Proposed (to be confirmed by the team): short enough to feel like a click,
// long enough to be heard.
constexpr uint32_t kBeepMs = 80;
constexpr uint32_t kBeepGapMs = 80;

enum class BeepPattern : uint8_t {
  Short,    // one beep: a button press
  Confirm,  // two beeps: the long press was accepted
  Error,    // three beeps
};

class BeepPlayer {
 public:
  // Starts a pattern and replaces the one that is playing. False if quiet mode
  // muted it.
  bool play(BeepPattern pattern, uint32_t nowMs);

  // True while the buzzer should be on. nowMs must not be older than the time
  // given to play().
  bool shouldSound(uint32_t nowMs);

  // Proposed (to be confirmed by the team): quiet mode mutes Short and Error.
  // Confirm still sounds, because the person is holding a button on purpose and
  // needs to know when to let go.
  void setQuiet(bool quiet) { quiet_ = quiet; }
  bool quiet() const { return quiet_; }

  void stop() { steps_ = nullptr; }

 private:
  // Durations that alternate on, off, on, and so on, starting with on.
  // nullptr when nothing is playing.
  const uint32_t *steps_ = nullptr;
  uint8_t stepCount_ = 0;
  uint32_t startMs_ = 0;
  bool quiet_ = false;
};
