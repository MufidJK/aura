// What the OLED shows: three pages of 21 characters by 8 lines (128 x 64 pixels
// at text size 1, where one character is 6 x 8 pixels). Plain C++ with no Arduino
// or library headers, so the layout can be unit-tested on a computer. The
// drawing itself is in display.h.
//
// Page 1, home:    time (WIB), room temperature and humidity, the radar's raw
//                  target state, the room state ("Room  occupied"), and the AC
//                  line ("AC on   auto on", or "AC learn: press btn" while a code
//                  is being learned).
// Page 2, sensors: light, probe temperature, radar distances and energies, and
//                  the name of the room sensor.
// Page 3, system:  firmware version, uptime, free heap, reset reason, and the
//                  sensors that are in error.
// A notice (for example "AC off: sent") replaces the last two lines of any page.
//
// The home page's second line is the network line ("net: online", see
// formatNetLine()). While the WiFi setup hotspot is open, the whole screen is the
// setup page instead of any of the three pages (and a notice does not cover it):
// the hotspot name, its password, the address to open on the phone, and the minutes
// left. The password is shown here and nowhere else (not on the serial log).

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "status_text.h"

constexpr size_t kScreenColumns = 21;
constexpr size_t kScreenRows = 8;
constexpr uint8_t kPageCount = 3;

// The address of the setup page on the hotspot (the default address of the ESP32's
// access point, which the portal sets explicitly).
constexpr char kSetupPageAddress[] = "192.168.4.1";

// Bits of StatusData::errorMask.
constexpr uint8_t kErrorRoom = 1 << 0;
constexpr uint8_t kErrorLight = 1 << 1;
constexpr uint8_t kErrorRadar = 1 << 2;
constexpr uint8_t kErrorProbe = 1 << 3;
constexpr uint8_t kErrorClock = 1 << 4;
constexpr uint8_t kErrorBitCount = 5;

// The name of one error bit, such as "room"; "?" for anything else.
const char *sensorErrorName(uint8_t bit);

// Everything the pages show, as plain values. Temperatures are in tenths of a
// degree and light in tenths of a lux (see status_text.h). Text pointers may be
// nullptr.
struct StatusData {
  uint8_t page;  // 0 to kPageCount - 1

  bool timeValid;
  uint8_t wibHour;
  uint8_t wibMinute;

  bool roomValid;
  int32_t temperatureTenthsC;
  int32_t humidityPct;
  const char *roomSensorName;  // "DHT22" or "SHT31"

  bool lightValid;
  int32_t luxTenths;

  bool probeValid;
  int32_t probeTenthsC;

  bool radarStale;
  uint8_t radarTargetState;
  uint16_t radarMovingCm;
  uint8_t radarMovingEnergy;
  uint16_t radarStillCm;
  uint8_t radarStillEnergy;
  uint16_t radarDetectionCm;
  bool radarOutKnown;
  bool radarOutHigh;

  // The room state (lib/aura_presence), as plain values: the numeric
  // PresenceState, the seconds left until it counts as empty (used in "leaving"
  // only), and whether only the radar's OUT pin is in use. See formatPresence().
  uint8_t presenceState;
  uint32_t presenceSecondsLeft;
  bool presenceDegraded;

  // The AC (lib/aura_ac), as plain values: learning a code now, the numeric
  // AcPowerState (0 unknown, 1 off, 2 on), and whether empty-room auto-off is
  // enabled. See formatAcLine().
  bool acLearning;
  uint8_t acPower;
  bool acAutoEnabled;

  // The network (lib/aura_net), as plain values. See formatNetLine().
  NetStatus net;

  // The WiFi setup hotspot. While setupActive is true the screen is the setup page.
  // The name and the password are texts that stay valid during the call; nullptr
  // shows "?".
  bool setupActive;
  const char *setupApName;
  const char *setupPassword;
  uint32_t setupSecondsLeft;  // shown in whole minutes, rounded up

  const char *firmwareVersion;
  uint32_t uptimeSeconds;
  uint32_t freeHeapBytes;
  const char *resetReason;
  uint8_t errorMask;

  const char *notice;  // nullptr = none
};

// The text of the screen: one terminated string per line.
struct ScreenLines {
  char row[kScreenRows][kScreenColumns + 1];
};

// Builds the page named by data.page, and the notice over it if there is one.
// A page number outside the range gives page 1.
void buildScreen(const StatusData &data, ScreenLines &lines);

// True if both screens are the same text.
bool sameScreen(const ScreenLines &a, const ScreenLines &b);
