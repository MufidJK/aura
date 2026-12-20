// AURA hardware test, block 5: radar.
//
// Reads the HLK-LD2410C radar (lib/aura_radar) and its OUT pin, prints what they
// say, and checks automatically that reports arrive and commands are answered.
// It only reads: it never changes a radar setting, never sends anything to an
// AC, starts no radio, and uses no pin except GPIO16 (radar OUT, input) and
// GPIO17 and GPIO18 (UART1 to the radar). Serial uses UART0.
// It does not decide whether the room is empty: that presence logic comes later.
//
// Run from the firmware/ folder:
//   pio run -e test-block5 -t upload
//   pio device monitor
//
// Commands typed in the serial monitor, then Enter: version, params, help

#include <Arduino.h>
#include <string.h>

#include "radar_link.h"

namespace {

constexpr uint32_t kSerialBaud = 115200;
constexpr uint32_t kMonitorAttachDelayMs = 1000;

constexpr uint8_t kRadarOutPin = 16;  // HIGH when the radar sees someone

constexpr uint32_t kStatusIntervalMs = 1000;
constexpr uint32_t kSummaryIntervalMs = 60000;
constexpr uint32_t kNoReportHintMs = 3000;  // after boot
// OUT is compared with the UART state this often, for the agreement figure.
constexpr uint32_t kAgreementSampleMs = 100;
constexpr size_t kCommandBufferSize = 16;

RadarLink radar;

bool commandsAnswered = false;  // by the last readInfo()

// Last UART state that was printed.
bool stateKnown = false;
uint8_t lastState = 0;
bool targetPresent = false;
uint32_t presentSinceMs = 0;

int outLevel = LOW;

uint32_t agreementSamples = 0;
uint32_t agreementMatches = 0;

uint32_t lastStatusMs = 0;
uint32_t reportsAtLastStatus = 0;

bool outAgrees() {
  return (outLevel == HIGH) == radar.report().hasTarget();
}

const char *levelText(int level) {
  return level == HIGH ? "HIGH" : "LOW";
}

void printUptime(uint32_t ms) {
  Serial.printf("[t=%lu.%lu s] ", static_cast<unsigned long>(ms / 1000),
                static_cast<unsigned long>(ms % 1000 / 100));
}

void printChecklist() {
  Serial.println("Manual checklist (details in firmware/README.md):");
  Serial.println("  Electrical, with a multimeter, not by this program:");
  Serial.println("    [ ] Radar VCC is 4.8 to 5.25 V.");
  Serial.println("    [ ] OUT is about 3.3 V with someone present, below 3.6 V.");
  Serial.println("        If it is about 5 V, stop and unplug the OUT wire.");
  Serial.println("    [ ] The radar is only warm after 10 minutes.");
  Serial.println("  In the room:");
  Serial.println("    [ ] Walk in front: state \"moving\", the distance changes.");
  Serial.println("    [ ] Sit still for 2 minutes: still detected.");
  Serial.println("    [ ] Lie still for 2 minutes: still detected.");
  Serial.println("    [ ] Everyone leaves: state becomes \"none\" (note how many seconds it took).");
  Serial.println("    [ ] OUT matches the UART state.");
  Serial.println("  Interference, with nobody in the room (note any false \"present\"):");
  Serial.println("    [ ] Fan on.  [ ] AC swing on.  [ ] Curtain moving.");
}

void printStep(const char *name, RadarStep step) {
  const char *text = "ok";
  switch (step) {
    case RadarStep::NotSent:
      text = "not sent";
      break;
    case RadarStep::NoAnswer:
      text = "no answer";
      break;
    case RadarStep::Refused:
      text = "refused, or data this program cannot read";
      break;
    case RadarStep::Ok:
      break;
  }
  Serial.printf("  %s: %s\n", name, text);
}

void printParameters(const RadarParameters &parameters) {
  Serial.printf("  max distance gate: %u, max moving gate: %u, max still gate: %u\n",
                parameters.maxDistanceGate, parameters.maxMovingGate,
                parameters.maxStillGate);
  Serial.println("  sensitivity per gate (moving / still):");
  for (uint8_t gate = 0; gate <= parameters.maxDistanceGate; gate++) {
    Serial.printf("    gate %u: %u / %u\n", gate, parameters.movingSensitivity[gate],
                  parameters.stillSensitivity[gate]);
  }
  Serial.printf("  unoccupied duration: %u s (the radar waits this long after the last\n",
                parameters.unoccupiedDurationS);
  Serial.println("  detection before it reports \"none\")");
}

void printInfo(const RadarInfo &info) {
  printStep("enable configuration", info.enableStep);
  printStep("read firmware version", info.versionStep);
  printStep("read parameters", info.parametersStep);
  printStep("end configuration", info.endStep);

  if (info.versionStep == RadarStep::Ok) {
    char version[kRadarVersionTextSize];
    formatFirmwareVersion(info.version, version, sizeof(version));
    Serial.printf("  firmware version: %s (type 0x%04X)\n", version, info.version.type);
  }
  if (info.parametersStep == RadarStep::Ok) printParameters(info.parameters);

  if (info.unanswered()) {
    Serial.println(
        "No answer from the radar to a command: check radar RX to GPIO17, and that the "
        "radar is powered with 5V. If reports arrive but commands get no answer, only "
        "the GPIO17 wire is wrong.");
  }
}

// Prints a line when the target state of the latest report differs from the
// last one printed.
void handleReport() {
  const RadarReport &report = radar.report();
  if (stateKnown && report.targetState == lastState) return;

  const uint32_t atMs = radar.lastReportMs();
  printUptime(atMs);
  Serial.printf("UART state: %s -> %s",
                stateKnown ? radarStateText(lastState) : "(first report)",
                report.stateText());
  if (targetPresent && !report.hasTarget()) {
    Serial.printf(" (target was present for %.1f s)", (atMs - presentSinceMs) / 1000.0f);
  }
  Serial.println();

  if (report.hasTarget() && !targetPresent) presentSinceMs = atMs;
  targetPresent = report.hasTarget();
  lastState = report.targetState;
  stateKnown = true;
}

// The boot query, repeated by the version and params commands. This is the only
// part of the program that blocks.
void queryRadar() {
  Serial.println("Asking the radar for its firmware version and parameters...");
  const RadarInfo info = radar.readInfo();
  commandsAnswered = info.complete();
  printInfo(info);

  if (radar.hasReport()) handleReport();  // reports that arrived while waiting
  // The query took a while: start a new second for the status line.
  lastStatusMs = millis();
  reportsAtLastStatus = radar.reportCount();
}

void printHelp() {
  Serial.println("Commands (then Enter):");
  Serial.println("  version  ask the radar for its firmware version and parameters again");
  Serial.println("  params   the same as version");
  Serial.println("  help     show this list");
}

void handleCommand(const char *line) {
  if (strcmp(line, "version") == 0 || strcmp(line, "params") == 0) {
    queryRadar();
  } else if (strcmp(line, "help") == 0) {
    printHelp();
  } else {
    Serial.println("Not understood. Type help for the commands.");
  }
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

    line[length] = '\0';
    // A cut-off line must not be accepted as a command.
    handleCommand(tooLong ? "" : line);
    length = 0;
    tooLong = false;
  }
}

void checkOut() {
  const int level = digitalRead(kRadarOutPin);
  if (level == outLevel) return;
  printUptime(millis());
  Serial.printf("OUT: %s -> %s\n", levelText(outLevel), levelText(level));
  outLevel = level;
}

void printNoReportHints() {
  Serial.println("No valid report from the radar yet. Check, with USB unplugged:");
  Serial.println("  1. TX and RX are crossed: radar TX to GPIO18, radar RX to GPIO17 (the most common mistake).");
  Serial.println("  2. The radar is powered with 5V.");
  Serial.println("  3. GND is connected.");
  Serial.println("  4. The wires are on GPIO18, GPIO17, and GPIO16, not on the pins labeled TX and RX.");
  Serial.println("  5. The radar's baud rate was not changed in the app (this program needs 256000).");
}

void printStatus() {
  const uint32_t reports = radar.reportCount();
  const uint32_t reportsInInterval = reports - reportsAtLastStatus;
  reportsAtLastStatus = reports;

  if (radar.hasReport()) {
    const RadarReport &report = radar.report();
    Serial.printf("state: %s | moving %u cm, energy %u | still %u cm, energy %u | detection %u cm",
                  report.stateText(), report.movingDistanceCm, report.movingEnergy,
                  report.stillDistanceCm, report.stillEnergy, report.detectionDistanceCm);
  } else {
    Serial.print("state: -- (no report yet)");
  }

  const bool stale = radar.stale();
  Serial.printf(" | OUT %s", levelText(outLevel));
  if (!stale) Serial.print(outAgrees() ? " (agrees)" : " (DIFFERS)");
  Serial.printf(" | reports/s %lu | rejected %lu",
                static_cast<unsigned long>(reportsInInterval),
                static_cast<unsigned long>(radar.rejectedCount()));
  if (stale) Serial.print(" | STALE");
  Serial.println();
}

void printSummary() {
  const bool reportsOk = !radar.stale();

  Serial.println();
  Serial.println("Automatic checks:");
  Serial.printf("  [%s] UART reports arriving\n", reportsOk ? "PASS" : "FAIL");
  Serial.printf("  [%s] radar answers commands\n", commandsAnswered ? "PASS" : "FAIL");
  if (agreementSamples > 0) {
    // Information only: OUT can lag the UART by a moment.
    Serial.printf("  [INFO] OUT agreed with UART %.0f%% of the time\n",
                  100.0f * agreementMatches / agreementSamples);
  } else {
    Serial.println("  [INFO] OUT could not be compared with UART: no reports");
  }
  Serial.println(
      "Presence tests (walk, sit, lie, leave) and interference tests are checked by eye; "
      "see the README.");

  if (reportsOk && commandsAnswered) {
    Serial.println("BLOCK 5 RESULT: PASS (automatic checks)");
  } else {
    Serial.print("BLOCK 5 RESULT: FAIL (");
    if (!reportsOk) Serial.print("no UART report in the last 2 seconds");
    if (!reportsOk && !commandsAnswered) Serial.print("; ");
    if (!commandsAnswered) Serial.print("the radar did not answer the last query completely");
    Serial.println(")");
  }
  Serial.println();
}

}  // namespace

void setup() {
  pinMode(kRadarOutPin, INPUT);
  Serial.begin(kSerialBaud);
  delay(kMonitorAttachDelayMs);  // time for the serial monitor to attach

  Serial.println();
  Serial.println("AURA block 5 radar test");
  Serial.printf("Radar UART1: RX GPIO%d (from radar TX), TX GPIO%d (to radar RX), %lu baud, 8N1\n",
                kRadarRxPin, kRadarTxPin, static_cast<unsigned long>(kRadarBaud));
  Serial.printf("Radar OUT: GPIO%u (input, HIGH = present)\n", kRadarOutPin);
  printChecklist();
  printHelp();

  outLevel = digitalRead(kRadarOutPin);
  Serial.printf("OUT is %s at start\n", levelText(outLevel));

  if (!radar.begin()) {
    Serial.println("ERROR: UART1 could not be started");
  }
  queryRadar();
}

// Nothing here waits, except the radar query of the version and params commands.
void loop() {
  static uint32_t lastAgreementMs = 0;
  static uint32_t lastSummaryMs = 0;
  static bool hintsChecked = false;

  readSerialCommands();
  while (radar.poll()) handleReport();
  checkOut();

  const uint32_t now = millis();
  if (!hintsChecked && now >= kNoReportHintMs) {
    hintsChecked = true;
    if (!radar.hasReport()) printNoReportHints();
  }
  if (now - lastAgreementMs >= kAgreementSampleMs) {
    lastAgreementMs = now;
    if (!radar.stale()) {
      agreementSamples++;
      if (outAgrees()) agreementMatches++;
    }
  }
  if (now - lastStatusMs >= kStatusIntervalMs) {
    lastStatusMs = now;
    printStatus();
  }
  if (now - lastSummaryMs >= kSummaryIntervalMs) {
    lastSummaryMs = now;
    printSummary();
  }
}
