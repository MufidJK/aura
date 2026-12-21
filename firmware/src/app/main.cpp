// AURA application: the real firmware, growing one pull request at a time.
//
// It reads every sensor together, shows them on the OLED and in the serial log,
// runs the two buttons and the buzzer, decides the room state, and controls the AC
// by IR. It doubles as the "all blocks together for 30 minutes" test (wiring guide
// block 7, part D; see firmware/README.md).
//
// AC control (this version):
// - The IR codes of the AC remote are learned with "ac learn on" and "ac learn off"
//   and kept in RAM only: they are lost at reset, and learned again until a later
//   version stores them in flash.
// - EVERY transmission to the AC goes through requestAc() below, which asks the
//   safety gate (lib/aura_ac/safety_gate.h, rules Proposed, for Raden's review) and
//   is the only caller of AcIr::send(). Button 1, the serial commands, and the
//   empty-room automation all use it.
// - The empty-room automation (lib/aura_ac/empty_room_automation.h) can only ask for
//   OFF, once per empty period. Automation never turns the AC on.
// - No AC command is sent at boot (SR-04). GPIO5 (the IR transmitter) is set LOW as
//   the very first thing in setup() (SR-07); after that only lib/aura_ir drives it,
//   and leaves it LOW at the end of every send.
//
// What it does NOT do, on purpose:
// - It uses no WiFi, Bluetooth, MQTT, OTA, or NTP, and writes nothing to flash.
//   Settings (quiet mode, the presence timeout, auto on/off, the learned codes, the
//   clock aside) live in RAM and are lost at reset.
// - No schedules, no other IR devices, no temperature, mode, or fan control beyond
//   replaying the two learned codes.
//
// Run from the firmware/ folder:
//   pio run -e aura -t upload
//   pio device monitor
//
// Commands typed in the serial monitor, then Enter: help, status,
// time YYYY-MM-DD HH:MM:SS (WIB), quiet on, quiet off, page,
// presence timeout [minutes], ac on, ac off, ac learn on, ac learn off, ac cancel,
// ac codes, ac forget, auto on, auto off.

#include <Arduino.h>
#include <Wire.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "ac_ir.h"
#include "ac_types.h"
#include "active_temp_sensor.h"
#include "app_config.h"
#include "beep_player.h"
#include "button.h"
#include "buzzer.h"
#include "clock.h"
#include "display.h"
#include "empty_room_automation.h"
#include "health.h"
#include "light_sensor.h"
#include "line_reader.h"
#include "outlet_probe.h"
#include "presence.h"
#include "radar_link.h"
#include "safety_gate.h"
#include "screen_pages.h"
#include "screen_power.h"
#include "status_text.h"
#include "system_info.h"
#include "temp_humidity_tracker.h"
#include "time_command.h"

// SR-07: the QC-only "GPIO5 HIGH for 2 s" LED test of [env:test-block6] must never
// be built into the application. Nothing in [env:aura] sets this flag.
#if defined(AURA_IR_QC_MODE) && AURA_IR_QC_MODE
#error "AURA_IR_QC_MODE is the QC-only IR LED test (PRD SR-07): it must never be built into the application"
#endif

// The loop task is added to the task watchdog by enableLoopWDT() at the end of
// setup(). The timeout comes from the core's configuration (sdkconfig).
#ifndef CONFIG_ESP_TASK_WDT_TIMEOUT_S
#error "CONFIG_ESP_TASK_WDT_TIMEOUT_S is not defined: the loop watchdog timeout is unknown"
#endif

namespace {

// ---------------------------------------------------------------- State

#if AURA_BUZZER_TYPE == AURA_BUZZER_PASSIVE_PIEZO
constexpr const char *kBuzzerTypeText = "passive piezo (PWM tone, idle LOW)";
#elif AURA_BUZZER_TYPE == AURA_BUZZER_PASSIVE_MODULE_LOW
constexpr const char *kBuzzerTypeText = "passive module (PWM tone, sounds when LOW, idle HIGH)";
#else
constexpr const char *kBuzzerTypeText = "active module (sounds when LOW, idle HIGH)";
#endif

// What the boot scan found. 0x08 to 0x77 that are none of the three are listed
// as "other" (for example the RTC's EEPROM at 0x57, or an SHT31 at 0x44).
constexpr size_t kMaxOtherDevices = 8;
constexpr uint8_t kWireNoAnswer = 2;  // Wire.endTransmission(): no device at that address

struct I2cScan {
  bool oled;
  bool bh1750;
  bool rtc;
  bool busError;
  uint8_t busErrorCode;
  uint8_t busErrorAddress;
  uint8_t otherCount;
  uint8_t others[kMaxOtherDevices];
};

I2cScan i2cScan = {};

Button button1;                // no long press
Button button2(kLongPressMs);  // long press: WiFi setup, later
BeepPlayer beeper;
Buzzer buzzer;
RadarLink radar;
PresenceTracker presence(kPresenceEmptyTimeoutMs);
SafetyGate gate;
EmptyRoomAutomation automation;
AcIr acIr(kIrLearnWindowMs, kIrPauseAfterSendMs);
OutletProbe probe;
LightSensor light;
Clock rtcClock;
Display display;
ScreenPower screenPower;
Health health;
LineReader lineReader;

TempHumiditySensor *roomSensor = nullptr;
TempHumidityTracker roomTracker;
uint32_t roomReads = 0;
uint32_t roomFailedReads = 0;
const char *roomLastError = nullptr;  // static text from the sensor, nullptr if none yet

ClockReading clockReading = {false, 0};  // the last read, once per second

uint32_t button1Presses = 0;
uint32_t button2Presses = 0;
uint32_t button2LongPresses = 0;

uint8_t page = 0;
uint32_t lastInteractionMs = 0;  // last button press or "page" command
const char *noticeText = nullptr;
uint32_t noticeStartMs = 0;
char acNoticeBuffer[48];  // the text of the latest AC notice (noticeText points here)

// After the gate said "too fast" to the automation, it is not asked again until the
// wait is over, so that the log shows one line, not one per pass of loop().
bool automationHold = false;
uint32_t automationHoldStartMs = 0;
uint32_t automationHoldMs = 0;

bool buzzerReady = false;
uint32_t displayDraws = 0;
uint32_t roomReadIntervalMs = kRoomReadIntervalMs;

// Times one step of loop() and adds it to the health record when it goes out of scope.
class ScopedStep {
 public:
  explicit ScopedStep(Step step) : step_(step), startUs_(micros()) {}
  ~ScopedStep() { health.addStep(step_, micros() - startUs_); }
  ScopedStep(const ScopedStep &) = delete;
  ScopedStep &operator=(const ScopedStep &) = delete;

 private:
  Step step_;
  uint32_t startUs_;
};

// ---------------------------------------------------------------- Helpers

uint32_t uptimeSeconds() {
  // 64 bits from the ESP timer, so the uptime does not wrap after 49 days like
  // millis() does.
  return static_cast<uint32_t>(esp_timer_get_time() / 1000000);
}

int32_t toTenths(float value) { return static_cast<int32_t>(lroundf(value * 10.0f)); }

// Skips the padding that status_text.h puts on the left.
const char *trimmed(const char *text) {
  while (*text == ' ') text++;
  return text;
}

void beep(BeepPattern pattern) { beeper.play(pattern, millis()); }

void showNotice(const char *text, uint32_t now) {
  noticeText = text;
  noticeStartMs = now;
  Serial.println(text);
}

const char *radarStepText(RadarStep step) {
  switch (step) {
    case RadarStep::NotSent:  return "not sent";
    case RadarStep::NoAnswer: return "no answer";
    case RadarStep::Refused:  return "refused, or data this program cannot read";
    case RadarStep::Ok:       return "ok";
  }
  return "?";
}

const char *probeStatusText() {
  switch (probe.status()) {
    case ProbeStatus::Waiting:      return "waiting for a reading";
    case ProbeStatus::NotConnected: return "not connected (optional)";
    case ProbeStatus::Ok:           return "ok";
    case ProbeStatus::Error:        return "ERROR";
  }
  return "?";
}

const char *lightStatusText() {
  switch (light.status()) {
    case LightStatus::NotStarted: return "not found";
    case LightStatus::Waiting:    return "waiting for a reading";
    case LightStatus::Ok:         return "ok";
    case LightStatus::Error:      return "ERROR";
  }
  return "?";
}

const char *clockStatusText() {
  switch (rtcClock.status()) {
    case ClockStatus::NotStarted: return "not found";
    case ClockStatus::NotSet:     return "not set: type time YYYY-MM-DD HH:MM:SS (WIB)";
    case ClockStatus::Ok:         return "ok";
    case ClockStatus::Error:      return "ERROR (stopped answering)";
  }
  return "?";
}

// The sensors that need attention, for the system page and the log. A probe that
// is not connected is not an error: it is optional.
uint8_t sensorErrorMask() {
  uint8_t mask = 0;
  if (roomTracker.sensorError()) mask |= kErrorRoom;
  if (light.status() == LightStatus::Error || light.status() == LightStatus::NotStarted) {
    mask |= kErrorLight;
  }
  if (radar.stale()) mask |= kErrorRadar;
  if (probe.status() == ProbeStatus::Error) mask |= kErrorProbe;
  if (rtcClock.status() == ClockStatus::Error || rtcClock.status() == ClockStatus::NotStarted) {
    mask |= kErrorClock;
  }
  return mask;
}

void printSensorErrors(uint8_t mask) {
  if (mask == 0) {
    Serial.print("none");
    return;
  }
  for (uint8_t bit = 0; bit < kErrorBitCount; bit++) {
    if ((mask & (1u << bit)) != 0) Serial.printf("%s ", sensorErrorName(bit));
  }
}

void printCivil(const CivilTime &time) {
  Serial.printf("%04u-%02u-%02u %02u:%02u:%02u", time.year, time.month, time.day, time.hour,
                time.minute, time.second);
}

void printWibAndUtc(uint32_t utcSeconds) {
  printCivil(civilFromUnix(wibFromUtc(utcSeconds)));
  Serial.print(" WIB | ");
  printCivil(civilFromUnix(utcSeconds));
  Serial.print(" UTC");
}

// "14 min 05 s", from milliseconds (rounded down to whole seconds).
void printMinutesSeconds(uint32_t ms) {
  const uint32_t seconds = ms / 1000;
  Serial.printf("%lu min %02lu s", static_cast<unsigned long>(seconds / 60),
                static_cast<unsigned long>(seconds % 60));
}

// ---------------------------------------------------------------- Presence

// What the radar sends to the presence logic (rule 1 and 2 of presence.h).
PresenceInput presenceInput() {
  PresenceInput input;
  input.uartFresh = !radar.stale();
  input.uartTarget = radar.hasReport() && radar.report().hasTarget();
  input.outHigh = digitalRead(kPinRadarOut) == HIGH;
  return input;
}

// One line at every change of the room state, with the WIB time if the clock is
// set (it is read once per second, so it can be up to a second old) and the uptime.
void printPresenceChange(PresenceState before, PresenceState after) {
  Serial.printf("presence: %s -> %s (source: %s)", presenceStateText(before),
                presenceStateText(after),
                presence.degraded() ? "OUT pin only, radar UART stale" : "radar UART");
  if (clockReading.valid) {
    Serial.print(" | ");
    printCivil(civilFromUnix(wibFromUtc(clockReading.utcSeconds)));
    Serial.print(" WIB");
  }
  Serial.printf(" | up %lu s\n", static_cast<unsigned long>(uptimeSeconds()));
}

// True if the room state changed.
bool updatePresence(uint32_t now) {
  const PresenceState before = presence.state();
  if (!presence.update(presenceInput(), now)) return false;
  printPresenceChange(before, presence.state());
  return true;
}

// Seconds left until the room counts as empty, rounded up.
uint32_t presenceSecondsLeft(uint32_t now) {
  const uint32_t ms = presence.msUntilEmpty(now);
  return ms / 1000 + (ms % 1000 != 0 ? 1 : 0);
}

// ---------------------------------------------------------------- AC control

// "2 min 40 s", or "40 s" below a minute. Rounded UP to whole seconds, so that a
// wait is never shown shorter than it is.
void printWaitLeft(uint32_t ms) {
  const uint32_t seconds = ms / 1000 + (ms % 1000 != 0 ? 1 : 0);
  if (seconds >= 60) {
    Serial.printf("%lu min %02lu s", static_cast<unsigned long>(seconds / 60),
                  static_cast<unsigned long>(seconds % 60));
  } else {
    Serial.printf("%lu s", static_cast<unsigned long>(seconds));
  }
}

// The 3 s notice on the screen (rows 7 and 8): "AC off: sent", "AC on refused: wait
// 2m 40s", "AC off refused: no code learned". At most 42 characters in practice.
void showAcNotice(AcCommand command, const GateDecision &decision, uint32_t now) {
  if (decision.allowed()) {
    snprintf(acNoticeBuffer, sizeof(acNoticeBuffer), "AC %s: sent", acCommandText(command));
  } else if (decision.waitMs > 0) {
    const uint32_t seconds = decision.waitMs / 1000 + (decision.waitMs % 1000 != 0 ? 1 : 0);
    if (seconds >= 60) {
      snprintf(acNoticeBuffer, sizeof(acNoticeBuffer), "AC %s refused: wait %lum %02lus",
               acCommandText(command), static_cast<unsigned long>(seconds / 60),
               static_cast<unsigned long>(seconds % 60));
    } else {
      snprintf(acNoticeBuffer, sizeof(acNoticeBuffer), "AC %s refused: wait %lus",
               acCommandText(command), static_cast<unsigned long>(seconds));
    }
  } else {
    snprintf(acNoticeBuffer, sizeof(acNoticeBuffer), "AC %s refused: %s", acCommandText(command),
             gateVerdictText(decision.verdict));
  }
  // Not showNotice(): the log line of requestAc() already says it.
  noticeText = acNoticeBuffer;
  noticeStartMs = now;
}

GateContext buildGateContext(uint32_t now) {
  GateContext context = {};
  context.nowMs = now;
  context.onCodeLearned = acIr.hasCode(AcCommand::On);
  context.offCodeLearned = acIr.hasCode(AcCommand::Off);
  context.offCodeIsRealOff = acIr.offCodeIsRealOff();
  context.presenceUnknown = presence.state() == PresenceState::Unknown;
  context.presenceDegraded = presence.degraded();
  context.radarError = radar.stale();
  return context;
}

// THE ONLY PLACE THAT SENDS AN IR CODE TO THE AC (ARCHITECTURE.md section 7). Button
// 1, the serial commands, and the automation all call it. It builds the context,
// asks the safety gate, sends only if the gate says Send, tells the gate what went
// out, beeps, shows a 3 s notice, and logs one line:
//   ac: off requested by button -> sent
//   ac: on requested by serial -> refused: compressor rest, 2 min 40 s left
//
// Beeps: a person who asked (button, serial) hears Confirm when it was sent and
// Error when it was refused. The automation is silent when refused, and plays the
// short beep (muted by quiet mode) when it turned the AC off: nobody asked, and a
// refusal in an empty room is not worth waking anyone for.
//
// Returns the gate's decision, which the automation records. A send that failed after
// the gate said Send (the slot was empty) is returned as RefusedNoCode.
GateDecision requestAc(AcCommand command, AcSource source) {
  const bool asked = source != AcSource::Automation;
  uint32_t now = millis();
  const GateDecision decision = gate.check(command, source, buildGateContext(now));
  Serial.printf("ac: %s requested by %s -> ", acCommandText(command), acSourceText(source));

  if (!decision.allowed()) {
    Serial.printf("refused: %s", gateVerdictText(decision.verdict));
    if (decision.waitMs > 0) {
      Serial.print(", ");
      printWaitLeft(decision.waitMs);
      Serial.print(" left");
    }
    Serial.println();
    showAcNotice(command, decision, now);
    if (asked) beep(BeepPattern::Error);
    return decision;
  }

  const IrSendResult result = acIr.send(command);  // blocks for the length of the message
  now = millis();
  if (result == IrSendResult::NoCode) {
    Serial.println("failed: the code slot is empty, nothing was sent");
    const GateDecision failed = {GateVerdict::RefusedNoCode, 0};
    showAcNotice(command, failed, now);
    if (asked) beep(BeepPattern::Error);
    return failed;
  }

  gate.recordSent(command, now);
  Serial.printf("sent (%s). Known AC power: %s\n",
                result == IrSendResult::SentEncoder ? "protocol encoder" : "raw timings at 38 kHz",
                acPowerStateText(gate.knownPower()));
  showAcNotice(command, decision, now);
  beep(asked ? BeepPattern::Confirm : BeepPattern::Short);
  return decision;
}

void printIrCapture() {
  irPrintCode(Serial, acIr.lastCapture());
  Serial.println();
}

void printLearnRejected(LearnReject reason) {
  switch (reason) {
    case LearnReject::Overflow:
      Serial.println("Not stored: the code is longer than the capture buffer, so it is cut off.");
      break;
    case LearnReject::Repeat:
      Serial.println("Not stored: that was only a repeat signal. Press the button again.");
      break;
    case LearnReject::TooShort:
      Serial.println("Not stored: too short, it looks like noise.");
      break;
    case LearnReject::DoesNotFit:
      Serial.println("Not stored: the raw timings do not fit in a slot.");
      break;
    case LearnReject::IsOffCode:
      Serial.println("Not stored: this is an OFF code, but the ON code is being learned. Press the ON button.");
      break;
    case LearnReject::IsOnCode:
      Serial.println("Not stored: this is an ON code, but the OFF code is being learned. Press the OFF button.");
      break;
    case LearnReject::None:
      break;
  }
  Serial.println("Still listening until the time is up (ac cancel stops it).");
}

void printLearnStored(const IrEvent &event) {
  Serial.printf("Stored the %s code: ", acCommandText(event.slot));
  irPrintCode(Serial, acIr.code(event.slot));
  Serial.println();
  Serial.println("It is kept in RAM only and is lost at reset.");
  if (event.slot == AcCommand::On) {
    if (event.check == LearnCheck::AcceptUnreadable) {
      Serial.println("Note: AURA cannot read the power state from this ON code. It is accepted.");
    }
  } else if (event.check == LearnCheck::Accept) {
    Serial.println("This OFF code is a real off (the library decodes it as power off): automatic off can use it.");
  } else {
    Serial.println(
        "WARNING: AURA cannot read the power state from this OFF code, so it is not known to be a "
        "real off. AUTO-OFF IS DISABLED for this remote (gate rule 5): the code could turn an AC "
        "that is already off ON. The button and ac off still work.");
  }
  if (event.toggleOnly) {
    Serial.println(
        "WARNING: the ON code and the OFF code are the same. This remote only toggles power. "
        "Auto-off is disabled for it (gate rule 5).");
  }
}

// Receives, learns, and tells the gate what the original remote did (PRD FR-06).
void irStep(uint32_t now) {
  const IrEvent event = acIr.poll(now);

  if (event.heard) {
    // The remote's own press changed the AC, also while a code is being learned.
    gate.recordHeard(event.heardPower, millis());
    Serial.printf("ir: heard the original remote: AC power %s. ", acPowerStateText(event.heardPower));
    printIrCapture();
  } else if (event.captured && acIr.learning()) {
    Serial.print("ir: received: ");
    printIrCapture();
  }

  switch (event.learn) {
    case LearnResult::None:
      break;
    case LearnResult::Rejected:
      printLearnRejected(event.reject);
      break;
    case LearnResult::Stored:
      printLearnStored(event);
      break;
    case LearnResult::TimedOut:
      Serial.printf("Nothing valid received in %lu s: the %s code was not changed.\n",
                    static_cast<unsigned long>(kIrLearnWindowMs / 1000), acCommandText(event.slot));
      break;
  }
}

// The empty-room automation (FR-08): once per empty period, asks the gate for OFF.
void automationStep(uint32_t now) {
  automation.observePower(gate.knownPower());
  if (automationHold) {
    if (now - automationHoldStartMs < automationHoldMs) return;
    automationHold = false;
  }
  if (!automation.wantsOff(presence.state(), gate.knownPower())) return;

  const GateDecision decision = requestAc(AcCommand::Off, AcSource::Automation);
  const uint32_t after = millis();
  automation.recordAttempt(decision.verdict, after);
  if (decision.verdict == GateVerdict::RefusedTooFast) {
    automationHold = true;
    automationHoldStartMs = after;
    automationHoldMs = decision.waitMs;
  }
}

// ---------------------------------------------------------------- Status data

StatusData collectStatus() {
  StatusData data = {};
  data.page = page;

  data.timeValid = clockReading.valid;
  if (clockReading.valid) {
    const CivilTime wib = civilFromUnix(wibFromUtc(clockReading.utcSeconds));
    data.wibHour = wib.hour;
    data.wibMinute = wib.minute;
  }

  // Only a value the tracker allows may be shown (SR-02): not an old or failed one.
  data.roomValid = roomTracker.hasUsableValue();
  if (data.roomValid) {
    data.temperatureTenthsC = toTenths(roomTracker.lastValidReading().temperatureC);
    data.humidityPct = static_cast<int32_t>(lroundf(roomTracker.lastValidReading().humidityPct));
  }
  data.roomSensorName = roomSensor != nullptr ? roomSensor->name() : nullptr;

  data.lightValid = light.status() == LightStatus::Ok;
  if (data.lightValid) data.luxTenths = toTenths(light.lux());

  data.probeValid = probe.status() == ProbeStatus::Ok;
  if (data.probeValid) data.probeTenthsC = toTenths(probe.temperatureC());

  data.radarStale = radar.stale();
  if (radar.hasReport()) {
    const RadarReport &report = radar.report();
    data.radarTargetState = report.targetState;
    data.radarMovingCm = report.movingDistanceCm;
    data.radarMovingEnergy = report.movingEnergy;
    data.radarStillCm = report.stillDistanceCm;
    data.radarStillEnergy = report.stillEnergy;
    data.radarDetectionCm = report.detectionDistanceCm;
  }
  data.radarOutKnown = true;
  data.radarOutHigh = digitalRead(kPinRadarOut) == HIGH;

  data.presenceState = static_cast<uint8_t>(presence.state());
  data.presenceSecondsLeft = presenceSecondsLeft(millis());
  data.presenceDegraded = presence.degraded();

  data.acLearning = acIr.learning();
  data.acPower = static_cast<uint8_t>(gate.knownPower());
  data.acAutoEnabled = automation.enabled();

  data.firmwareVersion = kFirmwareVersion;
  data.uptimeSeconds = uptimeSeconds();
  data.freeHeapBytes = ESP.getFreeHeap();
  data.resetReason = resetReasonText(esp_reset_reason());
  data.errorMask = sensorErrorMask();

  data.notice = noticeText;
  return data;
}

// ---------------------------------------------------------------- Serial output

void printHelp() {
  Serial.println("Commands (then Enter):");
  Serial.println("  help                        this list");
  Serial.println("  status                      everything: sensors, counters, I2C devices, health");
  Serial.println("  time YYYY-MM-DD HH:MM:SS    set the clock, in WIB (UTC+7), for example:");
  Serial.println("                              time 2026-12-22 14:30:00");
  Serial.println("  quiet on                    mute short and error beeps (lost at reset)");
  Serial.println("  quiet off                   all beeps again");
  Serial.println("  page                        next screen page");
  Serial.printf("  presence timeout            show the empty-room timeout (default %lu minutes)\n",
                static_cast<unsigned long>(kPresenceEmptyTimeoutMs / 60000UL));
  Serial.printf("  presence timeout <minutes>  set it, %lu to %lu whole minutes, for tests (lost at reset)\n",
                static_cast<unsigned long>(kPresenceTimeoutMinMinutes),
                static_cast<unsigned long>(kPresenceTimeoutMaxMinutes));
  Serial.println("  ac on, ac off               send the learned code, through the safety gate");
  Serial.printf("  ac learn on, ac learn off   learn the ON or OFF code: press the remote within %lu s\n",
                static_cast<unsigned long>(kIrLearnWindowMs / 1000));
  Serial.println("  ac cancel                   stop learning");
  Serial.println("  ac codes                    what is learned: protocol, readable power, real off or not");
  Serial.println("  ac forget                   forget both learned codes");
  Serial.println("  auto on, auto off           empty-room auto-off (default on, lost at reset)");
  Serial.println("Learned codes live in RAM only: learn them again after every reset.");
}

// One line every kStatusLineIntervalMs.
void printStatusLine() {
  const StatusData data = collectStatus();
  char temperature[kStatusTextSize];
  char humidity[kStatusTextSize];
  char lux[kStatusTextSize];
  char radarText[kStatusTextSize];
  char probeText[kStatusTextSize];
  char roomText[kStatusTextSize];
  char time[kStatusTextSize];
  formatTemperature(temperature, sizeof(temperature), data.roomValid, data.temperatureTenthsC);
  formatHumidity(humidity, sizeof(humidity), data.roomValid, data.humidityPct);
  formatLux(lux, sizeof(lux), data.lightValid, data.luxTenths);
  formatRadar(radarText, sizeof(radarText), data.radarStale, data.radarTargetState,
              data.radarMovingCm, data.radarStillCm, data.radarDetectionCm);
  formatProbe(probeText, sizeof(probeText), data.probeValid, data.probeTenthsC);
  formatPresence(roomText, sizeof(roomText), data.presenceState, data.presenceSecondsLeft,
                 data.presenceDegraded);
  formatTime(time, sizeof(time), data.timeValid, data.wibHour, data.wibMinute);

  const uint32_t longestUs = health.takeLongestSinceLastTakeUs();
  Serial.printf(
      "[up %lu s] temp %s | hum %s | lux %s | target %s | room %s | probe %s | time %s WIB | "
      "screen %s | heap %lu, min %lu | longest loop %lu.%lu ms\n",
      static_cast<unsigned long>(data.uptimeSeconds), trimmed(temperature), trimmed(humidity),
      trimmed(lux), radarText, roomText, trimmed(probeText), trimmed(time),
      screenPower.screenOn() ? "on" : "off", static_cast<unsigned long>(data.freeHeapBytes),
      static_cast<unsigned long>(ESP.getMinFreeHeap()),
      static_cast<unsigned long>(longestUs / 1000),
      static_cast<unsigned long>(longestUs % 1000 / 100));
  // A wrong time that looks right is worse than no time, so the log keeps asking.
  if (rtcClock.status() == ClockStatus::NotSet) {
    Serial.println("  clock not set: type time YYYY-MM-DD HH:MM:SS (WIB)");
  }
}

void printDeviceLine(const char *name, uint8_t address, bool found) {
  Serial.printf("  %-6s 0x%02X: %s\n", name, address, found ? "found" : "MISSING");
}

void printCodeSlot(const char *name, AcCommand slot) {
  Serial.printf("  %s code: ", name);
  irPrintCode(Serial, acIr.code(slot));
  Serial.println();
}

// The AC section of "status". Rules: lib/aura_ac/safety_gate.h.
void printAcStatus(uint32_t now) {
  Serial.printf("AC: known power %s (from %s)\n", acPowerStateText(gate.knownPower()),
                powerSourceText(gate.powerSource()));
  Serial.print("  last OFF (AURA's, the remote's, or boot): ");
  printMinutesSeconds(now - gate.lastOffMs());
  Serial.println(" ago");
  const uint32_t wait = gate.compressorWaitLeftMs(now);
  if (wait > 0) {
    Serial.print("  compressor rest: ");
    printWaitLeft(wait);
    Serial.println(" left (an ON is refused until then)");
  } else {
    Serial.println("  compressor rest: over (an ON is allowed)");
  }
  printCodeSlot("ON ", AcCommand::On);
  printCodeSlot("OFF", AcCommand::Off);
  Serial.printf("  OFF code is a real off: %s%s\n", acIr.offCodeIsRealOff() ? "yes" : "no",
                acIr.hasCode(AcCommand::Off) && !acIr.offCodeIsRealOff()
                    ? " (auto-off is disabled: gate rule 5)"
                    : "");
  if (acIr.learning()) {
    Serial.printf("  learning the %s code: press its button on the remote\n",
                  acCommandText(acIr.learningSlot()));
  }
  Serial.printf("  auto-off when the room is empty: %s (RAM only)\n",
                automation.enabled() ? "enabled" : "disabled");
  if (automation.hasAttempt()) {
    Serial.print("  last automation attempt: ");
    Serial.print(gateVerdictText(automation.lastVerdict()));
    Serial.print(", ");
    printMinutesSeconds(now - automation.lastAttemptMs());
    Serial.printf(" ago (%lu attempts since boot)\n",
                  static_cast<unsigned long>(automation.attemptCount()));
  } else {
    Serial.println("  last automation attempt: none yet");
  }
  Serial.printf("  transmissions since boot: %lu\n", static_cast<unsigned long>(gate.sentCount()));
}

void printStatusReport() {
  const uint32_t now = millis();
  Serial.println("---- status ----");
  Serial.printf("firmware %s, settings: RAM only in this version\n", kFirmwareVersion);
  Serial.printf("uptime %lu s, reset reason: %s\n", static_cast<unsigned long>(uptimeSeconds()),
                resetReasonText(esp_reset_reason()));
  Serial.printf("heap: free %lu bytes, minimum since boot %lu bytes\n",
                static_cast<unsigned long>(ESP.getFreeHeap()),
                static_cast<unsigned long>(ESP.getMinFreeHeap()));
  Serial.printf("loop: %lu passes, %lu slower than %lu ms, longest %lu.%lu ms",
                static_cast<unsigned long>(health.loopCount()),
                static_cast<unsigned long>(health.slowLoopCount()),
                static_cast<unsigned long>(kLoopWarnMs),
                static_cast<unsigned long>(health.longestLoopUs() / 1000),
                static_cast<unsigned long>(health.longestLoopUs() % 1000 / 100));
  if (health.longestLoopMainStep() != Step::Count) {
    Serial.printf(" (mostly %s)", stepName(health.longestLoopMainStep()));
  }
  Serial.println();

  Serial.println("I2C devices found at boot:");
  printDeviceLine("OLED", kI2cAddressOled, i2cScan.oled);
  printDeviceLine("BH1750", kI2cAddressBh1750, i2cScan.bh1750);
  printDeviceLine("RTC", kI2cAddressRtc, i2cScan.rtc);
  if (i2cScan.busError) Serial.println("  the I2C bus had an error during the scan");

  Serial.printf("sensors in error: ");
  printSensorErrors(sensorErrorMask());
  Serial.println();

  Serial.printf("clock: %s\n", clockStatusText());
  if (clockReading.valid) {
    Serial.print("  ");
    printWibAndUtc(clockReading.utcSeconds);
    Serial.println();
  }
  Serial.printf("  failed reads: %lu, in a row: %lu\n",
                static_cast<unsigned long>(rtcClock.failedReads()),
                static_cast<unsigned long>(rtcClock.consecutiveFailures()));

  roomTracker.tick(now);
  Serial.printf("room sensor %s: %s\n", roomSensor != nullptr ? roomSensor->name() : "?",
                roomTracker.sensorError() ? "ERROR" : (roomTracker.hasValidReading() ? "ok" : "no reading yet"));
  Serial.printf("  reads: %lu, failed: %lu, failures in a row: %lu, last error: %s\n",
                static_cast<unsigned long>(roomReads), static_cast<unsigned long>(roomFailedReads),
                static_cast<unsigned long>(roomTracker.consecutiveFailures()),
                roomLastError != nullptr ? roomLastError : "none");
  if (roomTracker.hasValidReading()) {
    Serial.printf("  last valid: %.1f C, %.1f %% (%.1f s old)\n",
                  roomTracker.lastValidReading().temperatureC,
                  roomTracker.lastValidReading().humidityPct, roomTracker.lastValidAgeMs() / 1000.0f);
  }

  Serial.printf("light (BH1750): %s\n", lightStatusText());
  Serial.printf("  good reads: %lu, failed: %lu, failures in a row: %lu\n",
                static_cast<unsigned long>(light.goodReads()),
                static_cast<unsigned long>(light.failedReads()),
                static_cast<unsigned long>(light.consecutiveFailures()));
  if (light.status() == LightStatus::Ok) {
    Serial.printf("  last: %.1f lux (%.1f s old)\n", light.lux(), light.ageMs(now) / 1000.0f);
  }

  Serial.printf("radar: %s\n", radar.stale() ? "STALE (no report in the last 2 s)" : "reports arriving");
  Serial.printf("  reports: %lu, rejected frames: %lu, OUT pin: %s\n",
                static_cast<unsigned long>(radar.reportCount()),
                static_cast<unsigned long>(radar.rejectedCount()),
                digitalRead(kPinRadarOut) == HIGH ? "HIGH" : "LOW");
  if (radar.hasReport()) {
    const RadarReport &report = radar.report();
    Serial.printf("  target: %s, moving %u cm (energy %u), still %u cm (energy %u), detection %u cm\n",
                  report.stateText(), report.movingDistanceCm, report.movingEnergy,
                  report.stillDistanceCm, report.stillEnergy, report.detectionDistanceCm);
  }

  // Rules: lib/aura_presence/presence.h. The empty-room automation acts on Empty only.
  Serial.printf("presence: %s\n", presenceStateText(presence.state()));
  if (presence.state() == PresenceState::Unknown || presence.state() == PresenceState::Leaving) {
    Serial.print("  empty in: ");
    printMinutesSeconds(presence.msUntilEmpty(now));
    Serial.println();
  }
  Serial.printf("  empty-room timeout: %lu min (default %lu min, RAM only)\n",
                static_cast<unsigned long>(presence.emptyTimeoutMs() / 60000UL),
                static_cast<unsigned long>(kPresenceEmptyTimeoutMs / 60000UL));
  Serial.printf("  source: %s\n", presence.degraded() ? "OUT pin only (radar UART stale)"
                                                       : "radar UART (and OUT pin)");
  Serial.print("  since the last target: ");
  printMinutesSeconds(presence.msSinceTarget(now));
  Serial.println(presence.everSawTarget() ? "" : " (no target yet: counted from boot)");
  Serial.printf("  target seen since boot: %s, state changes since boot: %lu\n",
                presence.everSawTarget() ? "yes" : "no",
                static_cast<unsigned long>(presence.changeCount()));

  printAcStatus(now);

  const ProbeCounters &probeCounters = probe.counters();
  Serial.printf("probe (DS18B20, optional): %s\n", probeStatusText());
  Serial.printf("  good reads: %lu, no presence pulse: %lu, failures in a row: %lu\n",
                static_cast<unsigned long>(probeCounters.good),
                static_cast<unsigned long>(probeCounters.noPresence),
                static_cast<unsigned long>(probeCounters.consecutiveFailures));
  if (probe.status() == ProbeStatus::Ok) {
    Serial.printf("  last: %.1f C (%.1f s old)\n", probe.temperatureC(), probe.ageMs(now) / 1000.0f);
  }

  Serial.printf("button 1: %lu presses%s\n", static_cast<unsigned long>(button1Presses),
                button1.stuck() ? ", STUCK since start" : "");
  Serial.printf("button 2: %lu presses, %lu long presses%s\n",
                static_cast<unsigned long>(button2Presses),
                static_cast<unsigned long>(button2LongPresses),
                button2.stuck() ? ", STUCK since start" : "");
  Serial.printf("buzzer: %s, quiet mode %s\n", kBuzzerTypeText, beeper.quiet() ? "on" : "off");
  Serial.printf("screen: %s%s, page %u of %u, %lu redraws, OLED %s\n",
                screenPower.screenOn() ? "on" : "off", screenPower.dark() ? " (room is dark)" : "",
                static_cast<unsigned>(page) + 1u, static_cast<unsigned>(kPageCount),
                static_cast<unsigned long>(displayDraws), display.ready() ? "present" : "not found");
  Serial.println("----------------");
}

// ---------------------------------------------------------------- Commands

void nextPage(uint32_t now) {
  page = (page + 1) % kPageCount;
  lastInteractionMs = now;
}

void handleTimeCommand(const char *line) {
  uint32_t utcSeconds = 0;
  if (!parseTimeCommand(line, utcSeconds)) {
    Serial.printf("Not understood. Expected: time YYYY-MM-DD HH:MM:SS in WIB, year %u to %u,\n",
                  kMinClockYear, kMaxClockYear);
    Serial.println("for example: time 2026-12-22 14:30:00");
    return;
  }
  switch (rtcClock.setUtc(utcSeconds)) {
    case SetClockResult::Ok:
      clockReading = rtcClock.read();
      Serial.print("Time set: ");
      printWibAndUtc(utcSeconds);
      Serial.println();
      break;
    case SetClockResult::NoClock:
      Serial.println("ERROR: RTC not found, time not set");
      break;
    case SetClockResult::NotTaken:
      Serial.println("ERROR: the RTC did not take the new time, try again");
      break;
  }
}

// True if text is only digits (at least one) and the value is at most 99999. A
// bigger number is "not understood" too, and it keeps the arithmetic from overflowing.
bool parseWholeNumber(const char *text, uint32_t &value) {
  if (*text == '\0') return false;
  uint32_t result = 0;
  for (; *text != '\0'; text++) {
    if (*text < '0' || *text > '9') return false;
    result = result * 10 + static_cast<uint32_t>(*text - '0');
    if (result > 99999) return false;
  }
  value = result;
  return true;
}

void printPresenceTimeout() {
  Serial.printf("Empty-room timeout: %lu minutes (default %lu; kept in RAM only, lost at reset).\n",
                static_cast<unsigned long>(presence.emptyTimeoutMs() / 60000UL),
                static_cast<unsigned long>(kPresenceEmptyTimeoutMs / 60000UL));
}

void printPresenceUsage() {
  Serial.printf("Usage: presence timeout [minutes], a whole number from %lu to %lu.\n",
                static_cast<unsigned long>(kPresenceTimeoutMinMinutes),
                static_cast<unsigned long>(kPresenceTimeoutMaxMinutes));
}

// "presence timeout" shows the empty-room timeout, "presence timeout <minutes>"
// sets it. Only for tests: RAM only, back to the default at reset.
void handlePresenceCommand(const char *line) {
  const char *rest = line + strlen("presence");
  while (*rest == ' ') rest++;
  if (strncmp(rest, "timeout", 7) != 0 || (rest[7] != '\0' && rest[7] != ' ')) {
    printPresenceUsage();
    return;
  }
  const char *argument = rest + 7;
  while (*argument == ' ') argument++;
  if (*argument == '\0') {
    printPresenceTimeout();
    return;
  }
  uint32_t minutes = 0;
  if (!parseWholeNumber(argument, minutes) || minutes < kPresenceTimeoutMinMinutes ||
      minutes > kPresenceTimeoutMaxMinutes) {
    printPresenceUsage();
    return;
  }
  presence.setEmptyTimeoutMs(minutes * 60000UL);
  Serial.printf("Empty-room timeout set to %lu minute%s. Kept in RAM only: lost at reset.\n",
                static_cast<unsigned long>(minutes), minutes == 1 ? "" : "s");
  if (presence.state() == PresenceState::Leaving || presence.state() == PresenceState::Unknown) {
    Serial.println("It applies to the timer that is already running.");
  }
}

void printAcUsage() {
  Serial.println("Usage: ac on | ac off | ac learn on | ac learn off | ac cancel | ac codes | ac forget");
}

void startLearning(AcCommand slot) {
  acIr.startLearning(slot, millis());
  Serial.printf("Learning the %s code: point the original remote at the receiver and press its %s button (%lu s).\n",
                acCommandText(slot), acCommandText(slot),
                static_cast<unsigned long>(kIrLearnWindowMs / 1000));
  Serial.println("The remote also changes the AC itself: AURA hears it and remembers the power state.");
}

void printAcCodes() {
  Serial.println("Learned codes (RAM only, lost at reset):");
  printCodeSlot("ON ", AcCommand::On);
  printCodeSlot("OFF", AcCommand::Off);
  if (acIr.hasCode(AcCommand::Off)) {
    Serial.printf("  OFF code is a real off: %s\n", acIr.offCodeIsRealOff() ? "yes" : "no");
    if (!acIr.offCodeIsRealOff()) {
      Serial.println("  -> auto-off is disabled for this remote (gate rule 5). Button 1 and ac off still work.");
    }
  }
  if (acIr.hasCode(AcCommand::On) && acIr.hasCode(AcCommand::Off) && acIr.codesAreTheSame()) {
    Serial.println("  WARNING: the ON and OFF codes are the same: this remote only toggles power.");
  }
}

// "ac ..." (the whole line is already without spaces at the ends).
void handleAcCommand(const char *line) {
  const char *rest = line + strlen("ac");
  while (*rest == ' ') rest++;
  if (strcmp(rest, "on") == 0) {
    requestAc(AcCommand::On, AcSource::Serial);
  } else if (strcmp(rest, "off") == 0) {
    requestAc(AcCommand::Off, AcSource::Serial);
  } else if (strcmp(rest, "learn on") == 0) {
    startLearning(AcCommand::On);
  } else if (strcmp(rest, "learn off") == 0) {
    startLearning(AcCommand::Off);
  } else if (strcmp(rest, "cancel") == 0) {
    Serial.println(acIr.learning() ? "Learning stopped." : "Not learning.");
    acIr.cancelLearning();
  } else if (strcmp(rest, "codes") == 0) {
    printAcCodes();
  } else if (strcmp(rest, "forget") == 0) {
    acIr.forget();
    Serial.println("Both learned codes forgotten. Auto-off cannot work until they are learned again.");
  } else {
    printAcUsage();
  }
}

// "auto on" and "auto off": the empty-room auto-off. Never turns the AC on.
void handleAutoCommand(const char *line) {
  const char *rest = line + strlen("auto");
  while (*rest == ' ') rest++;
  if (strcmp(rest, "on") != 0 && strcmp(rest, "off") != 0) {
    Serial.println("Usage: auto on | auto off");
    return;
  }
  automation.setEnabled(strcmp(rest, "on") == 0);
  Serial.printf("Empty-room auto-off %s (kept in RAM only, lost at reset). It only ever turns the AC off.\n",
                automation.enabled() ? "enabled" : "disabled");
}

void handleCommand(const char *rawLine, bool tooLong) {
  if (tooLong) {
    Serial.println("That line is too long. Type help for the commands.");
    return;
  }
  // Without spaces at the ends.
  char line[LineReader::kCapacity];
  while (*rawLine == ' ') rawLine++;
  strncpy(line, rawLine, sizeof(line) - 1);
  line[sizeof(line) - 1] = '\0';
  for (size_t length = strlen(line); length > 0 && line[length - 1] == ' '; length--) {
    line[length - 1] = '\0';
  }

  if (strcmp(line, "help") == 0) {
    printHelp();
  } else if (strcmp(line, "status") == 0) {
    printStatusReport();
  } else if (strcmp(line, "page") == 0) {
    nextPage(millis());
    Serial.printf("Page %u of %u\n", static_cast<unsigned>(page) + 1u, static_cast<unsigned>(kPageCount));
  } else if (strcmp(line, "quiet on") == 0 || strcmp(line, "quiet off") == 0) {
    beeper.setQuiet(strcmp(line, "quiet on") == 0);
    Serial.printf("Quiet mode %s (kept in RAM only, lost at reset).\n", beeper.quiet() ? "on" : "off");
  } else if (strncmp(line, "time", 4) == 0 && (line[4] == '\0' || line[4] == ' ')) {
    handleTimeCommand(line);
  } else if (strncmp(line, "presence", 8) == 0 && (line[8] == '\0' || line[8] == ' ')) {
    handlePresenceCommand(line);
  } else if (strncmp(line, "ac", 2) == 0 && (line[2] == '\0' || line[2] == ' ')) {
    handleAcCommand(line);
  } else if (strncmp(line, "auto", 4) == 0 && (line[4] == '\0' || line[4] == ' ')) {
    handleAutoCommand(line);
  } else {
    Serial.println("Not understood. Type help for the commands.");
  }
}

void readSerialCommands() {
  while (Serial.available() > 0) {
    if (lineReader.feed(static_cast<char>(Serial.read()))) {
      handleCommand(lineReader.line(), lineReader.tooLong());
    }
  }
}

// ---------------------------------------------------------------- Buttons

void pollButtons(uint32_t now) {
  switch (button1.update(digitalRead(kPinButton1) == LOW, now)) {
    case ButtonEvent::Pressed:
      button1Presses++;
      lastInteractionMs = now;
      screenPower.wake(now);
      // FR-12, SR-05: the press toggles the AC, through the safety gate like every
      // other source. Known on or unknown: ask for OFF (a manual OFF is always
      // allowed). Known off: ask for ON (the 3-minute rest applies). requestAc()
      // beeps and shows the result.
      Serial.printf("button 1: press #%lu. ", static_cast<unsigned long>(button1Presses));
      requestAc(gate.knownPower() == AcPowerState::Off ? AcCommand::On : AcCommand::Off,
                AcSource::Button);
      break;
    case ButtonEvent::StuckAtStart:
      Serial.println("WARNING: button 1 was pressed at start: check the leg pair or a short. It is ignored until released.");
      break;
    case ButtonEvent::LongPress:  // not set for button 1
    case ButtonEvent::Released:
    case ButtonEvent::None:
      break;
  }

  switch (button2.update(digitalRead(kPinButton2) == LOW, now)) {
    case ButtonEvent::Pressed:
      button2Presses++;
      lastInteractionMs = now;
      screenPower.wake(now);
      break;
    case ButtonEvent::Released:
      // A short press: the next page. (A long press has done its work already.)
      if (!button2.longPressFired()) {
        nextPage(now);
        Serial.printf("button 2: short press, page %u of %u\n", static_cast<unsigned>(page) + 1u,
                      static_cast<unsigned>(kPageCount));
      }
      break;
    case ButtonEvent::LongPress:
      button2LongPresses++;
      lastInteractionMs = now;
      screenPower.wake(now);
      beep(BeepPattern::Confirm);
      Serial.printf("button 2: long press (%lu s). ", static_cast<unsigned long>(kLongPressMs / 1000));
      showNotice(kNoticeWifiSetup, now);
      break;
    case ButtonEvent::StuckAtStart:
      Serial.println("WARNING: button 2 was pressed at start: check the leg pair or a short. It is ignored until released.");
      break;
    case ButtonEvent::None:
      break;
  }
}

// ---------------------------------------------------------------- Sensors

void readRoomSensor() {
  const TempHumidityReading raw = roomSensor->read();
  const TempHumidityReading checked = roomTracker.update(raw, millis());
  roomReads++;
  if (!checked.ok) {
    roomFailedReads++;
    roomLastError = checked.error;
  }
}

// Draws the screen when it is time, only while it is on, and switches the panel
// to match. The panel is switched on after the redraw, so that it never shows an
// old picture.
void updateDisplay(uint32_t now) {
  static uint32_t lastRedrawMs = 0;

  const bool wantOn = screenPower.screenOn();
  if (!wantOn) {
    display.setPower(false);
    return;
  }
  if (now - lastRedrawMs < kDisplayRedrawIntervalMs) return;
  lastRedrawMs = now;

  // May block for roughly 100 ms (see display.h). Does nothing if the text is
  // the same as the last one drawn.
  if (display.draw(collectStatus())) displayDraws++;
  display.setPower(true);
}

// ---------------------------------------------------------------- Boot

I2cScan runI2cScan() {
  I2cScan result = {};
  for (uint8_t address = kI2cFirstScanAddress; address <= kI2cLastScanAddress; address++) {
    Wire.beginTransmission(address);
    const uint8_t error = Wire.endTransmission();
    if (error == 0) {
      if (address == kI2cAddressOled) {
        result.oled = true;
      } else if (address == kI2cAddressBh1750) {
        result.bh1750 = true;
      } else if (address == kI2cAddressRtc) {
        result.rtc = true;
      } else if (result.otherCount < kMaxOtherDevices) {
        result.others[result.otherCount++] = address;
      }
    } else if (error != kWireNoAnswer) {
      // Every further address would wait for the timeout too, so stop here.
      result.busError = true;
      result.busErrorCode = error;
      result.busErrorAddress = address;
      break;
    }
  }
  return result;
}

void printI2cScan(const I2cScan &scan) {
  Serial.printf("I2C scan (SDA GPIO%u, SCL GPIO%u, %lu Hz):\n", kPinI2cSda, kPinI2cScl,
                static_cast<unsigned long>(kI2cHz));
  printDeviceLine("OLED", kI2cAddressOled, scan.oled);
  printDeviceLine("BH1750", kI2cAddressBh1750, scan.bh1750);
  printDeviceLine("RTC", kI2cAddressRtc, scan.rtc);
  if (scan.otherCount > 0) {
    Serial.print("  other addresses:");
    for (uint8_t i = 0; i < scan.otherCount; i++) Serial.printf(" 0x%02X", scan.others[i]);
    Serial.println(" (0x50 to 0x57 is the RTC module's memory chip, 0x44 an SHT31)");
  }
  if (scan.busError) {
    Serial.printf("ERROR: I2C bus error (code %u) at 0x%02X: the bus is stuck or shorted.\n",
                  scan.busErrorCode, scan.busErrorAddress);
    Serial.println("Unplug USB and check SDA and SCL for a short to GND, 3V3, or each other.");
  }
}

void printBootInfo() {
  const uint32_t flashBytes = physicalFlashBytes();
  const uint32_t psramBytes = ESP.getPsramSize();
  Serial.println();
  Serial.println("AURA boot OK");
  Serial.printf("Firmware version: %s\n", kFirmwareVersion);
  Serial.printf("Flash size (physical chip): %lu bytes (%.2f MiB)\n",
                static_cast<unsigned long>(flashBytes), flashBytes / (1024.0 * 1024.0));
  Serial.printf("PSRAM size: %lu bytes (%.2f MiB)\n", static_cast<unsigned long>(psramBytes),
                psramBytes / (1024.0 * 1024.0));
  Serial.printf("Reset reason: %s\n", resetReasonText(esp_reset_reason()));
  Serial.println("settings: RAM only in this version");
  Serial.println("AC control: every command goes through the safety gate. No AC command is sent at boot (SR-04).");
  Serial.println("The IR codes are learned with ac learn on / ac learn off and kept in RAM only.");
  Serial.printf("Presence: empty-room timeout %lu minutes. Empty-room auto-off only ever turns the AC off.\n",
                static_cast<unsigned long>(kPresenceEmptyTimeoutMs / 60000UL));
  if (!buzzerReady) Serial.println("ERROR: the buzzer PWM could not be set up");
}

void startRadar() {
  if (!radar.begin()) {
    Serial.println("ERROR: UART1 for the radar could not be started");
    return;
  }
  // The only readInfo() of the application. It blocks while the radar answers,
  // and for up to about 4 s if it does not: expected, and before the watchdog.
  Serial.println("radar: asking for its firmware version (slow at boot, this is expected)...");
  const RadarInfo info = radar.readInfo();
  if (info.versionStep == RadarStep::Ok) {
    char version[kRadarVersionTextSize];
    formatFirmwareVersion(info.version, version, sizeof(version));
    Serial.printf("radar: firmware version %s\n", version);
  } else {
    Serial.printf("radar: no firmware version (%s)\n", radarStepText(info.versionStep));
  }
  if (info.unanswered()) {
    Serial.println("WARNING: no answer from the radar to a command. Check radar RX to GPIO17 and that the radar has 5V.");
  }
}

}  // namespace

void setup() {
  // First of all, before Serial and before anything else: GPIO5, the IR
  // transmitter, LOW (SR-07; the 10k pull-down in hardware holds it LOW too). After
  // this only lib/aura_ir writes it, and it leaves it LOW. Then GPIO12 at the
  // buzzer's idle level (LOW for the passive piezo, HIGH for the two module types),
  // so that nothing beeps at boot while the rest starts.
  pinMode(kPinIrTransmit, OUTPUT);
  digitalWrite(kPinIrTransmit, LOW);
  buzzerReady = buzzer.begin();

  // The safety gate counts boot as the last AC OFF (3-minute rest, rule 3) and starts
  // its boot grace (rule 5). It sends nothing, and nothing else in setup() does: no AC
  // command at boot (SR-04).
  gate.begin(millis());

  Serial.begin(kSerialBaud);
  delay(kMonitorAttachDelayMs);  // time for the serial monitor to attach

  printBootInfo();

  // I2C: scan once, then start each device that answered.
  if (!Wire.begin(kPinI2cSda, kPinI2cScl, kI2cHz)) {
    Serial.println("ERROR: the I2C bus could not be started");
  }
  Wire.setTimeOut(kI2cTimeoutMs);
  i2cScan = runI2cScan();
  printI2cScan(i2cScan);

  if (i2cScan.oled && !display.begin(Wire, kI2cAddressOled, kI2cHz)) {
    Serial.println("ERROR: the OLED answered but could not be started: running without it");
  }
  if (!i2cScan.oled) Serial.println("OLED not found: running without a screen");
  if (i2cScan.bh1750 && !light.begin(Wire, kI2cAddressBh1750)) {
    Serial.println("ERROR: the BH1750 answered but could not be started");
  }
  if (i2cScan.rtc && !rtcClock.begin(Wire, kI2cAddressRtc)) {
    Serial.println("ERROR: the RTC answered but could not be started");
  }
  if (rtcClock.status() == ClockStatus::NotSet) {
    // Never set from the build time: a wrong time that looks right is worse than none.
    Serial.println("clock not set: type time YYYY-MM-DD HH:MM:SS (WIB)");
  }
  clockReading = rtcClock.read();

  // The other sensors, the buttons.
  roomSensor = &activeTempHumiditySensor();
  if (!roomSensor->begin()) {
    Serial.println("WARNING: the room sensor does not answer yet; the loop keeps trying");
  }
  roomReadIntervalMs = max(kRoomReadIntervalMs, roomSensor->minReadIntervalMs());
  Serial.printf("Room sensor: %s, read every %lu ms\n", roomSensor->name(),
                static_cast<unsigned long>(roomReadIntervalMs));

  startRadar();
  pinMode(kPinRadarOut, INPUT);  // plain input, no pull resistor; HIGH = present
  presence.begin(millis());      // after the radar has started: the empty-room timer starts here
  probe.begin();
  pinMode(kPinButton1, INPUT_PULLUP);
  pinMode(kPinButton2, INPUT_PULLUP);

  // The IR receiver and sender start after the display and the buttons. This only
  // listens: the sender keeps GPIO5 LOW.
  acIr.begin();
  Serial.printf("IR: transmitter GPIO%u (LOW), receiver GPIO%u. No codes learned: type ac learn on, ac learn off.\n",
                kPinIrTransmit, kPinIrReceive);

  Serial.printf("Buzzer: %s\n", kBuzzerTypeText);
  Serial.println("Type help for the commands.");
  lastInteractionMs = millis();

  // Last step of setup(), after the blocking radar query: the loop task joins the
  // task watchdog, so a loop() that hangs restarts the device instead of leaving
  // it frozen. The timeout is the core's setting (CONFIG_ESP_TASK_WDT_TIMEOUT_S in
  // its sdkconfig); every pass of loop() below takes a small fraction of it.
  Serial.printf("Loop watchdog: on, timeout %d s (restarts the device if loop() does not return)\n",
                CONFIG_ESP_TASK_WDT_TIMEOUT_S);
  enableLoopWDT();
}

// Nothing here waits (NFR-03), except while an IR code is being sent. That blocks
// loop() for the length of the message, because IRremoteESP8266 makes the 38 kHz
// carrier in software. Estimate, not measured: an AC message takes about 0.2 to
// 0.6 s, and the longest raw replay that fits a slot (1024 timings) about 0.6 to
// 1.0 s, against the 5 s loop watchdog. A "slow loop" warning right after a send,
// naming the IR step (or buttons or serial command), is expected. The other long
// steps are the display redraw (roughly 100 ms at 100 kHz I2C, once per second at
// most, and only if the text changed; an estimate, not measured), then the DHT22
// read and the serial output, a few milliseconds each.
void loop() {
  // Both start at 0: the first room read is 2.5 s after boot, as a DHT22 needs
  // about 2 s after power-up, and the first status line is 10 s after boot.
  static uint32_t lastRoomReadMs = 0;
  static uint32_t lastClockReadMs = 0;
  static uint32_t lastStatusLineMs = 0;

  const uint32_t loopStartUs = micros();
  health.beginLoop();

  {
    // Until it returns false, so that no report is left in the buffer.
    ScopedStep step(Step::Radar);
    while (radar.poll()) {
    }
  }

  uint32_t now = millis();
  // Cheap (a few comparisons), so it has no health step of its own.
  const bool presenceChanged = updatePresence(now);
  gate.update(now);
  {
    // A send blocks here for the length of the message (see lib/aura_ir/ac_ir.h).
    ScopedStep step(Step::Ir);
    irStep(now);
    if (presenceChanged) automation.presenceChanged(presence.state());
    automationStep(now);
  }
  {
    ScopedStep step(Step::Buttons);
    pollButtons(now);
  }
  {
    ScopedStep step(Step::Commands);
    readSerialCommands();
  }

  roomTracker.tick(now);  // before the value is used: an old value expires
  if (now - lastRoomReadMs >= roomReadIntervalMs) {
    lastRoomReadMs = now;
    ScopedStep step(Step::RoomSensor);
    readRoomSensor();
  }
  {
    ScopedStep step(Step::Light);
    light.update(now);
  }
  {
    ScopedStep step(Step::Probe);
    probe.update(now);
  }
  if (now - lastClockReadMs >= kClockReadIntervalMs) {
    lastClockReadMs = now;
    ScopedStep step(Step::Clock);
    clockReading = rtcClock.read();
  }

  screenPower.update(now, light.status() == LightStatus::Ok, light.lux());
  if (noticeText != nullptr && now - noticeStartMs >= kNoticeMs) noticeText = nullptr;
  if (page != 0 && now - lastInteractionMs >= kPageTimeoutMs) page = 0;
  {
    ScopedStep step(Step::Display);
    updateDisplay(now);
  }

  if (now - lastStatusLineMs >= kStatusLineIntervalMs) {
    lastStatusLineMs = now;
    ScopedStep step(Step::StatusLine);
    printStatusLine();
  }

  // Last, with a fresh time: a beep may have started above.
  now = millis();
  buzzer.update(beeper.shouldSound(now), now);

  const uint32_t durationUs = micros() - loopStartUs;
  if (health.endLoop(durationUs, kLoopWarnMs * 1000UL)) {
    char what[96];
    health.describeLastLoop(what, sizeof(what));
    Serial.printf("WARNING: slow loop: %lu.%lu ms (limit %lu ms): %s\n",
                  static_cast<unsigned long>(durationUs / 1000),
                  static_cast<unsigned long>(durationUs % 1000 / 100),
                  static_cast<unsigned long>(kLoopWarnMs), what);
  }
}
