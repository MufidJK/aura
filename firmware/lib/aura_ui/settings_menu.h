// The settings menu on the OLED, and what every button press means. Plain C++ with
// no Arduino or library headers, so it can be unit-tested on a computer. It knows no
// hardware: it gets the events of the two buttons, the time in milliseconds, and the
// present values, and returns what the application must do.
//
//                     Button 1 short  Button 1 held 2 s   Button 2 short  Button 2 held 5 s
//   Data pages        AC on/off       opens the menu      next page       WiFi hotspot
//   Menu, list        next setting    opens the setting   closes the menu closes the menu, WiFi hotspot
//   Menu, one setting next value      nothing             back to list    closes the menu, WiFi hotspot
//
// Safety (PRD FR-12, SR-05): the button must always be able to turn the AC off, and a
// press that was meant for the menu must never switch the AC. So:
// - A short press counts when the button is let go. A press that reached kMenuHoldMs
//   never switches the AC, also if the loop was too slow to report the long press.
// - A press means what the screen showed when it BEGAN. If the screen changed while
//   the button was down (for example the menu closed by itself), the press does
//   nothing. Only the 5 s hold of button 2 works from everywhere.
// - For kMenuCloseGraceMs after the menu closed, a new press does nothing: it began
//   while the menu was still on the screen (debounce and redraw take that long).
// - The menu closes by itself kMenuTimeoutMs after the last button event, so button 1
//   is soon the AC button again.
// - blocked (the setup hotspot is open, or an IR code is being learned): the menu does
//   not open, and closes if it is open. A short press still switches the AC.

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "button.h"

// Long press of button 1, for its Button object. Requested by Faiz ("about 2 s").
constexpr uint32_t kMenuHoldMs = 2000;
// Proposed (to be confirmed by the team).
constexpr uint32_t kMenuTimeoutMs = 20000;
// Proposed: the 40 ms debounce, the 150 ms between two redraws, and a redraw (at most
// 107 ms, measured) are 297 ms.
constexpr uint32_t kMenuCloseGraceMs = 300;

enum class MenuScreen : uint8_t { Closed, List, Setting };

enum class MenuItem : uint8_t { AutoOff, EmptyTime, Quiet, Pages };
constexpr uint8_t kMenuItemCount = 4;

// The present values of the settings. The menu keeps no copy: the application passes
// them in, so a change from outside (MQTT, serial) is always the one that counts.
struct SettingsValues {
  bool autoOff;             // empty-room auto-off is enabled
  uint32_t emptyTimeoutMs;  // the empty-room timeout
  bool quiet;               // quiet mode
  bool pagesStay;           // the pages do not change by themselves
};

// "Auto off", "Empty time", "Quiet", "Pages".
const char *settingName(MenuItem item);

// The longest value is "4294967 s" (nobody can set that).
constexpr size_t kSettingValueSize = 16;

// "ON", "OFF", "15 min", "5 s", "STAY". A timeout that is not in whole minutes shows in
// seconds ("450 s"), so that it is never rounded to a value that is not in use.
void formatSettingValue(char *out, size_t size, MenuItem item, const SettingsValues &values);

// The next timeout of the list 5, 10, 15, 30, 60, 120 minutes: the first one that is
// larger, or 5 minutes when there is none.
uint32_t nextEmptyTimeoutMs(uint32_t currentMs);

enum class UiAction : uint8_t {
  None,
  ToggleAc,     // ask for AC on or off, through the safety gate
  NextPage,
  Hotspot,      // open (or close) the WiFi setup hotspot
  OpenMenu,
  NextSetting,
  OpenSetting,
  ChangeValue,  // apply the setting `item` from `values`
  BackToList,
  CloseMenu,
};

struct UiResult {
  UiAction action;
  bool menuClosed;        // the menu was open and is closed now (CloseMenu, Hotspot)
  MenuItem item;          // the selected setting
  SettingsValues values;  // ChangeValue: the present values with `item` changed
};

class SettingsMenu {
 public:
  // Call on every loop, before the button events. True if the menu closed by itself.
  bool update(uint32_t nowMs, bool blocked);

  // Every event of the button, with Button::heldMs() (used for Released only).
  UiResult button1(ButtonEvent event, uint32_t heldMs, uint32_t nowMs,
                   const SettingsValues &values, bool blocked);
  UiResult button2(ButtonEvent event, uint32_t heldMs, uint32_t nowMs);

  MenuScreen screen() const { return screen_; }
  bool isOpen() const { return screen_ != MenuScreen::Closed; }
  MenuItem item() const { return item_; }

 private:
  // What the screen showed when a press began. Nothing: the press has no meaning (any more).
  enum class Origin : uint8_t { Nothing, Pages, List, Setting };

  Origin originNow() const;
  Origin originOfNewPress(uint32_t nowMs) const;
  void close(uint32_t nowMs);
  UiResult result(UiAction action) const;

  MenuScreen screen_ = MenuScreen::Closed;
  MenuItem item_ = MenuItem::AutoOff;
  uint32_t lastEventMs_ = 0;
  bool justClosed_ = false;
  uint32_t closedMs_ = 0;
  Origin origin1_ = Origin::Nothing;
  Origin origin2_ = Origin::Nothing;
};
