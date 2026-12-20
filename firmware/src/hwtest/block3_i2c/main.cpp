// AURA hardware test, block 3: I2C bus.
//
// Scans the I2C bus (SDA GPIO8, SCL GPIO9, 100 kHz) and tests whatever is
// fitted: OLED text, BH1750 light level, and DS3231 clock. Any subset of the
// modules works; missing ones are reported.
// It starts no radio and uses no pin except the I2C bus (Serial uses UART0).
//
// Run from the firmware/ folder:
//   pio run -e test-block3 -t upload
//   pio device monitor
//
// Set the clock by typing this in the serial monitor, in WIB, then Enter:
//   time YYYY-MM-DD HH:MM:SS
//
// Files: bus_scan (scanner and addresses), rtc_clock (DS3231 and the time
// command), main.cpp (OLED, light sensor, report, timing).

#include <Adafruit_SSD1306.h>
#include <Arduino.h>
#include <BH1750.h>
#include <Wire.h>

#include "bus_scan.h"
#include "rtc_clock.h"

namespace {

constexpr uint32_t kSerialBaud = 115200;
constexpr uint32_t kMonitorAttachDelayMs = 1000;

constexpr int kSdaPin = 8;
constexpr int kSclPin = 9;
constexpr uint32_t kI2cHz = 100000;
// Makes a stuck bus return an error instead of freezing the program.
constexpr uint16_t kI2cTimeoutMs = 50;

constexpr uint32_t kScanIntervalMs = 5000;
// The report follows the scan by this much, so that a BH1750 that was just
// started has finished its first measurement (up to 180 ms).
constexpr uint32_t kReportDelayMs = 250;
constexpr uint32_t kReadIntervalMs = 1000;
constexpr uint32_t kTimePrintIntervalMs = 5000;

constexpr int kOledWidth = 128;
constexpr int kOledHeight = 64;
constexpr int8_t kOledNoResetPin = -1;

// Both clock arguments are set, or the library would speed the bus up to
// 400 kHz while it draws.
Adafruit_SSD1306 oled(kOledWidth, kOledHeight, &Wire, kOledNoResetPin, kI2cHz,
                      kI2cHz);
BH1750 lightMeter;

FoundModules found = {};
bool oledReady = false;
uint8_t bh1750ReadyAddress = 0;  // address the sensor was started at
bool luxValid = false;
float lux = 0;

bool reportPending = false;
uint32_t scanDoneMs = 0;
uint32_t lastScanMs = 0;

// Starts each module the first time it is found.
void startModules() {
  // A module that stopped answering must be started again when it returns.
  if (found.oled == 0) oledReady = false;
  if (found.bh1750 != bh1750ReadyAddress) bh1750ReadyAddress = 0;

  if (found.oled != 0 && !oledReady) {
    // No reset pin, and Wire is already started with our pins.
    oledReady = oled.begin(SSD1306_SWITCHCAPVCC, found.oled, false, false);
    if (!oledReady) Serial.println("ERROR: OLED could not be started");
  }
  if (found.bh1750 != 0 && bh1750ReadyAddress == 0) {
    if (lightMeter.begin(BH1750::CONTINUOUS_HIGH_RES_MODE, found.bh1750, &Wire)) {
      bh1750ReadyAddress = found.bh1750;
    } else {
      Serial.println("ERROR: BH1750 could not be started");
    }
  }
  if (found.rtc != 0) startClock(found.rtc);
}

void readLux() {
  if (bh1750ReadyAddress == 0) {
    luxValid = false;
    return;
  }
  // Reading too early would return an old or empty value.
  if (!lightMeter.measurementReady(true)) return;

  lux = lightMeter.readLightLevel();
  luxValid = lux >= 0;
  if (!luxValid) Serial.println("ERROR: BH1750 reading failed");
}

void printLux() {
  static bool hintShown = false;

  if (!luxValid) return;
  Serial.printf("Light: %.1f lux\n", lux);
  if (!hintShown) {
    hintShown = true;
    Serial.println("  cover the sensor: lux should drop; shine a phone light: lux should rise");
  }
}

void drawOled(const ClockReading &clock) {
  if (!oledReady) return;
  if (!deviceAnswers(found.oled)) {
    oledReady = false;  // the next scan starts it again
    return;
  }

  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);
  oled.setTextSize(3);
  oled.setCursor(0, 0);
  oled.print("AURA");

  oled.setTextSize(1);
  oled.setCursor(0, 30);
  oled.print("Block 3 I2C test");

  oled.setCursor(0, 42);
  if (luxValid) {
    oled.printf("lux: %.1f", lux);
  } else {
    oled.print("lux: --");
  }

  oled.setCursor(0, 54);
  if (clock.valid) {
    const DateTime wib = toWib(clock.utc);
    oled.printf("time: %02u:%02u:%02u WIB", wib.hour(), wib.minute(), wib.second());
  } else {
    oled.print("time: --");
  }
  oled.display();
}

void printStatus(const char *name, uint8_t address) {
  if (address != 0) {
    Serial.printf("[FOUND]   %s at 0x%02X\n", name, address);
  } else {
    Serial.printf("[MISSING] %s\n", name);
  }
}

void addMissing(String &missing, bool ok, const char *what) {
  if (ok) return;
  if (missing.length() > 0) missing += ", ";
  missing += what;
}

void printReport() {
  readLux();
  const ClockReading clock = readClock();

  printStatus("OLED", found.oled);
  printStatus("BH1750", found.bh1750);
  printStatus("RTC", found.rtc);
  printStatus("RTC EEPROM", found.eeprom);
  printStatus("SHT31 (optional, fitted later)", found.sht31);

  String missing;
  addMissing(missing, found.oled != 0, "OLED");
  addMissing(missing, found.bh1750 != 0, "BH1750");
  addMissing(missing, found.rtc != 0, "RTC");
  addMissing(missing, found.eeprom != 0, "RTC EEPROM");
  // A module that answers must also deliver usable data.
  addMissing(missing, found.bh1750 == 0 || luxValid, "valid BH1750 reading");
  addMissing(missing, found.rtc == 0 || clock.valid, "valid RTC time");

  if (missing.length() == 0) {
    Serial.println("BLOCK 3 RESULT: PASS");
  } else {
    Serial.printf("BLOCK 3 RESULT: INCOMPLETE (missing: %s)\n", missing.c_str());
  }
}

void runScan(uint32_t now) {
  lastScanMs = now;
  found = scanBus();
  startModules();
  reportPending = true;
  scanDoneMs = millis();
}

}  // namespace

void setup() {
  Serial.begin(kSerialBaud);
  delay(kMonitorAttachDelayMs);  // time for the serial monitor to attach

  Serial.println();
  Serial.println("AURA block 3 I2C test");
  Serial.printf("I2C: SDA GPIO%d, SCL GPIO%d, %lu Hz\n", kSdaPin, kSclPin,
                static_cast<unsigned long>(kI2cHz));
  Serial.println("QC: the CR2032 must not get warm or swell. The RTC module must be on 3V3, never 5V.");
  Serial.println("To set the clock, type: time YYYY-MM-DD HH:MM:SS (WIB), then Enter");

  if (!Wire.begin(kSdaPin, kSclPin, kI2cHz)) {
    Serial.println("ERROR: the I2C bus could not be started");
  }
  Wire.setTimeOut(kI2cTimeoutMs);

  runScan(millis());
}

void loop() {
  static uint32_t lastReadMs = 0;
  static uint32_t lastTimePrintMs = 0;

  readSerialCommands();

  const uint32_t now = millis();
  if (now - lastScanMs >= kScanIntervalMs) {
    runScan(now);
  }
  if (reportPending && millis() - scanDoneMs >= kReportDelayMs) {
    reportPending = false;
    printReport();
  }
  if (now - lastReadMs >= kReadIntervalMs) {
    lastReadMs = now;
    readLux();
    printLux();
    drawOled(readClock());
  }
  if (now - lastTimePrintMs >= kTimePrintIntervalMs) {
    lastTimePrintMs = now;
    printClock();
  }
}
