// The screens of the OLED, and what every button press means. Plain C++ with no Arduino
// or library headers, so it can be unit-tested on a computer. It knows no hardware: it
// gets the events of the two buttons, the time in milliseconds, and the present values,
// and returns what the application must do.
//
//             Button 1 short     Button 2 short   Button 1 held 2 s   Button 2 held 5 s
//   Home      AC on/off          opens Tabs       opens Tabs          WiFi hotspot
//   Tabs      opens the tab      next tab         Home                Home, hotspot
//   Settings  changes the value  next row         Tabs                Home, hotspot
//             ("< Back": Tabs)
//   Features  AC on/off          next slide       Tabs                Home, hotspot
//   WiFi      "Change WiFi":     next row         Tabs                Home, hotspot
//             hotspot; "< Back": Tabs
//
// Safety (PRD FR-12, SR-05): button 1 must always be able to switch the AC from Home and
// the slides, and a press that was meant for Tabs, Settings, or WiFi must never switch
// it. So:
// - A short press counts when the button is let go. A press that reached kMenuHoldMs is
//   never a short press, also if the loop was too slow to report the long press.
// - A press means what the screen showed when it BEGAN. If the screen changed while the
//   button was down (a timeout, the hotspot, learning), the release does nothing. Only
//   the 5 s hold of button 2 works from everywhere.
// - For kMenuCloseGraceMs after Tabs, Settings, or WiFi was left for Home or Features, a
//   new press does nothing: it may have begun while the old screen was still shown.
// - Tabs, Settings, and WiFi return to Home kMenuTimeoutMs after the last button event.
//   Features never does: a person chose to watch it.
// - A press that begins while the panel is off (wakeOnly) only wakes the screen.
// - Blocked (the setup hotspot is open, or an IR code is being learned): Tabs, Settings,
//   and WiFi do not open, and return to Home. A short press of button 1 still asks for
//   the AC. Button 1 held closes an open hotspot.

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "button.h"

// Long press of button 1, for its Button object. Requested by Faiz ("about 2 s").
constexpr uint32_t kMenuHoldMs = 2000;
// Proposed (to be confirmed by the team).
constexpr uint32_t kMenuTimeoutMs = 20000;
// Proposed. A new screen reaches the panel one page per pass of loop(), so it can be
// late: src/app/app_config.h adds this up and fails the build if this value is too small.
constexpr uint32_t kMenuCloseGraceMs = 500;

enum class Screen : uint8_t { Home, Tabs, Settings, Features, Wifi };

enum class Tab : uint8_t { Settings, Features, Wifi };
constexpr uint8_t kTabCount = 3;

enum class SettingRow : uint8_t { Slides, SlideTime, AutoOff, EmptyTime, Quiet, Back };
constexpr uint8_t kSettingRowCount = 6;

enum class WifiRow : uint8_t { ChangeWifi, Back };
constexpr uint8_t kWifiRowCount = 2;

// The present values of the settings. The navigation keeps no copy: the application
// passes them in, so a change from outside (MQTT, serial) is always the one that counts.
struct SettingsValues {
  bool autoOff;             // empty-room auto-off is enabled
  uint32_t emptyTimeoutMs;  // the empty-room timeout
  bool quiet;               // quiet mode
  bool slidesStay;          // the slides do not change by themselves
  uint32_t slideTimeMs;     // how long each slide stays
};

// "Slides", "Slide time", "Auto off", "Empty time", "Quiet", "< Back".
const char *settingName(SettingRow row);

// The longest value is "4294967 s" (nobody can set that).
constexpr size_t kSettingValueSize = 16;

// "AUTO", "STAY", "5 s", "ON", "OFF", "15 min"; "" for "< Back". A timeout that is not in
// whole minutes shows in seconds ("450 s"), so it is never rounded to a value not in use.
void formatSettingValue(char *out, size_t size, SettingRow row, const SettingsValues &values);

// The next timeout of the list 5, 10, 15, 30, 60, 120 minutes: the first one that is
// larger, or 5 minutes when there is none.
uint32_t nextEmptyTimeoutMs(uint32_t currentMs);

enum class UiAction : uint8_t {
  None,
  ToggleAc,      // ask for AC on or off, through the safety gate
  NextSlide,
  Hotspot,       // button 2 held: open or close the WiFi setup hotspot
  OpenHotspot,   // "Change WiFi"
  CloseHotspot,  // button 1 held while the hotspot is open
  OpenTabs,
  OpenTab,       // Settings, Features, or WiFi was opened
  NextTab,
  NextRow,
  ChangeValue,   // apply the setting `row` from `values`
  Home,
};
constexpr uint8_t kUiActionCount = 12;

struct UiResult {
  UiAction action;
  SettingRow row;         // ChangeValue: the changed setting
  SettingsValues values;  // ChangeValue: the present values with `row` changed
};

// What takes the screen away from the navigation.
struct UiBlock {
  bool hotspot;   // the WiFi setup hotspot is open
  bool learning;  // an IR code is being learned
};

enum class UiUpdate : uint8_t { None, TimedOut, Blocked };

class Navigation {
 public:
  // Call on every loop, before the button events. Says why it returned to Home.
  UiUpdate update(uint32_t nowMs, const UiBlock &block);

  // Every event of the button, with Button::heldMs() (used for Released only). wakeOnly
  // is read at Pressed: the panel is off and works, so this press only wakes it.
  UiResult button1(ButtonEvent event, uint32_t heldMs, uint32_t nowMs,
                   const SettingsValues &values, const UiBlock &block, bool wakeOnly);
  UiResult button2(ButtonEvent event, uint32_t heldMs, uint32_t nowMs, const UiBlock &block,
                   bool wakeOnly);

  // The serial command "page": shows Features.
  void showFeatures(uint32_t nowMs);

  Screen screen() const { return screen_; }
  // The selected tab.
  Tab tab() const { return tab_; }
  // The selected row of Settings (SettingRow) or WiFi (WifiRow).
  uint8_t row() const { return row_; }

 private:
  // What the screen showed when a press began. Nothing: the press has no meaning (any more).
  enum class Shown : uint8_t {
    Nothing,
    SetupPage,
    LearnPage,
    Home,
    Tabs,
    Settings,
    Features,
    Wifi,
  };

  Shown shownNow(const UiBlock &block) const;
  Shown originOfNewPress(uint32_t nowMs, const UiBlock &block, bool wakeOnly) const;
  void go(Screen screen, uint32_t nowMs);
  UiResult openTabs(uint32_t nowMs);
  UiResult shortPress1(uint32_t nowMs, const SettingsValues &values);
  static UiResult result(UiAction action);

  Screen screen_ = Screen::Home;
  Tab tab_ = Tab::Settings;
  Tab usedTab_ = Tab::Settings;
  uint8_t row_ = 0;
  uint32_t lastEventMs_ = 0;
  bool justClosed_ = false;
  uint32_t closedMs_ = 0;
  Shown origin1_ = Shown::Nothing;
  Shown origin2_ = Shown::Nothing;
};
