// Unit tests of the OLED page layout (lib/aura_ui/screen_pages.cpp). Run on the
// computer: pio test -e native
//
// The screen has 8 lines of 21 characters. buildScreen() turns plain values into
// the text of every line, and the tests check that text, line by line.

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <unity.h>

#include "screen_pages.h"

// Unity looks for these two by their C names.
extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

namespace {

// Ordinary values, page 1 (home).
StatusData sampleData() {
  StatusData d = {};
  d.page = 0;
  d.timeValid = true;
  d.wibHour = 14;
  d.wibMinute = 32;
  d.roomValid = true;
  d.temperatureTenthsC = 274;
  d.humidityPct = 65;
  d.roomSensorName = "DHT22";
  d.lightValid = true;
  d.luxTenths = 1230;
  d.probeValid = true;
  d.probeTenthsC = 312;
  d.radarStale = false;
  d.radarTargetState = 1;
  d.radarMovingCm = 120;
  d.radarMovingEnergy = 50;
  d.radarStillCm = 85;
  d.radarStillEnergy = 40;
  d.radarDetectionCm = 100;
  d.radarOutKnown = true;
  d.radarOutHigh = true;
  d.presenceState = 1;  // occupied
  d.presenceSecondsLeft = 0;
  d.presenceDegraded = false;
  d.firmwareVersion = "0.1.0";
  d.uptimeSeconds = 274320;  // 3d 04:12
  d.freeHeapBytes = 200000;
  d.resetReason = "power-on";
  d.errorMask = 0;
  d.notice = nullptr;
  return d;
}

// The largest value of everything, and texts that are far too long.
StatusData maxData() {
  StatusData d = sampleData();
  d.wibHour = 23;
  d.wibMinute = 59;
  d.temperatureTenthsC = 999;
  d.humidityPct = 100;
  d.roomSensorName = "A-ROOM-SENSOR-NAME-THAT-IS-MUCH-TOO-LONG";
  d.luxTenths = INT32_MAX;
  d.probeTenthsC = 999;
  d.radarTargetState = 1;
  d.radarMovingCm = 65535;
  d.radarMovingEnergy = 255;
  d.radarStillCm = 65535;
  d.radarStillEnergy = 255;
  d.radarDetectionCm = 65535;
  d.presenceState = 2;  // leaving, the longest presence text
  d.presenceSecondsLeft = UINT32_MAX;
  d.presenceDegraded = true;
  d.firmwareVersion = "A-FIRMWARE-VERSION-THAT-IS-MUCH-TOO-LONG";
  d.uptimeSeconds = UINT32_MAX;
  d.freeHeapBytes = UINT32_MAX;
  d.resetReason = "A-RESET-REASON-THAT-IS-MUCH-TOO-LONG";
  d.errorMask = (1u << kErrorBitCount) - 1;  // all five errors
  return d;
}

ScreenLines build(const StatusData &data) {
  ScreenLines lines;
  memset(&lines, 0xAA, sizeof(lines));  // build must not depend on what was there
  buildScreen(data, lines);
  return lines;
}

// Every line is terminated within the screen width.
void assertEveryLineFits(const ScreenLines &lines, const char *what) {
  for (size_t row = 0; row < kScreenRows; row++) {
    TEST_ASSERT_NOT_NULL_MESSAGE(memchr(lines.row[row], '\0', kScreenColumns + 1), what);
    TEST_ASSERT_TRUE_MESSAGE(strlen(lines.row[row]) <= kScreenColumns, what);
  }
}

}  // namespace

// --- Sizes -------------------------------------------------------------------

void test_screen_is_21_columns_by_8_rows_with_3_pages() {
  TEST_ASSERT_EQUAL_UINT32(21, kScreenColumns);
  TEST_ASSERT_EQUAL_UINT32(8, kScreenRows);
  TEST_ASSERT_EQUAL_UINT8(3, kPageCount);
  TEST_ASSERT_EQUAL_UINT32(22, sizeof(ScreenLines::row[0]));
}

// --- Every line fits ---------------------------------------------------------

void test_every_line_of_every_page_fits_21_characters() {
  for (uint8_t page = 0; page < kPageCount; page++) {
    StatusData d = sampleData();
    d.page = page;
    assertEveryLineFits(build(d), "sample values");
  }
}

void test_every_line_of_every_page_fits_21_characters_with_maximum_values() {
  for (uint8_t page = 0; page < kPageCount; page++) {
    StatusData d = maxData();
    d.page = page;
    assertEveryLineFits(build(d), "maximum values");
  }
}

void test_every_line_fits_21_characters_with_a_long_notice() {
  for (uint8_t page = 0; page < kPageCount; page++) {
    StatusData d = maxData();
    d.page = page;
    d.notice = "A notice that is much too long to fit into the last two lines of the screen";
    assertEveryLineFits(build(d), "long notice");
  }
}

void test_every_line_fits_21_characters_with_nothing_known() {
  for (uint8_t page = 0; page < kPageCount; page++) {
    StatusData d = {};
    d.page = page;
    assertEveryLineFits(build(d), "all values missing");
  }
}

void test_longest_home_target_line_uses_exactly_21_characters() {
  StatusData d = maxData();
  d.page = 0;
  const ScreenLines lines = build(d);
  TEST_ASSERT_EQUAL_STRING("Target: moving 655.4m", lines.row[4]);
  TEST_ASSERT_EQUAL_UINT32(21, strlen(lines.row[4]));
}

void test_sensors_page_moving_and_still_lines_fit_with_maximum_values() {
  StatusData d = maxData();
  d.page = 1;
  const ScreenLines lines = build(d);
  TEST_ASSERT_EQUAL_STRING("Moving 65535cm e255", lines.row[3]);
  TEST_ASSERT_EQUAL_STRING("Still  65535cm e255", lines.row[4]);
}

// --- Page 1: home ------------------------------------------------------------

void test_home_line_0_is_exactly_the_name_and_the_wib_time() {
  const ScreenLines lines = build(sampleData());
  TEST_ASSERT_EQUAL_STRING("AURA        14:32 WIB", lines.row[0]);
  TEST_ASSERT_EQUAL_UINT32(21, strlen(lines.row[0]));
}

void test_home_line_0_shows_dashes_when_the_time_is_not_known() {
  StatusData d = sampleData();
  d.timeValid = false;
  TEST_ASSERT_EQUAL_STRING("AURA        --:-- WIB", build(d).row[0]);
}

void test_home_shows_temperature_humidity_and_radar() {
  const ScreenLines lines = build(sampleData());
  TEST_ASSERT_EQUAL_STRING("Temp  27.4C", lines.row[2]);
  TEST_ASSERT_EQUAL_STRING("Humid  65%", lines.row[3]);
  TEST_ASSERT_EQUAL_STRING("Target: moving 1.2m", lines.row[4]);
}

void test_home_shows_dashes_when_the_room_sensor_has_no_value() {
  StatusData d = sampleData();
  d.roomValid = false;
  const ScreenLines lines = build(d);
  TEST_ASSERT_EQUAL_STRING("Temp  --.-C", lines.row[2]);
  TEST_ASSERT_EQUAL_STRING("Humid  --%", lines.row[3]);
}

void test_home_shows_that_the_radar_has_no_recent_report() {
  StatusData d = sampleData();
  d.radarStale = true;
  TEST_ASSERT_EQUAL_STRING("Target: radar ?", build(d).row[4]);
}

void test_home_shows_none_when_the_radar_sees_no_target() {
  StatusData d = sampleData();
  d.radarTargetState = 0;
  TEST_ASSERT_EQUAL_STRING("Target: none", build(d).row[4]);
}

// Row 6 used to say "AC not controlled yet" (an older version of this test pinned
// that text). With AC control it shows the AC power and the auto setting.
void test_home_line_6_shows_the_ac_power_and_the_auto_setting() {
  StatusData d = sampleData();
  d.acPower = 2;
  d.acAutoEnabled = true;
  TEST_ASSERT_EQUAL_STRING("AC on   auto on", build(d).row[6]);
  d.acPower = 1;
  d.acAutoEnabled = false;
  TEST_ASSERT_EQUAL_STRING("AC off  auto off", build(d).row[6]);
  d.acPower = 0;
  d.acAutoEnabled = true;
  TEST_ASSERT_EQUAL_STRING("AC ?    auto on", build(d).row[6]);
}

void test_home_line_6_while_learning_asks_to_press_a_button_of_the_remote() {
  StatusData d = sampleData();
  d.acLearning = true;
  d.acPower = 2;
  d.acAutoEnabled = true;
  TEST_ASSERT_EQUAL_STRING("AC learn: press btn", build(d).row[6]);
}

void test_home_line_6_does_not_say_not_controlled_any_more() {
  const ScreenLines lines = build(sampleData());
  for (size_t row = 0; row < kScreenRows; row++) {
    TEST_ASSERT_NULL(strstr(lines.row[row], "not controlled"));
  }
}

void test_home_line_6_with_nothing_known_is_the_unknown_power_line() {
  StatusData d = {};
  TEST_ASSERT_EQUAL_STRING("AC ?    auto off", build(d).row[6]);
}

void test_the_ac_line_is_only_on_the_home_page() {
  for (uint8_t page = 1; page < kPageCount; page++) {
    StatusData a = sampleData();
    StatusData b = sampleData();
    a.page = page;
    b.page = page;
    b.acPower = 2;
    b.acAutoEnabled = true;
    b.acLearning = true;
    TEST_ASSERT_TRUE(sameScreen(build(a), build(b)));
  }
}

void test_a_notice_replaces_the_ac_line() {
  StatusData d = sampleData();
  d.acPower = 2;
  d.acAutoEnabled = true;
  d.notice = "AC off: sent";
  const ScreenLines lines = build(d);
  TEST_ASSERT_EQUAL_STRING("AC off: sent", lines.row[6]);
  for (size_t row = 0; row < kScreenRows; row++) {
    TEST_ASSERT_NULL(strstr(lines.row[row], "auto"));
  }
}

void test_same_screen_detects_a_change_of_the_ac_power() {
  StatusData a = sampleData();
  StatusData b = sampleData();
  b.acPower = 2;
  TEST_ASSERT_FALSE(sameScreen(build(a), build(b)));
}

void test_every_home_line_fits_with_every_ac_state() {
  for (int learning = 0; learning < 2; learning++) {
    for (uint8_t power = 0; power < 4; power++) {
      for (int autoOn = 0; autoOn < 2; autoOn++) {
        StatusData d = maxData();
        d.acLearning = learning != 0;
        d.acPower = power;
        d.acAutoEnabled = autoOn != 0;
        assertEveryLineFits(build(d), "every AC state");
      }
    }
  }
}

void test_home_footer_is_page_1_of_3() {
  TEST_ASSERT_EQUAL_STRING("page 1/3", build(sampleData()).row[7]);
}

void test_home_line_1_shows_the_network_line() {
  // Line 1 used to be empty here: it now shows the network state (see below).
  const ScreenLines lines = build(sampleData());
  TEST_ASSERT_EQUAL_STRING("net: no setup", lines.row[1]);
  TEST_ASSERT_EQUAL_STRING("page 1/3", lines.row[7]);
}

void test_home_line_1_for_each_network_state() {
  StatusData d = sampleData();
  d.net = {true, true, true, true};
  TEST_ASSERT_EQUAL_STRING("net: online", build(d).row[1]);
  d.net = {true, true, true, false};
  TEST_ASSERT_EQUAL_STRING("net: wifi, no mqtt", build(d).row[1]);
  d.net = {true, false, true, false};
  TEST_ASSERT_EQUAL_STRING("net: no wifi", build(d).row[1]);
  d.net = {false, false, true, false};
  TEST_ASSERT_EQUAL_STRING("net: no setup", build(d).row[1]);
  d.net = {true, true, false, false};
  TEST_ASSERT_EQUAL_STRING("net: off (no secrets)", build(d).row[1]);
}

void test_home_keeps_the_other_lines_with_the_network_line() {
  StatusData d = sampleData();
  d.net = {true, true, true, true};
  const ScreenLines lines = build(d);
  TEST_ASSERT_EQUAL_STRING("AURA        14:32 WIB", lines.row[0]);
  TEST_ASSERT_EQUAL_STRING("Temp  27.4C", lines.row[2]);
  TEST_ASSERT_EQUAL_STRING("Target: moving 1.2m", lines.row[4]);
  TEST_ASSERT_EQUAL_STRING("Room  occupied", lines.row[5]);
  TEST_ASSERT_EQUAL_STRING("page 1/3", lines.row[7]);
}

void test_the_network_line_is_only_on_the_home_page() {
  for (uint8_t page = 1; page < kPageCount; page++) {
    StatusData d = sampleData();
    d.page = page;
    d.net = {true, true, true, true};
    const ScreenLines lines = build(d);
    for (size_t row = 0; row < kScreenRows; row++) {
      TEST_ASSERT_NULL(strstr(lines.row[row], "net:"));
    }
  }
}

void test_a_notice_does_not_cover_the_network_line() {
  StatusData d = sampleData();
  d.net = {true, true, true, true};
  d.notice = "Short notice";
  TEST_ASSERT_EQUAL_STRING("net: online", build(d).row[1]);
}

void test_same_screen_detects_a_change_of_the_network_state() {
  StatusData d = sampleData();
  d.net = {true, true, true, false};
  const ScreenLines before = build(d);
  d.net = {true, true, true, true};
  TEST_ASSERT_FALSE(sameScreen(before, build(d)));
}

void test_every_line_fits_with_every_network_state() {
  for (int mask = 0; mask < 16; mask++) {
    StatusData d = maxData();
    d.net = {(mask & 1) != 0, (mask & 2) != 0, (mask & 4) != 0, (mask & 8) != 0};
    assertEveryLineFits(build(d), "every network state");
  }
}

// --- The setup page -------------------------------------------------------------

StatusData setupData() {
  StatusData d = sampleData();
  d.setupActive = true;
  d.setupApName = "AURA-Setup-A1B2";
  d.setupPassword = "k3mP9QwT2z";
  d.setupSecondsLeft = 300;
  return d;
}

void test_setup_page_shows_the_hotspot_the_password_and_where_to_go() {
  const ScreenLines lines = build(setupData());
  TEST_ASSERT_EQUAL_STRING("WIFI SETUP", lines.row[0]);
  TEST_ASSERT_EQUAL_STRING("Join this WiFi:", lines.row[1]);
  TEST_ASSERT_EQUAL_STRING("AURA-Setup-A1B2", lines.row[2]);
  TEST_ASSERT_EQUAL_STRING("Pass: k3mP9QwT2z", lines.row[3]);
  TEST_ASSERT_EQUAL_STRING("Open the page on your", lines.row[4]);
  TEST_ASSERT_EQUAL_STRING("phone: 192.168.4.1", lines.row[5]);
  TEST_ASSERT_EQUAL_STRING("Closes in 5 min", lines.row[6]);
  TEST_ASSERT_EQUAL_STRING("Hold btn 2: cancel", lines.row[7]);
}

void test_setup_page_address_is_the_one_of_the_hotspot() {
  TEST_ASSERT_EQUAL_STRING("192.168.4.1", kSetupPageAddress);
}

void test_setup_page_replaces_every_page() {
  for (uint8_t page = 0; page < kPageCount; page++) {
    StatusData d = setupData();
    d.page = page;
    const ScreenLines lines = build(d);
    TEST_ASSERT_EQUAL_STRING("WIFI SETUP", lines.row[0]);
    for (size_t row = 0; row < kScreenRows; row++) {
      // The footer is "page N/M"; the setup text itself says "Open the page on".
      TEST_ASSERT_FALSE(strncmp(lines.row[row], "page ", 5) == 0);
      TEST_ASSERT_NULL(strstr(lines.row[row], "WIB"));
    }
  }
}

void test_setup_page_is_not_covered_by_a_notice() {
  StatusData d = setupData();
  d.notice = "AC off: sent";
  const ScreenLines lines = build(d);
  TEST_ASSERT_EQUAL_STRING("Pass: k3mP9QwT2z", lines.row[3]);
  TEST_ASSERT_EQUAL_STRING("Hold btn 2: cancel", lines.row[7]);
  for (size_t row = 0; row < kScreenRows; row++) {
    TEST_ASSERT_NULL(strstr(lines.row[row], "AC off"));
  }
}

void test_setup_page_minutes_left_are_rounded_up() {
  StatusData d = setupData();
  d.setupSecondsLeft = 241;
  TEST_ASSERT_EQUAL_STRING("Closes in 5 min", build(d).row[6]);
  d.setupSecondsLeft = 240;
  TEST_ASSERT_EQUAL_STRING("Closes in 4 min", build(d).row[6]);
  d.setupSecondsLeft = 61;
  TEST_ASSERT_EQUAL_STRING("Closes in 2 min", build(d).row[6]);
  d.setupSecondsLeft = 60;
  TEST_ASSERT_EQUAL_STRING("Closes in 1 min", build(d).row[6]);
  d.setupSecondsLeft = 1;
  TEST_ASSERT_EQUAL_STRING("Closes in 1 min", build(d).row[6]);
}

void test_setup_page_with_no_time_left_says_closing() {
  StatusData d = setupData();
  d.setupSecondsLeft = 0;
  TEST_ASSERT_EQUAL_STRING("Closing...", build(d).row[6]);
}

void test_setup_page_huge_time_left_does_not_overflow() {
  StatusData d = setupData();
  d.setupSecondsLeft = UINT32_MAX;
  const ScreenLines lines = build(d);
  assertEveryLineFits(lines, "huge seconds");
  // ceil(4294967295 / 60) = 71582789 minutes: 22 characters, cut to the 21 of the screen.
  TEST_ASSERT_EQUAL_STRING("Closes in 71582789 mi", lines.row[6]);
}

void test_setup_page_without_a_name_or_password_shows_question_marks() {
  StatusData d = setupData();
  d.setupApName = nullptr;
  d.setupPassword = nullptr;
  const ScreenLines lines = build(d);
  TEST_ASSERT_EQUAL_STRING("?", lines.row[2]);
  TEST_ASSERT_EQUAL_STRING("Pass: ?", lines.row[3]);
}

void test_setup_page_lines_fit_with_texts_that_are_too_long() {
  StatusData d = setupData();
  d.setupApName = "AN-ACCESS-POINT-NAME-THAT-IS-MUCH-TOO-LONG";
  d.setupPassword = "A-PASSWORD-THAT-IS-MUCH-TOO-LONG";
  assertEveryLineFits(build(d), "long setup texts");
}

void test_setup_page_changes_the_screen_once_a_minute_not_every_second() {
  StatusData d = setupData();
  d.setupSecondsLeft = 299;
  const ScreenLines a = build(d);
  d.setupSecondsLeft = 250;
  TEST_ASSERT_TRUE(sameScreen(a, build(d)));
  d.setupSecondsLeft = 240;
  TEST_ASSERT_FALSE(sameScreen(a, build(d)));
}

void test_the_setup_page_is_a_different_screen_than_the_home_page() {
  StatusData d = sampleData();
  const ScreenLines home = build(d);
  d.setupActive = true;
  d.setupApName = "AURA-Setup-A1B2";
  d.setupPassword = "k3mP9QwT2z";
  d.setupSecondsLeft = 300;
  TEST_ASSERT_FALSE(sameScreen(home, build(d)));
}

void test_the_setup_page_is_not_built_when_setup_is_not_active() {
  StatusData d = setupData();
  d.setupActive = false;
  const ScreenLines lines = build(d);
  TEST_ASSERT_EQUAL_STRING("AURA        14:32 WIB", lines.row[0]);
  for (size_t row = 0; row < kScreenRows; row++) {
    TEST_ASSERT_NULL(strstr(lines.row[row], "k3mP9QwT2z"));
  }
}

void test_home_line_5_shows_the_room_state() {
  const ScreenLines lines = build(sampleData());
  TEST_ASSERT_EQUAL_STRING("Room  occupied", lines.row[5]);
}

void test_home_line_5_for_each_presence_state() {
  StatusData d = sampleData();
  d.presenceState = 0;
  TEST_ASSERT_EQUAL_STRING("Room  unknown", build(d).row[5]);
  d.presenceState = 1;
  TEST_ASSERT_EQUAL_STRING("Room  occupied", build(d).row[5]);
  d.presenceState = 2;
  d.presenceSecondsLeft = 840;
  TEST_ASSERT_EQUAL_STRING("Room  leaving 14m", build(d).row[5]);
  d.presenceState = 3;
  TEST_ASSERT_EQUAL_STRING("Room  empty", build(d).row[5]);
}

void test_home_line_5_for_an_invalid_presence_state_is_a_question_mark() {
  StatusData d = sampleData();
  d.presenceState = 9;
  TEST_ASSERT_EQUAL_STRING("Room  ?", build(d).row[5]);
}

void test_home_line_5_shows_out_when_the_radar_uart_is_lost() {
  StatusData d = sampleData();
  d.presenceState = 2;
  d.presenceSecondsLeft = 840;
  d.presenceDegraded = true;
  const ScreenLines lines = build(d);
  TEST_ASSERT_EQUAL_STRING("Room  leaving 14m OUT", lines.row[5]);
  TEST_ASSERT_EQUAL_UINT32(21, strlen(lines.row[5]));  // the whole width, still fits
}

void test_home_line_5_longest_text_is_cut_to_21_characters() {
  // "leaving 120m OUT" is one character too long for the line after "Room  ".
  StatusData d = sampleData();
  d.presenceState = 2;
  d.presenceSecondsLeft = 7200;
  d.presenceDegraded = true;
  const ScreenLines lines = build(d);
  TEST_ASSERT_EQUAL_STRING("Room  leaving 120m OU", lines.row[5]);
  TEST_ASSERT_EQUAL_UINT32(21, strlen(lines.row[5]));
}

void test_home_keeps_the_target_line_and_the_ac_line_with_the_room_state() {
  StatusData d = sampleData();
  d.presenceState = 2;
  d.presenceSecondsLeft = 840;
  const ScreenLines lines = build(d);
  TEST_ASSERT_EQUAL_STRING("Target: moving 1.2m", lines.row[4]);
  TEST_ASSERT_EQUAL_STRING("AC ?    auto off", lines.row[6]);  // sampleData() knows no AC state
}

void test_the_room_state_is_not_shown_on_the_other_pages() {
  for (uint8_t page = 1; page < kPageCount; page++) {
    StatusData a = sampleData();
    StatusData b = sampleData();
    a.page = page;
    b.page = page;
    b.presenceState = 3;
    b.presenceSecondsLeft = 840;
    b.presenceDegraded = true;
    TEST_ASSERT_TRUE(sameScreen(build(a), build(b)));
  }
}

// --- Page 2: sensors ---------------------------------------------------------

void test_sensors_page_lines() {
  StatusData d = sampleData();
  d.page = 1;
  const ScreenLines lines = build(d);
  TEST_ASSERT_EQUAL_STRING("SENSORS", lines.row[0]);
  TEST_ASSERT_EQUAL_STRING("Light   123 lx", lines.row[1]);
  TEST_ASSERT_EQUAL_STRING("Probe 31.2C", lines.row[2]);
  TEST_ASSERT_EQUAL_STRING("Moving 120cm e50", lines.row[3]);
  TEST_ASSERT_EQUAL_STRING("Still  85cm e40", lines.row[4]);
  TEST_ASSERT_EQUAL_STRING("Detect 100cm OUT HIGH", lines.row[5]);
  TEST_ASSERT_EQUAL_STRING("Room: DHT22", lines.row[6]);
  TEST_ASSERT_EQUAL_STRING("page 2/3", lines.row[7]);
}

void test_sensors_page_shows_the_radar_out_pin_as_low_and_unknown() {
  StatusData d = sampleData();
  d.page = 1;
  d.radarOutHigh = false;
  TEST_ASSERT_EQUAL_STRING("Detect 100cm OUT LOW", build(d).row[5]);
  d.radarOutKnown = false;
  TEST_ASSERT_EQUAL_STRING("Detect 100cm OUT ?", build(d).row[5]);
}

void test_sensors_page_says_so_when_the_radar_has_no_data() {
  StatusData d = sampleData();
  d.page = 1;
  d.radarStale = true;
  const ScreenLines lines = build(d);
  TEST_ASSERT_EQUAL_STRING("Radar: no data", lines.row[3]);
  TEST_ASSERT_EQUAL_STRING("", lines.row[4]);
  TEST_ASSERT_EQUAL_STRING("", lines.row[5]);
}

void test_sensors_page_shows_dashes_for_missing_light_and_probe() {
  StatusData d = sampleData();
  d.page = 1;
  d.lightValid = false;
  d.probeValid = false;
  const ScreenLines lines = build(d);
  TEST_ASSERT_EQUAL_STRING("Light    -- lx", lines.row[1]);
  TEST_ASSERT_EQUAL_STRING("Probe    --", lines.row[2]);
}

void test_sensors_page_shows_a_question_mark_without_a_room_sensor_name() {
  StatusData d = sampleData();
  d.page = 1;
  d.roomSensorName = nullptr;
  TEST_ASSERT_EQUAL_STRING("Room: ?", build(d).row[6]);
}

// --- Page 3: system ----------------------------------------------------------

void test_system_page_lines() {
  StatusData d = sampleData();
  d.page = 2;
  const ScreenLines lines = build(d);
  TEST_ASSERT_EQUAL_STRING("SYSTEM", lines.row[0]);
  TEST_ASSERT_EQUAL_STRING("FW 0.1.0", lines.row[1]);
  TEST_ASSERT_EQUAL_STRING("Up 3d 04:12", lines.row[2]);
  TEST_ASSERT_EQUAL_STRING("Heap 195 kB", lines.row[3]);
  TEST_ASSERT_EQUAL_STRING("Reset: power-on", lines.row[4]);
  TEST_ASSERT_EQUAL_STRING("In error: none", lines.row[5]);
  TEST_ASSERT_EQUAL_STRING("", lines.row[6]);
  TEST_ASSERT_EQUAL_STRING("page 3/3", lines.row[7]);
}

void test_system_page_with_all_five_errors_fits_on_two_lines() {
  StatusData d = sampleData();
  d.page = 2;
  d.errorMask = kErrorRoom | kErrorLight | kErrorRadar | kErrorProbe | kErrorClock;
  const ScreenLines lines = build(d);
  TEST_ASSERT_EQUAL_STRING("In error: room light", lines.row[5]);
  TEST_ASSERT_EQUAL_STRING("radar probe clock", lines.row[6]);
}

void test_system_page_with_one_error_names_it() {
  StatusData d = sampleData();
  d.page = 2;
  d.errorMask = kErrorProbe;
  const ScreenLines lines = build(d);
  TEST_ASSERT_EQUAL_STRING("In error: probe", lines.row[5]);
  TEST_ASSERT_EQUAL_STRING("", lines.row[6]);
}

void test_system_page_with_two_errors_lists_them_in_bit_order() {
  StatusData d = sampleData();
  d.page = 2;
  d.errorMask = kErrorRadar | kErrorRoom;
  TEST_ASSERT_EQUAL_STRING("In error: room radar", build(d).row[5]);
}

void test_system_page_shows_question_marks_for_missing_texts() {
  StatusData d = sampleData();
  d.page = 2;
  d.firmwareVersion = nullptr;
  d.resetReason = nullptr;
  const ScreenLines lines = build(d);
  TEST_ASSERT_EQUAL_STRING("FW ?", lines.row[1]);
  TEST_ASSERT_EQUAL_STRING("Reset: ?", lines.row[4]);
}

void test_sensor_error_names() {
  TEST_ASSERT_EQUAL_STRING("room", sensorErrorName(0));
  TEST_ASSERT_EQUAL_STRING("light", sensorErrorName(1));
  TEST_ASSERT_EQUAL_STRING("radar", sensorErrorName(2));
  TEST_ASSERT_EQUAL_STRING("probe", sensorErrorName(3));
  TEST_ASSERT_EQUAL_STRING("clock", sensorErrorName(4));
  TEST_ASSERT_EQUAL_STRING("?", sensorErrorName(5));
  TEST_ASSERT_EQUAL_STRING("?", sensorErrorName(255));
}

void test_error_bits_match_the_error_names() {
  TEST_ASSERT_EQUAL_UINT8(5, kErrorBitCount);
  TEST_ASSERT_EQUAL_UINT8(1u << 0, kErrorRoom);
  TEST_ASSERT_EQUAL_UINT8(1u << 1, kErrorLight);
  TEST_ASSERT_EQUAL_UINT8(1u << 2, kErrorRadar);
  TEST_ASSERT_EQUAL_UINT8(1u << 3, kErrorProbe);
  TEST_ASSERT_EQUAL_UINT8(1u << 4, kErrorClock);
}

// --- Notice ------------------------------------------------------------------

void test_notice_wraps_over_the_last_two_lines() {
  StatusData d = sampleData();
  d.notice = "AC control: coming in a later version";
  const ScreenLines lines = build(d);
  TEST_ASSERT_EQUAL_STRING("AC control: coming in", lines.row[6]);
  TEST_ASSERT_EQUAL_STRING("a later version", lines.row[7]);
}

void test_notice_replaces_the_footer_and_the_line_above_it() {
  StatusData d = sampleData();
  d.notice = "AC control: coming in a later version";
  const ScreenLines lines = build(d);
  // The "AC not controlled yet" line and the page footer are gone.
  for (size_t row = 0; row < kScreenRows; row++) {
    TEST_ASSERT_NULL(strstr(lines.row[row], "not controlled"));
    TEST_ASSERT_NULL(strstr(lines.row[row], "page "));
  }
  // The lines above are as before.
  TEST_ASSERT_EQUAL_STRING("AURA        14:32 WIB", lines.row[0]);
  TEST_ASSERT_EQUAL_STRING("Target: moving 1.2m", lines.row[4]);
}

void test_notice_covers_the_last_two_lines_of_every_page() {
  for (uint8_t page = 1; page < kPageCount; page++) {
    StatusData d = sampleData();
    d.page = page;
    d.notice = "Short notice";
    const ScreenLines lines = build(d);
    TEST_ASSERT_EQUAL_STRING("Short notice", lines.row[6]);
    TEST_ASSERT_EQUAL_STRING("", lines.row[7]);
  }
}

void test_notice_does_not_touch_line_5() {
  StatusData d = sampleData();
  d.page = 2;
  d.errorMask = kErrorRoom;
  d.notice = "Short notice";
  TEST_ASSERT_EQUAL_STRING("In error: room", build(d).row[5]);
}

void test_notice_does_not_touch_the_room_state_on_the_home_page() {
  StatusData d = sampleData();
  d.notice = "Short notice";
  TEST_ASSERT_EQUAL_STRING("Room  occupied", build(d).row[5]);
}

void test_notice_longer_than_two_lines_is_cut() {
  StatusData d = sampleData();
  d.notice = "one two three four five six seven eight nine ten eleven twelve thirteen";
  const ScreenLines lines = build(d);
  TEST_ASSERT_EQUAL_STRING("one two three four", lines.row[6]);   // "five" would be column 23
  TEST_ASSERT_EQUAL_STRING("five six seven eight", lines.row[7]);  // "nine" would be column 25
}

void test_word_longer_than_the_screen_is_cut_to_21_characters() {
  StatusData d = sampleData();
  d.notice = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
  TEST_ASSERT_EQUAL_STRING("ABCDEFGHIJKLMNOPQRSTU", build(d).row[6]);
}

// --- Page number and sameScreen ----------------------------------------------

void test_page_number_out_of_range_gives_page_1() {
  const ScreenLines first = build(sampleData());
  const uint8_t outOfRange[] = {3, 4, 100, 255};
  for (const uint8_t page : outOfRange) {
    StatusData d = sampleData();
    d.page = page;
    const ScreenLines lines = build(d);
    TEST_ASSERT_TRUE(sameScreen(first, lines));
    TEST_ASSERT_EQUAL_STRING("page 1/3", lines.row[7]);
  }
}

void test_same_values_give_the_same_screen() {
  TEST_ASSERT_TRUE(sameScreen(build(sampleData()), build(sampleData())));
}

void test_same_screen_detects_a_one_minute_change() {
  StatusData a = sampleData();
  StatusData b = sampleData();
  b.wibMinute = a.wibMinute + 1;
  TEST_ASSERT_FALSE(sameScreen(build(a), build(b)));
}

void test_same_screen_detects_a_change_on_another_page() {
  StatusData a = sampleData();
  StatusData b = sampleData();
  a.page = 1;
  b.page = 1;
  b.luxTenths = a.luxTenths + 10;  // 123 lx becomes 124 lx
  TEST_ASSERT_FALSE(sameScreen(build(a), build(b)));
}

void test_same_screen_detects_a_change_of_the_room_state() {
  StatusData a = sampleData();
  StatusData b = sampleData();
  b.presenceState = 2;
  b.presenceSecondsLeft = 840;
  TEST_ASSERT_FALSE(sameScreen(build(a), build(b)));
}

void test_pages_are_different_screens() {
  StatusData a = sampleData();
  StatusData b = sampleData();
  b.page = 1;
  TEST_ASSERT_FALSE(sameScreen(build(a), build(b)));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_screen_is_21_columns_by_8_rows_with_3_pages);
  RUN_TEST(test_every_line_of_every_page_fits_21_characters);
  RUN_TEST(test_every_line_of_every_page_fits_21_characters_with_maximum_values);
  RUN_TEST(test_every_line_fits_21_characters_with_a_long_notice);
  RUN_TEST(test_every_line_fits_21_characters_with_nothing_known);
  RUN_TEST(test_longest_home_target_line_uses_exactly_21_characters);
  RUN_TEST(test_sensors_page_moving_and_still_lines_fit_with_maximum_values);
  RUN_TEST(test_home_line_0_is_exactly_the_name_and_the_wib_time);
  RUN_TEST(test_home_line_0_shows_dashes_when_the_time_is_not_known);
  RUN_TEST(test_home_shows_temperature_humidity_and_radar);
  RUN_TEST(test_home_shows_dashes_when_the_room_sensor_has_no_value);
  RUN_TEST(test_home_shows_that_the_radar_has_no_recent_report);
  RUN_TEST(test_home_shows_none_when_the_radar_sees_no_target);
  RUN_TEST(test_home_line_6_shows_the_ac_power_and_the_auto_setting);
  RUN_TEST(test_home_line_6_while_learning_asks_to_press_a_button_of_the_remote);
  RUN_TEST(test_home_line_6_does_not_say_not_controlled_any_more);
  RUN_TEST(test_home_line_6_with_nothing_known_is_the_unknown_power_line);
  RUN_TEST(test_the_ac_line_is_only_on_the_home_page);
  RUN_TEST(test_a_notice_replaces_the_ac_line);
  RUN_TEST(test_same_screen_detects_a_change_of_the_ac_power);
  RUN_TEST(test_every_home_line_fits_with_every_ac_state);
  RUN_TEST(test_home_footer_is_page_1_of_3);
  RUN_TEST(test_home_line_1_shows_the_network_line);
  RUN_TEST(test_home_line_1_for_each_network_state);
  RUN_TEST(test_home_keeps_the_other_lines_with_the_network_line);
  RUN_TEST(test_the_network_line_is_only_on_the_home_page);
  RUN_TEST(test_a_notice_does_not_cover_the_network_line);
  RUN_TEST(test_same_screen_detects_a_change_of_the_network_state);
  RUN_TEST(test_every_line_fits_with_every_network_state);
  RUN_TEST(test_setup_page_shows_the_hotspot_the_password_and_where_to_go);
  RUN_TEST(test_setup_page_address_is_the_one_of_the_hotspot);
  RUN_TEST(test_setup_page_replaces_every_page);
  RUN_TEST(test_setup_page_is_not_covered_by_a_notice);
  RUN_TEST(test_setup_page_minutes_left_are_rounded_up);
  RUN_TEST(test_setup_page_with_no_time_left_says_closing);
  RUN_TEST(test_setup_page_huge_time_left_does_not_overflow);
  RUN_TEST(test_setup_page_without_a_name_or_password_shows_question_marks);
  RUN_TEST(test_setup_page_lines_fit_with_texts_that_are_too_long);
  RUN_TEST(test_setup_page_changes_the_screen_once_a_minute_not_every_second);
  RUN_TEST(test_the_setup_page_is_a_different_screen_than_the_home_page);
  RUN_TEST(test_the_setup_page_is_not_built_when_setup_is_not_active);
  RUN_TEST(test_home_line_5_shows_the_room_state);
  RUN_TEST(test_home_line_5_for_each_presence_state);
  RUN_TEST(test_home_line_5_for_an_invalid_presence_state_is_a_question_mark);
  RUN_TEST(test_home_line_5_shows_out_when_the_radar_uart_is_lost);
  RUN_TEST(test_home_line_5_longest_text_is_cut_to_21_characters);
  RUN_TEST(test_home_keeps_the_target_line_and_the_ac_line_with_the_room_state);
  RUN_TEST(test_the_room_state_is_not_shown_on_the_other_pages);
  RUN_TEST(test_sensors_page_lines);
  RUN_TEST(test_sensors_page_shows_the_radar_out_pin_as_low_and_unknown);
  RUN_TEST(test_sensors_page_says_so_when_the_radar_has_no_data);
  RUN_TEST(test_sensors_page_shows_dashes_for_missing_light_and_probe);
  RUN_TEST(test_sensors_page_shows_a_question_mark_without_a_room_sensor_name);
  RUN_TEST(test_system_page_lines);
  RUN_TEST(test_system_page_with_all_five_errors_fits_on_two_lines);
  RUN_TEST(test_system_page_with_one_error_names_it);
  RUN_TEST(test_system_page_with_two_errors_lists_them_in_bit_order);
  RUN_TEST(test_system_page_shows_question_marks_for_missing_texts);
  RUN_TEST(test_sensor_error_names);
  RUN_TEST(test_error_bits_match_the_error_names);
  RUN_TEST(test_notice_wraps_over_the_last_two_lines);
  RUN_TEST(test_notice_replaces_the_footer_and_the_line_above_it);
  RUN_TEST(test_notice_covers_the_last_two_lines_of_every_page);
  RUN_TEST(test_notice_does_not_touch_line_5);
  RUN_TEST(test_notice_does_not_touch_the_room_state_on_the_home_page);
  RUN_TEST(test_notice_longer_than_two_lines_is_cut);
  RUN_TEST(test_word_longer_than_the_screen_is_cut_to_21_characters);
  RUN_TEST(test_page_number_out_of_range_gives_page_1);
  RUN_TEST(test_same_values_give_the_same_screen);
  RUN_TEST(test_same_screen_detects_a_one_minute_change);
  RUN_TEST(test_same_screen_detects_a_change_on_another_page);
  RUN_TEST(test_same_screen_detects_a_change_of_the_room_state);
  RUN_TEST(test_pages_are_different_screens);
  return UNITY_END();
}
