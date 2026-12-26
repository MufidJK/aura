// Unit tests of Navigation: the screens of the OLED and what every button press means
// (lib/aura_ui/navigation.cpp). Run on the computer: pio test -e native
//
// The first part gives the navigation button events directly. The second part ("Rig")
// drives two real Button objects every 10 ms, as the application does.
// The most important check: a press in Tabs, Settings, or WiFi never gives ToggleAc.

#include <stdint.h>

#include <unity.h>

#include "button.h"
#include "navigation.h"

// Unity looks for these two by their C names.
extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

namespace {

constexpr uint32_t kMinuteMs = 60000;
constexpr SettingsValues kDefaults = {true, 15 * kMinuteMs, false, false, 5000};
constexpr UiBlock kFree = {false, false};
constexpr UiBlock kHotspot = {true, false};
constexpr UiBlock kLearning = {false, true};

void assertAction(UiAction expected, UiAction actual) {
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(expected), static_cast<uint8_t>(actual));
}
void assertScreen(Screen expected, const Navigation &nav) {
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(expected), static_cast<uint8_t>(nav.screen()));
}
void assertTab(Tab expected, const Navigation &nav) {
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(expected), static_cast<uint8_t>(nav.tab()));
}
void assertRow(uint8_t expected, const Navigation &nav) {
  TEST_ASSERT_EQUAL_UINT8(expected, nav.row());
}

// Presses with a running clock. Each one is a whole press, and afterwards the clock is
// past the grace time, so that the next press counts.
struct Pad {
  Navigation nav;
  uint32_t now = 1000;
  SettingsValues values = kDefaults;
  UiBlock block = kFree;
  bool wakeOnly = false;

  UiResult press1(uint32_t heldMs, bool longEvent) {
    nav.update(now, block);
    assertAction(UiAction::None,
                 nav.button1(ButtonEvent::Pressed, 0, now, values, block, wakeOnly).action);
    UiResult result = {};
    if (longEvent) {
      now += kMenuHoldMs;
      result = nav.button1(ButtonEvent::LongPress, 0, now, values, block, false);
      now += 100;
      assertAction(
          UiAction::None,
          nav.button1(ButtonEvent::Released, heldMs, now, values, block, false).action);
    } else {
      now += heldMs;
      result = nav.button1(ButtonEvent::Released, heldMs, now, values, block, false);
    }
    now += 1000;
    return result;
  }
  UiResult short1() { return press1(100, false); }
  UiResult hold1() { return press1(kMenuHoldMs + 100, true); }

  UiResult short2() {
    nav.update(now, block);
    assertAction(UiAction::None, nav.button2(ButtonEvent::Pressed, 0, now, block, wakeOnly).action);
    now += 100;
    const UiResult result = nav.button2(ButtonEvent::Released, 100, now, block, false);
    now += 1000;
    return result;
  }
  UiResult hold2() {
    nav.update(now, block);
    assertAction(UiAction::None, nav.button2(ButtonEvent::Pressed, 0, now, block, wakeOnly).action);
    now += kLongPressMs;
    const UiResult result = nav.button2(ButtonEvent::LongPress, 0, now, block, false);
    now += 100;
    assertAction(UiAction::None,
                 nav.button2(ButtonEvent::Released, kLongPressMs + 100, now, block, false).action);
    now += 1000;
    return result;
  }

  // Ways to every screen, from Home.
  void toTabs(Tab tab) {
    assertAction(UiAction::OpenTabs, short2().action);
    while (nav.tab() != tab) short2();
  }
  void toSettings(uint8_t row = 0) {
    toTabs(Tab::Settings);
    assertAction(UiAction::OpenTab, short1().action);
    for (uint8_t i = 0; i < row; i++) short2();
  }
  void toFeatures() {
    toTabs(Tab::Features);
    assertAction(UiAction::OpenTab, short1().action);
  }
  void toWifi(uint8_t row = 0) {
    toTabs(Tab::Wifi);
    assertAction(UiAction::OpenTab, short1().action);
    for (uint8_t i = 0; i < row; i++) short2();
  }
};

constexpr uint8_t kRowSlides = static_cast<uint8_t>(SettingRow::Slides);
constexpr uint8_t kRowSlideTime = static_cast<uint8_t>(SettingRow::SlideTime);
constexpr uint8_t kRowAutoOff = static_cast<uint8_t>(SettingRow::AutoOff);
constexpr uint8_t kRowEmptyTime = static_cast<uint8_t>(SettingRow::EmptyTime);
constexpr uint8_t kRowQuiet = static_cast<uint8_t>(SettingRow::Quiet);
constexpr uint8_t kRowBack = static_cast<uint8_t>(SettingRow::Back);
constexpr uint8_t kRowChangeWifi = static_cast<uint8_t>(WifiRow::ChangeWifi);
constexpr uint8_t kRowWifiBack = static_cast<uint8_t>(WifiRow::Back);

// Two real buttons in front of the navigation, polled every 10 ms.
struct Rig {
  Button button1{kMenuHoldMs};
  Button button2{kLongPressMs};
  Navigation nav;
  bool down1 = false;
  bool down2 = false;
  UiBlock block = kFree;
  bool panelOff = false;
  uint32_t now = 0;
  int count[kUiActionCount] = {};

  int times(UiAction action) const { return count[static_cast<uint8_t>(action)]; }

  void step(uint32_t stepMs) {
    now += stepMs;
    nav.update(now, block);
    const ButtonEvent event1 = button1.update(down1, now);
    count[static_cast<uint8_t>(
        nav.button1(event1, button1.heldMs(), now, kDefaults, block, panelOff).action)]++;
    const ButtonEvent event2 = button2.update(down2, now);
    count[static_cast<uint8_t>(
        nav.button2(event2, button2.heldMs(), now, block, panelOff).action)]++;
  }
  void run(uint32_t ms) {
    for (uint32_t i = 0; i < ms; i += 10) step(10);
  }
  void press1(uint32_t ms) {
    down1 = true;
    run(ms);
    down1 = false;
    run(600);
  }
  void press2(uint32_t ms) {
    down2 = true;
    run(ms);
    down2 = false;
    run(600);
  }
};

}  // namespace

// --- The table: Home --------------------------------------------------------------------

void test_the_times_are_the_decided_ones() {
  TEST_ASSERT_EQUAL_UINT32(2000, kMenuHoldMs);
  TEST_ASSERT_EQUAL_UINT32(20000, kMenuTimeoutMs);
  TEST_ASSERT_EQUAL_UINT32(500, kMenuCloseGraceMs);
  TEST_ASSERT_EQUAL_UINT32(5000, kLongPressMs);
}

void test_after_boot_the_screen_is_home_and_the_selected_tab_is_settings() {
  Navigation nav;
  assertScreen(Screen::Home, nav);
  assertTab(Tab::Settings, nav);
}

void test_home_button_1_short_asks_for_the_ac() {
  Pad pad;
  assertAction(UiAction::ToggleAc, pad.short1().action);
  assertScreen(Screen::Home, pad.nav);
}

void test_home_button_1_held_opens_the_tabs() {
  Pad pad;
  assertAction(UiAction::OpenTabs, pad.hold1().action);
  assertScreen(Screen::Tabs, pad.nav);
}

void test_home_button_2_short_opens_the_tabs() {
  Pad pad;
  assertAction(UiAction::OpenTabs, pad.short2().action);
  assertScreen(Screen::Tabs, pad.nav);
}

void test_home_button_2_held_is_the_hotspot() {
  Pad pad;
  assertAction(UiAction::Hotspot, pad.hold2().action);
  assertScreen(Screen::Home, pad.nav);
}

// --- The table: Tabs --------------------------------------------------------------------

void test_tabs_button_1_short_opens_the_selected_tab() {
  const Screen screens[] = {Screen::Settings, Screen::Features, Screen::Wifi};
  for (uint8_t i = 0; i < kTabCount; i++) {
    Pad pad;
    pad.toTabs(static_cast<Tab>(i));
    assertAction(UiAction::OpenTab, pad.short1().action);
    assertScreen(screens[i], pad.nav);
    assertRow(0, pad.nav);
  }
}

void test_tabs_button_2_short_is_the_next_tab_and_wraps() {
  Pad pad;
  pad.toTabs(Tab::Settings);
  assertAction(UiAction::NextTab, pad.short2().action);
  assertTab(Tab::Features, pad.nav);
  pad.short2();
  assertTab(Tab::Wifi, pad.nav);
  pad.short2();
  assertTab(Tab::Settings, pad.nav);
}

void test_tabs_button_1_held_goes_home() {
  Pad pad;
  pad.toTabs(Tab::Wifi);
  assertAction(UiAction::Home, pad.hold1().action);
  assertScreen(Screen::Home, pad.nav);
}

void test_tabs_open_at_the_tab_that_was_used_last() {
  Pad pad;
  pad.toWifi();
  pad.hold1();  // back to Tabs
  assertTab(Tab::Wifi, pad.nav);
  pad.short2();  // Settings is only selected, not used
  pad.hold1();   // Home
  pad.short2();
  assertTab(Tab::Wifi, pad.nav);
}

// --- The table: Settings ----------------------------------------------------------------

void test_settings_button_2_short_goes_through_the_rows_and_wraps() {
  Pad pad;
  pad.toSettings();
  for (uint8_t i = 1; i <= kSettingRowCount; i++) {
    assertAction(UiAction::NextRow, pad.short2().action);
    assertRow(i % kSettingRowCount, pad.nav);
  }
}

void test_settings_button_1_short_changes_the_selected_value_at_once() {
  for (uint8_t row = 0; row < kRowBack; row++) {
    Pad pad;
    pad.toSettings(row);
    const UiResult result = pad.short1();
    assertAction(UiAction::ChangeValue, result.action);
    TEST_ASSERT_EQUAL_UINT8(row, static_cast<uint8_t>(result.row));
    assertScreen(Screen::Settings, pad.nav);
    assertRow(row, pad.nav);
  }
}

void test_settings_button_1_on_back_goes_to_the_tabs() {
  Pad pad;
  pad.toSettings(kRowBack);
  assertAction(UiAction::OpenTabs, pad.short1().action);
  assertScreen(Screen::Tabs, pad.nav);
  assertTab(Tab::Settings, pad.nav);
}

void test_settings_button_1_held_goes_back_to_the_tabs() {
  Pad pad;
  pad.toSettings(kRowQuiet);
  assertAction(UiAction::OpenTabs, pad.hold1().action);
  assertScreen(Screen::Tabs, pad.nav);
}

void test_settings_open_at_the_first_row_every_time() {
  Pad pad;
  pad.toSettings(kRowQuiet);
  pad.hold1();
  pad.short1();
  assertScreen(Screen::Settings, pad.nav);
  assertRow(kRowSlides, pad.nav);
}

// --- The table: Features ----------------------------------------------------------------

void test_features_button_1_short_asks_for_the_ac() {
  Pad pad;
  pad.toFeatures();
  assertAction(UiAction::ToggleAc, pad.short1().action);
  assertScreen(Screen::Features, pad.nav);
}

void test_features_button_2_short_is_the_next_slide() {
  Pad pad;
  pad.toFeatures();
  assertAction(UiAction::NextSlide, pad.short2().action);
  assertScreen(Screen::Features, pad.nav);
}

void test_features_button_1_held_goes_back_to_the_tabs() {
  Pad pad;
  pad.toFeatures();
  assertAction(UiAction::OpenTabs, pad.hold1().action);
  assertScreen(Screen::Tabs, pad.nav);
  assertTab(Tab::Features, pad.nav);
}

// --- The table: WiFi --------------------------------------------------------------------

void test_wifi_button_2_short_goes_through_the_two_rows_and_wraps() {
  Pad pad;
  pad.toWifi();
  assertRow(kRowChangeWifi, pad.nav);
  assertAction(UiAction::NextRow, pad.short2().action);
  assertRow(kRowWifiBack, pad.nav);
  pad.short2();
  assertRow(kRowChangeWifi, pad.nav);
}

void test_wifi_change_opens_the_hotspot_and_leaves_to_home() {
  Pad pad;
  pad.toWifi(kRowChangeWifi);
  assertAction(UiAction::OpenHotspot, pad.short1().action);
  assertScreen(Screen::Home, pad.nav);
}

void test_wifi_back_goes_to_the_tabs() {
  Pad pad;
  pad.toWifi(kRowWifiBack);
  assertAction(UiAction::OpenTabs, pad.short1().action);
  assertScreen(Screen::Tabs, pad.nav);
  assertTab(Tab::Wifi, pad.nav);
}

void test_wifi_button_1_held_goes_back_to_the_tabs() {
  Pad pad;
  pad.toWifi();
  assertAction(UiAction::OpenTabs, pad.hold1().action);
  assertScreen(Screen::Tabs, pad.nav);
}

void test_button_2_held_goes_home_then_the_hotspot_from_every_screen() {
  for (int where = 0; where < 5; where++) {
    Pad pad;
    if (where == 1) pad.toTabs(Tab::Features);
    if (where == 2) pad.toSettings(kRowQuiet);
    if (where == 3) pad.toFeatures();
    if (where == 4) pad.toWifi(kRowWifiBack);
    assertAction(UiAction::Hotspot, pad.hold2().action);
    assertScreen(Screen::Home, pad.nav);
  }
}

// --- The safety rule --------------------------------------------------------------------

// Every screen that is not an AC screen, with every selection.
void buildNonAcScreen(Pad &pad, int which) {
  if (which < kTabCount) {
    pad.toTabs(static_cast<Tab>(which));
  } else if (which < kTabCount + kSettingRowCount) {
    pad.toSettings(static_cast<uint8_t>(which - kTabCount));
  } else {
    pad.toWifi(static_cast<uint8_t>(which - kTabCount - kSettingRowCount));
  }
}

void test_no_press_in_tabs_settings_or_wifi_ever_returns_the_ac_action() {
  const ButtonEvent events[] = {ButtonEvent::None, ButtonEvent::Pressed, ButtonEvent::LongPress,
                                ButtonEvent::Released, ButtonEvent::StuckAtStart};
  const uint32_t holds[] = {0, 100, kMenuHoldMs - 1, kMenuHoldMs, kLongPressMs, UINT32_MAX};
  const UiBlock blocks[] = {kFree, kHotspot, kLearning};
  const int screens = kTabCount + kSettingRowCount + kWifiRowCount;
  for (int which = 0; which < screens; which++) {
    for (int button = 1; button <= 2; button++) {
      for (const ButtonEvent event : events) {
        for (const uint32_t heldMs : holds) {
          for (const UiBlock &block : blocks) {
            for (int wake = 0; wake < 2; wake++) {
              Pad pad;
              buildNonAcScreen(pad, which);
              // The event alone, and after a press that began on this screen.
              for (int began = 0; began < 2; began++) {
                Navigation nav = pad.nav;
                if (began == 1) {
                  if (button == 1) {
                    nav.button1(ButtonEvent::Pressed, 0, pad.now, pad.values, kFree, wake != 0);
                  } else {
                    nav.button2(ButtonEvent::Pressed, 0, pad.now, kFree, wake != 0);
                  }
                }
                const UiResult result =
                    button == 1 ? nav.button1(event, heldMs, pad.now + 100, pad.values, block,
                                              wake != 0)
                                : nav.button2(event, heldMs, pad.now + 100, block, wake != 0);
                TEST_ASSERT_TRUE(result.action != UiAction::ToggleAc);
              }
            }
          }
        }
      }
    }
  }
}

void test_only_a_press_that_began_on_home_or_features_returns_the_ac_action() {
  // Every order of 6 presses (short 1, hold 1, short 2) from every non-AC screen.
  for (int which = 0; which < kTabCount + kSettingRowCount + kWifiRowCount; which++) {
    Pad start;
    buildNonAcScreen(start, which);
    for (int code = 0; code < 729; code++) {
      Pad pad = start;
      for (int step = 0, rest = code; step < 6; step++, rest /= 3) {
        const Screen before = pad.nav.screen();
        const UiResult result = rest % 3 == 0   ? pad.short1()
                                : rest % 3 == 1 ? pad.hold1()
                                                : pad.short2();
        if (result.action == UiAction::ToggleAc) {
          TEST_ASSERT_TRUE(before == Screen::Home || before == Screen::Features);
        }
      }
    }
  }
}

// --- Press origin, hold, and grace ------------------------------------------------------

void test_a_press_that_reached_2_seconds_is_never_a_short_press() {
  // The loop was busy while the 2 seconds passed: no long press was reported.
  Navigation nav;
  nav.button1(ButtonEvent::Pressed, 0, 0, kDefaults, kFree, false);
  assertAction(UiAction::None,
               nav.button1(ButtonEvent::Released, 2000, 2400, kDefaults, kFree, false).action);
  nav.button2(ButtonEvent::Pressed, 0, 3000, kFree, false);
  assertAction(UiAction::None,
               nav.button2(ButtonEvent::Released, 2000, 5400, kFree, false).action);
  assertScreen(Screen::Home, nav);
}

void test_a_release_on_another_screen_does_nothing() {
  Navigation nav;
  nav.button1(ButtonEvent::Pressed, 0, 0, kDefaults, kFree, false);
  nav.button2(ButtonEvent::Pressed, 0, 10, kFree, false);
  assertAction(UiAction::OpenTabs,
               nav.button2(ButtonEvent::Released, 100, 110, kFree, false).action);
  assertAction(UiAction::None,
               nav.button1(ButtonEvent::Released, 200, 200, kDefaults, kFree, false).action);
  assertScreen(Screen::Tabs, nav);
}

void test_a_release_after_the_hotspot_opened_does_nothing() {
  Navigation nav;
  nav.button1(ButtonEvent::Pressed, 0, 0, kDefaults, kFree, false);
  assertAction(UiAction::None,
               nav.button1(ButtonEvent::Released, 200, 200, kDefaults, kHotspot, false).action);
}

void test_a_release_after_learning_started_does_nothing() {
  Navigation nav;
  nav.button1(ButtonEvent::Pressed, 0, 0, kDefaults, kFree, false);
  assertAction(UiAction::None,
               nav.button1(ButtonEvent::Released, 200, 200, kDefaults, kLearning, false).action);
}

void test_a_press_right_after_the_tabs_closed_by_themselves_does_nothing() {
  Pad pad;
  pad.toTabs(Tab::Settings);  // the last event was 1000 ms ago
  const uint32_t closed = pad.now - 1000 + kMenuTimeoutMs;
  TEST_ASSERT_TRUE(pad.nav.update(closed, kFree) == UiUpdate::TimedOut);
  pad.nav.button1(ButtonEvent::Pressed, 0, closed + kMenuCloseGraceMs - 1, kDefaults, kFree, false);
  assertAction(UiAction::None, pad.nav.button1(ButtonEvent::Released, 100,
                                               closed + kMenuCloseGraceMs + 99, kDefaults, kFree,
                                               false)
                                   .action);
  pad.nav.button1(ButtonEvent::Pressed, 0, closed + kMenuCloseGraceMs + 200, kDefaults, kFree,
                  false);
  assertAction(UiAction::ToggleAc, pad.nav.button1(ButtonEvent::Released, 100,
                                                   closed + kMenuCloseGraceMs + 300, kDefaults,
                                                   kFree, false)
                                       .action);
}

void test_the_grace_also_counts_when_features_is_opened() {
  // The tabs may still be on the screen when the finger goes down again.
  Navigation nav;
  nav.button2(ButtonEvent::Pressed, 0, 0, kFree, false);
  nav.button2(ButtonEvent::Released, 100, 100, kFree, false);
  nav.button2(ButtonEvent::Pressed, 0, 1000, kFree, false);
  nav.button2(ButtonEvent::Released, 100, 1100, kFree, false);  // Features selected
  nav.button1(ButtonEvent::Pressed, 0, 2000, kDefaults, kFree, false);
  nav.button1(ButtonEvent::Released, 100, 2100, kDefaults, kFree, false);
  assertScreen(Screen::Features, nav);
  nav.button1(ButtonEvent::Pressed, 0, 2200, kDefaults, kFree, false);
  assertAction(UiAction::None,
               nav.button1(ButtonEvent::Released, 100, 2300, kDefaults, kFree, false).action);
}

void test_a_button_that_is_stuck_at_start_does_nothing() {
  Navigation nav;
  assertAction(UiAction::None, nav.button1(ButtonEvent::StuckAtStart, 0, 0, kDefaults, kFree,
                                           false)
                                   .action);
  assertAction(UiAction::None,
               nav.button2(ButtonEvent::StuckAtStart, 0, 0, kFree, false).action);
  assertScreen(Screen::Home, nav);
}

// --- The timeout ------------------------------------------------------------------------

void test_tabs_settings_and_wifi_time_out_after_exactly_20_seconds() {
  for (int where = 0; where < 3; where++) {
    Pad pad;
    if (where == 0) pad.toTabs(Tab::Settings);
    if (where == 1) pad.toSettings();
    if (where == 2) pad.toWifi();
    const uint32_t last = pad.now - 1000;  // the last button event
    TEST_ASSERT_TRUE(pad.nav.update(last + 19999, kFree) == UiUpdate::None);
    TEST_ASSERT_TRUE(pad.nav.update(last + 20000, kFree) == UiUpdate::TimedOut);
    assertScreen(Screen::Home, pad.nav);
    TEST_ASSERT_TRUE(pad.nav.update(last + 20001, kFree) == UiUpdate::None);  // reported once
  }
}

void test_features_and_home_never_time_out() {
  Pad pad;
  TEST_ASSERT_TRUE(pad.nav.update(pad.now + 1000000, kFree) == UiUpdate::None);
  pad.toFeatures();
  TEST_ASSERT_TRUE(pad.nav.update(pad.now + 1000000, kFree) == UiUpdate::None);
  assertScreen(Screen::Features, pad.nav);
}

void test_the_timeout_across_the_millis_wrap() {
  Pad pad;
  pad.now = UINT32_MAX - 4999;
  pad.toTabs(Tab::Settings);
  const uint32_t last = pad.now - 1000;  // wrapped or not, the difference counts
  TEST_ASSERT_TRUE(pad.nav.update(last + 19999, kFree) == UiUpdate::None);
  TEST_ASSERT_TRUE(pad.nav.update(last + 20000, kFree) == UiUpdate::TimedOut);
}

void test_the_grace_across_the_millis_wrap() {
  Pad pad;
  pad.now = UINT32_MAX - 2000;
  pad.toTabs(Tab::Settings);
  const uint32_t closed = UINT32_MAX - 99;
  pad.nav.update(closed, kHotspot);  // closed by itself, 100 ms before the wrap
  assertScreen(Screen::Home, pad.nav);
  pad.nav.update(100, kFree);
  pad.nav.button1(ButtonEvent::Pressed, 0, 100, kDefaults, kFree, false);
  assertAction(UiAction::None,
               pad.nav.button1(ButtonEvent::Released, 100, 200, kDefaults, kFree, false).action);
  pad.nav.update(600, kFree);
  pad.nav.button1(ButtonEvent::Pressed, 0, 600, kDefaults, kFree, false);
  assertAction(UiAction::ToggleAc,
               pad.nav.button1(ButtonEvent::Released, 100, 700, kDefaults, kFree, false).action);
}

// --- Blocked: the hotspot is open, or a code is learned ---------------------------------

void test_blocked_the_tabs_do_not_open() {
  const UiBlock blocks[] = {kHotspot, kLearning};
  for (const UiBlock &block : blocks) {
    Pad pad;
    pad.block = block;
    assertAction(UiAction::None, pad.short2().action);
    assertScreen(Screen::Home, pad.nav);
  }
  Pad pad;
  pad.block = kLearning;
  assertAction(UiAction::None, pad.hold1().action);
  assertScreen(Screen::Home, pad.nav);
}

void test_blocked_tabs_settings_and_wifi_return_to_home() {
  for (int where = 0; where < 3; where++) {
    Pad pad;
    if (where == 0) pad.toTabs(Tab::Settings);
    if (where == 1) pad.toSettings();
    if (where == 2) pad.toWifi();
    TEST_ASSERT_TRUE(pad.nav.update(pad.now, kLearning) == UiUpdate::Blocked);
    assertScreen(Screen::Home, pad.nav);
  }
}

void test_blocked_features_stays_underneath() {
  Pad pad;
  pad.toFeatures();
  TEST_ASSERT_TRUE(pad.nav.update(pad.now, kLearning) == UiUpdate::None);
  assertScreen(Screen::Features, pad.nav);
}

void test_blocked_a_short_press_of_button_1_still_asks_for_the_ac() {
  const UiBlock blocks[] = {kHotspot, kLearning};
  for (const UiBlock &block : blocks) {
    Pad pad;
    pad.block = block;
    assertAction(UiAction::ToggleAc, pad.short1().action);
  }
}

void test_button_1_held_closes_the_open_hotspot() {
  Pad pad;
  pad.block = kHotspot;
  assertAction(UiAction::CloseHotspot, pad.hold1().action);
}

void test_button_2_held_is_the_hotspot_also_while_blocked() {
  Pad pad;
  pad.block = kHotspot;
  assertAction(UiAction::Hotspot, pad.hold2().action);
}

// --- A press on a dark screen -----------------------------------------------------------

void test_a_press_that_begins_while_the_panel_is_off_only_wakes_it() {
  Pad pad;
  pad.wakeOnly = true;
  assertAction(UiAction::None, pad.short1().action);
  assertAction(UiAction::None, pad.short2().action);
  assertAction(UiAction::None, pad.hold1().action);
  assertScreen(Screen::Home, pad.nav);
  pad.wakeOnly = false;  // the panel is on now
  assertAction(UiAction::ToggleAc, pad.short1().action);
}

void test_a_wake_press_does_nothing_on_every_screen() {
  for (int where = 0; where < 4; where++) {
    Pad pad;
    if (where == 0) pad.toTabs(Tab::Settings);
    if (where == 1) pad.toSettings();
    if (where == 2) pad.toFeatures();
    if (where == 3) pad.toWifi();
    const Screen before = pad.nav.screen();
    pad.wakeOnly = true;
    assertAction(UiAction::None, pad.short1().action);
    assertAction(UiAction::None, pad.short2().action);
    assertScreen(before, pad.nav);
  }
}

void test_the_5_second_hold_works_with_the_panel_off() {
  Pad pad;
  pad.wakeOnly = true;
  assertAction(UiAction::Hotspot, pad.hold2().action);
}

void test_without_a_working_oled_the_first_press_asks_for_the_ac() {
  // The application passes false when the OLED is missing or does not answer.
  Pad pad;
  assertAction(UiAction::ToggleAc, pad.short1().action);
}

void test_the_wake_decision_counts_from_the_begin_of_the_press() {
  Navigation nav;
  nav.button1(ButtonEvent::Pressed, 0, 0, kDefaults, kFree, true);
  assertAction(UiAction::None,
               nav.button1(ButtonEvent::Released, 100, 100, kDefaults, kFree, false).action);
  nav.button1(ButtonEvent::Pressed, 0, 1000, kDefaults, kFree, false);
  assertAction(UiAction::ToggleAc,
               nav.button1(ButtonEvent::Released, 100, 1100, kDefaults, kFree, true).action);
}

// --- The page command -------------------------------------------------------------------

void test_show_features_opens_it_from_every_screen() {
  Pad pad;
  pad.toSettings();
  pad.nav.showFeatures(pad.now);
  assertScreen(Screen::Features, pad.nav);
  pad.hold1();
  assertTab(Tab::Features, pad.nav);
}

// --- The values -------------------------------------------------------------------------

void test_slides_steps_auto_stay_auto() {
  Pad pad;
  pad.toSettings(kRowSlides);
  pad.values = pad.short1().values;
  TEST_ASSERT_TRUE(pad.values.slidesStay);
  pad.values = pad.short1().values;
  TEST_ASSERT_FALSE(pad.values.slidesStay);
}

void test_slide_time_steps_through_the_list_and_wraps() {
  Pad pad;
  pad.toSettings(kRowSlideTime);
  const uint32_t expected[] = {10000, 15000, 30000, 60000, 3000, 5000};
  for (const uint32_t ms : expected) {
    pad.values = pad.short1().values;
    TEST_ASSERT_EQUAL_UINT32(ms, pad.values.slideTimeMs);
  }
}

void test_a_slide_time_that_is_not_in_the_list_goes_to_the_next_larger_one() {
  Pad pad;
  pad.toSettings(kRowSlideTime);
  pad.values.slideTimeMs = 7000;
  TEST_ASSERT_EQUAL_UINT32(10000, pad.short1().values.slideTimeMs);
  pad.values.slideTimeMs = 90000;
  TEST_ASSERT_EQUAL_UINT32(3000, pad.short1().values.slideTimeMs);
}

void test_auto_off_and_quiet_toggle() {
  Pad pad;
  pad.toSettings(kRowAutoOff);
  TEST_ASSERT_FALSE(pad.short1().values.autoOff);
  Pad quiet;
  quiet.toSettings(kRowQuiet);
  TEST_ASSERT_TRUE(quiet.short1().values.quiet);
}

void test_empty_time_steps_through_the_list_and_wraps() {
  Pad pad;
  pad.toSettings(kRowEmptyTime);
  const uint32_t expected[] = {30, 60, 120, 5, 10, 15};
  for (const uint32_t minutes : expected) {
    pad.values = pad.short1().values;
    TEST_ASSERT_EQUAL_UINT32(minutes * kMinuteMs, pad.values.emptyTimeoutMs);
  }
}

void test_a_timeout_that_is_not_in_the_list_goes_to_the_next_larger_one() {
  TEST_ASSERT_EQUAL_UINT32(5 * kMinuteMs, nextEmptyTimeoutMs(2 * kMinuteMs));
  TEST_ASSERT_EQUAL_UINT32(10 * kMinuteMs, nextEmptyTimeoutMs(450000));
  TEST_ASSERT_EQUAL_UINT32(5 * kMinuteMs, nextEmptyTimeoutMs(121 * kMinuteMs));
  TEST_ASSERT_EQUAL_UINT32(5 * kMinuteMs, nextEmptyTimeoutMs(UINT32_MAX));
}

void test_a_change_leaves_the_other_settings_as_they_are() {
  Pad pad;
  pad.toSettings(kRowAutoOff);
  pad.values = {true, 123000, true, true, 7000};
  const SettingsValues after = pad.short1().values;
  TEST_ASSERT_FALSE(after.autoOff);
  TEST_ASSERT_EQUAL_UINT32(123000, after.emptyTimeoutMs);
  TEST_ASSERT_TRUE(after.quiet);
  TEST_ASSERT_TRUE(after.slidesStay);
  TEST_ASSERT_EQUAL_UINT32(7000, after.slideTimeMs);
}

void test_names_and_values_as_text() {
  const char *const names[] = {"Slides", "Slide time", "Auto off", "Empty time", "Quiet", "< Back"};
  const char *const values[] = {"AUTO", "5 s", "ON", "15 min", "OFF", ""};
  for (uint8_t i = 0; i < kSettingRowCount; i++) {
    const SettingRow row = static_cast<SettingRow>(i);
    TEST_ASSERT_EQUAL_STRING(names[i], settingName(row));
    char text[kSettingValueSize] = "x";
    formatSettingValue(text, sizeof(text), row, kDefaults);
    TEST_ASSERT_EQUAL_STRING(values[i], text);
  }
  char text[kSettingValueSize] = {};
  SettingsValues values2 = kDefaults;
  values2.slidesStay = true;
  formatSettingValue(text, sizeof(text), SettingRow::Slides, values2);
  TEST_ASSERT_EQUAL_STRING("STAY", text);
  values2.emptyTimeoutMs = 450000;
  formatSettingValue(text, sizeof(text), SettingRow::EmptyTime, values2);
  TEST_ASSERT_EQUAL_STRING("450 s", text);
  values2.slideTimeMs = 7000;
  formatSettingValue(text, sizeof(text), SettingRow::SlideTime, values2);
  TEST_ASSERT_EQUAL_STRING("7 s", text);
}

// --- With two real buttons --------------------------------------------------------------

void test_rig_a_short_press_asks_for_the_ac_once() {
  Rig rig;
  rig.run(100);
  rig.press1(300);
  TEST_ASSERT_EQUAL_INT(1, rig.times(UiAction::ToggleAc));
}

void test_rig_every_press_length_is_either_the_ac_or_the_tabs() {
  for (uint32_t ms = 1900; ms <= 2100; ms += 10) {
    // Let go exactly at 2 s: the button waits for its debounce, so there is no long press,
    // and it is no short press either. It does nothing (the next test).
    if (ms == kMenuHoldMs) continue;
    Rig rig;
    rig.run(100);
    rig.press1(ms);
    TEST_ASSERT_EQUAL_INT(ms < kMenuHoldMs ? 1 : 0, rig.times(UiAction::ToggleAc));
    TEST_ASSERT_EQUAL_INT(ms < kMenuHoldMs ? 0 : 1, rig.times(UiAction::OpenTabs));
  }
}

void test_rig_a_press_of_exactly_2_seconds_does_nothing() {
  Rig rig;
  rig.run(100);
  rig.press1(kMenuHoldMs);
  TEST_ASSERT_EQUAL_INT(0, rig.times(UiAction::ToggleAc));
  TEST_ASSERT_EQUAL_INT(0, rig.times(UiAction::OpenTabs));
}

void test_rig_a_stalled_loop_does_not_turn_a_hold_into_an_ac_press() {
  Rig rig;
  rig.run(100);
  rig.down1 = true;
  rig.run(1900);
  rig.down1 = false;
  rig.step(600);  // the loop was busy: it sees the release only now
  rig.run(200);
  TEST_ASSERT_EQUAL_INT(0, rig.times(UiAction::ToggleAc));
}

void test_rig_no_press_around_the_timeout_switches_the_ac() {
  // The tabs close 20 s after the release of the opening hold. A press that begins up to
  // 440 ms after that does nothing to the AC.
  for (uint32_t offset = 0; offset <= 600; offset += 10) {
    Rig rig;
    rig.run(100);
    rig.press1(2500);
    rig.run(19240 + offset);
    rig.press1(100);
    TEST_ASSERT_EQUAL_INT(0, rig.times(UiAction::ToggleAc));
  }
}

void test_rig_a_press_on_the_dark_screen_then_one_that_switches() {
  Rig rig;
  rig.run(100);
  rig.panelOff = true;
  rig.press1(200);
  TEST_ASSERT_EQUAL_INT(0, rig.times(UiAction::ToggleAc));
  rig.panelOff = false;
  rig.press1(200);
  TEST_ASSERT_EQUAL_INT(1, rig.times(UiAction::ToggleAc));
}

void test_rig_a_button_that_is_stuck_at_start_does_nothing_for_a_minute() {
  Rig rig;
  rig.down1 = true;
  rig.run(60000);
  rig.down1 = false;
  rig.run(200);
  TEST_ASSERT_EQUAL_INT(0, rig.times(UiAction::ToggleAc));
  TEST_ASSERT_EQUAL_INT(0, rig.times(UiAction::OpenTabs));
  rig.press1(200);
  TEST_ASSERT_EQUAL_INT(1, rig.times(UiAction::ToggleAc));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_the_times_are_the_decided_ones);
  RUN_TEST(test_after_boot_the_screen_is_home_and_the_selected_tab_is_settings);
  RUN_TEST(test_home_button_1_short_asks_for_the_ac);
  RUN_TEST(test_home_button_1_held_opens_the_tabs);
  RUN_TEST(test_home_button_2_short_opens_the_tabs);
  RUN_TEST(test_home_button_2_held_is_the_hotspot);
  RUN_TEST(test_tabs_button_1_short_opens_the_selected_tab);
  RUN_TEST(test_tabs_button_2_short_is_the_next_tab_and_wraps);
  RUN_TEST(test_tabs_button_1_held_goes_home);
  RUN_TEST(test_tabs_open_at_the_tab_that_was_used_last);
  RUN_TEST(test_settings_button_2_short_goes_through_the_rows_and_wraps);
  RUN_TEST(test_settings_button_1_short_changes_the_selected_value_at_once);
  RUN_TEST(test_settings_button_1_on_back_goes_to_the_tabs);
  RUN_TEST(test_settings_button_1_held_goes_back_to_the_tabs);
  RUN_TEST(test_settings_open_at_the_first_row_every_time);
  RUN_TEST(test_features_button_1_short_asks_for_the_ac);
  RUN_TEST(test_features_button_2_short_is_the_next_slide);
  RUN_TEST(test_features_button_1_held_goes_back_to_the_tabs);
  RUN_TEST(test_wifi_button_2_short_goes_through_the_two_rows_and_wraps);
  RUN_TEST(test_wifi_change_opens_the_hotspot_and_leaves_to_home);
  RUN_TEST(test_wifi_back_goes_to_the_tabs);
  RUN_TEST(test_wifi_button_1_held_goes_back_to_the_tabs);
  RUN_TEST(test_button_2_held_goes_home_then_the_hotspot_from_every_screen);
  RUN_TEST(test_no_press_in_tabs_settings_or_wifi_ever_returns_the_ac_action);
  RUN_TEST(test_only_a_press_that_began_on_home_or_features_returns_the_ac_action);
  RUN_TEST(test_a_press_that_reached_2_seconds_is_never_a_short_press);
  RUN_TEST(test_a_release_on_another_screen_does_nothing);
  RUN_TEST(test_a_release_after_the_hotspot_opened_does_nothing);
  RUN_TEST(test_a_release_after_learning_started_does_nothing);
  RUN_TEST(test_a_press_right_after_the_tabs_closed_by_themselves_does_nothing);
  RUN_TEST(test_the_grace_also_counts_when_features_is_opened);
  RUN_TEST(test_a_button_that_is_stuck_at_start_does_nothing);
  RUN_TEST(test_tabs_settings_and_wifi_time_out_after_exactly_20_seconds);
  RUN_TEST(test_features_and_home_never_time_out);
  RUN_TEST(test_the_timeout_across_the_millis_wrap);
  RUN_TEST(test_the_grace_across_the_millis_wrap);
  RUN_TEST(test_blocked_the_tabs_do_not_open);
  RUN_TEST(test_blocked_tabs_settings_and_wifi_return_to_home);
  RUN_TEST(test_blocked_features_stays_underneath);
  RUN_TEST(test_blocked_a_short_press_of_button_1_still_asks_for_the_ac);
  RUN_TEST(test_button_1_held_closes_the_open_hotspot);
  RUN_TEST(test_button_2_held_is_the_hotspot_also_while_blocked);
  RUN_TEST(test_a_press_that_begins_while_the_panel_is_off_only_wakes_it);
  RUN_TEST(test_a_wake_press_does_nothing_on_every_screen);
  RUN_TEST(test_the_5_second_hold_works_with_the_panel_off);
  RUN_TEST(test_without_a_working_oled_the_first_press_asks_for_the_ac);
  RUN_TEST(test_the_wake_decision_counts_from_the_begin_of_the_press);
  RUN_TEST(test_show_features_opens_it_from_every_screen);
  RUN_TEST(test_slides_steps_auto_stay_auto);
  RUN_TEST(test_slide_time_steps_through_the_list_and_wraps);
  RUN_TEST(test_a_slide_time_that_is_not_in_the_list_goes_to_the_next_larger_one);
  RUN_TEST(test_auto_off_and_quiet_toggle);
  RUN_TEST(test_empty_time_steps_through_the_list_and_wraps);
  RUN_TEST(test_a_timeout_that_is_not_in_the_list_goes_to_the_next_larger_one);
  RUN_TEST(test_a_change_leaves_the_other_settings_as_they_are);
  RUN_TEST(test_names_and_values_as_text);
  RUN_TEST(test_rig_a_short_press_asks_for_the_ac_once);
  RUN_TEST(test_rig_every_press_length_is_either_the_ac_or_the_tabs);
  RUN_TEST(test_rig_a_press_of_exactly_2_seconds_does_nothing);
  RUN_TEST(test_rig_a_stalled_loop_does_not_turn_a_hold_into_an_ac_press);
  RUN_TEST(test_rig_no_press_around_the_timeout_switches_the_ac);
  RUN_TEST(test_rig_a_press_on_the_dark_screen_then_one_that_switches);
  RUN_TEST(test_rig_a_button_that_is_stuck_at_start_does_nothing_for_a_minute);
  return UNITY_END();
}
