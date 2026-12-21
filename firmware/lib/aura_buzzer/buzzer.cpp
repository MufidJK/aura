// Device-only file: skipped by the native unit-test build (pio test -e native).
#ifdef ARDUINO

#include "buzzer.h"

#include <Arduino.h>

// The three types and their idle level on GPIO12:
//   AURA_BUZZER_PASSIVE_PIEZO:      idle LOW. A bare piezo takes no current at rest,
//                                   and LOW is the pin level at reset. Tone: normal PWM.
//   AURA_BUZZER_ACTIVE_LOW:         idle HIGH. The module sounds while its input is
//                                   LOW, so HIGH keeps its transistor off. It makes
//                                   its own tone: the pin is only switched.
//   AURA_BUZZER_PASSIVE_MODULE_LOW: idle HIGH, for the same reason. It needs a tone,
//                                   so the PWM output is inverted in hardware
//                                   (ledcOutputInvert): duty 0 = pin HIGH = silent,
//                                   and the tone runs with its levels swapped. Idle
//                                   LOW here would keep the transistor on all the
//                                   time: a steady current through the buzzer coil.

namespace {

#if AURA_BUZZER_TYPE == AURA_BUZZER_PASSIVE_PIEZO
constexpr uint8_t kIdleLevel = LOW;
#else
constexpr uint8_t kIdleLevel = HIGH;
#endif

#if AURA_BUZZER_TYPE == AURA_BUZZER_PASSIVE_PIEZO || \
    AURA_BUZZER_TYPE == AURA_BUZZER_PASSIVE_MODULE_LOW
#define AURA_BUZZER_USES_PWM 1
// The resolution that ledcWriteTone() of Arduino-ESP32 core 3 uses.
constexpr uint8_t kPwmResolutionBits = 10;
#endif

}  // namespace

bool Buzzer::begin() {
  // digitalWrite() only works on a pin that pinMode() has set up, so for the two
  // module types (idle HIGH) the pin can be LOW for a few microseconds between
  // the two calls. That is far too short to be heard.
  pinMode(kBuzzerPin, OUTPUT);
  digitalWrite(kBuzzerPin, kIdleLevel);
  on_ = false;
  testing_ = false;

#ifdef AURA_BUZZER_USES_PWM
  if (!ledcAttach(kBuzzerPin, kBuzzerToneHz, kPwmResolutionBits)) {
    pinMode(kBuzzerPin, OUTPUT);
    digitalWrite(kBuzzerPin, kIdleLevel);
    return false;
  }
#if AURA_BUZZER_TYPE == AURA_BUZZER_PASSIVE_MODULE_LOW
  // Right after the attach, because ledcAttach() hands the pin to the LEDC
  // channel with duty 0 and no inversion, which drives it LOW (core 3.3.13,
  // esp32-hal-ledc.c). ledcOutputInvert() then reconnects the same channel with
  // the output inverted, which makes the pin HIGH again. For a module that
  // sounds while LOW, the pin is LOW from the attach until this call returns:
  // microseconds with the default log level (nothing is printed in between), too
  // short to be heard. With CORE_DEBUG_LEVEL 3 or more, ledcAttach() prints a
  // log line just before it returns, and that line makes the LOW time longer.
  if (!ledcOutputInvert(kBuzzerPin, true)) {
    // The channel is attached at this point, so detach it. ledcDetach() also
    // clears the inversion, then the pin goes back to a plain output.
    ledcDetach(kBuzzerPin);
    pinMode(kBuzzerPin, OUTPUT);
    digitalWrite(kBuzzerPin, kIdleLevel);
    return false;
  }
#endif
  silence();
#endif
  return true;
}

void Buzzer::sound(uint32_t hz) {
#ifdef AURA_BUZZER_USES_PWM
  // 50 % duty. In the module build the hardware inversion swaps the levels, which
  // does not change the tone.
  ledcWriteTone(kBuzzerPin, hz);
#else
  (void)hz;
  digitalWrite(kBuzzerPin, LOW);
#endif
}

void Buzzer::silence() {
#if AURA_BUZZER_TYPE == AURA_BUZZER_PASSIVE_PIEZO
  // Duty 0 holds the pin LOW. ledcWriteTone(pin, 0) in the core does the same.
  ledcWrite(kBuzzerPin, 0);
#elif AURA_BUZZER_TYPE == AURA_BUZZER_PASSIVE_MODULE_LOW
  // Duty 0 holds the PWM signal LOW, and the inversion makes that a HIGH pin.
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
#ifdef AURA_BUZZER_USES_PWM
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

#endif  // ARDUINO
