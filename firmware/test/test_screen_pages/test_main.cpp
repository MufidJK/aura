// Unit tests of the OLED layout (lib/aura_ui/screen_pages.cpp). Run on the computer:
// pio test -e native
//
// buildScreen() turns plain values into a list of texts with a position and a size. The
// helper build() runs one generic check on EVERY screen of these tests: each text ends
// inside 128 x 64 pixels, and no two texts overlap.

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <unity.h>

#include "safety_gate.h"
#include "screen_pages.h"

// Unity looks for these two by their C names.
extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

namespace {

// Ordinary values, page 1.
StatusData sampleData(uint8_t page = kPageRoom) {
  StatusData d = {};
  d.page = page;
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
  d.probeTenthsC = 123;
  d.radarTargetState = 3;  // moving and still
  d.radarMovingCm = 120;
  d.radarMovingEnergy = 45;
  d.radarStillCm = 80;
  d.radarStillEnergy = 60;
  d.radarDetectionCm = 100;
  d.radarOutKnown = true;
  d.radarOutHigh = true;
  d.presenceState = 1;  // occupied
  d.acPower = 2;        // on
  d.acAutoEnabled = true;
  d.settings = {true, 15UL * 60000UL, false, false};
  d.net = {true, true, true, true};
  d.firmwareVersion = "0.1.0-dev";
  d.uptimeSeconds = 274320;  // 3d 04:12
  d.freeHeapBytes = 200000;
  d.resetReason = "power-on";
  return d;
}

// The largest value of everything, and texts that are far too long.
StatusData maxData(uint8_t page) {
  StatusData d = sampleData(page);
  d.wibHour = 23;
  d.wibMinute = 59;
  d.temperatureTenthsC = 999;
  d.humidityPct = 100;
  d.roomSensorName = "A-ROOM-SENSOR-NAME-THAT-IS-MUCH-TOO-LONG";
  d.luxTenths = INT32_MAX;
  d.probeTenthsC = 999;
  d.radarMovingCm = 65535;
  d.radarMovingEnergy = 255;
  d.radarStillCm = 65535;
  d.radarStillEnergy = 255;
  d.radarDetectionCm = 65535;
  d.presenceState = 2;
  d.presenceSecondsLeft = UINT32_MAX;
  d.presenceDegraded = true;
  d.settings.emptyTimeoutMs = UINT32_MAX;
  d.firmwareVersion = "A-FIRMWARE-VERSION-THAT-IS-MUCH-TOO-LONG";
  d.uptimeSeconds = UINT32_MAX;
  d.freeHeapBytes = UINT32_MAX;
  d.resetReason = "A-RESET-REASON-THAT-IS-MUCH-TOO-LONG";
  d.errorMask = (1u << kErrorBitCount) - 1;  // all five errors
  return d;
}

int rightOf(const ScreenItem &item) {
  return item.x + static_cast<int>(strlen(item.text)) * kCharWidth * item.size;
}
int bottomOf(const ScreenItem &item) { return item.y + kCharHeight * item.size; }

// THE generic check, for every screen that a test builds.
void assertLayoutIsGood(const ScreenLayout &layout) {
  TEST_ASSERT_TRUE(layout.count > 0);
  TEST_ASSERT_TRUE(layout.count <= kMaxScreenItems);
  for (size_t i = 0; i < layout.count; i++) {
    const ScreenItem &a = layout.items[i];
    TEST_ASSERT_TRUE(a.size >= 1 && a.size <= 3);
    TEST_ASSERT_TRUE(strlen(a.text) > 0);
    TEST_ASSERT_TRUE(rightOf(a) <= kScreenWidth);
    TEST_ASSERT_TRUE(bottomOf(a) <= kScreenHeight);
    for (size_t j = i + 1; j < layout.count; j++) {
      const ScreenItem &b = layout.items[j];
      const bool apart = rightOf(a) <= b.x || rightOf(b) <= a.x || bottomOf(a) <= b.y ||
                         bottomOf(b) <= a.y;
      TEST_ASSERT_TRUE(apart);
    }
  }
}

ScreenLayout build(const StatusData &data) {
  ScreenLayout layout = {};
  layout.count = 200;  // buildScreen() must not depend on what was there
  for (ScreenItem &item : layout.items) item = {99, 99, 9, "old text"};
  buildScreen(data, layout);
  assertLayoutIsGood(layout);
  return layout;
}

const ScreenItem *find(const ScreenLayout &layout, const char *text) {
  for (size_t i = 0; i < layout.count; i++) {
    if (strcmp(layout.items[i].text, text) == 0) return &layout.items[i];
  }
  return nullptr;
}

// The text is on the screen, whole, at this place and size.
void assertText(const ScreenLayout &layout, const char *text, int x, int y, int size) {
  const ScreenItem *item = find(layout, text);
  TEST_ASSERT_NOT_NULL_MESSAGE(item, text);
  TEST_ASSERT_EQUAL_INT(x, item->x);
  TEST_ASSERT_EQUAL_INT(y, item->y);
  TEST_ASSERT_EQUAL_INT(size, item->size);
}

void assertNoText(const ScreenLayout &layout, const char *part) {
  for (size_t i = 0; i < layout.count; i++) {
    TEST_ASSERT_NULL(strstr(layout.items[i].text, part));
  }
}

// All lines of a notice, joined with one space, are the whole notice.
void assertNotice(const char *notice, int size) {
  StatusData d = sampleData();
  d.notice = notice;
  const ScreenLayout layout = build(d);
  char joined[200] = {};
  size_t length = 0;
  for (size_t i = 0; i < layout.count; i++) {
    TEST_ASSERT_EQUAL_INT(size, layout.items[i].size);
    if (i > 0) joined[length++] = ' ';
    for (const char *p = layout.items[i].text; *p != '\0'; p++) joined[length++] = *p;
  }
  TEST_ASSERT_EQUAL_STRING(notice, joined);
}

StatusData setupData() {
  StatusData d = sampleData();
  d.setupActive = true;
  d.setupApName = "AURA-Setup-A1B2";
  d.setupPassword = "k3mP9QwT2z";
  d.setupSecondsLeft = 300;
  return d;
}

StatusData menuData(MenuScreen screen, MenuItem item) {
  StatusData d = sampleData();
  d.menuScreen = screen;
  d.menuItem = item;
  return d;
}

}  // namespace

// --- Every page --------------------------------------------------------------------

void test_every_page_has_its_title_and_the_time_at_the_top() {
  const char *const titles[] = {"ROOM", "PRESENCE", "RADAR", "AC", "LIGHT / AIR", "NETWORK", "SYSTEM"};
  for (uint8_t page = 0; page < kPageCount; page++) {
    const ScreenLayout layout = build(sampleData(page));
    assertText(layout, titles[page], 0, 0, 1);
    assertText(layout, "14:32", 98, 0, 1);
  }
}

void test_the_time_is_dashes_when_the_clock_is_not_set() {
  for (uint8_t page = 0; page < kPageCount; page++) {
    StatusData d = sampleData(page);
    d.timeValid = false;
    assertText(build(d), "--:--", 98, 0, 1);
  }
}

void test_every_page_fits_with_maximum_values() {
  for (uint8_t page = 0; page < kPageCount; page++) build(maxData(page));
}

void test_every_page_fits_with_nothing_known() {
  for (uint8_t page = 0; page < kPageCount; page++) {
    StatusData d = {};
    d.page = page;
    build(d);
  }
}

void test_page_number_out_of_range_gives_page_1() {
  const uint8_t outOfRange[] = {7, 8, 100, 255};
  for (const uint8_t page : outOfRange) {
    TEST_ASSERT_TRUE(sameScreen(build(sampleData(0)), build(sampleData(page))));
  }
}

// --- 1 ROOM ----------------------------------------------------------------------------

void test_room_page() {
  const ScreenLayout layout = build(sampleData());
  assertText(layout, "27.4C", 0, 12, 3);
  assertText(layout, "Humid 65%", 0, 44, 2);
}

void test_room_page_with_extreme_values() {
  StatusData d = sampleData();
  d.temperatureTenthsC = -99;
  d.humidityPct = 100;
  const ScreenLayout layout = build(d);
  assertText(layout, "-9.9C", 0, 12, 3);
  assertText(layout, "Humid 100%", 0, 44, 2);
}

void test_room_page_without_a_value_shows_dashes() {
  StatusData d = sampleData();
  d.roomValid = false;
  const ScreenLayout layout = build(d);
  assertText(layout, "--.-C", 0, 12, 3);
  assertText(layout, "Humid --%", 0, 44, 2);
}

// --- 2 PRESENCE --------------------------------------------------------------------------

void test_presence_page_for_each_state() {
  const char *const names[] = {"UNKNOWN", "OCCUPIED", "LEAVING", "EMPTY", "UNKNOWN"};
  for (uint8_t state = 0; state < 5; state++) {
    StatusData d = sampleData(kPagePresence);
    d.presenceState = state;
    assertText(build(d), names[state], 0, 14, 2);
  }
}

void test_presence_page_shows_the_minutes_left_while_leaving_rounded_up() {
  StatusData d = sampleData(kPagePresence);
  d.presenceState = 2;
  d.presenceSecondsLeft = 781;
  assertText(build(d), "14m left", 0, 34, 2);
  d.presenceSecondsLeft = 780;
  assertText(build(d), "13m left", 0, 34, 2);
  d.presenceSecondsLeft = 0;
  assertText(build(d), "1m left", 0, 34, 2);
  d.presenceSecondsLeft = 7200;
  assertText(build(d), "120m left", 0, 34, 2);
}

void test_presence_page_shows_the_distance_of_the_target() {
  StatusData d = sampleData(kPagePresence);
  d.radarTargetState = 1;
  assertText(build(d), "1.2 m", 0, 34, 2);  // the moving one
  d.radarTargetState = 2;
  assertText(build(d), "0.8 m", 0, 34, 2);  // the still one
  d.radarTargetState = 3;
  assertText(build(d), "1.0 m", 0, 34, 2);  // the detection distance
  d.radarDetectionCm = 600;
  assertText(build(d), "6.0 m", 0, 34, 2);
}

void test_presence_page_shows_no_distance_without_a_target_or_a_recent_report() {
  StatusData d = sampleData(kPagePresence);
  d.radarTargetState = 0;
  TEST_ASSERT_EQUAL_UINT8(3, build(d).count);  // the title, the time, and the state
  d.radarTargetState = 1;
  d.radarStale = true;
  TEST_ASSERT_EQUAL_UINT8(3, build(d).count);
}

void test_presence_page_says_when_only_the_out_pin_is_used() {
  StatusData d = sampleData(kPagePresence);
  assertNoText(build(d), "OUT");
  d.presenceDegraded = true;
  d.radarStale = true;
  assertText(build(d), "OUT pin only", 0, 55, 1);
}

// --- 3 RADAR ----------------------------------------------------------------------------

void test_radar_page() {
  const ScreenLayout layout = build(sampleData(kPageRadar));
  assertText(layout, "Move 1.2m", 0, 14, 2);
  assertText(layout, "Still 0.8m", 0, 34, 2);
  assertText(layout, "E 45/60 OUT HIGH", 0, 55, 1);
}

void test_radar_page_shows_dashes_for_the_kind_that_is_not_there() {
  StatusData d = sampleData(kPageRadar);
  d.radarTargetState = 0;
  assertText(build(d), "Move --", 0, 14, 2);
  assertText(build(d), "Still --", 0, 34, 2);
  d.radarTargetState = 1;
  assertText(build(d), "Move 1.2m", 0, 14, 2);
  assertText(build(d), "Still --", 0, 34, 2);
  d.radarTargetState = 2;
  assertText(build(d), "Move --", 0, 14, 2);
  assertText(build(d), "Still 0.8m", 0, 34, 2);
}

void test_radar_page_at_the_far_end() {
  StatusData d = sampleData(kPageRadar);
  d.radarMovingCm = 600;
  d.radarStillCm = 600;
  const ScreenLayout layout = build(d);
  assertText(layout, "Move 6.0m", 0, 14, 2);
  assertText(layout, "Still 6.0m", 0, 34, 2);
}

void test_radar_page_an_impossible_distance_looks_missing() {
  StatusData d = sampleData(kPageRadar);
  d.radarMovingCm = 994;  // the last one that has room: 9.9 m
  d.radarStillCm = 995;
  const ScreenLayout layout = build(d);
  assertText(layout, "Move 9.9m", 0, 14, 2);
  assertText(layout, "Still --", 0, 34, 2);
}

void test_radar_page_shows_the_out_pin_as_low_and_unknown() {
  StatusData d = sampleData(kPageRadar);
  d.radarOutHigh = false;
  assertText(build(d), "E 45/60 OUT LOW", 0, 55, 1);
  d.radarOutKnown = false;
  assertText(build(d), "E 45/60 OUT ?", 0, 55, 1);
}

void test_radar_page_without_recent_reports_shows_no_old_value() {
  StatusData d = sampleData(kPageRadar);
  d.radarStale = true;
  const ScreenLayout layout = build(d);
  assertText(layout, "NO DATA", 0, 14, 2);
  assertText(layout, "E --/-- OUT HIGH", 0, 55, 1);  // the pin is read directly
  assertNoText(layout, "Move");
  assertNoText(layout, "45");
}

void test_radar_page_with_an_unknown_target_state_is_no_data() {
  StatusData d = sampleData(kPageRadar);
  d.radarTargetState = 4;
  assertText(build(d), "NO DATA", 0, 14, 2);
}

// --- 4 AC -------------------------------------------------------------------------------

void test_ac_page_for_each_power_state() {
  const char *const names[] = {"?", "OFF", "ON", "?"};
  for (uint8_t power = 0; power < 4; power++) {
    StatusData d = sampleData(kPageAc);
    d.acPower = power;
    assertText(build(d), names[power], 0, 12, 3);
  }
}

void test_ac_page_shows_the_auto_setting() {
  StatusData d = sampleData(kPageAc);
  assertText(build(d), "Auto on", 0, 44, 2);
  d.acAutoEnabled = false;
  assertText(build(d), "Auto off", 0, 44, 2);
}

void test_ac_page_while_learning_asks_for_the_remote() {
  StatusData d = sampleData(kPageAc);
  d.acLearning = true;
  const ScreenLayout layout = build(d);
  assertText(layout, "LEARN", 0, 12, 2);
  assertText(layout, "press the", 0, 30, 2);
  assertText(layout, "remote", 0, 47, 2);
  assertNoText(layout, "Auto");
}

// --- 5 LIGHT / AIR ------------------------------------------------------------------------

void test_light_page() {
  const ScreenLayout layout = build(sampleData(kPageLightAir));
  assertText(layout, "123 lx", 0, 14, 2);
  assertText(layout, "Out 12.3C", 0, 34, 2);
}

void test_light_page_with_extreme_values() {
  StatusData d = sampleData(kPageLightAir);
  d.luxTenths = 999990;
  d.probeTenthsC = -99;
  const ScreenLayout layout = build(d);
  assertText(layout, "99999 lx", 0, 14, 2);
  assertText(layout, "Out -9.9C", 0, 34, 2);
}

void test_light_page_without_values_shows_dashes() {
  StatusData d = sampleData(kPageLightAir);
  d.lightValid = false;
  d.probeValid = false;
  const ScreenLayout layout = build(d);
  assertText(layout, "-- lx", 0, 14, 2);
  assertText(layout, "Out --", 0, 34, 2);
}

// --- 6 NETWORK ----------------------------------------------------------------------------

void test_network_page() {
  const ScreenLayout layout = build(sampleData(kPageNetwork));
  assertText(layout, "WiFi ok", 0, 14, 2);
  assertText(layout, "MQTT ok", 0, 34, 2);
  assertText(layout, "net: online", 0, 55, 1);
}

void test_network_page_without_the_broker() {
  StatusData d = sampleData(kPageNetwork);
  d.net.mqttUp = false;
  const ScreenLayout layout = build(d);
  assertText(layout, "WiFi ok", 0, 14, 2);
  assertText(layout, "MQTT --", 0, 34, 2);
  assertText(layout, "net: wifi, no mqtt", 0, 55, 1);
}

void test_network_page_without_wifi_never_says_mqtt_ok() {
  StatusData d = sampleData(kPageNetwork);
  d.net.wifiUp = false;  // the MQTT client has not noticed yet
  const ScreenLayout layout = build(d);
  assertText(layout, "WiFi --", 0, 14, 2);
  assertText(layout, "MQTT --", 0, 34, 2);
  assertText(layout, "net: no wifi", 0, 55, 1);
}

void test_network_page_fits_with_every_network_state() {
  for (int mask = 0; mask < 64; mask++) {
    StatusData d = sampleData(kPageNetwork);
    d.net = {(mask & 1) != 0, (mask & 2) != 0,  (mask & 4) != 0,
             (mask & 8) != 0, (mask & 16) != 0, (mask & 32) != 0};
    build(d);
  }
}

// --- 7 SYSTEM -----------------------------------------------------------------------------

void test_system_page() {
  const ScreenLayout layout = build(sampleData(kPageSystem));
  assertText(layout, "FW 0.1.0-dev", 0, 8, 1);
  assertText(layout, "Up 3d 04:12", 0, 16, 1);
  assertText(layout, "Heap 195 kB", 0, 24, 1);
  assertText(layout, "Reset: power-on", 0, 32, 1);
  assertText(layout, "Room: DHT22", 0, 40, 1);
  assertText(layout, "In error: none", 0, 48, 1);
}

void test_system_page_with_all_five_errors_uses_two_lines() {
  StatusData d = sampleData(kPageSystem);
  d.errorMask = (1u << kErrorBitCount) - 1;
  const ScreenLayout layout = build(d);
  assertText(layout, "In error: room light", 0, 48, 1);
  assertText(layout, "radar probe clock", 0, 56, 1);
}

void test_system_page_with_two_errors_lists_them_in_bit_order() {
  StatusData d = sampleData(kPageSystem);
  d.errorMask = kErrorRadar | kErrorRoom;
  assertText(build(d), "In error: room radar", 0, 48, 1);
}

void test_system_page_shows_question_marks_for_missing_texts() {
  StatusData d = sampleData(kPageSystem);
  d.firmwareVersion = nullptr;
  d.resetReason = nullptr;
  d.roomSensorName = nullptr;
  const ScreenLayout layout = build(d);
  assertText(layout, "FW ?", 0, 8, 1);
  assertText(layout, "Reset: ?", 0, 32, 1);
  assertText(layout, "Room: ?", 0, 40, 1);
}

void test_sensor_error_names_match_the_bits() {
  TEST_ASSERT_EQUAL_UINT8(5, kErrorBitCount);
  TEST_ASSERT_EQUAL_UINT8(1u << 0, kErrorRoom);
  TEST_ASSERT_EQUAL_UINT8(1u << 1, kErrorLight);
  TEST_ASSERT_EQUAL_UINT8(1u << 2, kErrorRadar);
  TEST_ASSERT_EQUAL_UINT8(1u << 3, kErrorProbe);
  TEST_ASSERT_EQUAL_UINT8(1u << 4, kErrorClock);
  TEST_ASSERT_EQUAL_STRING("room", sensorErrorName(0));
  TEST_ASSERT_EQUAL_STRING("light", sensorErrorName(1));
  TEST_ASSERT_EQUAL_STRING("radar", sensorErrorName(2));
  TEST_ASSERT_EQUAL_STRING("probe", sensorErrorName(3));
  TEST_ASSERT_EQUAL_STRING("clock", sensorErrorName(4));
  TEST_ASSERT_EQUAL_STRING("?", sensorErrorName(5));
}

// --- Notices --------------------------------------------------------------------------------

void test_a_notice_takes_the_whole_screen_at_size_2() {
  StatusData d = sampleData();
  d.notice = "AC off: sent";
  const ScreenLayout layout = build(d);
  TEST_ASSERT_EQUAL_UINT8(2, layout.count);
  assertText(layout, "AC off:", 0, 0, 2);
  assertText(layout, "sent", 0, 16, 2);
}

void test_a_refusal_shows_the_whole_remaining_time() {
  StatusData d = sampleData();
  d.notice = "AC on refused: wait 2m 40s";
  const ScreenLayout layout = build(d);
  assertText(layout, "AC on", 0, 0, 2);
  assertText(layout, "refused:", 0, 16, 2);
  assertText(layout, "wait 2m", 0, 32, 2);
  assertText(layout, "40s", 0, 48, 2);
}

void test_every_waiting_time_of_a_refusal_fits_at_size_2() {
  // The texts of showAcNotice() in src/app/main.cpp, for every second of the 3 minutes.
  for (unsigned seconds = 1; seconds <= 180; seconds++) {
    char notice[48] = {};
    if (seconds >= 60) {
      snprintf(notice, sizeof(notice), "AC off refused: wait %um %02us", seconds / 60, seconds % 60);
    } else {
      snprintf(notice, sizeof(notice), "AC off refused: wait %us", seconds);
    }
    assertNotice(notice, 2);
  }
}

void test_every_other_refusal_is_shown_whole() {
  for (uint8_t i = 0; i <= static_cast<uint8_t>(GateVerdict::RefusedOffCodeNotReal); i++) {
    const GateVerdict verdict = static_cast<GateVerdict>(i);
    char notice[48] = {};
    snprintf(notice, sizeof(notice), "AC off refused: %s", gateVerdictText(verdict));
    const bool tooLong = verdict == GateVerdict::RefusedOffCodeNotReal ||
                         verdict == GateVerdict::RefusedAutomationOn;
    assertNotice(notice, tooLong ? 1 : 2);
  }
}

void test_the_wifi_notice_fits_at_size_2() { assertNotice("WiFi saved: connecting", 2); }

void test_a_notice_that_does_not_fit_uses_size_1() {
  StatusData d = sampleData();
  d.notice = "AC off refused: off code not a real off";
  const ScreenLayout layout = build(d);
  assertText(layout, "AC off refused: off", 0, 0, 1);
  assertText(layout, "code not a real off", 0, 8, 1);
}

void test_a_word_longer_than_a_large_line_uses_size_1() {
  assertNotice("ABCDEFGHIJ", 2);
  assertNotice("ABCDEFGHIJK", 1);
}

void test_a_word_longer_than_the_screen_goes_on_in_the_next_line() {
  StatusData d = sampleData();
  d.notice = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
  const ScreenLayout layout = build(d);
  assertText(layout, "ABCDEFGHIJKLMNOPQRSTU", 0, 0, 1);
  assertText(layout, "VWXYZ", 0, 8, 1);
}

void test_a_notice_longer_than_the_screen_still_fits() {
  StatusData d = sampleData();
  d.notice =
      "one two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen "
      "sixteen seventeen eighteen nineteen twenty one two three four five six seven eight nine "
      "ten eleven twelve thirteen fourteen";
  TEST_ASSERT_EQUAL_UINT8(8, build(d).count);
}

void test_a_notice_covers_every_page_and_the_menu() {
  StatusData d = sampleData();
  d.notice = "AC off: sent";
  const ScreenLayout expected = build(d);
  for (uint8_t page = 0; page < kPageCount; page++) {
    d.page = page;
    TEST_ASSERT_TRUE(sameScreen(expected, build(d)));
  }
  d.menuScreen = MenuScreen::Setting;
  TEST_ASSERT_TRUE(sameScreen(expected, build(d)));
}

// --- The settings menu -------------------------------------------------------------------------

void test_menu_list() {
  const ScreenLayout layout = build(menuData(MenuScreen::List, MenuItem::EmptyTime));
  assertText(layout, "SETTINGS 2/4", 0, 0, 1);
  assertText(layout, "14:32", 98, 0, 1);
  assertText(layout, "Empty time", 0, 11, 2);
  assertText(layout, "15 min", 0, 29, 2);
  assertText(layout, "1:next 1 hold:edit", 0, 48, 1);
  assertText(layout, "2:exit", 0, 56, 1);
}

void test_menu_with_one_setting_open_marks_the_value() {
  const ScreenLayout layout = build(menuData(MenuScreen::Setting, MenuItem::EmptyTime));
  assertText(layout, "SETTINGS 2/4", 0, 0, 1);
  assertText(layout, "Empty time", 0, 11, 2);
  assertText(layout, "> 15 min", 0, 29, 2);
  assertText(layout, "1:change", 0, 48, 1);
  assertText(layout, "2:back", 0, 56, 1);
}

void test_menu_names_and_values_of_every_setting() {
  const char *const titles[] = {"SETTINGS 1/4", "SETTINGS 2/4", "SETTINGS 3/4", "SETTINGS 4/4"};
  const char *const values[] = {"ON", "15 min", "OFF", "5 s"};
  const char *const marked[] = {"> ON", "> 15 min", "> OFF", "> 5 s"};
  for (uint8_t i = 0; i < kMenuItemCount; i++) {
    const MenuItem item = static_cast<MenuItem>(i);
    const ScreenLayout list = build(menuData(MenuScreen::List, item));
    assertText(list, titles[i], 0, 0, 1);
    assertText(list, settingName(item), 0, 11, 2);
    assertText(list, values[i], 0, 29, 2);
    assertText(build(menuData(MenuScreen::Setting, item)), marked[i], 0, 29, 2);
  }
}

void test_menu_shows_a_value_that_changed_from_outside() {
  StatusData d = menuData(MenuScreen::Setting, MenuItem::EmptyTime);
  const ScreenLayout before = build(d);
  d.settings.emptyTimeoutMs = 7199000;
  const ScreenLayout after = build(d);
  TEST_ASSERT_FALSE(sameScreen(before, after));
  assertText(after, "> 7199 s", 0, 29, 2);
}

void test_menu_fits_with_every_setting_and_extreme_values() {
  for (uint8_t i = 0; i < kMenuItemCount; i++) {
    StatusData d = maxData(kPageRoom);
    d.menuItem = static_cast<MenuItem>(i);
    d.menuScreen = MenuScreen::List;
    build(d);
    d.menuScreen = MenuScreen::Setting;
    build(d);
  }
}

void test_the_menu_covers_the_page() {
  assertNoText(build(menuData(MenuScreen::List, MenuItem::AutoOff)), "27.4C");
}

// --- The setup page ----------------------------------------------------------------------------

void test_setup_page() {
  const ScreenLayout layout = build(setupData());
  TEST_ASSERT_EQUAL_UINT8(8, layout.count);
  assertText(layout, "WIFI SETUP", 0, 0, 1);
  assertText(layout, "Join this WiFi:", 0, 8, 1);
  assertText(layout, "AURA-Setup-A1B2", 0, 16, 1);
  assertText(layout, "Pass: k3mP9QwT2z", 0, 24, 1);
  assertText(layout, "Open the page on your", 0, 32, 1);
  assertText(layout, "phone: 192.168.4.1", 0, 40, 1);
  assertText(layout, "Closes in 5 min", 0, 48, 1);
  assertText(layout, "Hold btn 2: cancel", 0, 56, 1);
  TEST_ASSERT_EQUAL_STRING("192.168.4.1", kSetupPageAddress);
}

void test_setup_page_has_priority_over_everything() {
  const ScreenLayout expected = build(setupData());
  for (uint8_t page = 0; page < kPageCount; page++) {
    StatusData d = setupData();
    d.page = page;
    d.notice = "AC off: sent";
    d.menuScreen = MenuScreen::List;
    TEST_ASSERT_TRUE(sameScreen(expected, build(d)));
  }
}

void test_setup_page_minutes_left_are_rounded_up() {
  StatusData d = setupData();
  d.setupSecondsLeft = 241;
  assertText(build(d), "Closes in 5 min", 0, 48, 1);
  d.setupSecondsLeft = 240;
  assertText(build(d), "Closes in 4 min", 0, 48, 1);
  d.setupSecondsLeft = 1;
  assertText(build(d), "Closes in 1 min", 0, 48, 1);
  d.setupSecondsLeft = 0;
  assertText(build(d), "Closing...", 0, 48, 1);
}

void test_setup_page_changes_once_a_minute_not_every_second() {
  StatusData d = setupData();
  d.setupSecondsLeft = 299;
  const ScreenLayout before = build(d);
  d.setupSecondsLeft = 250;
  TEST_ASSERT_TRUE(sameScreen(before, build(d)));
}

void test_setup_page_without_a_name_or_password_shows_question_marks() {
  StatusData d = setupData();
  d.setupApName = nullptr;
  d.setupPassword = nullptr;
  const ScreenLayout layout = build(d);
  assertText(layout, "?", 0, 16, 1);
  assertText(layout, "Pass: ?", 0, 24, 1);
}

void test_setup_page_fits_with_values_that_are_too_long() {
  StatusData d = setupData();
  d.setupApName = "AN-ACCESS-POINT-NAME-THAT-IS-MUCH-TOO-LONG";
  d.setupPassword = "A-PASSWORD-THAT-IS-MUCH-TOO-LONG";
  d.setupSecondsLeft = UINT32_MAX;
  build(d);
}

void test_the_password_is_not_on_the_screen_when_the_hotspot_is_closed() {
  StatusData d = setupData();
  d.setupActive = false;
  assertNoText(build(d), "k3mP9QwT2z");
  assertText(build(d), "ROOM", 0, 0, 1);
}

// --- sameScreen ----------------------------------------------------------------------------------

void test_same_values_give_the_same_screen() {
  TEST_ASSERT_TRUE(sameScreen(build(sampleData()), build(sampleData())));
}

void test_same_screen_detects_a_change_of_text_position_size_and_count() {
  const ScreenLayout a = build(sampleData());
  ScreenLayout b = a;
  b.items[1].text[0] = 'x';
  TEST_ASSERT_FALSE(sameScreen(a, b));
  b = a;
  b.items[1].x++;
  TEST_ASSERT_FALSE(sameScreen(a, b));
  b = a;
  b.items[1].y++;
  TEST_ASSERT_FALSE(sameScreen(a, b));
  b = a;
  b.items[1].size++;
  TEST_ASSERT_FALSE(sameScreen(a, b));
  b = a;
  b.count--;
  TEST_ASSERT_FALSE(sameScreen(a, b));
}

void test_pages_are_different_screens() {
  for (uint8_t page = 1; page < kPageCount; page++) {
    TEST_ASSERT_FALSE(sameScreen(build(sampleData(0)), build(sampleData(page))));
  }
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_every_page_has_its_title_and_the_time_at_the_top);
  RUN_TEST(test_the_time_is_dashes_when_the_clock_is_not_set);
  RUN_TEST(test_every_page_fits_with_maximum_values);
  RUN_TEST(test_every_page_fits_with_nothing_known);
  RUN_TEST(test_page_number_out_of_range_gives_page_1);
  RUN_TEST(test_room_page);
  RUN_TEST(test_room_page_with_extreme_values);
  RUN_TEST(test_room_page_without_a_value_shows_dashes);
  RUN_TEST(test_presence_page_for_each_state);
  RUN_TEST(test_presence_page_shows_the_minutes_left_while_leaving_rounded_up);
  RUN_TEST(test_presence_page_shows_the_distance_of_the_target);
  RUN_TEST(test_presence_page_shows_no_distance_without_a_target_or_a_recent_report);
  RUN_TEST(test_presence_page_says_when_only_the_out_pin_is_used);
  RUN_TEST(test_radar_page);
  RUN_TEST(test_radar_page_shows_dashes_for_the_kind_that_is_not_there);
  RUN_TEST(test_radar_page_at_the_far_end);
  RUN_TEST(test_radar_page_an_impossible_distance_looks_missing);
  RUN_TEST(test_radar_page_shows_the_out_pin_as_low_and_unknown);
  RUN_TEST(test_radar_page_without_recent_reports_shows_no_old_value);
  RUN_TEST(test_radar_page_with_an_unknown_target_state_is_no_data);
  RUN_TEST(test_ac_page_for_each_power_state);
  RUN_TEST(test_ac_page_shows_the_auto_setting);
  RUN_TEST(test_ac_page_while_learning_asks_for_the_remote);
  RUN_TEST(test_light_page);
  RUN_TEST(test_light_page_with_extreme_values);
  RUN_TEST(test_light_page_without_values_shows_dashes);
  RUN_TEST(test_network_page);
  RUN_TEST(test_network_page_without_the_broker);
  RUN_TEST(test_network_page_without_wifi_never_says_mqtt_ok);
  RUN_TEST(test_network_page_fits_with_every_network_state);
  RUN_TEST(test_system_page);
  RUN_TEST(test_system_page_with_all_five_errors_uses_two_lines);
  RUN_TEST(test_system_page_with_two_errors_lists_them_in_bit_order);
  RUN_TEST(test_system_page_shows_question_marks_for_missing_texts);
  RUN_TEST(test_sensor_error_names_match_the_bits);
  RUN_TEST(test_a_notice_takes_the_whole_screen_at_size_2);
  RUN_TEST(test_a_refusal_shows_the_whole_remaining_time);
  RUN_TEST(test_every_waiting_time_of_a_refusal_fits_at_size_2);
  RUN_TEST(test_every_other_refusal_is_shown_whole);
  RUN_TEST(test_the_wifi_notice_fits_at_size_2);
  RUN_TEST(test_a_notice_that_does_not_fit_uses_size_1);
  RUN_TEST(test_a_word_longer_than_a_large_line_uses_size_1);
  RUN_TEST(test_a_word_longer_than_the_screen_goes_on_in_the_next_line);
  RUN_TEST(test_a_notice_longer_than_the_screen_still_fits);
  RUN_TEST(test_a_notice_covers_every_page_and_the_menu);
  RUN_TEST(test_menu_list);
  RUN_TEST(test_menu_with_one_setting_open_marks_the_value);
  RUN_TEST(test_menu_names_and_values_of_every_setting);
  RUN_TEST(test_menu_shows_a_value_that_changed_from_outside);
  RUN_TEST(test_menu_fits_with_every_setting_and_extreme_values);
  RUN_TEST(test_the_menu_covers_the_page);
  RUN_TEST(test_setup_page);
  RUN_TEST(test_setup_page_has_priority_over_everything);
  RUN_TEST(test_setup_page_minutes_left_are_rounded_up);
  RUN_TEST(test_setup_page_changes_once_a_minute_not_every_second);
  RUN_TEST(test_setup_page_without_a_name_or_password_shows_question_marks);
  RUN_TEST(test_setup_page_fits_with_values_that_are_too_long);
  RUN_TEST(test_the_password_is_not_on_the_screen_when_the_hotspot_is_closed);
  RUN_TEST(test_same_values_give_the_same_screen);
  RUN_TEST(test_same_screen_detects_a_change_of_text_position_size_and_count);
  RUN_TEST(test_pages_are_different_screens);
  return UNITY_END();
}
