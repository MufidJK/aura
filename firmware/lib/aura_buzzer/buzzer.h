// Arduino driver for the buzzer chosen at build time (AURA_BUZZER_TYPE). It only
// switches the buzzer; BeepPlayer decides when.

#pragma once

#include <stdint.h>

#include "buzzer_config.h"

constexpr uint8_t kBuzzerPin = 12;  // ARCHITECTURE.md, section 4

// Passive piezo only. Proposed: small piezos are typically loudest at about 2 to
// 4 kHz. Use the block 7 "tone" command to find the best value for the real one.
constexpr uint32_t kBuzzerToneHz = 2000;

// Limits of testTone().
constexpr uint32_t kMinTestToneHz = 200;
constexpr uint32_t kMaxTestToneHz = 5000;
constexpr uint32_t kMaxTestToneMs = 1000;

class Buzzer {
 public:
  // Puts GPIO12 in its idle level (LOW for the passive piezo, HIGH for the
  // active module) and prepares the tone. Safe to call as the first line of
  // setup(). False if the PWM could not be set up: the buzzer stays silent.
  bool begin();

  // Call on every loop with BeepPlayer::shouldSound(). A beep ends a test tone;
  // otherwise a test tone runs until its time is over.
  void update(bool beepOn, uint32_t nowMs);

  // Passive piezo only: a tone of this frequency for this long, without waiting.
  // Ignores quiet mode, because someone asked for it. False in the active build
  // or outside the limits.
  bool testTone(uint32_t hz, uint32_t ms, uint32_t nowMs);

 private:
  void sound(uint32_t hz);  // passive piezo: hz; active module: any hz = on
  void silence();

  bool on_ = false;
  bool testing_ = false;
  uint32_t testStartMs_ = 0;
  uint32_t testLengthMs_ = 0;
};
