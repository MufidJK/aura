// Block 3 test: I2C scanner and the addresses of the block 3 modules.

#pragma once

#include <stdint.h>

// Addresses seen in the last scan, 0 if the module did not answer.
struct FoundModules {
  uint8_t oled;
  uint8_t bh1750;
  uint8_t rtc;
  uint8_t eeprom;
  uint8_t sht31;
};

// True if a device acknowledges this address right now.
bool deviceAnswers(uint8_t address);

// Scans the bus, prints one line per device, and returns the known modules.
// Wire must already be started.
FoundModules scanBus();
