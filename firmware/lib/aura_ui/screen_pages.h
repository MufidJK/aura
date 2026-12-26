// What the OLED shows, built as a display list (screen_layout.h). Plain C++ with no
// Arduino or library headers, so the layout can be unit-tested on a computer. The drawing
// itself is in display.h.
//
// What is on the screen, the first that applies:
// 1. The WiFi setup page, while the hotspot is open: the hotspot name, its password, the
//    address to open on the phone, and the minutes left. The password is shown here and
//    nowhere else (not on the serial log).
// 2. A notice (for example "AC off: sent"), on the whole screen.
// 3. The AC page "LEARN press the remote", while an IR code is being learned.
// 4. The screen of the navigation (navigation.h): Home, Tabs, Settings, WiFi, or one of
//    the slides of Features (page_rotation.h).

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "navigation.h"
#include "page_rotation.h"
#include "screen_layout.h"
#include "status_text.h"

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

// Everything the screens show, as plain values. Temperatures are in tenths of a
// degree and light in tenths of a lux (see status_text.h). Text pointers may be
// nullptr.
struct StatusData {
  // The navigation: the screen, the selected tab, and the selected row of a list.
  Screen screen;
  Tab tab;
  uint8_t row;
  SettingsValues settings;  // the present values

  uint8_t page;  // the slide, 0 to kPageCount - 1
  uint16_t slideProgressPermille;
  uint32_t mascotFrame;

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
  // only), and whether only the radar's OUT pin is in use.
  uint8_t presenceState;
  uint32_t presenceSecondsLeft;
  bool presenceDegraded;

  // The AC (lib/aura_ac), as plain values: learning a code now, the numeric
  // AcPowerState (0 unknown, 1 off, 2 on), and whether empty-room auto-off is
  // enabled.
  bool acLearning;
  uint8_t acPower;
  bool acAutoEnabled;

  // The network (lib/aura_net), as plain values. See formatNetLine(). The name of the
  // stored network; never its password.
  NetStatus net;
  const char *wifiSsid;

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

// Builds the whole screen. A slide number outside the range gives the first one.
void buildScreen(const StatusData &data, ScreenLayout &layout);
