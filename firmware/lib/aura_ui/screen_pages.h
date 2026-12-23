// What the OLED shows (128 x 64 pixels), as a short list of texts with a position and a
// size. Plain C++ with no Arduino or library headers, so the layout can be unit-tested
// on a computer. The drawing itself is in display.h.
//
// One character is 6 x 8 pixels times the text size (1, 2, or 3), so a line has at most
// 21, 10, or 7 characters.
//
// Every data page has a header line at size 1 (the title and the time in WIB) and large
// text below it, readable from about 2 metres. The pages are listed in page_rotation.h,
// which also decides which one is shown.
//
// What is on the screen, the first that applies:
// 1. The WiFi setup page, while the hotspot is open: the hotspot name, its password, the
//    address to open on the phone, and the minutes left. The password is shown here and
//    nowhere else (not on the serial log).
// 2. A notice (for example "AC off: sent"), on the whole screen.
// 3. The settings menu (settings_menu.h).
// 4. The data page.

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "page_rotation.h"
#include "settings_menu.h"
#include "status_text.h"

constexpr int kScreenWidth = 128;
constexpr int kScreenHeight = 64;
constexpr int kCharWidth = 6;
constexpr int kCharHeight = 8;
// Characters in a line at size 1.
constexpr size_t kScreenColumns = kScreenWidth / kCharWidth;
// The SYSTEM page with two lines of errors has 9.
constexpr size_t kMaxScreenItems = 9;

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
  // enabled.
  bool acLearning;
  uint8_t acPower;
  bool acAutoEnabled;

  // The settings menu. While it is open it shows the present values of `settings`.
  MenuScreen menuScreen;
  MenuItem menuItem;
  SettingsValues settings;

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

// One text on the screen. x and y are the top left corner in pixels.
struct ScreenItem {
  uint8_t x;
  uint8_t y;
  uint8_t size;  // 1, 2, or 3
  char text[kScreenColumns + 1];
};

struct ScreenLayout {
  uint8_t count;
  ScreenItem items[kMaxScreenItems];
};

// Builds the whole screen. A page number outside the range gives page 1.
void buildScreen(const StatusData &data, ScreenLayout &layout);

// True if both screens look the same.
bool sameScreen(const ScreenLayout &a, const ScreenLayout &b);
