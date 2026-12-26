// Unit tests of the OLED layout (lib/aura_ui/screen_pages.cpp). Run on the computer:
// pio test -e native
//
// buildScreen() turns plain values into a display list. The helper build() runs one
// generic check on EVERY screen of these tests: every item is inside 128 x 64 pixels, no
// two texts overlap, and the list did not run out of space.

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <unity.h>

#include "mascot.h"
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
  d.screen = Screen::Features;
  d.settings = {true, 15UL * 60000UL, false, false, 5000};
  d.wifiSsid = "HomeWiFi";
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
  d.wifiSsid = "ABCDEFGHIJKLMNOPQRSTUVWXYZ012345";  // 32 characters
  d.slideProgressPermille = 65535;
  d.firmwareVersion = "A-FIRMWARE-VERSION-THAT-IS-MUCH-TOO-LONG";
  d.uptimeSeconds = UINT32_MAX;
  d.freeHeapBytes = UINT32_MAX;
  d.resetReason = "A-RESET-REASON-THAT-IS-MUCH-TOO-LONG";
  d.errorMask = (1u << kErrorBitCount) - 1;  // all five errors
  return d;
}

// THE generic check, for every screen that a test builds.
void assertLayoutIsGood(const ScreenLayout &layout) {
  TEST_ASSERT_TRUE(layout.count > 0);
  TEST_ASSERT_TRUE(layout.count <= kMaxScreenItems);
  TEST_ASSERT_EQUAL_UINT8(0, layout.dropped);
  for (size_t i = 0; i < layout.count; i++) {
    const ScreenBox a = itemBox(layout.items[i]);
    TEST_ASSERT_TRUE(a.left >= 0 && a.top >= 0 && a.right > a.left && a.bottom > a.top);
    TEST_ASSERT_TRUE_MESSAGE(a.right <= kScreenWidth && a.bottom <= kScreenHeight,
                             layout.items[i].text);
    if (!isText(layout.items[i])) continue;
    TEST_ASSERT_TRUE(strlen(layout.items[i].text) > 0);
    for (size_t j = i + 1; j < layout.count; j++) {
      if (!isText(layout.items[j])) continue;
      const ScreenBox b = itemBox(layout.items[j]);
      const bool apart =
          a.right <= b.left || b.right <= a.left || a.bottom <= b.top || b.bottom <= a.top;
      TEST_ASSERT_TRUE_MESSAGE(apart, layout.items[j].text);
    }
  }
}

ScreenLayout build(const StatusData &data) {
  static ScreenLayout layout;
  layout.count = 40;  // buildScreen() must not depend on what was there
  buildScreen(data, layout);
  assertLayoutIsGood(layout);
  return layout;
}

const ScreenItem *find(const ScreenLayout &layout, const char *text) {
  for (size_t i = 0; i < layout.count; i++) {
    if (isText(layout.items[i]) && strcmp(layout.items[i].text, text) == 0) {
      return &layout.items[i];
    }
  }
  return nullptr;
}

void assertText(const ScreenLayout &layout, const char *text) {
  TEST_ASSERT_NOT_NULL_MESSAGE(find(layout, text), text);
}

void assertBold(const ScreenLayout &layout, const char *text) {
  const ScreenItem *item = find(layout, text);
  TEST_ASSERT_NOT_NULL_MESSAGE(item, text);
  TEST_ASSERT_TRUE_MESSAGE(item->kind == DrawKind::BoldText, text);
}

void assertNoText(const ScreenLayout &layout, const char *part) {
  for (size_t i = 0; i < layout.count; i++) {
    TEST_ASSERT_NULL(strstr(layout.items[i].text, part));
  }
}

// All words of the notice are on the screen, in order.
void assertNoticeWhole(const char *notice) {
  StatusData d = sampleData();
  d.notice = notice;
  const ScreenLayout layout = build(d);
  char shown[200] = {};
  for (size_t i = 0; i < layout.count; i++) {
    for (const char *p = layout.items[i].text; *p != '\0'; p++) {
      if (*p != ' ' && *p != ':') strncat(shown, p, 1);
    }
  }
  char wanted[200] = {};
  for (const char *p = notice; *p != '\0'; p++) {
    if (*p != ' ' && *p != ':') strncat(wanted, p, 1);
  }
  TEST_ASSERT_EQUAL_STRING(wanted, shown);
}

StatusData setupData() {
  StatusData d = sampleData();
  d.setupActive = true;
  d.setupApName = "AURA-Setup-A1B2";
  d.setupPassword = "k3mP9QwT2z";
  d.setupSecondsLeft = 300;
  return d;
}

StatusData listData(Screen screen, uint8_t row) {
  StatusData d = sampleData();
  d.screen = screen;
  d.row = row;
  return d;
}

}  // namespace

// --- Home -------------------------------------------------------------------------------------

void test_home_shows_the_name_the_temperature_and_the_ac() {
  StatusData d = sampleData();
  d.screen = Screen::Home;
  const ScreenLayout layout = build(d);
  assertBold(layout, "AURA");
  assertText(layout, "by BIPANG");
  assertText(layout, "27C");
  assertText(layout, "AC ON");
  d.acPower = 1;
  d.temperatureTenthsC = 276;
  assertText(build(d), "28C");
  assertText(build(d), "AC OFF");
  d.acPower = 0;
  d.roomValid = false;
  assertText(build(d), "--");
  assertText(build(d), "AC ?");
}

void test_home_fits_with_extreme_values() {
  StatusData d = sampleData();
  d.screen = Screen::Home;
  const int32_t temperatures[] = {-99, -5, 0, 999, -1000, 1000, INT32_MAX, INT32_MIN};
  for (const int32_t temperature : temperatures) {
    d.temperatureTenthsC = temperature;
    build(d);
  }
  d.temperatureTenthsC = -99;
  assertText(build(d), "-10C");
}

void test_every_mascot_frame_of_every_home_screen_fits() {
  for (uint8_t presence = 0; presence < 4; presence++) {
    for (uint8_t ac = 0; ac < 3; ac++) {
      for (uint32_t frame = 0; frame < kMascotCycleFrames; frame++) {
        StatusData d = sampleData();
        d.screen = Screen::Home;
        d.presenceState = presence;
        d.acPower = ac;
        d.mascotFrame = frame;
        build(d);
      }
    }
  }
}

// --- Tabs ----------------------------------------------------------------------------------------

void test_tabs_name_the_selected_tab_and_the_buttons() {
  const char *const names[] = {"Settings", "Features", "WiFi"};
  for (uint8_t i = 0; i < kTabCount; i++) {
    StatusData d = sampleData();
    d.screen = Screen::Tabs;
    d.tab = static_cast<Tab>(i);
    const ScreenLayout layout = build(d);
    assertBold(layout, names[i]);
    assertText(layout, "1:open");
    assertText(layout, "2:next");
    int filled = 0;
    for (size_t k = 0; k < layout.count; k++) {
      if (layout.items[k].kind == DrawKind::FillRoundRect) filled++;
    }
    TEST_ASSERT_EQUAL_INT(1, filled);
  }
}

// --- Settings ----------------------------------------------------------------------------------------

void test_settings_shows_every_row_and_its_value() {
  const char *const names[] = {"Slides", "Slide time", "Auto off", "Empty time", "Quiet", "< Back"};
  for (uint8_t row = 0; row < kSettingRowCount; row++) {
    const ScreenLayout layout = build(listData(Screen::Settings, row));
    assertText(layout, "SETTINGS");
    assertText(layout, "14:32");
    assertText(layout, names[row]);
    assertText(layout, row == kSettingRowCount - 1 ? "1:back" : "1:change");
    assertText(layout, "2:next");
    TEST_ASSERT_FALSE(find(layout, names[row])->white);  // the selected row is inverted
  }
  const ScreenLayout top = build(listData(Screen::Settings, 0));
  assertText(top, "AUTO");
  assertText(top, "5 s");
  assertText(top, "ON");
  assertText(top, "15 min");
  assertNoText(top, "Quiet");
}

void test_settings_fits_with_every_row_and_extreme_values() {
  for (uint8_t row = 0; row < kSettingRowCount; row++) {
    StatusData d = maxData(kPageRoom);
    d.screen = Screen::Settings;
    d.row = row;
    d.settings.slideTimeMs = UINT32_MAX;
    build(d);
  }
}

void test_settings_shows_a_value_that_changed_from_outside() {
  StatusData d = listData(Screen::Settings, 3);
  const ScreenLayout before = build(d);
  d.settings.emptyTimeoutMs = 120UL * 60000UL;
  const ScreenLayout after = build(d);
  TEST_ASSERT_FALSE(sameScreen(before, after));
  assertText(after, "120 min");
}

// --- WiFi ------------------------------------------------------------------------------------------

void test_wifi_shows_the_status_in_four_words() {
  StatusData d = listData(Screen::Wifi, 0);
  assertText(build(d), "Online");
  d.net.mqttUp = false;
  assertText(build(d), "No server");
  d.net.wifiUp = false;
  assertText(build(d), "No WiFi");
  d.net.wifiStored = false;
  assertText(build(d), "Not set");
}

void test_wifi_rows_and_hints() {
  const ScreenLayout change = build(listData(Screen::Wifi, 0));
  assertText(change, "HomeWiFi");
  assertText(change, "Change WiFi");
  assertText(change, "< Back");
  assertText(change, "1:open");
  TEST_ASSERT_FALSE(find(change, "Change WiFi")->white);
  TEST_ASSERT_TRUE(find(change, "Status")->white);
  const ScreenLayout back = build(listData(Screen::Wifi, 1));
  assertText(back, "1:back");
  TEST_ASSERT_FALSE(find(back, "< Back")->white);
}

void test_wifi_cuts_a_long_name_and_hides_unprintable_characters() {
  StatusData d = listData(Screen::Wifi, 0);
  d.wifiSsid = "ABCDEFGHIJKLMNOPQRSTUVWXYZ012345";
  assertText(build(d), "ABCDEFGHIJKL..");
  d.wifiSsid = "ABCDEFGHIJKLMN";
  assertText(build(d), "ABCDEFGHIJKLMN");
  d.wifiSsid = "a\tb\x7F\xC3\xA9";
  assertText(build(d), "a?b???");
  d.wifiSsid = "";
  assertText(build(d), "--");
  d.wifiSsid = nullptr;
  assertText(build(d), "--");
}

void test_wifi_never_shows_the_password() {
  StatusData d = listData(Screen::Wifi, 0);
  d.setupPassword = "k3mP9QwT2z";
  assertNoText(build(d), "k3mP9QwT2z");
}

// --- The slides ----------------------------------------------------------------------------------

void test_every_slide_has_its_title_and_the_time() {
  const char *const titles[] = {"ROOM", "PRESENCE", "RADAR", "AC", "LIGHT / AIR", "NETWORK", "SYSTEM"};
  for (uint8_t page = 0; page < kPageCount; page++) {
    const ScreenLayout layout = build(sampleData(page));
    assertText(layout, titles[page]);
    assertText(layout, "14:32");
    StatusData d = sampleData(page);
    d.timeValid = false;
    assertText(build(d), "--:--");
  }
}

void test_every_slide_fits_with_maximum_values_nothing_and_stay() {
  for (uint8_t page = 0; page < kPageCount; page++) {
    StatusData max = maxData(page);
    build(max);
    max.settings.slidesStay = true;
    build(max);
    StatusData none = {};
    none.screen = Screen::Features;
    none.page = page;
    build(none);
    none.settings.slidesStay = true;
    build(none);
  }
}

void test_a_slide_shows_the_progress_or_stay() {
  StatusData d = sampleData();
  d.slideProgressPermille = 0;
  const ScreenLayout start = build(d);
  d.slideProgressPermille = 1000;
  TEST_ASSERT_FALSE(sameScreen(start, build(d)));
  assertNoText(build(d), "STAY");
  d.settings.slidesStay = true;
  assertText(build(d), "STAY");
}

void test_page_number_out_of_range_gives_the_first_slide() {
  const uint8_t outOfRange[] = {7, 8, 100, 255};
  for (const uint8_t page : outOfRange) {
    TEST_ASSERT_TRUE(sameScreen(build(sampleData(0)), build(sampleData(page))));
  }
}

void test_room_slide() {
  const ScreenLayout layout = build(sampleData());
  assertBold(layout, "27.4");
  assertText(layout, "C");
  assertText(layout, "RH");
  assertText(layout, "65%");
  StatusData d = sampleData();
  d.temperatureTenthsC = -99;
  d.humidityPct = 100;
  assertBold(build(d), "-9.9");
  assertText(build(d), "100%");
  d.roomValid = false;
  assertBold(build(d), "--.-");
  assertText(build(d), "--%");
}

void test_presence_slide_keeps_every_state() {
  const char *const names[] = {"Unknown", "Occupied", "Leaving", "Empty", "Unknown"};
  for (uint8_t state = 0; state < 5; state++) {
    StatusData d = sampleData(kPagePresence);
    d.presenceState = state;
    assertBold(build(d), names[state]);
  }
  StatusData d = sampleData(kPagePresence);
  d.presenceState = 2;
  d.presenceSecondsLeft = 781;
  assertText(build(d), "14m left");
  d.presenceSecondsLeft = 0;
  assertText(build(d), "1m left");
  d.presenceSecondsLeft = 7200;
  assertText(build(d), "120m left");
  d.presenceState = 1;
  d.radarTargetState = 1;
  assertText(build(d), "Move 1.2 m");
  d.radarTargetState = 2;
  assertText(build(d), "Still 0.8 m");
  d.radarTargetState = 3;
  assertText(build(d), "Both 1.0 m");
  d.radarStale = true;
  assertText(build(d), "--");
  d.presenceDegraded = true;
  assertText(build(d), "OUT pin only");
}

void test_radar_slide_keeps_distances_energies_and_the_out_pin() {
  StatusData d = sampleData(kPageRadar);
  ScreenLayout layout = build(d);
  assertText(layout, "Move");
  assertBold(layout, "1.2m");
  assertText(layout, "Still");
  assertBold(layout, "0.8m");
  assertText(layout, "Energy 45/60");
  assertText(layout, "OUT HIGH");
  d.radarTargetState = 0;
  assertBold(build(d), "--");
  d.radarOutHigh = false;
  assertText(build(d), "OUT LOW");
  d.radarOutKnown = false;
  assertText(build(d), "OUT ?");
  d.radarTargetState = 3;
  d.radarMovingCm = 994;
  d.radarStillCm = 995;
  assertBold(build(d), "9.9m");
  assertBold(build(d), "--");
}

void test_radar_slide_without_recent_reports_shows_no_old_value() {
  StatusData d = sampleData(kPageRadar);
  d.radarStale = true;
  const ScreenLayout layout = build(d);
  assertBold(layout, "NO DATA");
  assertText(layout, "Energy --/--");
  assertText(layout, "OUT HIGH");
  assertNoText(layout, "45");
  d.radarStale = false;
  d.radarTargetState = 4;
  assertBold(build(d), "NO DATA");
}

void test_ac_slide() {
  const char *const names[] = {"?", "OFF", "ON", "?"};
  for (uint8_t power = 0; power < 4; power++) {
    StatusData d = sampleData(kPageAc);
    d.acPower = power;
    assertBold(build(d), names[power]);
  }
  StatusData d = sampleData(kPageAc);
  assertText(build(d), "Auto on");
  d.acAutoEnabled = false;
  assertText(build(d), "Auto off");
}

void test_learning_shows_on_every_screen() {
  const Screen screens[] = {Screen::Home, Screen::Tabs, Screen::Settings, Screen::Features,
                            Screen::Wifi};
  for (const Screen screen : screens) {
    StatusData d = sampleData(kPageRoom);
    d.screen = screen;
    d.acLearning = true;
    const ScreenLayout layout = build(d);
    assertBold(layout, "LEARN");
    assertText(layout, "press the remote");
  }
}

void test_light_slide() {
  StatusData d = sampleData(kPageLightAir);
  assertBold(build(d), "123 lx");
  assertText(build(d), "AC air");
  assertBold(build(d), "12.3 C");
  d.luxTenths = 999990;
  d.probeTenthsC = -99;
  assertBold(build(d), "99999 lx");
  assertBold(build(d), "-9.9 C");
  d.lightValid = false;
  d.probeValid = false;
  assertBold(build(d), "-- lx");
  assertBold(build(d), "--");
}

void test_network_slide_never_says_ok_without_wifi() {
  StatusData d = sampleData(kPageNetwork);
  assertText(build(d), "net: online");
  assertBold(build(d), "OK");
  d.net.wifiUp = false;
  const ScreenLayout layout = build(d);
  TEST_ASSERT_NULL(find(layout, "OK"));
  assertText(layout, "net: no wifi");
}

void test_network_slide_fits_with_every_network_state() {
  for (int mask = 0; mask < 64; mask++) {
    StatusData d = sampleData(kPageNetwork);
    d.net = {(mask & 1) != 0, (mask & 2) != 0,  (mask & 4) != 0,
             (mask & 8) != 0, (mask & 16) != 0, (mask & 32) != 0};
    build(d);
  }
}

void test_system_slide_keeps_every_value() {
  const ScreenLayout layout = build(sampleData(kPageSystem));
  assertText(layout, "FW 0.1.0-dev");
  assertText(layout, "DHT22");
  assertText(layout, "Up 3d 04:12");
  assertText(layout, "Heap 195 kB");
  assertText(layout, "Reset: power-on");
  assertText(layout, "In error: none");
}

void test_system_slide_with_errors_and_missing_texts() {
  StatusData d = sampleData(kPageSystem);
  d.errorMask = (1u << kErrorBitCount) - 1;
  assertText(build(d), "In error: room light");
  assertText(build(d), "radar probe clock");
  d.firmwareVersion = nullptr;
  d.resetReason = nullptr;
  d.roomSensorName = nullptr;
  assertText(build(d), "FW ?");
  assertText(build(d), "Reset: ?");
  assertText(build(d), "?");
}

void test_sensor_error_names_match_the_bits() {
  TEST_ASSERT_EQUAL_UINT8(5, kErrorBitCount);
  const char *const names[] = {"room", "light", "radar", "probe", "clock", "?"};
  for (uint8_t bit = 0; bit < 6; bit++) TEST_ASSERT_EQUAL_STRING(names[bit], sensorErrorName(bit));
}

// --- Notices --------------------------------------------------------------------------------

void test_a_notice_has_its_main_words_in_bold_in_a_frame() {
  StatusData d = sampleData();
  d.notice = "AC off: sent";
  const ScreenLayout layout = build(d);
  assertBold(layout, "AC off");
  assertText(layout, "sent");
  TEST_ASSERT_TRUE(layout.items[0].kind == DrawKind::RoundRect);
}

void test_every_waiting_time_of_a_refusal_is_shown_whole() {
  // The texts of showAcNotice() in src/app/main.cpp, for every second of the 3 minutes.
  const char *const commands[] = {"on", "off"};
  for (const char *command : commands) {
    for (unsigned seconds = 1; seconds <= 180; seconds++) {
      char notice[48] = {};
      if (seconds >= 60) {
        snprintf(notice, sizeof(notice), "AC %s refused: wait %um %02us", command, seconds / 60,
                 seconds % 60);
      } else {
        snprintf(notice, sizeof(notice), "AC %s refused: wait %us", command, seconds);
      }
      assertNoticeWhole(notice);
    }
  }
}

void test_every_other_notice_is_shown_whole() {
  for (uint8_t i = 0; i <= static_cast<uint8_t>(GateVerdict::RefusedOffCodeNotReal); i++) {
    char notice[48] = {};
    snprintf(notice, sizeof(notice), "AC off refused: %s",
             gateVerdictText(static_cast<GateVerdict>(i)));
    assertNoticeWhole(notice);
  }
  assertNoticeWhole("AC on: sent");
  assertNoticeWhole("WiFi saved: connecting");
  assertNoticeWhole("ABCDEFGHIJKLMNOPQRSTUVWXYZ");
}

void test_a_notice_longer_than_the_screen_still_fits() {
  StatusData d = sampleData();
  d.notice =
      "one two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen "
      "sixteen seventeen eighteen nineteen twenty one two three four five six seven eight nine "
      "ten eleven twelve thirteen fourteen";
  TEST_ASSERT_EQUAL_UINT8(8, build(d).count);
}

void test_a_notice_covers_every_screen() {
  StatusData d = sampleData();
  d.notice = "AC off: sent";
  const ScreenLayout expected = build(d);
  for (int screen = 0; screen < 5; screen++) {
    d.screen = static_cast<Screen>(screen);
    d.acLearning = screen == 2;
    TEST_ASSERT_TRUE(sameScreen(expected, build(d)));
  }
}

// --- The setup page ----------------------------------------------------------------------------

void test_setup_page() {
  const ScreenLayout layout = build(setupData());
  assertText(layout, "WIFI SETUP");
  assertText(layout, "5 min");
  assertText(layout, "1 Join on your phone");
  assertText(layout, "AURA-Setup-A1B2");
  assertText(layout, "Pass k3mP9QwT2z");
  assertText(layout, "2 Open 192.168.4.1");
  assertText(layout, "Hold 1: cancel");
  TEST_ASSERT_EQUAL_STRING("192.168.4.1", kSetupPageAddress);
}

void test_setup_page_has_priority_over_everything() {
  const ScreenLayout expected = build(setupData());
  StatusData d = setupData();
  d.screen = Screen::Settings;
  d.notice = "AC off: sent";
  d.acLearning = true;
  TEST_ASSERT_TRUE(sameScreen(expected, build(d)));
}

void test_setup_page_minutes_left_are_rounded_up() {
  StatusData d = setupData();
  d.setupSecondsLeft = 241;
  assertText(build(d), "5 min");
  d.setupSecondsLeft = 240;
  assertText(build(d), "4 min");
  d.setupSecondsLeft = 0;
  assertText(build(d), "closing");
  d.setupSecondsLeft = UINT32_MAX;
  assertText(build(d), "99 min");
}

void test_setup_page_with_missing_or_too_long_values() {
  StatusData d = setupData();
  d.setupApName = nullptr;
  d.setupPassword = nullptr;
  assertText(build(d), "?");
  assertText(build(d), "Pass ?");
  d.setupApName = "AN-ACCESS-POINT-NAME-THAT-IS-MUCH-TOO-LONG";
  d.setupPassword = "A-PASSWORD-THAT-IS-MUCH-TOO-LONG";
  build(d);
}

// --- sameScreen ----------------------------------------------------------------------------------

void test_same_screen_detects_every_change() {
  const ScreenLayout a = build(sampleData());
  TEST_ASSERT_TRUE(sameScreen(a, build(sampleData())));
  ScreenLayout b = a;
  b.items[0].text[0] = 'x';
  TEST_ASSERT_FALSE(sameScreen(a, b));
  b = a;
  b.items[1].x++;
  TEST_ASSERT_FALSE(sameScreen(a, b));
  b = a;
  b.items[1].white = !b.items[1].white;
  TEST_ASSERT_FALSE(sameScreen(a, b));
  b = a;
  b.count--;
  TEST_ASSERT_FALSE(sameScreen(a, b));
}

void test_the_list_says_when_it_is_full() {
  ScreenLayout layout = {};
  for (size_t i = 0; i < kMaxScreenItems + 3; i++) addText(layout, 0, 0, "x");
  TEST_ASSERT_EQUAL_UINT8(kMaxScreenItems, layout.count);
  TEST_ASSERT_EQUAL_UINT8(3, layout.dropped);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_home_shows_the_name_the_temperature_and_the_ac);
  RUN_TEST(test_home_fits_with_extreme_values);
  RUN_TEST(test_every_mascot_frame_of_every_home_screen_fits);
  RUN_TEST(test_tabs_name_the_selected_tab_and_the_buttons);
  RUN_TEST(test_settings_shows_every_row_and_its_value);
  RUN_TEST(test_settings_fits_with_every_row_and_extreme_values);
  RUN_TEST(test_settings_shows_a_value_that_changed_from_outside);
  RUN_TEST(test_wifi_shows_the_status_in_four_words);
  RUN_TEST(test_wifi_rows_and_hints);
  RUN_TEST(test_wifi_cuts_a_long_name_and_hides_unprintable_characters);
  RUN_TEST(test_wifi_never_shows_the_password);
  RUN_TEST(test_every_slide_has_its_title_and_the_time);
  RUN_TEST(test_every_slide_fits_with_maximum_values_nothing_and_stay);
  RUN_TEST(test_a_slide_shows_the_progress_or_stay);
  RUN_TEST(test_page_number_out_of_range_gives_the_first_slide);
  RUN_TEST(test_room_slide);
  RUN_TEST(test_presence_slide_keeps_every_state);
  RUN_TEST(test_radar_slide_keeps_distances_energies_and_the_out_pin);
  RUN_TEST(test_radar_slide_without_recent_reports_shows_no_old_value);
  RUN_TEST(test_ac_slide);
  RUN_TEST(test_learning_shows_on_every_screen);
  RUN_TEST(test_light_slide);
  RUN_TEST(test_network_slide_never_says_ok_without_wifi);
  RUN_TEST(test_network_slide_fits_with_every_network_state);
  RUN_TEST(test_system_slide_keeps_every_value);
  RUN_TEST(test_system_slide_with_errors_and_missing_texts);
  RUN_TEST(test_sensor_error_names_match_the_bits);
  RUN_TEST(test_a_notice_has_its_main_words_in_bold_in_a_frame);
  RUN_TEST(test_every_waiting_time_of_a_refusal_is_shown_whole);
  RUN_TEST(test_every_other_notice_is_shown_whole);
  RUN_TEST(test_a_notice_longer_than_the_screen_still_fits);
  RUN_TEST(test_a_notice_covers_every_screen);
  RUN_TEST(test_setup_page);
  RUN_TEST(test_setup_page_has_priority_over_everything);
  RUN_TEST(test_setup_page_minutes_left_are_rounded_up);
  RUN_TEST(test_setup_page_with_missing_or_too_long_values);
  RUN_TEST(test_same_screen_detects_every_change);
  RUN_TEST(test_the_list_says_when_it_is_full);
  return UNITY_END();
}
