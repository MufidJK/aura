// AURA hardware test, block 6: infrared (IR) receive, learn, and send.
//
// Prints every IR code the receiver hears, keeps a few of them in RAM, and sends
// them back only when a command is typed. It is not the AC controller: there is
// no automation, nothing is stored in flash, and the safety gate of
// ARCHITECTURE.md section 7 does not exist yet (only the 3-minute test guard in
// power_guard.h). No radio, and no pin except GPIO5 (IR transmitter, output)
// and GPIO6 (IR receiver, input).
//
// Run from the firmware/ folder:
//   pio run -e test-block6 -t upload
//   pio device monitor
//
// Commands typed in the serial monitor, then Enter: learn, list, send, sendraw,
// help, and in the QC build the LED test.

#include <Arduino.h>
#include <string.h>

#include <IRrecv.h>
#include <IRsend.h>
#include <IRutils.h>
#include <IRac.h>

#include "ir_codes.h"
#include "power_guard.h"

// 1 compiles in the QC-only LED test. Only [env:test-block6] sets it.
#ifndef AURA_IR_QC_MODE
#define AURA_IR_QC_MODE 0
#endif

namespace {

constexpr uint32_t kSerialBaud = 115200;
constexpr uint32_t kMonitorAttachDelayMs = 1000;

constexpr uint8_t kIrTxPin = 5;  // drives the 2N2222: HIGH = IR LEDs on
constexpr uint8_t kIrRxPin = 6;  // receiver module output, active LOW

// Silence that ends a message. AC remotes pause 20 to 40 ms or more between the
// parts of one message, and the library's IRrecvDumpV3 example uses 50 ms for
// them. IRremoteESP8266 2.9.0 on Arduino core 3 always uses 50 ms, so another
// value here would have no effect.
constexpr uint8_t kCaptureTimeoutMs = 50;
// Unknown messages with fewer timings are treated as noise (IRrecvDumpV3).
constexpr uint16_t kMinUnknownSize = 12;

constexpr uint32_t kLearnWindowMs = 15000;
// So that a stuck key or a paste cannot fire a burst of codes.
constexpr uint32_t kMinSendIntervalMs = 2000;
// The receiver output lags behind the light: wait before listening again.
constexpr uint32_t kReceiverSettleMs = 20;
// Fits "sendraw <12 characters> force".
constexpr size_t kCommandBufferSize = 40;

IRrecv irrecv(kIrRxPin, kCaptureBufferSize, kCaptureTimeoutMs, true);
IRsend irsend(kIrTxPin);  // HIGH = LEDs on (not inverted)
decode_results results;

CodeStore codes;
PowerGuard guard;

bool learning = false;
char learnName[kMaxNameLength + 1] = {};
uint32_t learnStartMs = 0;

bool anythingSent = false;
uint32_t lastSendMs = 0;

#if AURA_IR_QC_MODE
// QC ONLY (wiring guide block 6, step 11C): holds the IR LEDs on so that the
// voltage across each resistor can be measured. This must NEVER be in the
// application firmware (PRD SR-07): the LEDs must not stay on.
constexpr uint32_t kQcLedOnMs = 2000;
bool qcLedOn = false;
uint32_t qcLedStartMs = 0;
#endif

bool qcBusy() {
#if AURA_IR_QC_MODE
  return qcLedOn;
#else
  return false;
#endif
}

const char *powerText(AcPower power) {
  switch (power) {
    case AcPower::On:
      return "on";
    case AcPower::Off:
      return "off";
    case AcPower::Unknown:
      break;
  }
  return "unknown";
}

void printUptime(uint32_t ms) {
  Serial.printf("[t=%lu.%lu s] ", static_cast<unsigned long>(ms / 1000),
                static_cast<unsigned long>(ms % 1000 / 100));
}

void printChecklist() {
  Serial.println("Manual checklist (details in firmware/README.md):");
  Serial.println("  Power off (USB unplugged):");
  Serial.println("    [ ] 2N2222 legs checked (E, B, C).");
  Serial.println("    [ ] Collector is not shorted to GND.");
  Serial.println("    [ ] LED polarity is right.");
  Serial.println("    [ ] Receiver is on 3V3.");
  Serial.println("  Power on, GPIO5 LOW:");
  Serial.println("    [ ] No voltage across the LED resistors.");
  Serial.println("    [ ] A phone camera sees no light from the IR LEDs.");
  Serial.println("    [ ] Receiver output is about 3.3 V, below 3.6 V.");
  Serial.println("  Remember:");
  Serial.println("    - The desk test uses 220 Ohm LED resistors on USB; 56 Ohm only with the adapter.");
  Serial.println("    - Do not look at the IR LEDs from close up for long; use a phone camera.");
  Serial.println("    - AC power: wait at least 3 minutes between OFF and ON.");
}

void printHelp() {
  Serial.println("Commands (then Enter):");
  Serial.println("  learn <name>          store the next code received within 15 s");
  Serial.println("  list                  show the learned codes");
  Serial.println("  send <name> [force]   send a code with its protocol if possible, else raw");
  Serial.println("  sendraw <name> [force]  send the raw timings at 38 kHz");
#if AURA_IR_QC_MODE
  Serial.println("  qc-led                QC only: GPIO5 HIGH for 2 s to measure the LED resistors");
#endif
  Serial.println("  help                  show this list");
  Serial.println("Names: letters, digits, - and _, at most 12 characters, at most 8 codes.");
  Serial.println("\"force\" is needed when AURA cannot tell whether a code turns the AC on.");
  Serial.println("Learned codes are kept in RAM only: they are lost at reset.");
}

void printCapture() {
  printUptime(millis());
  Serial.println("Received:");
  if (results.overflow) {
    Serial.printf("  WARNING: longer than the capture buffer (%u), data is cut off\n",
                  kCaptureBufferSize);
  }
  Serial.print("  protocol: ");
  Serial.println(typeToString(results.decode_type));
  Serial.printf("  bits: %u\n", results.bits);
  Serial.print(hasACState(results.decode_type) ? "  state: " : "  value: ");
  Serial.println(resultToHexidecimal(&results));
  Serial.printf("  repeat: %s\n", results.repeat ? "yes" : "no");
  Serial.printf("  raw timings: %u\n", getCorrectedRawLength(&results));
  if (results.decode_type == decode_type_t::UNKNOWN) {
    Serial.println("  UNKNOWN protocol: raw timings only");
    return;
  }
  const String description = IRAcUtils::resultAcToString(&results);
  if (description.length() > 0) {
    Serial.print("  AC: ");
    Serial.println(description);
  }
}

// Remembers the AC power of a code from the original remote (PRD FR-06).
void recordHeardPower() {
  const AcPower power = acPowerOf(results);
  if (power != AcPower::Unknown) {
    guard.record(power, millis());
    printUptime(guard.lastPowerMs());
    Serial.printf("last known AC power: %s\n", powerText(guard.lastPower()));
  } else if (results.decode_type != decode_type_t::UNKNOWN &&
             (hasACState(results.decode_type) ||
              IRAcUtils::resultAcToString(&results).length() > 0)) {
    Serial.println("  AC power cannot be told from this code: last known AC power not changed.");
  }
}

void storeLearned() {
  if (results.overflow) {
    Serial.println("Not stored: the code is cut off. Still waiting.");
    return;
  }
  if (results.repeat) {
    Serial.println("Not stored: that was only a repeat signal. Press the button again.");
    return;
  }
  LearnedCode *code = codes.slotFor(learnName);
  if (code == nullptr || !storeCapture(*code, learnName, results)) {
    Serial.println("Not stored: the code does not fit in a slot. Still waiting.");
    return;
  }
  learning = false;
  Serial.printf("Stored \"%s\": ", code->name);
  Serial.print(typeToString(code->protocol));
  Serial.printf(", %u bits, %u raw timings, AC power in this code: %s\n", code->bits,
                code->rawLength, powerText(code->power));
  Serial.println("It is kept in RAM only and is lost at reset.");
}

void pollReceiver() {
  if (!irrecv.decode(&results)) return;
  printCapture();
  recordHeardPower();
  if (learning) storeLearned();
}

void startLearning(const char *name) {
  if (!validName(name)) {
    Serial.println("Bad name: use letters, digits, - and _, at most 12 characters.");
    return;
  }
  if (codes.slotFor(name) == nullptr) {
    Serial.println("All 8 slots are used. Learn under an existing name, or reset the board.");
    return;
  }
  snprintf(learnName, sizeof(learnName), "%s", name);
  learning = true;
  learnStartMs = millis();
  Serial.printf("Learning \"%s\": point the remote at the receiver and press a button (15 s).\n",
                learnName);
}

void checkLearnTimeout() {
  if (!learning || millis() - learnStartMs < kLearnWindowMs) return;
  learning = false;
  Serial.printf("Nothing received in 15 s: \"%s\" was not changed.\n", learnName);
}

void listCodes() {
  bool any = false;
  for (size_t i = 0; i < kMaxSlots; i++) {
    const LearnedCode &code = codes.slot(i);
    if (!code.used) continue;
    any = true;
    Serial.printf("  %-12s  ", code.name);
    Serial.print(typeToString(code.protocol));
    Serial.printf(", %u bits", code.bits);
    if (code.description.length() > 0) {
      Serial.print(", ");
      Serial.print(code.description);
    }
    Serial.println();
  }
  if (!any) Serial.println("No codes learned yet.");
  Serial.println("Codes are kept in RAM only and are lost at reset.");
}

// Prints why a send is refused, or what to watch out for. True if it may go.
bool checkPower(const LearnedCode &code, bool force) {
  const SendCheck check = guard.check(code.power, force, millis());
  switch (check.verdict) {
    case SendVerdict::RefusedTooSoon:
      Serial.printf("Refused: this code turns the AC on, and it was turned off less than 3 minutes ago. Wait %lu s.\n",
                    static_cast<unsigned long>((check.remainingMs + 999) / 1000));
      break;
    case SendVerdict::RefusedUnknown:
      Serial.println("Refused: AURA cannot tell if this code turns the AC on.");
      Serial.println("If the AC has been off for at least 3 minutes, add force at the end of the command.");
      break;
    case SendVerdict::AllowedForced:
      Serial.println(
          "WARNING: AURA cannot tell if this code turns the AC on. "
          "Make sure the AC has been off for at least 3 minutes.");
      break;
    case SendVerdict::AllowedNoOffKnown:
      Serial.println(
          "Reminder: AURA does not know when the AC was last off. "
          "Make sure it has been off for at least 3 minutes.");
      break;
    case SendVerdict::Allowed:
      break;
  }
  return check.allowed();
}

void sendCode(const char *name, bool rawOnly, bool force) {
  const LearnedCode *code = codes.find(name);
  if (code == nullptr) {
    Serial.println("No code with that name. Type list.");
    return;
  }
  if (anythingSent && millis() - lastSendMs < kMinSendIntervalMs) {
    Serial.println("Too fast: wait 2 seconds between sends.");
    return;
  }
  if (!checkPower(*code, force)) return;

  irrecv.pause();  // AURA must not hear itself
  const bool encoded = !rawOnly && sendWithEncoder(irsend, *code);
  if (!encoded) irsend.sendRaw(code->raw, code->rawLength, kRawCarrierKhz);
  digitalWrite(kIrTxPin, LOW);  // the LEDs must never stay on
  delay(kReceiverSettleMs);
  irrecv.resume();

  anythingSent = true;
  lastSendMs = millis();
  guard.record(code->power, lastSendMs);
  Serial.printf("Sent \"%s\" %s.\n", code->name,
                encoded ? "with the protocol encoder" : "as raw timings at 38 kHz");
}

#if AURA_IR_QC_MODE
// Steady HIGH without a carrier. updateQcLed() ends it; nothing here waits.
void startQcLed() {
  irrecv.pause();
  qcLedOn = true;
  qcLedStartMs = millis();
  digitalWrite(kIrTxPin, HIGH);
  Serial.println("GPIO5 HIGH for 2 s: measure the voltage across each LED resistor now.");
}

void updateQcLed() {
  if (!qcLedOn || millis() - qcLedStartMs < kQcLedOnMs) return;
  digitalWrite(kIrTxPin, LOW);
  qcLedOn = false;
  irrecv.resume();
  Serial.println("GPIO5 LOW.");
}
#endif

void handleCommand(char *line) {
  if (qcBusy()) {
    Serial.println("Refused: the LED test is running.");
    return;
  }
  const char *command = strtok(line, " ");
  const char *name = strtok(nullptr, " ");
  const char *option = strtok(nullptr, " ");
  const bool extra = strtok(nullptr, " ") != nullptr;
  const bool force = option != nullptr && strcmp(option, "force") == 0;

  if (command != nullptr) {
    if (strcmp(command, "help") == 0 && name == nullptr) {
      printHelp();
      return;
    }
    if (strcmp(command, "list") == 0 && name == nullptr) {
      listCodes();
      return;
    }
    if (strcmp(command, "learn") == 0 && name != nullptr && option == nullptr) {
      startLearning(name);
      return;
    }
    const bool send = strcmp(command, "send") == 0;
    const bool sendRaw = strcmp(command, "sendraw") == 0;
    if ((send || sendRaw) && name != nullptr && (option == nullptr || force) && !extra) {
      sendCode(name, sendRaw, force);
      return;
    }
#if AURA_IR_QC_MODE
    if (strcmp(command, "qc-led") == 0 && name == nullptr) {
      startQcLed();
      return;
    }
#endif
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
  // First of all: GPIO5 LOW, so the IR LEDs are off before anything that takes
  // time or can fail (PRD SR-07).
  pinMode(kIrTxPin, OUTPUT);
  digitalWrite(kIrTxPin, LOW);

  Serial.begin(kSerialBaud);
  delay(kMonitorAttachDelayMs);  // time for the serial monitor to attach

  Serial.println();
  Serial.println("AURA block 6 IR test");
  Serial.printf("IR transmitter: GPIO%u (output, HIGH = LEDs on)\n", kIrTxPin);
  Serial.printf("IR receiver: GPIO%u (input, active LOW)\n", kIrRxPin);
  printChecklist();
  printHelp();

  irsend.begin();
  irrecv.setUnknownThreshold(kMinUnknownSize);
  irrecv.enableIRIn();
  Serial.println("Listening. Point a remote at the receiver.");
}

// Nothing here waits, except while a code is being sent.
void loop() {
#if AURA_IR_QC_MODE
  updateQcLed();  // first, so that nothing below delays the LEDs going off
#endif
  // Before the commands, so that an OFF from the remote counts before a send is
  // checked. Not while the receiver is paused: decode() would switch it on again.
  if (!qcBusy()) pollReceiver();
  readSerialCommands();
  checkLearnTimeout();
}
