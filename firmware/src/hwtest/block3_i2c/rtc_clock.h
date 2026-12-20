// Block 3 test: the DS3231 clock and the "time" serial command.
//
// The RTC keeps UTC. WIB is only used for typed input and for display.

#pragma once

#include <RTClib.h>

// A DS3231 reading. utc is only meaningful when valid is true.
struct ClockReading {
  bool valid;
  DateTime utc;
};

// Starts the DS3231 the first time it is called with the chip present, and sets
// it from the build time if it lost power. Later calls do nothing.
void startClock(uint8_t address);

// Reads the clock now.
ClockReading readClock();

DateTime toWib(const DateTime &utc);

// Prints the time in WIB and UTC and the chip temperature.
void printClock();

// Handles "time YYYY-MM-DD HH:MM:SS" (WIB) typed in the serial monitor.
void readSerialCommands();
