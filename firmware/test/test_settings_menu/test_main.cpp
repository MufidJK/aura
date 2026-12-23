// Unit tests of SettingsMenu: what every button press means, and the settings menu
// (lib/aura_ui/settings_menu.cpp). Run on the computer: pio test -e native
//
// The first part gives the menu button events directly. The second part ("Rig") drives
// two real Button objects every 10 ms, as the application does, and records every action.
// The most important check: a press that was meant for the menu never gives ToggleAc.

#include <stdint.h>

#include <unity.h>

#include "button.h"
#include "settings_menu.h"

// Unity looks for these two by their C names.
extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

namespace {

constexpr uint32_t kMinuteMs = 60000;
constexpr SettingsValues kDefaults = {true, 15 * kMinuteMs, false, false};

void assertAction(UiAction expected, UiAction actual) {
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(expected), static_cast<uint8_t>(actual));
}

void assertScreen(MenuScreen expected, const SettingsMenu &menu) {
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(expected), static_cast<uint8_t>(menu.screen()));
}

void assertItem(MenuItem expected, MenuItem actual) {
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(expected), static_cast<uint8_t>(actual));
}

// A whole short press of 100 ms that ends at nowMs + 100.
UiResult short1(SettingsMenu &menu, uint32_t nowMs, const SettingsValues &values = kDefaults,
                bool blocked = false) {
  assertAction(UiAction::None, menu.button1(ButtonEvent::Pressed, 0, nowMs, values, blocked).action);
  return menu.button1(ButtonEvent::Released, 100, nowMs + 100, values, blocked);
}

UiResult short2(SettingsMenu &menu, uint32_t nowMs) {
  assertAction(UiAction::None, menu.button2(ButtonEvent::Pressed, 0, nowMs).action);
  return menu.button2(ButtonEvent::Released, 100, nowMs + 100);
}

// A whole hold of button 1: 2 s, then let go, which must do nothing.
UiResult hold1(SettingsMenu &menu, uint32_t nowMs, const SettingsValues &values = kDefaults,
               bool blocked = false) {
  assertAction(UiAction::None, menu.button1(ButtonEvent::Pressed, 0, nowMs, values, blocked).action);
  const UiResult result =
      menu.button1(ButtonEvent::LongPress, 0, nowMs + kMenuHoldMs, values, blocked);
  assertAction(UiAction::None, menu.button1(ButtonEvent::Released, kMenuHoldMs + 100,
                                            nowMs + kMenuHoldMs + 100, values, blocked)
                                   .action);
  return result;
}

UiResult hold2(SettingsMenu &menu, uint32_t nowMs) {
  assertAction(UiAction::None, menu.button2(ButtonEvent::Pressed, 0, nowMs).action);
  const UiResult result = menu.button2(ButtonEvent::LongPress, 0, nowMs + kLongPressMs);
  assertAction(UiAction::None, menu.button2(ButtonEvent::Released, kLongPressMs + 100,
                                            nowMs + kLongPressMs + 100)
                                   .action);
  return result;
}

// Opens the menu at 0 (ready at 2100), then a setting (ready at 5100).
void openList(SettingsMenu &menu) {
  assertAction(UiAction::OpenMenu, hold1(menu, 0).action);
  assertScreen(MenuScreen::List, menu);
}

void openSetting(SettingsMenu &menu) {
  openList(menu);
  assertAction(UiAction::OpenSetting, hold1(menu, 3000).action);
  assertScreen(MenuScreen::Setting, menu);
}

// Two real buttons in front of the menu, polled every 10 ms.
struct Rig {
  Button button1{kMenuHoldMs};
  Button button2{kLongPressMs};
  SettingsMenu menu;
  bool down1 = false;
  bool down2 = false;
  bool blocked = false;
  uint32_t now = 0;
  int count[10] = {};
  int closedByItself = 0;

  int times(UiAction action) const { return count[static_cast<uint8_t>(action)]; }

  void step(uint32_t stepMs) {
    now += stepMs;
    if (menu.update(now, blocked)) closedByItself++;
    const ButtonEvent event1 = button1.update(down1, now);
    count[static_cast<uint8_t>(
        menu.button1(event1, button1.heldMs(), now, kDefaults, blocked).action)]++;
    const ButtonEvent event2 = button2.update(down2, now);
    count[static_cast<uint8_t>(menu.button2(event2, button2.heldMs(), now).action)]++;
  }
  void run(uint32_t ms) {
    for (uint32_t i = 0; i < ms; i += 10) step(10);
  }
  void press1(uint32_t ms) {
    down1 = true;
    run(ms);
    down1 = false;
    run(100);
  }
  void press2(uint32_t ms) {
    down2 = true;
    run(ms);
    down2 = false;
    run(100);
  }
};

}  // namespace

// --- The button table: data pages ------------------------------------------------

void test_the_times_are_the_decided_ones() {
  TEST_ASSERT_EQUAL_UINT32(2000, kMenuHoldMs);
  TEST_ASSERT_EQUAL_UINT32(20000, kMenuTimeoutMs);
  TEST_ASSERT_EQUAL_UINT32(5000, kLongPressMs);
}

void test_pages_button_1_short_toggles_the_ac_when_let_go() {
  SettingsMenu menu;
  assertAction(UiAction::None, menu.button1(ButtonEvent::Pressed, 0, 0, kDefaults, false).action);
  assertAction(UiAction::ToggleAc,
               menu.button1(ButtonEvent::Released, 1999, 1999, kDefaults, false).action);
  assertScreen(MenuScreen::Closed, menu);
}

void test_pages_button_1_held_opens_the_menu_and_never_toggles_the_ac() {
  SettingsMenu menu;
  const UiResult result = hold1(menu, 0);  // checks that letting go does nothing
  assertAction(UiAction::OpenMenu, result.action);
  TEST_ASSERT_FALSE(result.menuClosed);
  assertScreen(MenuScreen::List, menu);
  assertItem(MenuItem::AutoOff, menu.item());
}

void test_pages_button_2_short_is_the_next_page() {
  SettingsMenu menu;
  const UiResult result = short2(menu, 0);
  assertAction(UiAction::NextPage, result.action);
  TEST_ASSERT_FALSE(result.menuClosed);
}

void test_pages_button_2_held_is_the_hotspot() {
  SettingsMenu menu;
  const UiResult result = hold2(menu, 0);
  assertAction(UiAction::Hotspot, result.action);
  TEST_ASSERT_FALSE(result.menuClosed);
}

// --- The button table: the list ----------------------------------------------------

void test_list_button_1_short_goes_through_the_settings_and_wraps() {
  SettingsMenu menu;
  openList(menu);
  const MenuItem expected[] = {MenuItem::EmptyTime, MenuItem::Quiet, MenuItem::Pages,
                               MenuItem::AutoOff};
  uint32_t now = 3000;
  for (const MenuItem item : expected) {
    const UiResult result = short1(menu, now);
    assertAction(UiAction::NextSetting, result.action);
    assertItem(item, result.item);
    assertItem(item, menu.item());
    now += 1000;
  }
}

void test_list_button_1_held_opens_the_selected_setting() {
  SettingsMenu menu;
  openList(menu);
  short1(menu, 3000);
  const UiResult result = hold1(menu, 4000);
  assertAction(UiAction::OpenSetting, result.action);
  assertItem(MenuItem::EmptyTime, result.item);
  assertScreen(MenuScreen::Setting, menu);
}

void test_list_button_2_short_closes_the_menu() {
  SettingsMenu menu;
  openList(menu);
  const UiResult result = short2(menu, 3000);
  assertAction(UiAction::CloseMenu, result.action);
  TEST_ASSERT_TRUE(result.menuClosed);
  assertScreen(MenuScreen::Closed, menu);
}

void test_list_button_2_held_closes_the_menu_then_the_hotspot() {
  SettingsMenu menu;
  openList(menu);
  const UiResult result = hold2(menu, 3000);
  assertAction(UiAction::Hotspot, result.action);
  TEST_ASSERT_TRUE(result.menuClosed);
  assertScreen(MenuScreen::Closed, menu);
}

// --- The button table: one setting ---------------------------------------------------

void test_setting_button_1_short_changes_the_value() {
  SettingsMenu menu;
  openSetting(menu);
  const UiResult result = short1(menu, 6000);
  assertAction(UiAction::ChangeValue, result.action);
  assertItem(MenuItem::AutoOff, result.item);
  TEST_ASSERT_FALSE(result.values.autoOff);
  assertScreen(MenuScreen::Setting, menu);
}

void test_setting_button_1_held_does_nothing() {
  SettingsMenu menu;
  openSetting(menu);
  assertAction(UiAction::None, hold1(menu, 6000).action);
  assertScreen(MenuScreen::Setting, menu);
}

void test_setting_button_2_short_goes_back_to_the_list_at_the_same_setting() {
  SettingsMenu menu;
  openList(menu);
  short1(menu, 3000);
  hold1(menu, 4000);
  const UiResult result = short2(menu, 7000);
  assertAction(UiAction::BackToList, result.action);
  TEST_ASSERT_FALSE(result.menuClosed);
  assertScreen(MenuScreen::List, menu);
  assertItem(MenuItem::EmptyTime, menu.item());
}

void test_setting_button_2_held_closes_the_menu_then_the_hotspot() {
  SettingsMenu menu;
  openSetting(menu);
  const UiResult result = hold2(menu, 6000);
  assertAction(UiAction::Hotspot, result.action);
  TEST_ASSERT_TRUE(result.menuClosed);
  assertScreen(MenuScreen::Closed, menu);
}

void test_the_menu_opens_at_the_first_setting_every_time() {
  SettingsMenu menu;
  openList(menu);
  short1(menu, 3000);
  short2(menu, 4000);
  hold1(menu, 6000);
  assertScreen(MenuScreen::List, menu);
  assertItem(MenuItem::AutoOff, menu.item());
}

// --- A press that must not reach the AC ------------------------------------------------

void test_a_release_after_2_seconds_without_a_long_press_event_does_nothing() {
  // The loop was busy (an IR send) while the 2 seconds passed.
  SettingsMenu menu;
  menu.button1(ButtonEvent::Pressed, 0, 0, kDefaults, false);
  assertAction(UiAction::None,
               menu.button1(ButtonEvent::Released, 2000, 2400, kDefaults, false).action);
}

void test_no_press_in_the_menu_ever_toggles_the_ac() {
  // Every order of 6 presses, each one short 1, long 1, or short 2, from the open list on.
  for (int code = 0; code < 729; code++) {
    SettingsMenu menu;
    openList(menu);
    uint32_t now = 3000;
    for (int step = 0, rest = code; step < 6 && menu.isOpen(); step++, rest /= 3) {
      const UiResult result = rest % 3 == 0   ? short1(menu, now)
                              : rest % 3 == 1 ? hold1(menu, now)
                                              : short2(menu, now);
      TEST_ASSERT_TRUE(result.action != UiAction::ToggleAc);
      TEST_ASSERT_TRUE(result.action != UiAction::NextPage);
      now += 3000;
    }
  }
}

void test_menu_closed_by_the_timeout_while_button_1_is_down_the_release_does_nothing() {
  SettingsMenu menu;
  openList(menu);
  menu.button1(ButtonEvent::Pressed, 0, 3000, kDefaults, false);
  TEST_ASSERT_TRUE(menu.update(23000, false));
  assertAction(UiAction::None,
               menu.button1(ButtonEvent::Released, 1000, 24000, kDefaults, false).action);
}

void test_menu_closed_while_button_1_is_down_a_later_long_press_does_not_open_it() {
  SettingsMenu menu;
  openList(menu);
  menu.button1(ButtonEvent::Pressed, 0, 3000, kDefaults, false);
  menu.update(3500, true);  // the hotspot opened
  assertScreen(MenuScreen::Closed, menu);
  assertAction(UiAction::None,
               menu.button1(ButtonEvent::LongPress, 0, 5000, kDefaults, false).action);
  assertScreen(MenuScreen::Closed, menu);
}

void test_menu_closed_by_button_2_while_button_1_is_down_the_release_does_nothing() {
  SettingsMenu menu;
  openList(menu);
  menu.button1(ButtonEvent::Pressed, 0, 3000, kDefaults, false);
  assertAction(UiAction::CloseMenu, short2(menu, 3100).action);
  assertAction(UiAction::None,
               menu.button1(ButtonEvent::Released, 500, 3500, kDefaults, false).action);
}

void test_back_to_the_list_while_button_1_is_down_the_release_does_nothing() {
  SettingsMenu menu;
  openSetting(menu);
  menu.button1(ButtonEvent::Pressed, 0, 6000, kDefaults, false);
  assertAction(UiAction::BackToList, short2(menu, 6100).action);
  assertAction(UiAction::None,
               menu.button1(ButtonEvent::Released, 500, 6500, kDefaults, false).action);
  assertItem(MenuItem::AutoOff, menu.item());
}

void test_a_press_right_after_the_menu_closed_does_nothing() {
  // The finger went down while the menu was still on the screen.
  SettingsMenu menu;
  openList(menu);
  TEST_ASSERT_TRUE(menu.update(22100, false));
  menu.update(22399, false);
  assertAction(UiAction::None, short1(menu, 22399).action);
  menu.update(22600, false);
  assertAction(UiAction::ToggleAc, short1(menu, 22600).action);
}

void test_a_press_300_ms_after_the_menu_closed_is_for_the_ac_again() {
  SettingsMenu menu;
  openList(menu);
  short2(menu, 3000);  // closed at 3100
  menu.update(3400, false);
  assertAction(UiAction::ToggleAc, short1(menu, 3400).action);
}

void test_menu_closed_by_itself_while_button_2_is_down_the_release_is_not_next_page() {
  SettingsMenu menu;
  openList(menu);
  menu.button2(ButtonEvent::Pressed, 0, 3000);
  menu.update(3500, true);
  assertAction(UiAction::None, menu.button2(ButtonEvent::Released, 1000, 4000).action);
}

void test_menu_closed_by_itself_while_button_2_is_down_the_hold_still_opens_the_hotspot() {
  SettingsMenu menu;
  openList(menu);
  menu.button2(ButtonEvent::Pressed, 0, 19000);
  menu.update(39000, false);
  const UiResult result = menu.button2(ButtonEvent::LongPress, 0, 39100);
  assertAction(UiAction::Hotspot, result.action);
  TEST_ASSERT_FALSE(result.menuClosed);
}

void test_a_button_that_is_stuck_at_start_does_nothing() {
  SettingsMenu menu;
  assertAction(UiAction::None,
               menu.button1(ButtonEvent::StuckAtStart, 0, 0, kDefaults, false).action);
  assertAction(UiAction::None, menu.button2(ButtonEvent::StuckAtStart, 0, 0).action);
  assertScreen(MenuScreen::Closed, menu);
}

// --- The timeout ---------------------------------------------------------------------

void test_the_menu_closes_20_seconds_after_the_last_button_event() {
  SettingsMenu menu;
  openList(menu);  // let go at 2100
  TEST_ASSERT_FALSE(menu.update(22099, false));
  TEST_ASSERT_TRUE(menu.isOpen());
  TEST_ASSERT_TRUE(menu.update(22100, false));
  TEST_ASSERT_FALSE(menu.isOpen());
  TEST_ASSERT_FALSE(menu.update(22101, false));  // reported once
}

void test_a_press_starts_the_20_seconds_again() {
  SettingsMenu menu;
  openList(menu);
  short1(menu, 20000);  // let go at 20100
  TEST_ASSERT_FALSE(menu.update(40099, false));
  TEST_ASSERT_TRUE(menu.update(40100, false));
}

void test_a_press_of_button_2_starts_the_20_seconds_again() {
  SettingsMenu menu;
  openSetting(menu);
  short2(menu, 20000);
  TEST_ASSERT_FALSE(menu.update(40099, false));
  TEST_ASSERT_TRUE(menu.update(40100, false));
}

void test_an_open_setting_closes_too() {
  SettingsMenu menu;
  openSetting(menu);
  TEST_ASSERT_TRUE(menu.update(25100, false));
  assertScreen(MenuScreen::Closed, menu);
}

void test_a_button_that_stays_down_does_not_keep_the_menu_open() {
  SettingsMenu menu;
  openSetting(menu);
  menu.button1(ButtonEvent::Pressed, 0, 6000, kDefaults, false);
  menu.button1(ButtonEvent::LongPress, 0, 8000, kDefaults, false);
  TEST_ASSERT_FALSE(menu.update(27999, false));
  TEST_ASSERT_TRUE(menu.update(28000, false));
  assertAction(UiAction::None,
               menu.button1(ButtonEvent::Released, 23000, 29000, kDefaults, false).action);
}

void test_the_timeout_across_the_millis_wrap() {
  SettingsMenu menu;
  const uint32_t start = UINT32_MAX - 4999;  // 5000 ms before the wrap
  hold1(menu, start);                        // let go 2900 ms before the wrap
  TEST_ASSERT_TRUE(menu.isOpen());
  TEST_ASSERT_FALSE(menu.update(0, false));
  TEST_ASSERT_FALSE(menu.update(17099, false));
  TEST_ASSERT_TRUE(menu.update(17100, false));
}

void test_the_press_right_after_the_close_across_the_millis_wrap() {
  SettingsMenu menu;
  hold1(menu, UINT32_MAX - 4999);
  short2(menu, UINT32_MAX - 199);  // closed 100 ms before the wrap
  menu.update(100, false);
  assertAction(UiAction::None, short1(menu, 100).action);
  menu.update(300, false);
  assertAction(UiAction::ToggleAc, short1(menu, 300).action);
}

// --- Learning and the setup hotspot -----------------------------------------------------

void test_blocked_the_menu_does_not_open_and_the_hold_does_nothing() {
  SettingsMenu menu;
  assertAction(UiAction::None, hold1(menu, 0, kDefaults, true).action);
  assertScreen(MenuScreen::Closed, menu);
}

void test_blocked_a_short_press_still_toggles_the_ac() {
  SettingsMenu menu;
  assertAction(UiAction::ToggleAc, short1(menu, 0, kDefaults, true).action);
}

void test_blocked_button_2_works_as_on_the_pages() {
  SettingsMenu menu;
  menu.update(0, true);
  assertAction(UiAction::NextPage, short2(menu, 0).action);
  assertAction(UiAction::Hotspot, hold2(menu, 1000).action);
}

void test_the_menu_closes_when_learning_or_the_hotspot_starts() {
  SettingsMenu menu;
  openList(menu);
  TEST_ASSERT_TRUE(menu.update(3000, true));
  assertScreen(MenuScreen::Closed, menu);
}

// --- Values --------------------------------------------------------------------------

void test_auto_off_steps_on_off_on() {
  SettingsMenu menu;
  openSetting(menu);
  SettingsValues values = kDefaults;
  values = short1(menu, 6000, values).values;
  TEST_ASSERT_FALSE(values.autoOff);
  values = short1(menu, 7000, values).values;
  TEST_ASSERT_TRUE(values.autoOff);
}

void test_empty_time_steps_through_the_list_and_wraps() {
  SettingsMenu menu;
  openList(menu);
  short1(menu, 3000);
  hold1(menu, 4000);
  SettingsValues values = kDefaults;  // 15 minutes
  const uint32_t expectedMinutes[] = {30, 60, 120, 5, 10, 15};
  uint32_t now = 7000;
  for (const uint32_t minutes : expectedMinutes) {
    const UiResult result = short1(menu, now, values);
    assertAction(UiAction::ChangeValue, result.action);
    assertItem(MenuItem::EmptyTime, result.item);
    values = result.values;
    TEST_ASSERT_EQUAL_UINT32(minutes * kMinuteMs, values.emptyTimeoutMs);
    now += 1000;
  }
}

void test_quiet_steps_off_on_off() {
  SettingsMenu menu;
  openList(menu);
  short1(menu, 3000);
  short1(menu, 4000);
  hold1(menu, 5000);
  SettingsValues values = short1(menu, 8000).values;
  TEST_ASSERT_TRUE(values.quiet);
  values = short1(menu, 9000, values).values;
  TEST_ASSERT_FALSE(values.quiet);
}

void test_pages_steps_5_s_stay_5_s() {
  SettingsMenu menu;
  openList(menu);
  short1(menu, 3000);
  short1(menu, 4000);
  short1(menu, 5000);
  hold1(menu, 6000);
  SettingsValues values = short1(menu, 9000).values;
  TEST_ASSERT_TRUE(values.pagesStay);
  values = short1(menu, 10000, values).values;
  TEST_ASSERT_FALSE(values.pagesStay);
}

void test_a_change_leaves_the_other_settings_as_they_are() {
  SettingsMenu menu;
  openSetting(menu);
  const SettingsValues before = {true, 123000, true, true};
  const SettingsValues after = short1(menu, 6000, before).values;
  TEST_ASSERT_FALSE(after.autoOff);
  TEST_ASSERT_EQUAL_UINT32(123000, after.emptyTimeoutMs);
  TEST_ASSERT_TRUE(after.quiet);
  TEST_ASSERT_TRUE(after.pagesStay);
}

void test_the_next_value_starts_from_the_present_one_also_when_it_changed_outside() {
  SettingsMenu menu;
  openList(menu);
  short1(menu, 3000);
  hold1(menu, 4000);
  SettingsValues values = short1(menu, 7000).values;  // 30 minutes
  values.emptyTimeoutMs = 5 * kMinuteMs;              // then MQTT says 5
  TEST_ASSERT_EQUAL_UINT32(10 * kMinuteMs, short1(menu, 8000, values).values.emptyTimeoutMs);
}

void test_a_timeout_that_is_not_in_the_list_goes_to_the_next_larger_one() {
  TEST_ASSERT_EQUAL_UINT32(5 * kMinuteMs, nextEmptyTimeoutMs(2 * kMinuteMs));
  TEST_ASSERT_EQUAL_UINT32(10 * kMinuteMs, nextEmptyTimeoutMs(450000));
  TEST_ASSERT_EQUAL_UINT32(60 * kMinuteMs, nextEmptyTimeoutMs(45 * kMinuteMs));
  TEST_ASSERT_EQUAL_UINT32(120 * kMinuteMs, nextEmptyTimeoutMs(119 * kMinuteMs));
  TEST_ASSERT_EQUAL_UINT32(5 * kMinuteMs, nextEmptyTimeoutMs(121 * kMinuteMs));
  TEST_ASSERT_EQUAL_UINT32(5 * kMinuteMs, nextEmptyTimeoutMs(UINT32_MAX));
}

void test_setting_names() {
  TEST_ASSERT_EQUAL_STRING("Auto off", settingName(MenuItem::AutoOff));
  TEST_ASSERT_EQUAL_STRING("Empty time", settingName(MenuItem::EmptyTime));
  TEST_ASSERT_EQUAL_STRING("Quiet", settingName(MenuItem::Quiet));
  TEST_ASSERT_EQUAL_STRING("Pages", settingName(MenuItem::Pages));
}

void test_setting_values_as_text() {
  char text[kSettingValueSize] = {};
  SettingsValues values = kDefaults;
  formatSettingValue(text, sizeof(text), MenuItem::AutoOff, values);
  TEST_ASSERT_EQUAL_STRING("ON", text);
  formatSettingValue(text, sizeof(text), MenuItem::EmptyTime, values);
  TEST_ASSERT_EQUAL_STRING("15 min", text);
  formatSettingValue(text, sizeof(text), MenuItem::Quiet, values);
  TEST_ASSERT_EQUAL_STRING("OFF", text);
  formatSettingValue(text, sizeof(text), MenuItem::Pages, values);
  TEST_ASSERT_EQUAL_STRING("5 s", text);
  values.pagesStay = true;
  formatSettingValue(text, sizeof(text), MenuItem::Pages, values);
  TEST_ASSERT_EQUAL_STRING("STAY", text);
}

void test_the_real_timeout_is_shown_when_it_is_not_in_the_list() {
  char text[kSettingValueSize] = {};
  SettingsValues values = kDefaults;
  values.emptyTimeoutMs = 2 * kMinuteMs;
  formatSettingValue(text, sizeof(text), MenuItem::EmptyTime, values);
  TEST_ASSERT_EQUAL_STRING("2 min", text);
  values.emptyTimeoutMs = 450000;  // the MQTT config takes whole seconds
  formatSettingValue(text, sizeof(text), MenuItem::EmptyTime, values);
  TEST_ASSERT_EQUAL_STRING("450 s", text);
}

// --- With two real buttons --------------------------------------------------------------

void test_rig_a_short_press_toggles_the_ac_once() {
  Rig rig;
  rig.run(100);
  rig.press1(300);
  TEST_ASSERT_EQUAL_INT(1, rig.times(UiAction::ToggleAc));
  TEST_ASSERT_EQUAL_INT(0, rig.times(UiAction::OpenMenu));
}

void test_rig_a_hold_never_gives_a_short_press() {
  const uint32_t holds[] = {2010, 2100, 3000, 10000, 30000};
  for (const uint32_t ms : holds) {
    Rig rig;
    rig.run(100);
    rig.press1(ms);
    rig.run(500);
    TEST_ASSERT_EQUAL_INT(0, rig.times(UiAction::ToggleAc));
    TEST_ASSERT_EQUAL_INT(1, rig.times(UiAction::OpenMenu));
    TEST_ASSERT_EQUAL_INT(0, rig.times(UiAction::NextSetting));
  }
}

void test_rig_every_press_length_is_either_the_ac_or_the_menu() {
  for (uint32_t ms = 1900; ms <= 2100; ms += 10) {
    Rig rig;
    rig.run(100);
    rig.press1(ms);
    TEST_ASSERT_EQUAL_INT(ms < kMenuHoldMs ? 1 : 0, rig.times(UiAction::ToggleAc));
  }
}

void test_rig_a_stalled_loop_does_not_turn_a_hold_into_an_ac_press() {
  Rig rig;
  rig.run(100);
  rig.down1 = true;
  rig.run(1900);
  rig.down1 = false;
  rig.step(600);  // the loop was busy: it sees the release only now, 2.5 s after the press
  rig.run(200);
  TEST_ASSERT_EQUAL_INT(0, rig.times(UiAction::ToggleAc));
  TEST_ASSERT_EQUAL_INT(0, rig.times(UiAction::OpenMenu));
}

void test_rig_no_press_around_the_timeout_switches_the_ac_before_the_menu_is_gone() {
  // The menu closes 20 s after the release of the opening hold. A press that begins from
  // 200 ms before until 250 ms after that does nothing to the AC.
  for (uint32_t offset = 0; offset <= 450; offset += 10) {
    Rig rig;
    rig.run(100);
    rig.press1(2500);
    rig.run(19740 + offset);
    rig.press1(100);
    rig.run(500);
    TEST_ASSERT_EQUAL_INT(0, rig.times(UiAction::ToggleAc));
  }
}

void test_rig_after_the_timeout_button_1_is_the_ac_button_again() {
  Rig rig;
  rig.run(100);
  rig.press1(2500);
  rig.run(21000);
  TEST_ASSERT_EQUAL_INT(1, rig.closedByItself);
  rig.press1(100);
  TEST_ASSERT_EQUAL_INT(1, rig.times(UiAction::ToggleAc));
}

void test_rig_button_2_held_in_the_menu_opens_the_hotspot_once() {
  Rig rig;
  rig.run(100);
  rig.press1(2500);
  rig.press2(7000);
  TEST_ASSERT_EQUAL_INT(1, rig.times(UiAction::Hotspot));
  TEST_ASSERT_EQUAL_INT(0, rig.times(UiAction::CloseMenu));
  TEST_ASSERT_EQUAL_INT(0, rig.times(UiAction::NextPage));
  TEST_ASSERT_FALSE(rig.menu.isOpen());
}

void test_rig_the_hotspot_opens_while_button_1_is_held_in_the_menu() {
  Rig rig;
  rig.run(100);
  rig.press1(2500);
  rig.down1 = true;
  rig.run(500);
  rig.blocked = true;
  rig.run(300);
  rig.down1 = false;
  rig.run(200);
  TEST_ASSERT_EQUAL_INT(1, rig.closedByItself);
  TEST_ASSERT_EQUAL_INT(0, rig.times(UiAction::ToggleAc));
}

void test_rig_a_button_that_is_stuck_at_start_does_nothing_for_a_minute() {
  Rig rig;
  rig.down1 = true;
  rig.run(60000);
  rig.down1 = false;
  rig.run(200);
  TEST_ASSERT_EQUAL_INT(0, rig.times(UiAction::ToggleAc));
  TEST_ASSERT_EQUAL_INT(0, rig.times(UiAction::OpenMenu));
  rig.press1(200);
  TEST_ASSERT_EQUAL_INT(1, rig.times(UiAction::ToggleAc));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_the_times_are_the_decided_ones);
  RUN_TEST(test_pages_button_1_short_toggles_the_ac_when_let_go);
  RUN_TEST(test_pages_button_1_held_opens_the_menu_and_never_toggles_the_ac);
  RUN_TEST(test_pages_button_2_short_is_the_next_page);
  RUN_TEST(test_pages_button_2_held_is_the_hotspot);
  RUN_TEST(test_list_button_1_short_goes_through_the_settings_and_wraps);
  RUN_TEST(test_list_button_1_held_opens_the_selected_setting);
  RUN_TEST(test_list_button_2_short_closes_the_menu);
  RUN_TEST(test_list_button_2_held_closes_the_menu_then_the_hotspot);
  RUN_TEST(test_setting_button_1_short_changes_the_value);
  RUN_TEST(test_setting_button_1_held_does_nothing);
  RUN_TEST(test_setting_button_2_short_goes_back_to_the_list_at_the_same_setting);
  RUN_TEST(test_setting_button_2_held_closes_the_menu_then_the_hotspot);
  RUN_TEST(test_the_menu_opens_at_the_first_setting_every_time);
  RUN_TEST(test_a_release_after_2_seconds_without_a_long_press_event_does_nothing);
  RUN_TEST(test_no_press_in_the_menu_ever_toggles_the_ac);
  RUN_TEST(test_menu_closed_by_the_timeout_while_button_1_is_down_the_release_does_nothing);
  RUN_TEST(test_menu_closed_while_button_1_is_down_a_later_long_press_does_not_open_it);
  RUN_TEST(test_menu_closed_by_button_2_while_button_1_is_down_the_release_does_nothing);
  RUN_TEST(test_back_to_the_list_while_button_1_is_down_the_release_does_nothing);
  RUN_TEST(test_a_press_right_after_the_menu_closed_does_nothing);
  RUN_TEST(test_a_press_300_ms_after_the_menu_closed_is_for_the_ac_again);
  RUN_TEST(test_menu_closed_by_itself_while_button_2_is_down_the_release_is_not_next_page);
  RUN_TEST(test_menu_closed_by_itself_while_button_2_is_down_the_hold_still_opens_the_hotspot);
  RUN_TEST(test_a_button_that_is_stuck_at_start_does_nothing);
  RUN_TEST(test_the_menu_closes_20_seconds_after_the_last_button_event);
  RUN_TEST(test_a_press_starts_the_20_seconds_again);
  RUN_TEST(test_a_press_of_button_2_starts_the_20_seconds_again);
  RUN_TEST(test_an_open_setting_closes_too);
  RUN_TEST(test_a_button_that_stays_down_does_not_keep_the_menu_open);
  RUN_TEST(test_the_timeout_across_the_millis_wrap);
  RUN_TEST(test_the_press_right_after_the_close_across_the_millis_wrap);
  RUN_TEST(test_blocked_the_menu_does_not_open_and_the_hold_does_nothing);
  RUN_TEST(test_blocked_a_short_press_still_toggles_the_ac);
  RUN_TEST(test_blocked_button_2_works_as_on_the_pages);
  RUN_TEST(test_the_menu_closes_when_learning_or_the_hotspot_starts);
  RUN_TEST(test_auto_off_steps_on_off_on);
  RUN_TEST(test_empty_time_steps_through_the_list_and_wraps);
  RUN_TEST(test_quiet_steps_off_on_off);
  RUN_TEST(test_pages_steps_5_s_stay_5_s);
  RUN_TEST(test_a_change_leaves_the_other_settings_as_they_are);
  RUN_TEST(test_the_next_value_starts_from_the_present_one_also_when_it_changed_outside);
  RUN_TEST(test_a_timeout_that_is_not_in_the_list_goes_to_the_next_larger_one);
  RUN_TEST(test_setting_names);
  RUN_TEST(test_setting_values_as_text);
  RUN_TEST(test_the_real_timeout_is_shown_when_it_is_not_in_the_list);
  RUN_TEST(test_rig_a_short_press_toggles_the_ac_once);
  RUN_TEST(test_rig_a_hold_never_gives_a_short_press);
  RUN_TEST(test_rig_every_press_length_is_either_the_ac_or_the_menu);
  RUN_TEST(test_rig_a_stalled_loop_does_not_turn_a_hold_into_an_ac_press);
  RUN_TEST(test_rig_no_press_around_the_timeout_switches_the_ac_before_the_menu_is_gone);
  RUN_TEST(test_rig_after_the_timeout_button_1_is_the_ac_button_again);
  RUN_TEST(test_rig_button_2_held_in_the_menu_opens_the_hotspot_once);
  RUN_TEST(test_rig_the_hotspot_opens_while_button_1_is_held_in_the_menu);
  RUN_TEST(test_rig_a_button_that_is_stuck_at_start_does_nothing_for_a_minute);
  return UNITY_END();
}
