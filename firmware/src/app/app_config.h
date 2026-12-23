// Settings of the AURA application in one place: the pin map, the I2C addresses,
// and every interval and threshold of this version. Each value says where it
// comes from, or that it is Proposed (to be confirmed by the team).
//
// The libraries in lib/ keep their own pin constants (they need them to work on
// their own). The static_asserts below make the build fail if one of them ever
// differs from the pin map here.

#pragma once

#include <stdint.h>

#include "active_temp_sensor.h"
#include "buzzer.h"
#include "clock.h"
#include "display.h"
#include "light_sensor.h"
#include "outlet_probe.h"
#include "presence.h"
#include "radar_link.h"

// ---------------------------------------------------------------- Version

// Proposed. The 0.1 line is the skeleton: it reads and shows, and controls nothing.
constexpr char kFirmwareVersion[] = "0.1.0-dev";

// ---------------------------------------------------------------- Pin map

// ARCHITECTURE.md, section 4 (FINAL v1, 20 December 2026). The source of the pin
// map is the wiring guide, block 2: a pin change is made there first, then in
// ARCHITECTURE.md and here, in the same pull request.

constexpr uint8_t kPinI2cSda = 8;       // BH1750 0x23, OLED 0x3C, RTC 0x68 (+ EEPROM 0x57)
constexpr uint8_t kPinI2cScl = 9;
constexpr uint8_t kPinDht22Data = 4;    // DHT22 (temporary), read by lib/aura_temperature
constexpr uint8_t kPinRadarTx = 17;     // UART1 TX, to the radar's RX
constexpr uint8_t kPinRadarRx = 18;     // UART1 RX, from the radar's TX
constexpr uint8_t kPinRadarOut = 16;    // radar OUT, HIGH = present (input, cross-check)
// SR-07: set LOW as the first thing in setup(), and never written again. This
// version does not send IR. Nothing else uses this constant.
constexpr uint8_t kPinIrTransmit = 5;
constexpr uint8_t kPinIrReceive = 6;    // not used in this version
constexpr uint8_t kPinOutletProbe = 7;  // DS18B20 data, 4.7 kOhm pull-up
constexpr uint8_t kPinButton1 = 10;     // AC on/off, to GND, internal pull-up, active LOW
constexpr uint8_t kPinButton2 = 11;     // WiFi reset / mode, to GND, internal pull-up, active LOW
constexpr uint8_t kPinBuzzer = 12;      // type decided by Raden (open decision 9)
constexpr uint8_t kPinRtcInt = 13;      // RTC SQW/INT, optional, not used in this version

// ARCHITECTURE.md, section 4: never use 35, 36, 37 (octal PSRAM), 19 and 20 (USB),
// 43 and 44 (UART0, upload and serial monitor), 45 (strapping, can stop boot).
// Avoid 0, 3, 46 (strapping), 38 and 48 (onboard RGB LED).
constexpr bool isForbiddenPin(uint8_t pin) {
  return pin == 0 || pin == 3 || pin == 19 || pin == 20 || pin == 35 || pin == 36 ||
         pin == 37 || pin == 38 || pin == 43 || pin == 44 || pin == 45 || pin == 46 ||
         pin == 48;
}

static_assert(!isForbiddenPin(kPinI2cSda) && !isForbiddenPin(kPinI2cScl) &&
                  !isForbiddenPin(kPinDht22Data) && !isForbiddenPin(kPinRadarTx) &&
                  !isForbiddenPin(kPinRadarRx) && !isForbiddenPin(kPinRadarOut) &&
                  !isForbiddenPin(kPinIrTransmit) && !isForbiddenPin(kPinIrReceive) &&
                  !isForbiddenPin(kPinOutletProbe) && !isForbiddenPin(kPinButton1) &&
                  !isForbiddenPin(kPinButton2) && !isForbiddenPin(kPinBuzzer) &&
                  !isForbiddenPin(kPinRtcInt),
              "the pin map uses a pin that ARCHITECTURE.md section 4 forbids");

// The pin constants inside the libraries must match the pin map above.
static_assert(kRadarRxPin == kPinRadarRx, "lib/aura_radar kRadarRxPin differs from the pin map");
static_assert(kRadarTxPin == kPinRadarTx, "lib/aura_radar kRadarTxPin differs from the pin map");
static_assert(kBuzzerPin == kPinBuzzer, "lib/aura_buzzer kBuzzerPin differs from the pin map");
static_assert(kOutletProbePin == kPinOutletProbe,
              "lib/aura_outlet_probe kOutletProbePin differs from the pin map");
static_assert(kDht22DataPin == kPinDht22Data,
              "lib/aura_temperature kDht22DataPin differs from the pin map");

// I2C addresses (ARCHITECTURE.md, section 4), also checked against the libraries.
constexpr uint8_t kI2cAddressOled = 0x3C;
constexpr uint8_t kI2cAddressBh1750 = 0x23;
constexpr uint8_t kI2cAddressRtc = 0x68;
static_assert(kOledAddress == kI2cAddressOled, "lib/aura_ui kOledAddress differs from the pin map");
static_assert(kBh1750Address == kI2cAddressBh1750,
              "lib/aura_light kBh1750Address differs from the pin map");
static_assert(kRtcAddress == kI2cAddressRtc, "lib/aura_clock kRtcAddress differs from the pin map");

// ---------------------------------------------------------------- Serial and I2C

constexpr uint32_t kSerialBaud = 115200;  // same as every test program
// Time for the serial monitor to attach after Serial.begin(): the only delay() in
// the application, in setup().
constexpr uint32_t kMonitorAttachDelayMs = 1000;

constexpr uint32_t kI2cHz = 100000;  // same as the block 3 and block 4 tests
// Makes a stuck bus return an error instead of freezing the program (same as the
// block 3 test).
constexpr uint16_t kI2cTimeoutMs = 50;
// The I2C scan covers the usual 7-bit addresses (same as the block 3 test).
constexpr uint8_t kI2cFirstScanAddress = 0x08;
constexpr uint8_t kI2cLastScanAddress = 0x77;

// ---------------------------------------------------------------- Intervals and thresholds

// Room sensor: the DHT22 needs at least 2 s between reads (datasheet). 2.5 s is
// what the block 4 test uses. The loop also never reads faster than the sensor
// itself says (minReadIntervalMs()).
constexpr uint32_t kRoomReadIntervalMs = 2500;

// The light sensor reads once per second and the probe runs its own 5 s cycle:
// kLightReadIntervalMs in lib/aura_light, kProbeReadIntervalMs in
// lib/aura_outlet_probe.

// Proposed: the clock chip is read once per second, which is all a screen that
// shows hours and minutes needs.
constexpr uint32_t kClockReadIntervalMs = 1000;

// Proposed: the screen is redrawn at most this often, and only if its text
// changed. A full redraw blocks for roughly 100 ms (see display.h).
constexpr uint32_t kDisplayRedrawIntervalMs = 1000;

// Proposed: one status line on the serial log this often.
constexpr uint32_t kStatusLineIntervalMs = 10000;

// Proposed: how long "AC control: coming in a later version" stays on the screen.
constexpr uint32_t kNoticeMs = 3000;

// Proposed: the screen goes back to page 1 after this long without a button press.
constexpr uint32_t kPageTimeoutMs = 30000;

// Proposed: a pass of loop() that takes longer than this prints a warning. Above
// the estimated OLED redraw (roughly 100 ms at 100 kHz I2C), so that a normal
// redraw does not warn; the measured value from the first hardware test decides
// the final number. The loop watchdog (5 s) is more than 30 times longer.
constexpr uint32_t kLoopWarnMs = 150;

// Decided default: the room counts as empty after 15 minutes without a target
// (PRD FR-08 and SR-06). The rules are in lib/aura_presence/presence.h (Proposed,
// for Raden's review). This version only decides the room state: it controls
// nothing with it.
constexpr uint32_t kPresenceEmptyTimeoutMs = 15UL * 60UL * 1000UL;
static_assert(kPresenceEmptyTimeoutMs >= kPresenceMinTimeoutMs,
              "the default empty-room timeout is below the minimum of lib/aura_presence");

// Proposed: the range, in whole minutes, of the serial command "presence timeout
// <minutes>", which exists so that the team can test with 1 or 2 minutes instead
// of 15. The new value is kept in RAM only and is lost at reset.
constexpr uint32_t kPresenceTimeoutMinMinutes = 1;
constexpr uint32_t kPresenceTimeoutMaxMinutes = 120;
static_assert(kPresenceTimeoutMinMinutes * 60UL * 1000UL >= kPresenceMinTimeoutMs,
              "the shortest command value is below the minimum of lib/aura_presence");

// Screen power (dark, wake) is in lib/aura_ui/screen_power.h. Button debounce and
// the 5 s long press are in lib/aura_input/button.h. Beep lengths are in
// lib/aura_buzzer/beep_player.h.

// ---------------------------------------------------------------- Messages

// These two are exactly what the screen and the serial log show. They are wrapped
// over two lines of 21 characters on the screen.
constexpr char kNoticeAcControl[] = "AC control: coming in a later version";
constexpr char kNoticeWifiSetup[] = "WiFi setup: coming in a later version";
