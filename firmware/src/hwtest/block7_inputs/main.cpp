// AURA hardware test, block 7: two buttons, the buzzer, and the optional DS18B20
// probe at the AC air outlet.
//
// Prints every button event, beeps, and shows the probe next to the room sensor.
// It only reports: it sends no IR, resets no WiFi, starts no radio, and writes
// nothing to flash. The only pins used are GPIO10 and GPIO11 (buttons), GPIO12
// (buzzer), GPIO7 (probe), and GPIO4 (DHT22, through lib/aura_temperature/).
//
// Run from the firmware/ folder:
//   pio run -e test-block7 -t upload
//   pio device monitor
//
// Commands typed in the serial monitor, then Enter: help, status, beep, confirm,
// error, tone, quiet, scan.

#include <Arduino.h>
#include <stdlib.h>
#include <string.h>

#include "beep_player.h"
#include "button.h"
#include "buzzer.h"
#include "outlet_probe.h"
#include "temp_sensor_config.h"
#if AURA_TEMP_SENSOR == AURA_TEMP_SENSOR_DHT22
#include "active_temp_sensor.h"
#include "temp_humidity_tracker.h"
#endif

namespace {

constexpr uint32_t kSerialBaud = 115200;
constexpr uint32_t kMonitorAttachDelayMs = 1000;

constexpr uint8_t kButton1Pin = 10;  // AC on/off, to GND (ARCHITECTURE.md, section 4)
constexpr uint8_t kButton2Pin = 11;  // WiFi reset / mode, to GND

// The room sensor is read with each report, never faster than the DHT22 allows.
constexpr uint32_t kReportIntervalMs = kProbeReadIntervalMs;
// Probe and room sensor should agree within this (wiring guide, block 7 QC).
constexpr float kMaxRoomDifferenceC = 2.0f;

constexpr size_t kCommandBufferSize = 32;

#if AURA_BUZZER_TYPE == AURA_BUZZER_PASSIVE_PIEZO
constexpr const char *kBuzzerTypeText = "passive piezo (PWM tone, idle LOW)";
#elif AURA_BUZZER_TYPE == AURA_BUZZER_PASSIVE_MODULE_LOW
constexpr const char *kBuzzerTypeText = "passive module (PWM tone, sounds when LOW, idle HIGH)";
#else
constexpr const char *kBuzzerTypeText = "active module (sounds when LOW, idle HIGH)";
#endif

Button button1;                // no long press
Button button2(kLongPressMs);  // long press: WiFi reset in the application
BeepPlayer beeper;
Buzzer buzzer;
OutletProbe probe;

uint32_t button1Presses = 0;
uint32_t button2Presses = 0;
uint32_t button2LongPresses = 0;

#if AURA_TEMP_SENSOR == AURA_TEMP_SENSOR_DHT22
TempHumiditySensor *roomSensor = nullptr;
TempHumidityTracker roomTracker;
#endif

void printUptime(uint32_t ms) {
  Serial.printf("[t=%lu.%lu s] ", static_cast<unsigned long>(ms / 1000),
                static_cast<unsigned long>(ms % 1000 / 100));
}

void printChecklist() {
  Serial.println("Manual checklist (details in firmware/README.md):");
  Serial.println("  [ ] Buttons use diagonal legs and go to GND (no 3V3, no 5V).");
  Serial.println("  [ ] Buzzer type checked with the ohm meter first:");
  Serial.println("        piezo: no reading or very high;");
  Serial.println("        magnetic: about 10 to 50 Ohm, do NOT connect it to the GPIO.");
  Serial.println("  [ ] A buzzer module goes to 3V3, never 5V.");
  Serial.println("  [ ] Blue 3-pin module: connect I/O to GND with VCC on 3V3. A steady sound = active module");
  Serial.println("      (AURA_BUZZER_ACTIVE_LOW). Only a click or nothing = passive module (AURA_BUZZER_PASSIVE_MODULE_LOW).");
  Serial.println("  [ ] DS18B20 goes to 3V3; DATA to VCC reads about 4 to 5 kOhm with the power off.");
  Serial.println("  [ ] Do not mix up 4.7 kOhm (yellow-violet-red) and 470 Ohm (yellow-violet-brown).");
  Serial.println("Upload the build that matches your buzzer: a bare-piezo build on a module keeps the module switched on;");
  Serial.println("a module build on a bare piezo stays silent.");
}

void printHelp() {
  Serial.println("Commands (then Enter):");
  Serial.println("  status       counts, buzzer, quiet mode, probe");
  Serial.println("  beep         one short beep");
  Serial.println("  confirm      two beeps (long press accepted)");
  Serial.println("  error        three beeps");
  Serial.printf("  tone <hz>    passive buzzer only: %lu to %lu Hz for 1 s\n",
                static_cast<unsigned long>(kMinTestToneHz),
                static_cast<unsigned long>(kMaxTestToneHz));
  Serial.println("  quiet on     mute short and error beeps (lost at reset)");
  Serial.println("  quiet off    all beeps again");
  Serial.println("  scan         search the 1-Wire bus again");
  Serial.println("  help         show this list");
}

void beep(BeepPattern pattern) {
  if (!beeper.play(pattern, millis())) Serial.println("  (beep muted: quiet mode is on)");
}

void printStuck(int number) {
  Serial.printf("button %d: stuck pressed at start: check the leg pair or a short\n", number);
}

void printRelease(int number, const Button &button) {
  Serial.printf("button %d: release (held %.1f s)\n", number, button.heldMs() / 1000.0f);
}

void pollButtons(uint32_t now) {
  switch (button1.update(digitalRead(kButton1Pin) == LOW, now)) {
    case ButtonEvent::Pressed:
      printUptime(now);
      Serial.printf("button 1: press #%lu\n", static_cast<unsigned long>(++button1Presses));
      Serial.println("  the application will toggle the AC here (3-minute rule applies); this test sends nothing");
      beep(BeepPattern::Short);
      break;
    case ButtonEvent::Released:
      printUptime(now);
      printRelease(1, button1);
      break;
    case ButtonEvent::StuckAtStart:
      printUptime(now);
      printStuck(1);
      break;
    case ButtonEvent::LongPress:  // not set for button 1
    case ButtonEvent::None:
      break;
  }

  switch (button2.update(digitalRead(kButton2Pin) == LOW, now)) {
    case ButtonEvent::Pressed:
      printUptime(now);
      Serial.printf("button 2: press #%lu\n", static_cast<unsigned long>(++button2Presses));
      break;
    case ButtonEvent::LongPress:
      button2LongPresses++;
      printUptime(now);
      Serial.printf("button 2: LONG PRESS (%lu s): the application will reset WiFi here; this test only beeps\n",
                    static_cast<unsigned long>(kLongPressMs / 1000));
      beep(BeepPattern::Confirm);
      break;
    case ButtonEvent::Released:
      printUptime(now);
      printRelease(2, button2);
      break;
    case ButtonEvent::StuckAtStart:
      printUptime(now);
      printStuck(2);
      break;
    case ButtonEvent::None:
      break;
  }
}

void printProbe(uint32_t now) {
  Serial.print("probe: ");
  switch (probe.status()) {
    case ProbeStatus::Waiting:
      if (probe.counters().consecutiveFailures == 0) {
        Serial.print("no reading yet");
      } else {
        Serial.printf("no good reading yet, last: %s", probeResultText(probe.lastResult()));
      }
      break;
    case ProbeStatus::NotConnected:
      Serial.print("not connected");
      break;
    case ProbeStatus::Ok:
      Serial.printf("%.1f C (%.1f s old)", probe.temperatureC(), probe.ageMs(now) / 1000.0f);
      if (probe.counters().consecutiveFailures > 0) {
        Serial.printf(", last read failed: %s", probeResultText(probe.lastResult()));
      }
      break;
    case ProbeStatus::Error:
      Serial.printf("ERROR, %s", probeResultText(probe.lastResult()));
      break;
  }
}

// One line: the probe, the room sensor, and the difference.
void printReport() {
#if AURA_TEMP_SENSOR == AURA_TEMP_SENSOR_DHT22
  // The same single read as in block 4; it blocks for a few milliseconds.
  const TempHumidityReading raw = roomSensor->read();
  const TempHumidityReading room = roomTracker.update(raw, millis());
#endif
  const uint32_t now = millis();
  printUptime(now);
  printProbe(now);
#if AURA_TEMP_SENSOR == AURA_TEMP_SENSOR_DHT22
  if (room.ok) {
    Serial.printf(" | room %s: %.1f C", roomSensor->name(), room.temperatureC);
  } else {
    Serial.printf(" | room %s: %s", roomSensor->name(), room.error);
  }
  if (room.ok && probe.status() == ProbeStatus::Ok) {
    const float difference = probe.temperatureC() - room.temperatureC;
    Serial.printf(" | difference %+.1f C", difference);
    if (fabsf(difference) > kMaxRoomDifferenceC) {
      Serial.printf(" (MORE THAN %.0f C)", kMaxRoomDifferenceC);
    }
  }
  Serial.println();
#else
  Serial.println(" | room: not read, the SHT31 needs I2C (GPIO8/9), which this test does not use");
#endif
}

const char *probeStatusText() {
  switch (probe.status()) {
    case ProbeStatus::Waiting:      return "waiting for a reading";
    case ProbeStatus::NotConnected: return "not connected";
    case ProbeStatus::Ok:           return "ok";
    case ProbeStatus::Error:        return "error";
  }
  return "unknown";
}

void printStatus() {
  Serial.printf("button 1: %lu presses%s\n", static_cast<unsigned long>(button1Presses),
                button1.stuck() ? ", STUCK since start" : "");
  Serial.printf("button 2: %lu presses, %lu long presses%s\n",
                static_cast<unsigned long>(button2Presses),
                static_cast<unsigned long>(button2LongPresses),
                button2.stuck() ? ", STUCK since start" : "");
  Serial.printf("buzzer: %s, quiet mode %s\n", kBuzzerTypeText, beeper.quiet() ? "on" : "off");

  const ProbeCounters &counters = probe.counters();
  Serial.printf("probe status: %s\n", probeStatusText());
  Serial.printf("  good reads: %lu, no presence pulse: %lu, failures in a row: %lu\n",
                static_cast<unsigned long>(counters.good),
                static_cast<unsigned long>(counters.noPresence),
                static_cast<unsigned long>(counters.consecutiveFailures));
  // Index 0 is Ok, which is not a failure.
  for (size_t i = 1; i < kProbeResultCount; i++) {
    Serial.printf("  %s: %lu\n", probeResultText(static_cast<ProbeResult>(i)),
                  static_cast<unsigned long>(counters.failed[i]));
  }
}

void testTone(const char *text) {
#if AURA_BUZZER_TYPE == AURA_BUZZER_PASSIVE_PIEZO || AURA_BUZZER_TYPE == AURA_BUZZER_PASSIVE_MODULE_LOW
  char *end = nullptr;
  const unsigned long hz = strtoul(text, &end, 10);
  beeper.stop();
  if (*end != '\0' || !buzzer.testTone(hz, kMaxTestToneMs, millis())) {
    Serial.printf("Use a whole number from %lu to %lu, for example: tone 2500\n",
                  static_cast<unsigned long>(kMinTestToneHz),
                  static_cast<unsigned long>(kMaxTestToneHz));
    return;
  }
  Serial.printf("Tone: %lu Hz for 1 s\n", hz);
#else
  (void)text;
  Serial.println("tone needs a passive build (piezo or module): an active module makes its own tone.");
#endif
}

void handleCommand(char *line) {
  const char *command = strtok(line, " ");
  const char *argument = strtok(nullptr, " ");
  const bool extra = strtok(nullptr, " ") != nullptr;

  if (command != nullptr && !extra) {
    if (argument == nullptr) {
      if (strcmp(command, "help") == 0) {
        printHelp();
        return;
      }
      if (strcmp(command, "status") == 0) {
        printStatus();
        return;
      }
      if (strcmp(command, "beep") == 0) {
        beep(BeepPattern::Short);
        return;
      }
      if (strcmp(command, "confirm") == 0) {
        beep(BeepPattern::Confirm);
        return;
      }
      if (strcmp(command, "error") == 0) {
        beep(BeepPattern::Error);
        return;
      }
      if (strcmp(command, "scan") == 0) {
        probe.scan(Serial);
        return;
      }
    } else {
      if (strcmp(command, "tone") == 0) {
        testTone(argument);
        return;
      }
      if (strcmp(command, "quiet") == 0 &&
          (strcmp(argument, "on") == 0 || strcmp(argument, "off") == 0)) {
        beeper.setQuiet(strcmp(argument, "on") == 0);
        Serial.printf("Quiet mode %s (kept in RAM only, lost at reset).\n",
                      beeper.quiet() ? "on" : "off");
        return;
      }
    }
  }
  Serial.println("Not understood. Type help for the commands.");
}

// Collects typed characters into a line. CR, LF, or both end it.
void readSerialCommands() {
  static char line[kCommandBufferSize];
  static size_t length = 0;
  static bool tooLong = false;

  while (Serial.available() > 0) {
    const char c = static_cast<char>(Serial.read());
    // The monitor sends keys as they are typed, so typos arrive with their
    // corrections (Backspace or Delete).
    if (c == '\b' || c == 0x7F) {
      if (length > 0) length--;
      continue;
    }
    if (c != '\r' && c != '\n') {
      if (length < sizeof(line) - 1) {
        line[length++] = c;
      } else {
        tooLong = true;
      }
      continue;
    }
    if (length == 0) continue;  // the second half of CR+LF, or an empty line

    // A cut-off line must not be accepted as a command.
    line[tooLong ? 0 : length] = '\0';
    handleCommand(line);
    length = 0;
    tooLong = false;
  }
}

}  // namespace

void setup() {
  // First of all: GPIO12 at the buzzer's idle level (LOW for the passive piezo,
  // HIGH for the two module types), so that nothing beeps at boot while the rest
  // starts.
  const bool buzzerReady = buzzer.begin();

  Serial.begin(kSerialBaud);
  pinMode(kButton1Pin, INPUT_PULLUP);
  pinMode(kButton2Pin, INPUT_PULLUP);
  delay(kMonitorAttachDelayMs);  // time for the serial monitor to attach

  Serial.println();
  Serial.println("AURA block 7 inputs test");
  Serial.printf("Button 1: GPIO%u, button 2: GPIO%u (to GND, internal pull-up)\n",
                kButton1Pin, kButton2Pin);
  Serial.printf("Buzzer: GPIO%u, %s\n", kBuzzerPin, kBuzzerTypeText);
  Serial.printf("DS18B20 probe (optional): GPIO%u, external 4.7 kOhm pull-up\n",
                kOutletProbePin);
  if (!buzzerReady) Serial.println("ERROR: the buzzer PWM could not be set up");
  printChecklist();
  printHelp();

#if AURA_TEMP_SENSOR == AURA_TEMP_SENSOR_DHT22
  roomSensor = &activeTempHumiditySensor();
  roomSensor->begin();
#endif
  probe.begin();
  probe.scan(Serial);
}

// Nothing here waits. Only the sensor protocols block, for a few milliseconds.
void loop() {
  // Starts at 0, so the first report is 5 s after boot: a DHT22 needs about 2 s
  // after power-up.
  static uint32_t lastReportMs = 0;

  pollButtons(millis());
  readSerialCommands();
  probe.update(millis());
  if (millis() - lastReportMs >= kReportIntervalMs) {
    lastReportMs = millis();
    printReport();
  }
  // Last, with a fresh time: a beep may have started above.
  const uint32_t now = millis();
  buzzer.update(beeper.shouldSound(now), now);
}
