#include "bus_scan.h"

#include <Arduino.h>
#include <Wire.h>

namespace {

constexpr uint8_t kFirstScanAddress = 0x08;
constexpr uint8_t kLastScanAddress = 0x77;
// Wire.endTransmission() results. Anything else is a fault of the bus itself.
constexpr uint8_t kWireOk = 0;
constexpr uint8_t kWireNoAnswer = 2;

constexpr uint8_t kBh1750Address = 0x23;
constexpr uint8_t kBh1750AltAddress = 0x5C;  // ADDR pin tied to 3V3
constexpr uint8_t kOledAddress = 0x3C;
constexpr uint8_t kOledAltAddress = 0x3D;
constexpr uint8_t kRtcAddress = 0x68;
constexpr uint8_t kEepromFirstAddress = 0x50;  // depends on solder jumpers
constexpr uint8_t kEepromLastAddress = 0x57;
constexpr uint8_t kSht31Address = 0x44;
constexpr uint8_t kSht31AltAddress = 0x45;  // ADR pin tied to 3V3

// Names a known address and records it in found.
const char *identify(uint8_t address, FoundModules &found) {
  if (address == kBh1750Address || address == kBh1750AltAddress) {
    found.bh1750 = address;
    return "BH1750 light sensor";
  }
  if (address == kOledAddress || address == kOledAltAddress) {
    found.oled = address;
    return "OLED SSD1306";
  }
  if (address == kRtcAddress) {
    found.rtc = address;
    return "DS3231 RTC";
  }
  if (address >= kEepromFirstAddress && address <= kEepromLastAddress) {
    found.eeprom = address;
    return "RTC module EEPROM";
  }
  if (address == kSht31Address || address == kSht31AltAddress) {
    found.sht31 = address;
    return "SHT31";
  }
  return "unknown device";
}

void printTroubleshootingHints() {
  Serial.println("Check: SDA and SCL swapped (most common), GND not connected,");
  Serial.println("       module VCC not connected, wrong pins in the code.");
}

}  // namespace

bool deviceAnswers(uint8_t address) {
  Wire.beginTransmission(address);
  return Wire.endTransmission() == kWireOk;
}

FoundModules scanBus() {
  FoundModules found = {};
  int count = 0;

  Serial.println();
  Serial.println("I2C scan:");
  for (uint8_t address = kFirstScanAddress; address <= kLastScanAddress; address++) {
    Wire.beginTransmission(address);
    const uint8_t error = Wire.endTransmission();
    if (error == kWireOk) {
      Serial.printf("  0x%02X  %s\n", address, identify(address, found));
      count++;
    } else if (error != kWireNoAnswer) {
      // Every further address would wait for the timeout too, so stop here.
      Serial.printf("I2C bus error (code %u) at 0x%02X: the bus is stuck or shorted.\n",
                    error, address);
      Serial.println("Unplug USB and check SDA and SCL for a short to GND, 3V3, or each other.");
      return {};
    }
  }
  if (count == 0) {
    Serial.println("No devices found.");
    printTroubleshootingHints();
  }
  return found;
}
