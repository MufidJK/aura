// AURA application: the real firmware, growing one pull request at a time.
//
// It reads every sensor together, shows them on the OLED and in the serial log,
// runs the two buttons and the buzzer, decides the room state, and controls the AC
// by IR. It doubles as the "all blocks together for 30 minutes" test (wiring guide
// block 7, part D; see firmware/README.md).
//
// AC control (this version):
// - The IR codes of the AC remote are learned with "ac learn on" and "ac learn off"
//   and kept in flash (lib/aura_ir_store). setup() loads them; a stored code that is
//   damaged or does not fit is refused and must be learned again. Loading sends nothing.
// - EVERY transmission to the AC goes through requestAc() below, which asks the
//   safety gate (lib/aura_ac/safety_gate.h, approved by Raden, 24 Dec 2026) and
//   is the only caller of AcIr::send(). Button 1, the serial commands, and the
//   empty-room automation all use it.
// - The empty-room automation (lib/aura_ac/empty_room_automation.h) can only ask for
//   OFF, once per empty period. Automation never turns the AC on.
// - No AC command is sent at boot (SR-04). GPIO5 (the IR transmitter) is set LOW as
//   the very first thing in setup() (SR-07); after that only lib/aura_ir drives it,
//   and leaves it LOW at the end of every send.
//
// Network (this version): WiFi, NTP, and MQTT, all optional (NFR-01):
// - WiFi is set up from a phone through a hotspot (lib/aura_net/net_portal.h), started by
//   a long press of button 2 or by itself at boot when no WiFi is stored. The login is
//   kept by the WiFi stack; the device ID is in flash too.
// - NTP corrects the RTC when it is not set or off by more than 2 s.
// - MQTT (docs/specs/SCHEMA.md v0.3) needs src/app/secrets.h, which is not in the
//   repository. Without it everything else works and MQTT says "off".
// - A command that arrives over MQTT goes through requestAc() and the safety gate like
//   every other source (AcSource::Network). A retained command is ignored.
// - Live radar data (`radar_live`): once per second, only for 60 s after each request. It
//   only reads the radar and the light: it cannot reach the AC, the gate, or presence.
// - Nothing in loop() waits for the network (NFR-03): the connections live in other tasks
//   and loop() only reads their flags and queues. See the "Network" section below.
//
// What it does NOT do, on purpose:
// - No Bluetooth, no OTA, no web page of its own, no history. Quiet mode, the presence
//   timeout, and auto on/off live in RAM and are lost at reset. Kept in flash: the WiFi
//   login, the device ID, the learned AC codes, and the two settings of the slides (slide
//   time, and whether they stay).
// - No schedules, no other IR devices, no temperature, mode, or fan control beyond
//   replaying the two learned codes.
//
// Run from the firmware/ folder:
//   pio run -e aura -t upload
//   pio device monitor -e aura
//
// Commands typed in the serial monitor, then Enter: help, status,
// time YYYY-MM-DD HH:MM:SS (WIB), quiet on, quiet off, page,
// presence timeout [minutes], ac on, ac off, ac learn on, ac learn off, ac cancel,
// ac codes, ac forget, auto on, auto off, wifi, wifi setup, wifi forget yes, mqtt.

#include <Arduino.h>
#include <IRutils.h>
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
#include "clock_sync.h"
#include "command_parser.h"
#include "config_parser.h"
#include "device_id.h"
#include "display.h"
#include "empty_room_automation.h"
#include "health.h"
#include "ir_store.h"
#include "light_sensor.h"
#include "line_reader.h"
#include "mascot.h"
#include "navigation.h"
#include "net_mqtt.h"
#include "net_ntp.h"
#include "net_portal.h"
#include "net_settings.h"
#include "net_wifi.h"
#include "outlet_probe.h"
#include "page_rotation.h"
#include "payloads.h"
#include "presence.h"
#include "radar_link.h"
#include "radar_live_session.h"
#include "reason.h"
#include "safety_gate.h"
#include "screen_pages.h"
#include "screen_power.h"
#include "slide_settings.h"
#include "slide_store.h"
#include "status_text.h"
#include "system_info.h"
#include "temp_humidity_tracker.h"
#include "time_command.h"
#include "topics.h"

// The MQTT credentials. secrets.h is git-ignored and is NOT in the repository (only
// secrets.example.h is), so a fresh checkout and the GitHub build do not have it: then
// the firmware builds anyway and runs with MQTT switched off.
#if __has_include("secrets.h")
#include "secrets.h"
#define AURA_HAS_SECRETS 1
#ifndef MQTT_PORT
#define MQTT_PORT 8883
#endif
#if !defined(MQTT_HOST) || !defined(MQTT_USER) || !defined(MQTT_PASSWORD)
#error "secrets.h must define MQTT_HOST, MQTT_USER, and MQTT_PASSWORD (see secrets.example.h)"
#endif
// Optional: MQTT_TLS (1, the default, or 0 for a LAN test broker) and MQTT_CA_PEM (a
// root certificate for a local TLS broker). Whether the combination is allowed is
// decided at boot by checkBrokerConfig() (lib/aura_net/broker_config.h).
#ifndef MQTT_TLS
#define MQTT_TLS 1
#endif
#if MQTT_TLS != 0 && MQTT_TLS != 1
#error "MQTT_TLS must be 1 (the default) or 0 (see secrets.example.h)"
#endif
#else
#define AURA_HAS_SECRETS 0
#endif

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

Button button1(kMenuHoldMs);   // long press: the tabs
Button button2(kLongPressMs);  // long press: opens or closes the WiFi setup hotspot
Navigation nav;                // the screen shown, and what every press means
PageRotation rotation;
BeepPlayer beeper;
Buzzer buzzer;
RadarLink radar;
PresenceTracker presence(kPresenceEmptyTimeoutMs);
SafetyGate gate;
EmptyRoomAutomation automation;
AcIr acIr(kIrLearnWindowMs, kIrPauseAfterSendMs);
// Whether the code that is in use is also in flash. Index: AcCommand (0 = OFF, 1 = ON).
bool codeInFlash[2] = {false, false};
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

bool redrawSoon = false;  // something on the screen changed: do not wait for the interval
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
uint32_t mascotFrame = 0;  // the animation of the Home screen
Screen loggedScreen = Screen::Home;
// The slide settings as they are in flash, and whether a write is due (saveSlidesStep()).
SlideSettings storedSlides = {false, kDefaultSlideTimeMs};
bool slidesSavePending = false;
uint32_t roomReadIntervalMs = kRoomReadIntervalMs;

// Network (see the Network section below).
constexpr bool kSecretsPresent = AURA_HAS_SECRETS != 0;
#if AURA_HAS_SECRETS
constexpr bool kMqttTls = MQTT_TLS != 0;
#ifdef MQTT_CA_PEM
constexpr const char *kMqttCaPem = MQTT_CA_PEM;
#else
constexpr const char *kMqttCaPem = nullptr;  // the embedded roots (broker_root_ca.h)
#endif
#endif
NetSettings netSettings;
WifiService wifi;
SetupPortal portal;
NtpSync ntp;
MqttService mqtt;

// Who changed the AC last, in the words of SCHEMA.md (ac.source): "app", "local",
// "button", "automation", or "remote" (the original remote, heard). nullptr until
// something has.
const char *lastAcSource = nullptr;

// What the last `state` message said, to publish the next one only on a change.
struct StateSnapshot {
  bool valid;
  AcPowerState power;
  PowerSource powerSource;
  const char *acSource;
  uint32_t compressorWaitS;
  bool autoEnabled;
  uint32_t emptyTimeoutS;
  bool quiet;
};
StateSnapshot publishedState = {};
uint32_t lastCountdownPublishMs = 0;
uint32_t lastTelemetryMs = 0;
RadarLiveSession radarLive;     // the 60 s of `radar_live`
RadarSetupData radarSetup = {};  // what the radar said at start; ok is false until then
bool bootEventPending = true;  // the boot event goes out once per boot
bool ignoredScreenOffWhenDark = false;  // of the last config message (RAM only)
bool ignoredSchedules = false;
uint8_t lastEventErrorMask = 0;
bool lastEventErrorMaskKnown = false;
RtcCorrection lastNtpDecision = RtcCorrection::Keep;
bool ntpDecided = false;
uint32_t rtcCorrections = 0;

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

void setNotice(const char *text, uint32_t now) {
  noticeText = text;
  noticeStartMs = now;
  redrawSoon = true;
}

void clearNotice() {
  if (noticeText == nullptr) return;
  noticeText = nullptr;
  redrawSoon = true;
}

void showNotice(const char *text, uint32_t now) {
  setNotice(text, now);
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

// Defined in the Network section. They publish an event only if MQTT is connected.
void publishRemoteSeen(AcPowerState power);
void publishAutoOff(uint32_t emptyForS);
void publishAutomationRefusal(const GateDecision &decision);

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

// The 3 s notice on the whole screen: "AC off: sent", "AC on refused: wait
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
  setNotice(acNoticeBuffer, now);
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
  lastAcSource = schemaSource(source);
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

const char *codeSlotName(AcCommand slot) { return slot == AcCommand::On ? "ON" : "OFF"; }

// Saves a code that was just learned (PRD FR-05). Called once per learned code, in the IR
// step of loop(): the write to flash blocks for a moment.
void saveLearnedCode(AcCommand slot) {
  const bool saved = IrStore::save(slot, acIr.code(slot));
  codeInFlash[static_cast<uint8_t>(slot)] = saved;
  if (saved) {
    Serial.printf("ir: %s code: saved in flash\n", codeSlotName(slot));
    return;
  }
  Serial.printf("ERROR: ir: %s code: NOT saved: it will be lost at reset. It works until then. "
                "An older stored code may come back at the reset.\n",
                codeSlotName(slot));
  beep(BeepPattern::Error);
}

// Loads the codes from flash. Only for setup(). It sends nothing, and it says nothing
// about the AC: the known AC power stays unknown, and the safety gate's boot rules apply.
void loadStoredCodes() {
  static IrCode stored;  // about 2.3 kB: not on the stack
  for (const AcCommand slot : {AcCommand::On, AcCommand::Off}) {
    const IrLoadResult result = IrStore::load(slot, stored);
    Serial.printf("ir: %s code: ", codeSlotName(slot));
    switch (result.outcome) {
      case IrLoadOutcome::Found:
        acIr.restoreCode(slot, stored);
        codeInFlash[static_cast<uint8_t>(slot)] = true;
        Serial.printf("loaded from flash (%s, power %s)\n", typeToString(stored.protocol).c_str(),
                      acPowerStateText(stored.power));
        break;
      case IrLoadOutcome::Nothing:
        Serial.println("nothing stored");
        break;
      case IrLoadOutcome::Refused:
        Serial.printf("stored code refused: %s. Learn it again: ac learn %s\n", result.reason,
                      acCommandText(slot));
        break;
    }
  }
  if (!acIr.hasCode(AcCommand::On) && !acIr.hasCode(AcCommand::Off)) {
    Serial.println("IR: No codes learned: type ac learn on, ac learn off.");
  }
}

// Receives, learns, and tells the gate what the original remote did (PRD FR-06).
void irStep(uint32_t now) {
  const IrEvent event = acIr.poll(now);

  if (event.heard) {
    // The remote's own press changed the AC, also while a code is being learned.
    gate.recordHeard(event.heardPower, millis());
    lastAcSource = "remote";
    publishRemoteSeen(event.heardPower);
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
      saveLearnedCode(event.slot);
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
  if (decision.allowed()) {
    publishAutoOff(presence.msSinceTarget(after) / 1000);
  } else {
    publishAutomationRefusal(decision);
  }
  if (decision.verdict == GateVerdict::RefusedTooFast) {
    automationHold = true;
    automationHoldStartMs = after;
    automationHoldMs = decision.waitMs;
  }
}

// ---------------------------------------------------------------- Network

// Everything in this section runs in loop() and never waits for the network: the WiFi
// stack, the MQTT client, and the setup portal run in their own tasks, and loop() only
// reads their flags and queues and hands them messages (NFR-03). The device works the
// same with no WiFi, no internet, and no broker (NFR-01).
//
// Nothing here prints the hotspot password or the WiFi password. The broker user name
// and password are never printed either. The hotspot password is only ever handed to
// the screen (collectStatus()).

// Text from outside (a command id, a network name) with anything unprintable shown as
// "?", so that a message cannot put control characters in the log.
void printSafeText(const char *text) {
  for (; *text != '\0'; text++) Serial.print(*text >= 0x20 && *text < 0x7F ? *text : '?');
}

bool sameText(const char *a, const char *b) {
  if (a == nullptr || b == nullptr) return a == b;
  return strcmp(a, b) == 0;
}

Timestamp nowTimestamp() {
  Timestamp ts;
  ts.valid = clockReading.valid;
  ts.unixSeconds = clockReading.valid ? clockReading.utcSeconds : 0;
  return ts;
}

bool networkUp() { return wifi.up() && mqtt.connected(); }

// --- Events (SCHEMA.md section 3.4) ---

EventData newEvent(EventType type) {
  EventData event = {};
  event.ts = nowTimestamp();
  event.type = type;
  return event;
}

void publishEvent(const EventData &event) {
  if (!networkUp()) return;
  char text[kPayloadBufferSize];
  if (buildEvent(event, text, sizeof(text))) mqtt.publish(Topic::Event, text);
}

void publishRemoteSeen(AcPowerState power) {
  EventData event = newEvent(EventType::RemoteSeen);
  event.power = acPowerStateText(power);
  publishEvent(event);
}

void publishAutoOff(uint32_t emptyForS) {
  EventData event = newEvent(EventType::AutoOff);
  event.emptyForS = emptyForS;
  publishEvent(event);
}

void publishAutomationRefusal(const GateDecision &decision) {
  EventData event = newEvent(EventType::CmdRefused);
  event.reason = schemaReason(decision.verdict);
  event.source = schemaSource(AcSource::Automation);
  event.retryAfterS = retryAfterSeconds(decision);
  publishEvent(event);
}

// The room, light, radar, and clock sensors: an event when one goes into error and when
// it comes back. The probe is optional and has no event.
void sensorEventsStep() {
  constexpr uint8_t kEventSensors = kErrorRoom | kErrorLight | kErrorRadar | kErrorClock;
  const uint8_t mask = sensorErrorMask() & kEventSensors;
  if (!lastEventErrorMaskKnown) {
    lastEventErrorMask = mask;
    lastEventErrorMaskKnown = true;
    return;
  }
  const uint8_t changed = mask ^ lastEventErrorMask;
  lastEventErrorMask = mask;
  if (changed == 0) return;
  for (uint8_t bit = 0; bit < kErrorBitCount; bit++) {
    if ((changed & (1u << bit)) == 0) continue;
    EventData event = newEvent((mask & (1u << bit)) != 0 ? EventType::SensorError : EventType::SensorOk);
    event.sensor = sensorErrorName(bit);
    publishEvent(event);
  }
}

// --- Telemetry, state, config/current ---

void lowercaseInto(char *out, size_t size, const char *text) {
  size_t i = 0;
  for (; text != nullptr && text[i] != '\0' && i + 1 < size; i++) {
    out[i] = (text[i] >= 'A' && text[i] <= 'Z') ? static_cast<char>(text[i] - 'A' + 'a') : text[i];
  }
  out[i] = '\0';
}

// The radar's target and the light as they go into a message. telemetry and radar/live
// both use these, so that they can never disagree.
struct RadarValues {
  bool ok;
  RadarTarget target;
  uint16_t movingCm;
  uint16_t stillCm;
};

RadarValues radarValues() {
  RadarValues values = {};
  values.ok = !radar.stale() && radar.hasReport() && radar.report().targetState <= 3;
  if (values.ok) {
    const RadarReport &report = radar.report();
    values.target = static_cast<RadarTarget>(report.targetState);
    values.movingCm = report.movingDistanceCm;
    values.stillCm = report.stillDistanceCm;
  }
  return values;
}

struct LightValues {
  bool ok;
  int32_t luxTenths;
};

LightValues lightValues() {
  LightValues values = {};
  values.ok = light.status() == LightStatus::Ok;
  if (values.ok) values.luxTenths = toTenths(light.lux());
  return values;
}

bool publishTelemetry() {
  TelemetryData data = {};
  data.ts = nowTimestamp();

  data.tempOk = roomTracker.hasUsableValue();
  if (data.tempOk) {
    data.tempTenthsC = toTenths(roomTracker.lastValidReading().temperatureC);
    data.humidityPct = static_cast<int32_t>(lroundf(roomTracker.lastValidReading().humidityPct));
  }
  char sensorName[8] = {};
  if (roomSensor != nullptr) {
    lowercaseInto(sensorName, sizeof(sensorName), roomSensor->name());  // "dht22", "sht31"
    data.tempSensor = sensorName;
  }

  const LightValues lightNow = lightValues();
  data.luxOk = lightNow.ok;
  data.luxTenths = lightNow.luxTenths;

  data.outletOk = probe.status() == ProbeStatus::Ok;
  if (data.outletOk) data.outletTenthsC = toTenths(probe.temperatureC());

  data.presence = presence.state();

  const RadarValues radarNow = radarValues();
  data.radarOk = radarNow.ok;
  data.radarTarget = radarNow.target;
  data.radarMovingCm = radarNow.movingCm;
  data.radarStillCm = radarNow.stillCm;

  char text[kPayloadBufferSize];
  return buildTelemetry(data, text, sizeof(text)) && mqtt.publish(Topic::Telemetry, text);
}

// The radar and the messages must agree on the number of zones.
static_assert(kRadarZoneCount == kRadarGateCount, "SCHEMA.md has one number per radar gate");

// One radar/live message. If it cannot be sent it is dropped: the next one is newer.
void publishRadarLive() {
  RadarLiveData data = {};
  data.ts = nowTimestamp();

  const RadarValues radarNow = radarValues();
  data.radarOk = radarNow.ok;
  data.radarTarget = radarNow.target;
  data.radarMovingCm = radarNow.movingCm;
  data.radarStillCm = radarNow.stillCm;

  const RadarReport &report = radar.report();
  data.energiesOk = report.hasZoneEnergies;
  memcpy(data.moveEnergy, report.movingZoneEnergy, sizeof(data.moveEnergy));
  memcpy(data.stillEnergy, report.stillZoneEnergy, sizeof(data.stillEnergy));

  const LightValues lightNow = lightValues();
  data.luxOk = lightNow.ok;
  data.luxTenths = lightNow.luxTenths;

  char text[kPayloadBufferSize];
  if (buildRadarLive(data, text, sizeof(text))) mqtt.publish(Topic::RadarLive, text);
}

// Also when the radar did not answer at start ("ok": false): the message tells a
// dashboard that this firmware knows radar_live.
void publishRadarSetup() {
  char text[kPayloadBufferSize];
  if (buildRadarSetup(radarSetup, text, sizeof(text))) mqtt.publish(Topic::RadarSetup, text);
}

uint32_t compressorWaitSeconds(uint32_t now) {
  const uint32_t ms = gate.compressorWaitLeftMs(now);
  return ms / 1000 + (ms % 1000 != 0 ? 1 : 0);
}

StateSnapshot takeSnapshot(uint32_t now) {
  StateSnapshot snapshot = {};
  snapshot.valid = true;
  snapshot.power = gate.knownPower();
  snapshot.powerSource = gate.powerSource();
  snapshot.acSource = lastAcSource;
  snapshot.compressorWaitS = compressorWaitSeconds(now);
  snapshot.autoEnabled = automation.enabled();
  snapshot.emptyTimeoutS = presence.emptyTimeoutMs() / 1000;
  snapshot.quiet = beeper.quiet();
  return snapshot;
}

bool publishState(const StateSnapshot &snapshot, uint32_t now) {
  StateData data = {};
  data.ts = nowTimestamp();
  data.power = snapshot.power;
  data.source = snapshot.acSource;
  data.compressorWaitS = snapshot.compressorWaitS;
  data.emptyOff = snapshot.autoEnabled;
  data.emptyTimeoutS = snapshot.emptyTimeoutS;
  data.quietMode = snapshot.quiet;
  char text[kPayloadBufferSize];
  if (!buildState(data, text, sizeof(text)) || !mqtt.publish(Topic::State, text)) return false;
  publishedState = snapshot;
  lastCountdownPublishMs = now;
  return true;
}

bool publishConfigCurrent() {
  ConfigCurrentData data = {};
  data.emptyOff = automation.enabled();
  data.emptyTimeoutS = presence.emptyTimeoutMs() / 1000;
  data.quietMode = beeper.quiet();
  data.ignoredScreenOffWhenDark = ignoredScreenOffWhenDark;
  data.ignoredSchedules = ignoredSchedules;
  char text[kPayloadBufferSize];
  return buildConfigCurrent(data, text, sizeof(text)) && mqtt.publish(Topic::ConfigCurrent, text);
}

// `state` on a change of the AC power, its source, auto-off, the presence timeout, or
// quiet mode; and the compressor wait in whole seconds, at most once per
// kStateCountdownIntervalMs while it counts down. config/current follows the three
// settings, so that it never shows an old value (they can also be set from the serial
// commands).
void stateStep(uint32_t now) {
  const StateSnapshot snapshot = takeSnapshot(now);
  const bool changed = !publishedState.valid || snapshot.power != publishedState.power ||
                       snapshot.powerSource != publishedState.powerSource ||
                       !sameText(snapshot.acSource, publishedState.acSource) ||
                       snapshot.autoEnabled != publishedState.autoEnabled ||
                       snapshot.emptyTimeoutS != publishedState.emptyTimeoutS ||
                       snapshot.quiet != publishedState.quiet;
  const bool settingsChanged = publishedState.valid &&
                               (snapshot.autoEnabled != publishedState.autoEnabled ||
                                snapshot.emptyTimeoutS != publishedState.emptyTimeoutS ||
                                snapshot.quiet != publishedState.quiet);
  const bool countdownChanged = snapshot.compressorWaitS != publishedState.compressorWaitS &&
                                now - lastCountdownPublishMs >= kStateCountdownIntervalMs;
  if (!changed && !countdownChanged) return;
  if (publishState(snapshot, now) && settingsChanged) publishConfigCurrent();
}

// --- Messages from the broker ---

// The answer to a command. Only when the id was readable.
void answerCommand(const char *id, bool ok, const char *reason, uint32_t retryAfterS) {
  ResultData result = {};
  result.id = id;
  result.ok = ok;
  result.reason = reason;
  result.retryAfterS = retryAfterS;
  char text[kPayloadBufferSize];
  if (buildResult(result, text, sizeof(text))) mqtt.publish(Topic::CmdResult, text);
}

void refuseNetworkCommand(const char *id, const char *reason, uint32_t retryAfterS) {
  answerCommand(id, false, reason, retryAfterS);
  EventData event = newEvent(EventType::CmdRefused);
  event.reason = reason;
  event.source = schemaSource(AcSource::Network);
  event.id = id;
  event.retryAfterS = retryAfterS;
  publishEvent(event);
}

// ping: only the answer.
void handlePing(const ParsedCommand &command) {
  Serial.print("mqtt: ping (id ");
  printSafeText(command.id);
  Serial.println(")");
  answerCommand(command.id, true, nullptr, 0);
}

// radar_live: starts or renews the live session. One log line per session, not per
// renewal: a dashboard renews it all the time.
void handleRadarLive(const ParsedCommand &command, uint32_t now) {
  if (radarLive.request(now)) {
    Serial.printf("mqtt: live radar data: started (%lu s, a new radar_live renews it)\n",
                  static_cast<unsigned long>(kRadarLiveSessionMs / 1000));
  }
  answerCommand(command.id, true, nullptr, 0);
}

// ac_set: the one way a network command reaches the AC: the safety gate, like a button
// press.
void handleAcSet(const ParsedCommand &command) {
  Serial.print("mqtt: ac_set ");
  Serial.print(command.powerOn ? "on" : "off");
  Serial.print(" (id ");
  printSafeText(command.id);
  Serial.print("): ");
  const GateDecision decision =
      requestAc(command.powerOn ? AcCommand::On : AcCommand::Off, AcSource::Network);
  if (decision.allowed()) {
    answerCommand(command.id, true, nullptr, 0);
  } else {
    refuseNetworkCommand(command.id, schemaReason(decision.verdict), retryAfterSeconds(decision));
  }
}

// A message on aura/<id>/cmd. A retained one is old news: it is never acted on.
void handleCommandMessage(const MqttMessage &message, uint32_t now) {
  if (message.retain) {
    Serial.println("mqtt: ignored a retained message on cmd (a command is never replayed)");
    return;
  }
  const ParsedCommand command = parseCommand(message.payload, message.length);
  if (!command.ok) {
    Serial.printf("mqtt: command rejected: %s", command.reason);
    if (command.hasId) {
      Serial.print(" (id ");
      printSafeText(command.id);
      Serial.print(")");
    }
    Serial.println();
    // Without a readable id there is nothing to answer to: the log line is all.
    if (command.hasId) refuseNetworkCommand(command.id, command.reason, 0);
    return;
  }

  // Every type by its name, and no default: a new type does nothing until it gets its own
  // case here, so it can never reach the AC by accident.
  switch (command.type) {
    case CommandType::Ping:
      handlePing(command);
      break;
    case CommandType::RadarLive:
      handleRadarLive(command, now);
      break;
    case CommandType::AcSet:
      handleAcSet(command);
      break;
  }
}

// A message on aura/<id>/config: empty_off, empty_timeout_s, and quiet_mode are applied
// in RAM (they are lost at reset; the broker keeps the message and sends it again at
// the next connection). The rest is reported as ignored.
void handleConfigMessage(const MqttMessage &message) {
  const ParsedConfig config = parseConfig(message.payload, message.length);
  if (!config.ok) {
    Serial.printf("mqtt: config rejected: %s", config.reason);
    if (config.badField != nullptr) Serial.printf(" (field %s)", config.badField);
    Serial.println();
    EventData event = newEvent(EventType::CmdRefused);
    event.reason = config.reason;
    event.source = schemaSource(AcSource::Network);
    event.field = config.badField;
    publishEvent(event);
    return;
  }
  if (config.hasEmptyOff) automation.setEnabled(config.emptyOff);
  if (config.hasEmptyTimeout) presence.setEmptyTimeoutMs(config.emptyTimeoutS * 1000UL);
  if (config.hasQuietMode) beeper.setQuiet(config.quietMode);
  ignoredScreenOffWhenDark = config.ignoredScreenOffWhenDark;
  ignoredSchedules = config.ignoredSchedules;
  Serial.printf("mqtt: config applied (RAM only): auto-off %s, empty-room timeout %lu s, quiet mode %s%s\n",
                automation.enabled() ? "on" : "off",
                static_cast<unsigned long>(presence.emptyTimeoutMs() / 1000),
                beeper.quiet() ? "on" : "off",
                (config.ignoredScreenOffWhenDark || config.ignoredSchedules) ? " (some fields ignored)" : "");
  publishConfigCurrent();
}

// One message per pass: a command can block loop() for an IR send.
void drainMqttQueue(uint32_t now) {
  MqttMessage message;
  if (!mqtt.pop(message)) return;
  switch (incomingTopic(message.topic, netSettings.deviceId())) {
    case Topic::Cmd:
      handleCommandMessage(message, now);
      break;
    case Topic::Config:
      handleConfigMessage(message);
      break;
    default:
      Serial.println("mqtt: a message on a topic that is not ours was dropped");
      break;
  }
}

// At every connection: status online (retained, replaces the Last Will), state, and
// config/current (both retained), radar/setup (retained), a first telemetry, and the boot
// event once per boot.
// The subscriptions are made by the client's task (net_mqtt.cpp).
void onMqttConnected(uint32_t now) {
  Serial.printf("mqtt: connected to %s as %s\n", mqtt.host(), netSettings.deviceId());
  DeviceStatusData status = {kFirmwareVersion, nowTimestamp()};
  char text[kPayloadBufferSize];
  if (buildStatus(status, text, sizeof(text))) mqtt.publish(Topic::Status, text);
  publishState(takeSnapshot(now), now);
  publishConfigCurrent();
  publishRadarSetup();
  publishTelemetry();
  lastTelemetryMs = now;
  if (bootEventPending) {
    EventData boot = newEvent(EventType::Boot);
    boot.resetReason = resetReasonText(esp_reset_reason());
    if (buildEvent(boot, text, sizeof(text)) && mqtt.publish(Topic::Event, text)) bootEventPending = false;
  }
}

// --- NTP ---

// The SNTP client has the time: set the RTC if it is not set or is off by more than 2 s.
void syncClockFromNtp() {
  const uint32_t ntpUtc = NtpSync::utcNow();
  const ClockReading rtc = rtcClock.read();  // a fresh read: clockReading can be a second old
  const RtcCorrection decision = decideRtcCorrection(rtc.valid, rtc.utcSeconds, ntpUtc);
  lastNtpDecision = decision;
  ntpDecided = true;
  if (decision == RtcCorrection::IgnoreNtpTime) {
    Serial.println("ntp: the time from the server is outside the years the clock accepts: ignored");
    return;
  }
  if (!rtcCorrectionSetsClock(decision)) {
    Serial.printf("ntp: synchronised, the RTC is right (within %lu s)\n", static_cast<unsigned long>(kRtcMaxDriftS));
    return;
  }
  switch (rtcClock.setUtc(ntpUtc)) {
    case SetClockResult::Ok:
      rtcCorrections++;
      clockReading = rtcClock.read();
      Serial.printf("ntp: RTC corrected (%s). Was ", rtcCorrectionText(decision));
      if (rtc.valid) {
        printWibAndUtc(rtc.utcSeconds);
      } else {
        Serial.print("not set");
      }
      Serial.print(", now ");
      printWibAndUtc(ntpUtc);
      Serial.println();
      break;
    case SetClockResult::NoClock:
      Serial.println("ntp: synchronised, but there is no RTC to set");
      break;
    case SetClockResult::NotTaken:
      Serial.println("ERROR: ntp: the RTC did not take the new time");
      break;
  }
}

// --- WiFi setup portal ---

void startPortal(uint32_t now, const char *why) {
  if (portal.active()) {
    Serial.println("wifi setup: the hotspot is already open");
    return;
  }
  if (!portal.start(now, netSettings.deviceId())) {
    Serial.println("ERROR: wifi setup: the hotspot could not be started");
    return;
  }
  screenPower.wake(now);
  // The name is printed; the password is not: it is on the screen only.
  Serial.printf("wifi setup: hotspot %s is open (%s). Its password is on the screen. It closes after %lu minutes without use.\n",
                portal.apName(), why, static_cast<unsigned long>(kPortalIdleTimeoutMs / 60000UL));
}

void handlePortalEnded(const PortalResult &result, uint32_t now) {
  switch (result.end) {
    case PortalEnd::Saved:
      Serial.println("wifi setup: saved. The hotspot is closed. Connecting...");
      showNotice("WiFi saved: connecting", now);
      break;
    case PortalEnd::TimedOut:
      Serial.printf("wifi setup: closed after %lu minutes without use\n",
                    static_cast<unsigned long>(kPortalIdleTimeoutMs / 60000UL));
      break;
    case PortalEnd::Cancelled:
      Serial.println("wifi setup: closed");
      break;
    case PortalEnd::Failed:
      Serial.println("ERROR: wifi setup: the hotspot could not be started");
      break;
    case PortalEnd::None:
      break;
  }
  if (result.deviceIdRejected) {
    Serial.println("wifi setup: the device ID in the form is not valid (3 to 24 characters: a to z, 0 to 9, -): it was ignored");
  }
  if (result.deviceIdSaved) {
    netSettings.load();
    mqtt.setDeviceId(netSettings.deviceId());
    if (mqtt.changedAfterStart()) {
      Serial.printf("wifi setup: device ID %s is stored. MQTT uses it after the next restart.\n",
                    netSettings.deviceId());
    } else {
      Serial.printf("wifi setup: device ID %s\n", netSettings.deviceId());
    }
  }
  // Connect with the stored login: after a save, or to recover what the portal paused.
  if (!wifi.up()) wifi.connectNow();
}

// Erases the login of the WiFi stack and the device ID, each by itself. The learned AC
// codes have their own namespace in flash (lib/aura_ir_store) and are not touched.
void forgetNetwork() {
  wifi.forget();
  const bool idErased = NetSettings::forget();
  netSettings.load();
  Serial.println("wifi: the stored WiFi login is erased" );
  Serial.printf("wifi: the device ID is %s: %s\n", idErased ? "erased" : "NOT erased", netSettings.deviceId());
  Serial.println("wifi: the learned AC codes are not erased (ac forget does that)");
  if (mqtt.started()) Serial.println("wifi: MQTT keeps the old device ID until the next restart");
  Serial.println("wifi: hold button 2 for 5 s, or type wifi setup, to set up again");
}

// --- The network step of loop() ---

void netStep(uint32_t now) {
  wifi.update(now, portal.active());
  portal.update(now);
  if (wifi.takeStationJoined()) portal.noteUse(now);
  // The password is on the screen while the hotspot is open: keep the screen on.
  if (portal.active()) screenPower.wake(now);
  PortalResult portalResult;
  if (portal.takeResult(portalResult)) handlePortalEnded(portalResult, now);

  if (wifi.takeJustUp()) {
    char ip[16];
    wifi.localIp(ip, sizeof(ip));
    Serial.printf("wifi: connected, IP %s, signal %d dBm\n", ip, static_cast<int>(wifi.rssi()));
    ntp.start();
  }
  if (ntp.takeSynced()) syncClockFromNtp();

  mqtt.update(wifi.up());
  sensorEventsStep();
  if (!mqtt.enabled()) return;

  // The live session gets the `now` of this pass everywhere (radar_live_session.h).
  drainMqttQueue(now);
  if (mqtt.takeConnected()) onMqttConnected(now);
  // Before the network check: a session also ends while the network is down.
  if (radarLive.update(now)) Serial.println("mqtt: live radar data: ended");
  if (!networkUp()) return;
  if (mqtt.takeStateLost()) publishedState.valid = false;  // stateStep() sends it again
  stateStep(now);
  if (now - lastTelemetryMs >= kTelemetryIntervalMs) {
    lastTelemetryMs = now;  // also after a failed publish: no retry storm
    publishTelemetry();
  }
  if (radarLive.takeMessageDue(now)) publishRadarLive();
}

// --- Serial output of the network ---

void printWifiStatus() {
  char ssid[33];
  wifi.storedSsid(ssid, sizeof(ssid));
  if (wifi.up()) {
    char ip[16];
    wifi.localIp(ip, sizeof(ip));
    Serial.print("wifi: connected to \"");
    printSafeText(ssid);
    Serial.printf("\", IP %s, signal %d dBm\n", ip, static_cast<int>(wifi.rssi()));
  } else if (ssid[0] != '\0') {
    Serial.print("wifi: not connected. Stored network: \"");
    printSafeText(ssid);
    Serial.println("\"");
  } else {
    Serial.println("wifi: no network stored. Hold button 2 for 5 s, or type wifi setup.");
  }
  Serial.printf("  last disconnect: %s (reason %u), disconnects since boot: %lu\n",
                wifi.lastDisconnectText(), static_cast<unsigned>(wifi.lastDisconnectReason()),
                static_cast<unsigned long>(wifi.disconnectCount()));
  if (portal.active()) {
    Serial.printf("  setup hotspot: open as %s, closes in %lu s without use\n", portal.apName(),
                  static_cast<unsigned long>(portal.secondsLeft(millis())));
  } else {
    Serial.println("  setup hotspot: closed");
  }
}

void printNtpStatus() {
  Serial.printf("ntp: %s, synchronised %lu time%s since boot, RTC corrected %lu time%s\n", kNtpServer,
                static_cast<unsigned long>(ntp.syncCount()), ntp.syncCount() == 1 ? "" : "s",
                static_cast<unsigned long>(rtcCorrections), rtcCorrections == 1 ? "" : "s");
  if (ntpDecided) Serial.printf("  last decision: %s\n", rtcCorrectionText(lastNtpDecision));
}

void printMqttStatus() {
  if (!kSecretsPresent) {
    Serial.println("mqtt: OFF: secrets.h was not found when this firmware was built.");
    Serial.println("  Copy src/app/secrets.example.h to src/app/secrets.h, fill it in, and build again.");
    return;
  }
  if (mqtt.configCheck() != BrokerCheck::Ok) {
    Serial.printf("mqtt: OFF: broker settings refused: %s\n", brokerCheckText(mqtt.configCheck()));
    Serial.println("  Fix MQTT_HOST, MQTT_PORT, MQTT_TLS, or MQTT_CA_PEM in src/app/secrets.h and build again.");
    return;
  }
  Serial.printf("mqtt: enabled, broker %s, device ID %s (%s)\n", mqtt.host(), netSettings.deviceId(),
                netSettings.stored() ? "set up on the phone" : "default");
  if (!mqtt.tls()) Serial.println("  MQTT: WARNING: no TLS (LAN test broker only)");
  Serial.printf("  connection: %s\n", mqtt.connected() && wifi.up() ? "connected"
                                      : mqtt.started()            ? "not connected (retrying)"
                                                                  : "not started (waiting for WiFi)");
  char error[96];
  mqtt.lastErrorText(error, sizeof(error));
  Serial.printf("  last error: %s\n", error);
  Serial.printf("  messages: sent %lu, received %lu, dropped %lu, publish failures %lu, connects %lu\n",
                static_cast<unsigned long>(mqtt.sentCount()),
                static_cast<unsigned long>(mqtt.receivedCount()),
                static_cast<unsigned long>(mqtt.droppedCount()),
                static_cast<unsigned long>(mqtt.publishFailedCount()),
                static_cast<unsigned long>(mqtt.connectCount()));
  const uint32_t liveSecondsLeft = radarLive.secondsLeft(millis());
  if (liveSecondsLeft > 0) {
    Serial.printf("  live radar data: running, %lu s left\n", static_cast<unsigned long>(liveSecondsLeft));
  } else {
    Serial.println("  live radar data: off");
  }
}

// ---------------------------------------------------------------- Status data

// The settings as they are now. They live in their own modules: whoever changes them
// (the Settings screen, a serial command, the MQTT config), this is what is in use.
SettingsValues currentSettings() {
  return {automation.enabled(), presence.emptyTimeoutMs(), beeper.quiet(), rotation.stay(),
          rotation.intervalMs()};
}

StatusData collectStatus() {
  StatusData data = {};
  data.screen = nav.screen();
  data.tab = nav.tab();
  data.row = nav.row();
  data.page = rotation.page();
  data.slideProgressPermille = rotation.progressPermille(millis());
  data.mascotFrame = mascotFrame;
  data.settings = currentSettings();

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

  // The stored network name, for the WiFi screen only. Never the password.
  static char ssid[33];
  ssid[0] = '\0';
  if (nav.screen() == Screen::Wifi) wifi.storedSsid(ssid, sizeof(ssid));
  data.wifiSsid = ssid;
  data.net.wifiStored = wifi.hasStoredLogin();
  data.net.wifiUp = wifi.up();
  data.net.mqttConfigured = kSecretsPresent;
  data.net.mqttUp = mqtt.connected();
  data.net.mqttRefused = mqtt.configCheck() != BrokerCheck::Ok;
  data.net.mqttPlain = mqtt.enabled() && !mqtt.tls();
  // The only place that reads the hotspot password: it goes to the screen, not the log.
  data.setupActive = portal.active();
  if (data.setupActive) {
    data.setupApName = portal.apName();
    data.setupPassword = portal.password();
    data.setupSecondsLeft = portal.secondsLeft(millis());
  }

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
  Serial.printf("  page                        show the next slide (it stays for at least %lu s)\n",
                static_cast<unsigned long>(kPageHoldMs / 1000));
  Serial.printf("  presence timeout            show the empty-room timeout (default %lu minutes)\n",
                static_cast<unsigned long>(kPresenceEmptyTimeoutMs / 60000UL));
  Serial.printf("  presence timeout <minutes>  set it, %lu to %lu whole minutes, for tests (lost at reset)\n",
                static_cast<unsigned long>(kPresenceTimeoutMinMinutes),
                static_cast<unsigned long>(kPresenceTimeoutMaxMinutes));
  Serial.println("  ac on, ac off               send the learned code, through the safety gate");
  Serial.printf("  ac learn on, ac learn off   learn the ON or OFF code: press the remote within %lu s\n",
                static_cast<unsigned long>(kIrLearnWindowMs / 1000));
  Serial.println("  ac cancel                   stop learning");
  Serial.println("  ac codes                    what is learned: protocol, power, in flash or not, real off or not");
  Serial.println("  ac forget                   forget both learned codes, also in flash");
  Serial.println("  auto on, auto off           empty-room auto-off (default on, lost at reset)");
  Serial.println("  wifi                        WiFi: network name, IP address, signal (never the password)");
  Serial.println("  wifi setup                  open the setup hotspot (its password is on the screen)");
  Serial.println("  wifi forget yes             erase the stored WiFi login and the device ID (not the AC codes)");
  Serial.println("  mqtt                        MQTT: on or off, connected, broker, counters, last error");
  Serial.println("Learned AC codes are kept in flash: they are still there after a reset.");
  Serial.println("Home: button 1 short press = AC on or off; button 2 short press or button 1 held 2 s = tabs.");
  Serial.println("Tabs: button 1 = open, button 2 = next, button 1 held 2 s = back.");
  Serial.println("Hold button 2 for 5 s to open or close the WiFi setup hotspot.");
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
  if (acIr.hasCode(slot)) {
    Serial.print(codeInFlash[static_cast<uint8_t>(slot)] ? " | in flash"
                                                         : " | ONLY IN RAM: lost at reset");
  }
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
  Serial.printf("firmware %s. In flash: WiFi login, device ID, learned AC codes, slide settings\n",
                kFirmwareVersion);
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
  Serial.printf("  energy per zone: %s\n", radar.report().hasZoneEnergies ? "yes" : "no");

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

  printWifiStatus();
  printNtpStatus();
  printMqttStatus();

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
                static_cast<unsigned>(rotation.page()) + 1u, static_cast<unsigned>(kPageCount),
                static_cast<unsigned long>(displayDraws), display.ready() ? "present" : "not found");
  if (rotation.stay()) {
    Serial.println("  slides: stay");
  } else {
    Serial.printf("  slides: change every %lu s\n",
                  static_cast<unsigned long>(rotation.intervalMs() / 1000));
  }
  Serial.println("----------------");
}

// ---------------------------------------------------------------- Commands

// One line for every change of screen.
void reportScreen(const char *why) {
  if (nav.screen() == loggedScreen) return;
  loggedScreen = nav.screen();
  const char *const names[] = {"home", "tabs", "settings", "features", "wifi"};
  Serial.printf("ui: %s%s\n", names[static_cast<uint8_t>(loggedScreen)], why);
}

void nextPage(uint32_t now) {
  nav.showFeatures(now);
  reportScreen("");  // the serial command "page" may come from another screen
  rotation.next(now);
  clearNotice();  // it would hide the page
  redrawSoon = true;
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
  Serial.println("Learned codes:");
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
    codeInFlash[0] = codeInFlash[1] = false;
    if (IrStore::forget()) {
      Serial.println("Both learned codes forgotten, in RAM and in flash.");
    } else {
      Serial.println("ERROR: the codes are forgotten in RAM, but NOT erased from flash: the old codes "
                     "would come back at the next reset. Type ac forget again.");
      beep(BeepPattern::Error);
    }
    Serial.println("Auto-off cannot work until they are learned again.");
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

// "wifi", "wifi setup", "wifi forget yes". Never prints a password.
void handleWifiCommand(const char *line) {
  const char *rest = line + strlen("wifi");
  while (*rest == ' ') rest++;
  if (*rest == '\0') {
    printWifiStatus();
  } else if (strcmp(rest, "setup") == 0) {
    startPortal(millis(), "serial command");
  } else if (strcmp(rest, "forget") == 0) {
    Serial.println("This erases the stored WiFi login and the device ID. The learned AC codes stay. To do it, type: wifi forget yes");
  } else if (strcmp(rest, "forget yes") == 0) {
    forgetNetwork();
  } else {
    Serial.println("Usage: wifi | wifi setup | wifi forget yes");
  }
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
    Serial.printf("Page %u of %u\n", static_cast<unsigned>(rotation.page()) + 1u,
                  static_cast<unsigned>(kPageCount));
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
  } else if (strncmp(line, "wifi", 4) == 0 && (line[4] == '\0' || line[4] == ' ')) {
    handleWifiCommand(line);
  } else if (strcmp(line, "mqtt") == 0) {
    printMqttStatus();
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

// Applies one changed setting, through the same setters as the serial commands and the
// MQTT config: the `state` and `config/current` messages follow by themselves (stateStep()).
void applySetting(SettingRow row, const SettingsValues &values) {
  switch (row) {
    case SettingRow::Slides:
      rotation.setStay(values.slidesStay);
      break;
    case SettingRow::SlideTime:
      rotation.setIntervalMs(values.slideTimeMs, millis());
      break;
    case SettingRow::AutoOff:
      automation.setEnabled(values.autoOff);
      break;
    case SettingRow::EmptyTime:
      presence.setEmptyTimeoutMs(values.emptyTimeoutMs);
      break;
    case SettingRow::Quiet:
      beeper.setQuiet(values.quiet);
      break;
    case SettingRow::Back:
      return;
  }
  // The value that is in use now: "menu: empty time 30 min".
  char name[16];
  char value[kSettingValueSize];
  lowercaseInto(name, sizeof(name), settingName(row));
  formatSettingValue(value, sizeof(value), row, currentSettings());
  Serial.printf("menu: %s %s\n", name, value);
}

// Does what lib/aura_ui/navigation.h decided about a button event. The one place where a
// button reaches the AC is ToggleAc, and no press in Tabs, Settings, or WiFi returns it.
void handleUiResult(const UiResult &result, uint32_t now) {
  if (result.action == UiAction::None) return;
  redrawSoon = true;
  reportScreen("");

  switch (result.action) {
    case UiAction::ToggleAc:
      // FR-12, SR-05: through the safety gate like every other source. Known on or
      // unknown: ask for OFF (a manual OFF is always allowed). Known off: ask for ON (the
      // 3-minute rest applies). requestAc() beeps and shows the result.
      Serial.printf("button 1: short press (press #%lu). ", static_cast<unsigned long>(button1Presses));
      requestAc(gate.knownPower() == AcPowerState::Off ? AcCommand::On : AcCommand::Off,
                AcSource::Button);
      break;
    case UiAction::NextSlide:
      nextPage(now);
      Serial.printf("button 2: short press, page %u of %u\n",
                    static_cast<unsigned>(rotation.page()) + 1u, static_cast<unsigned>(kPageCount));
      break;
    case UiAction::Hotspot:
      button2LongPresses++;
      beep(BeepPattern::Confirm);
      Serial.printf("button 2: long press (%lu s). ", static_cast<unsigned long>(kLongPressMs / 1000));
      if (portal.active()) {
        portal.requestClose(PortalEnd::Cancelled);
        Serial.println("wifi setup: closing the hotspot.");
      } else {
        startPortal(now, "button 2");
      }
      break;
    case UiAction::OpenHotspot:
      beep(BeepPattern::Confirm);
      clearNotice();
      startPortal(now, "WiFi screen");
      break;
    case UiAction::CloseHotspot:
      beep(BeepPattern::Confirm);
      portal.requestClose(PortalEnd::Cancelled);
      Serial.println("button 1: held. wifi setup: closing the hotspot.");
      break;
    case UiAction::OpenTabs:
    case UiAction::OpenTab:
      clearNotice();
      beep(BeepPattern::Short);
      break;
    case UiAction::ChangeValue:
      clearNotice();
      applySetting(result.row, result.values);
      beep(BeepPattern::Short);  // after the change, so that quiet mode counts at once
      break;
    case UiAction::NextTab:
    case UiAction::NextRow:
    case UiAction::Home:
      clearNotice();
      break;
    case UiAction::None:
      break;
  }
}

void pollButtons(uint32_t now) {
  // Tabs, Settings, and WiFi close while the screen is needed for something else.
  const UiBlock block = {portal.active(), acIr.learning()};
  const UiUpdate update = nav.update(now, block);
  if (update != UiUpdate::None) {
    reportScreen(update == UiUpdate::TimedOut ? " (no button press)" : " (WiFi setup or IR learning)");
    redrawSoon = true;
  }

  const ButtonEvent event1 = button1.update(digitalRead(kPinButton1) == LOW, now);
  // Asked BEFORE the press wakes the screen: a press on a dark screen only wakes it.
  const bool wakeOnly1 = event1 == ButtonEvent::Pressed && display.asleep();
  if (event1 == ButtonEvent::Pressed) button1Presses++;
  const ButtonEvent event2 = button2.update(digitalRead(kPinButton2) == LOW, now);
  const bool wakeOnly2 = event2 == ButtonEvent::Pressed && display.asleep();
  if (event2 == ButtonEvent::Pressed) button2Presses++;

  if (event1 == ButtonEvent::Pressed || event1 == ButtonEvent::LongPress) {
    screenPower.wake(now);
    redrawSoon = true;
  }
  if (event1 == ButtonEvent::StuckAtStart) {
    Serial.println("WARNING: button 1 was pressed at start: check the leg pair or a short. It is ignored until released.");
  }
  handleUiResult(nav.button1(event1, button1.heldMs(), now, currentSettings(), block, wakeOnly1), now);

  if (event2 == ButtonEvent::Pressed || event2 == ButtonEvent::LongPress) {
    screenPower.wake(now);
    redrawSoon = true;
  }
  if (event2 == ButtonEvent::StuckAtStart) {
    Serial.println("WARNING: button 2 was pressed at start: check the leg pair or a short. It is ignored until released.");
  }
  handleUiResult(nav.button2(event2, button2.heldMs(), now, block, wakeOnly2), now);
}

// Writes the slide settings to flash after Settings was left, and only if they differ
// from what is stored. Not while an IR code is being learned: a flash write blocks.
void saveSlidesStep() {
  static Screen before = Screen::Home;
  if (before == Screen::Settings && nav.screen() != Screen::Settings) slidesSavePending = true;
  before = nav.screen();
  if (!slidesSavePending || acIr.learning()) return;
  slidesSavePending = false;

  const SlideSettings present = {rotation.stay(), rotation.intervalMs()};
  if (sameSlideSettings(present, storedSlides)) return;
  if (saveSlideSettings(present)) {
    storedSlides = present;
    Serial.println("settings: the slide settings are saved in flash");
  } else {
    Serial.println("ERROR: the slide settings could not be saved in flash");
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

// Moves to the next page when it is time (lib/aura_ui/page_rotation.h).
void updateRotation(uint32_t now) {
  RotationInput input = {};
  input.covered = noticeText != nullptr || nav.screen() != Screen::Features || portal.active() ||
                  !screenPower.screenOn();
  input.learning = acIr.learning();
  input.sensorError = sensorErrorMask() != 0;
  if (rotation.update(now, input)) redrawSoon = true;
}

// Makes a new picture when it is time, only while the screen is on, and sends one page of
// it per pass. The panel is switched on only when it holds the whole picture, so that it
// never shows an old one.
void updateDisplay(uint32_t now) {
  static uint32_t lastRedrawMs = 0;
  static uint32_t lastDrawEndMs = 0;
  static uint32_t lastFrameMs = 0;

  if (!screenPower.screenOn()) {
    display.setPower(false);
    return;
  }

  // The mascot moves only while Home is shown and nothing covers it.
  if (nav.screen() == Screen::Home && noticeText == nullptr && !portal.active() &&
      !acIr.learning() && now - lastFrameMs >= kMascotFrameMs) {
    lastFrameMs = now;
    mascotFrame = (mascotFrame + 1) % kMascotCycleFrames;
    redrawSoon = true;
  }

  const uint32_t interval =
      nav.screen() == Screen::Features ? kSlideRedrawIntervalMs : kDisplayRedrawIntervalMs;
  // The gap is counted from the end of the last picture, so that loop() gets time for
  // everything else. draw() does nothing if the screen looks the same as on the panel.
  if (!display.busy() && (redrawSoon || now - lastRedrawMs >= interval) &&
      now - lastDrawEndMs >= kDisplayMinRedrawGapMs) {
    lastRedrawMs = now;
    redrawSoon = false;
    if (display.draw(collectStatus())) displayDraws++;
  }
  if (display.busy()) {
    display.sendStep();  // at most one page: see display.h
    if (!display.busy()) lastDrawEndMs = millis();
  }
  if (display.upToDate()) display.setPower(true);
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
  Serial.println("In flash: WiFi login, device ID, learned AC codes, slide settings. Other settings: RAM only");
  Serial.println("AC control: every command goes through the safety gate. No AC command is sent at boot (SR-04).");
  Serial.println("The IR codes are learned with ac learn on / ac learn off and kept in flash.");
  Serial.printf("Presence: empty-room timeout %lu minutes. Empty-room auto-off only ever turns the AC off.\n",
                static_cast<unsigned long>(kPresenceEmptyTimeoutMs / 60000UL));
  if (!buzzerReady) Serial.println("ERROR: the buzzer PWM could not be set up");
}

void startRadar() {
  if (!radar.begin()) {
    Serial.println("ERROR: UART1 for the radar could not be started");
    return;
  }
  // The only place of the application that calls readInfo(): it blocks, so it must stay
  // before the watchdog and never move into loop(). With the power adapter the radar and
  // the ESP32 start at the same moment, so if the very first command gets no answer, the
  // whole sequence is tried one more time. How long this can take: 4 s if the radar never
  // answers (2 commands of 1 s, twice), and just under 7 s in the worst case (2 s, then
  // a second try in which only the first of its 5 commands is answered, late).
  // `true`: also turn on the energy per zone (command 0x0062, lib/aura_radar/README.md).
  Serial.println("radar: asking for its firmware version (slow at boot, this is expected)...");
  RadarInfo info = radar.readInfo(true);
  if (info.enableStep == RadarStep::NoAnswer) {
    Serial.println("radar: no answer yet, trying one more time");
    info = radar.readInfo(true);
  }
  if (info.versionStep == RadarStep::Ok) {
    char version[kRadarVersionTextSize];
    formatFirmwareVersion(info.version, version, sizeof(version));
    Serial.printf("radar: firmware version %s\n", version);
  } else {
    Serial.printf("radar: no firmware version (%s)\n", radarStepText(info.versionStep));
  }
  // Without the energies everything else works the same.
  if (info.zoneEnergiesStep == RadarStep::Ok) {
    Serial.println("radar: energy per zone: on");
  } else {
    Serial.printf("radar: energy per zone: OFF (%s)\n", radarStepText(info.zoneEnergiesStep));
  }
  // Kept for the radar/setup message.
  radarSetup.ok = info.parametersStep == RadarStep::Ok;
  if (radarSetup.ok) {
    const RadarParameters &parameters = info.parameters;
    radarSetup.maxMoveZone = parameters.maxMovingGate;
    radarSetup.maxStillZone = parameters.maxStillGate;
    memcpy(radarSetup.moveLimits, parameters.movingSensitivity, sizeof(radarSetup.moveLimits));
    memcpy(radarSetup.stillLimits, parameters.stillSensitivity, sizeof(radarSetup.stillLimits));
    radarSetup.unoccupiedS = parameters.unoccupiedDurationS;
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
  Serial.printf("IR: transmitter GPIO%u (LOW), receiver GPIO%u\n", kPinIrTransmit,
                kPinIrReceive);
  loadStoredCodes();

  Serial.printf("Buzzer: %s\n", kBuzzerTypeText);

  // Network: all of it optional (NFR-01), and nothing below waits for it. The WiFi
  // starts first, so that the setup hotspot can make a random password.
  netSettings.load();
  wifi.begin();
#if AURA_HAS_SECRETS
  if (mqtt.begin({MQTT_HOST, static_cast<uint16_t>(MQTT_PORT), MQTT_USER, MQTT_PASSWORD, kMqttTls,
                  kMqttCaPem})) {
    mqtt.setDeviceId(netSettings.deviceId());
    Serial.printf("MQTT: on, broker %s, device ID %s. It connects when the WiFi is up.\n", MQTT_HOST,
                  netSettings.deviceId());
    if (!mqtt.tls()) Serial.println("MQTT: WARNING: no TLS (LAN test broker only)");
  } else if (mqtt.configCheck() != BrokerCheck::Ok) {
    // checkBrokerConfig() refused the settings of secrets.h: MQTT stays off.
    Serial.printf("MQTT: OFF: broker settings refused: %s\n", brokerCheckText(mqtt.configCheck()));
    Serial.println("  Fix MQTT_HOST, MQTT_PORT, MQTT_TLS, or MQTT_CA_PEM in src/app/secrets.h and build again.");
  } else {
    Serial.println("ERROR: MQTT: its queues or its sender task could not be made, so MQTT is off");
  }
#else
  Serial.println("MQTT: OFF: src/app/secrets.h was not found when this firmware was built.");
  Serial.println("  Copy src/app/secrets.example.h to src/app/secrets.h and build again to turn it on. Everything else works.");
#endif
  if (wifi.hasStoredLogin()) {
    char ssid[33];
    wifi.storedSsid(ssid, sizeof(ssid));
    Serial.print("WiFi: connecting to the stored network \"");
    printSafeText(ssid);
    Serial.println("\" (type wifi for the state)");
  } else {
    startPortal(millis(), "no WiFi is stored yet");
  }
  Serial.println("Type help for the commands.");
  rotation.begin(millis());
  storedSlides = loadSlideSettings();
  rotation.setStay(storedSlides.stay);
  rotation.setIntervalMs(storedSlides.timeMs, millis());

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
// naming the IR step (or buttons or serial command), is expected. Saving a code that was
// just learned also blocks for a moment (the flash write; not measured yet). The display
// sends one page of changed bytes per pass, about 13 ms at most at 100 kHz I2C (calculated,
// see app_config.h); then the DHT22 read and the serial output, a few milliseconds each.
//
// The network step only reads flags and queues of other tasks (the WiFi stack, the MQTT
// client, the setup portal) and hands them messages: it never waits for a connection.
// MQTT messages go into a queue for the sender task (net_mqtt.h), which takes no time. If a pass is
// slow because of it, the warning names the "network" step.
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
    saveSlidesStep();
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
  {
    // WiFi, NTP, and MQTT: flags and queues only, nothing waits for the network.
    ScopedStep step(Step::Net);
    netStep(now);
  }

  screenPower.update(now, light.status() == LightStatus::Ok, light.lux());
  if (noticeText != nullptr && now - noticeStartMs >= kNoticeMs) clearNotice();
  updateRotation(now);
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
