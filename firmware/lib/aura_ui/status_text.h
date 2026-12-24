// Formats values for the screen and the serial log as fixed-width text. Plain C++
// with no Arduino or library headers, so it can be unit-tested on a computer.
//
// Everything is integer math: the caller gives temperatures in tenths of a
// degree, and so on. The output is exact (no float rounding in printf) and is
// the same on every platform.
//
// Every function writes into out (size bytes, with the terminating zero) and
// always writes a terminated string, cut short if the buffer is too small.
// kStatusTextSize is enough for all of them. Values that are valid and invalid
// have the same width, so a screen line does not jump when a sensor fails; short
// values are padded with spaces on the left.

#pragma once

#include <stddef.h>
#include <stdint.h>

constexpr size_t kStatusTextSize = 16;

constexpr size_t kTemperatureTextWidth = 5;  // "27.4C", "--.-C"
constexpr size_t kHumidityTextWidth = 4;     // " 65%", "100%", " --%"
constexpr size_t kLuxTextWidth = 8;          // "65535 lx", "   -- lx"
constexpr size_t kProbeTextWidth = 5;        // "12.3C", "   --"
constexpr size_t kTimeTextWidth = 5;         // "14:32", "--:--"

// What is shown for a temperature in tenths of a degree: -9.9 to 99.9 C. Outside
// this a sensor value is not believable in a bedroom, and is shown as missing.
// (The room sensor tracker already rejects anything outside -10 to 60 C.)
constexpr int32_t kMinShownTenthsC = -99;
constexpr int32_t kMaxShownTenthsC = 999;

// "27.4C" for 274; "--.-C" when not valid or out of range.
void formatTemperature(char *out, size_t size, bool valid, int32_t tenthsC);

// "65%" for 65 (padded to " 65%"); "--%" when not valid or not in 0 to 100.
void formatHumidity(char *out, size_t size, bool valid, int32_t percent);

// Light in lux from tenths of a lux: "3.4 lx" below 10 lux (one decimal, because
// the screen switches at 5 and 15 lux), else the whole number, "123 lx", at most
// 99999. "-- lx" when not valid or negative.
void formatLux(char *out, size_t size, bool valid, int32_t tenthsLux);

// The DS18B20 probe at the AC outlet: like the temperature, "12.3C", but "--"
// when there is no value (the probe is optional).
void formatProbe(char *out, size_t size, bool valid, int32_t tenthsC);

// The radar's raw target state, not a presence decision. targetState is the
// radar's own code: 0 none, 1 moving, 2 still, 3 moving and still.
//   none:   "none"
//   moving: "moving 1.2m" (the moving target's distance)
//   still:  "still 0.8m" (the still target's distance)
//   both:   "both 1.0m" (the detection distance)
// "radar ?" when stale is true (no recent report) or the state code is unknown.
// Distances are given in cm and shown in metres with one decimal, rounded.
// Not padded: the text is at most 13 characters.
void formatRadar(char *out, size_t size, bool stale, uint8_t targetState,
                 uint16_t movingCm, uint16_t stillCm, uint16_t detectionCm);

// The room state from the presence logic (lib/aura_presence). state is the numeric
// PresenceState (0 unknown, 1 occupied, 2 leaving, 3 empty); this library does not
// include aura_presence, so the numbers are repeated here and in a test.
//   "unknown", "occupied", "empty"
//   "leaving 14m": the minutes left until the room counts as empty, from
//                  secondsLeft, rounded UP (ceil(secondsLeft / 60)), at least 1m
//   "?"          : any other state value
// With degraded, " OUT" is appended (for example "leaving 14m OUT"): the radar
// UART is lost and only the OUT pin is used. Not padded. The longest text,
// "leaving 120m OUT" (the largest timeout of the serial command), is 16 characters
// and is cut to "leaving 120m OU" in a buffer of kStatusTextSize.
void formatPresence(char *out, size_t size, uint8_t state, uint32_t secondsLeft, bool degraded);

// Buffer size for formatAcLine(): a whole screen line (21 characters) and the
// terminating zero. kStatusTextSize is NOT enough for it.
constexpr size_t kAcLineSize = 22;

// The AC power and the auto-off setting in one line (lib/aura_ac). The AC page of the
// screen shows them as two large texts instead.
// power is the numeric AcPowerState (0 unknown, 1 off, 2 on); this library does not
// include aura_ac, so the numbers are repeated here and pinned in a test.
//   "AC on   auto on", "AC off  auto off", "AC ?    auto on"
//   while learning: "AC learn: press btn" (power and auto are not shown)
// A power value outside 0 to 2 shows "AC ?". Not padded, at most 19 characters.
void formatAcLine(char *out, size_t size, bool learning, uint8_t power, bool autoEnabled);

// Buffer size for formatNetLine(): "net: off (no secrets)" is 21 characters.
constexpr size_t kNetLineSize = 22;

// What the network line needs to know (lib/aura_net decides these, this library does
// not include it).
struct NetStatus {
  bool wifiStored;      // a WiFi login is stored (the setup was done)
  bool wifiUp;          // the WiFi is connected and has an IP address
  bool mqttConfigured;  // secrets.h was present at build time
  bool mqttUp;          // the broker connection is up
  bool mqttRefused = false;  // the broker settings were refused (lib/aura_net/broker_config)
  bool mqttPlain = false;    // MQTT runs without TLS (a LAN test broker)
};

// The network line of the NETWORK page, in this order of priority:
//   WiFi not connected, nothing stored:  "net: no setup"
//   WiFi not connected, login stored:    "net: no wifi"
//   WiFi up, no secrets.h at build time: "net: off (no secrets)"
//   WiFi up, broker settings refused:    "net: off (bad config)"
//   WiFi up, broker connected:           "net: online"
//   WiFi up, broker not connected:       "net: wifi, no mqtt"
//   The same two with MQTT without TLS:  "net: mqtt ok (no TLS)" (21 characters)
//                                        "net: no mqtt (no TLS)"
// A connected WiFi wins over "no setup", and an MQTT state is never shown without
// WiFi. Not padded, at most 21 characters.
void formatNetLine(char *out, size_t size, const NetStatus &status);

// "14:32" for hour 14, minute 32; "--:--" when not valid or out of range.
void formatTime(char *out, size_t size, bool valid, uint8_t hour, uint8_t minute);

// Days, hours, and minutes: "3d 04:12". Not padded.
void formatUptime(char *out, size_t size, uint32_t seconds);
