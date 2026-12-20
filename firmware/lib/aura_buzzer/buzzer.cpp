#include "buzzer.h"

#include <Arduino.h>

namespace {

#if AURA_BUZZER_TYPE == AURA_BUZZER_PASSIVE_PIEZO
constexpr uint8_t kIdleLevel = LOW;
// The resolution that ledcWriteTone() of Arduino-ESP32 core 3 uses.
constexpr uint8_t kPwmResolutionBits = 10;
#else
constexpr uint8_t kIdleLevel = HIGH;
#endif

}  // namespace

bool Buzzer::begin() {
  // digitalWrite() only works on a pin that pinMode() has set up, so the pin is
  // LOW for a few microseconds here. That is far too short to be heard.
  pinMode(kBuzzerPin, OUTPUT);
  digitalWrite(kBuzzerPin, kIdleLevel);
  on_ = false;
  testing_ = false;

#if AURA_BUZZER_TYPE == AURA_BUZZER_PASSIVE_PIEZO
  if (!ledcAttach(kBuzzerPin, kBuzzerToneHz, kPwmResolutionBits)) {
    pinMode(kBuzzerPin, OUTPUT);
    digitalWrite(kBuzzerPin, kIdleLevel);
    return false;
  }
  silence();
#endif
  return true;
}

void Buzzer::sound(uint32_t hz) {
#if AURA_BUZZER_TYPE == AURA_BUZZER_PASSIVE_PIEZO
  ledcWriteTone(kBuzzerPin, hz);  // 50 % duty
#else
  (void)hz;
  digitalWrite(kBuzzerPin, LOW);
#endif
}

void Buzzer::silence() {
#if AURA_BUZZER_TYPE == AURA_BUZZER_PASSIVE_PIEZO
  // Duty 0 holds the pin LOW. ledcWriteTone(pin, 0) in the core does the same.
  ledcWrite(kBuzzerPin, 0);
#else
  digitalWrite(kBuzzerPin, HIGH);
#endif
}

void Buzzer::update(bool beepOn, uint32_t nowMs) {
  if (testing_) {
    if (!beepOn && nowMs - testStartMs_ < testLengthMs_) return;
    testing_ = false;
    silence();
    on_ = false;
  }
  // Only on a change: ledcWriteTone() sets up the timer again on every call.
  if (beepOn == on_) return;
  on_ = beepOn;
  if (on_) {
    sound(kBuzzerToneHz);
  } else {
    silence();
  }
}

bool Buzzer::testTone(uint32_t hz, uint32_t ms, uint32_t nowMs) {
#if AURA_BUZZER_TYPE == AURA_BUZZER_PASSIVE_PIEZO
  if (hz < kMinTestToneHz || hz > kMaxTestToneHz || ms == 0 || ms > kMaxTestToneMs) {
    return false;
  }
  testing_ = true;
  testStartMs_ = nowMs;
  testLengthMs_ = ms;
  sound(hz);
  return true;
#else
  (void)hz;
  (void)ms;
  (void)nowMs;
  return false;
#endif
}
