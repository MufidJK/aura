#include "settings_menu.h"

#include <stdio.h>

#include "page_rotation.h"

// All times are compared with unsigned subtraction, so that the millisecond counter
// wrapping around (every 49 days) does not break anything.

namespace {

constexpr uint32_t kMsPerMinute = 60000;
constexpr uint32_t kEmptyTimeoutMinutes[] = {5, 10, 15, 30, 60, 120};

}  // namespace

const char *settingName(MenuItem item) {
  switch (item) {
    case MenuItem::AutoOff:   return "Auto off";
    case MenuItem::EmptyTime: return "Empty time";
    case MenuItem::Quiet:     return "Quiet";
    case MenuItem::Pages:     return "Pages";
  }
  return "?";
}

void formatSettingValue(char *out, size_t size, MenuItem item, const SettingsValues &values) {
  switch (item) {
    case MenuItem::AutoOff:
      snprintf(out, size, "%s", values.autoOff ? "ON" : "OFF");
      return;
    case MenuItem::EmptyTime:
      if (values.emptyTimeoutMs % kMsPerMinute == 0) {
        snprintf(out, size, "%lu min",
                 static_cast<unsigned long>(values.emptyTimeoutMs / kMsPerMinute));
      } else {
        snprintf(out, size, "%lu s", static_cast<unsigned long>(values.emptyTimeoutMs / 1000));
      }
      return;
    case MenuItem::Quiet:
      snprintf(out, size, "%s", values.quiet ? "ON" : "OFF");
      return;
    case MenuItem::Pages:
      if (values.pagesStay) {
        snprintf(out, size, "STAY");
      } else {
        snprintf(out, size, "%lu s", static_cast<unsigned long>(kPageRotateMs / 1000));
      }
      return;
  }
  snprintf(out, size, "?");
}

uint32_t nextEmptyTimeoutMs(uint32_t currentMs) {
  for (const uint32_t minutes : kEmptyTimeoutMinutes) {
    if (minutes * kMsPerMinute > currentMs) return minutes * kMsPerMinute;
  }
  return kEmptyTimeoutMinutes[0] * kMsPerMinute;
}

SettingsMenu::Origin SettingsMenu::originNow() const {
  switch (screen_) {
    case MenuScreen::List:    return Origin::List;
    case MenuScreen::Setting: return Origin::Setting;
    case MenuScreen::Closed:  break;
  }
  return Origin::Pages;
}

SettingsMenu::Origin SettingsMenu::originOfNewPress(uint32_t nowMs) const {
  // The finger went down while the menu was still on the screen.
  if (justClosed_ && nowMs - closedMs_ < kMenuCloseGraceMs) return Origin::Nothing;
  return originNow();
}

void SettingsMenu::close(uint32_t nowMs) {
  screen_ = MenuScreen::Closed;
  justClosed_ = true;
  closedMs_ = nowMs;
}

UiResult SettingsMenu::result(UiAction action) const {
  UiResult result = {};
  result.action = action;
  result.item = item_;
  return result;
}

bool SettingsMenu::update(uint32_t nowMs, bool blocked) {
  if (justClosed_ && nowMs - closedMs_ >= kMenuCloseGraceMs) justClosed_ = false;
  if (!isOpen()) return false;
  if (!blocked && nowMs - lastEventMs_ < kMenuTimeoutMs) return false;
  close(nowMs);
  return true;
}

UiResult SettingsMenu::button1(ButtonEvent event, uint32_t heldMs, uint32_t nowMs,
                               const SettingsValues &values, bool blocked) {
  if (event == ButtonEvent::None || event == ButtonEvent::StuckAtStart) {
    return result(UiAction::None);
  }
  lastEventMs_ = nowMs;
  if (event == ButtonEvent::Pressed) {
    origin1_ = originOfNewPress(nowMs);
    return result(UiAction::None);
  }

  // LongPress or Released: the press has its one meaning now, and none afterwards. It
  // has none at all if the screen is not the one that it began on.
  const Origin origin = origin1_;
  origin1_ = Origin::Nothing;
  if (origin == Origin::Nothing || origin != originNow()) return result(UiAction::None);

  if (event == ButtonEvent::LongPress) {
    if (origin == Origin::Pages && !blocked) {
      screen_ = MenuScreen::List;
      item_ = MenuItem::AutoOff;
      return result(UiAction::OpenMenu);
    }
    if (origin == Origin::List) {
      screen_ = MenuScreen::Setting;
      return result(UiAction::OpenSetting);
    }
    return result(UiAction::None);
  }

  // Held for 2 s, but the loop was too slow to report the long press: not a short press.
  if (heldMs >= kMenuHoldMs) return result(UiAction::None);

  if (origin == Origin::Pages) return result(UiAction::ToggleAc);
  if (origin == Origin::List) {
    item_ = static_cast<MenuItem>((static_cast<uint8_t>(item_) + 1) % kMenuItemCount);
    return result(UiAction::NextSetting);
  }

  UiResult change = result(UiAction::ChangeValue);
  change.values = values;
  switch (item_) {
    case MenuItem::AutoOff:
      change.values.autoOff = !values.autoOff;
      break;
    case MenuItem::EmptyTime:
      change.values.emptyTimeoutMs = nextEmptyTimeoutMs(values.emptyTimeoutMs);
      break;
    case MenuItem::Quiet:
      change.values.quiet = !values.quiet;
      break;
    case MenuItem::Pages:
      change.values.pagesStay = !values.pagesStay;
      break;
  }
  return change;
}

UiResult SettingsMenu::button2(ButtonEvent event, uint32_t heldMs, uint32_t nowMs) {
  if (event == ButtonEvent::None || event == ButtonEvent::StuckAtStart) {
    return result(UiAction::None);
  }
  lastEventMs_ = nowMs;
  if (event == ButtonEvent::Pressed) {
    origin2_ = originOfNewPress(nowMs);
    return result(UiAction::None);
  }

  const Origin origin = origin2_;
  origin2_ = Origin::Nothing;

  if (event == ButtonEvent::LongPress) {
    // FR-13: works from everywhere.
    UiResult hotspot = result(UiAction::Hotspot);
    hotspot.menuClosed = isOpen();
    if (isOpen()) close(nowMs);
    return hotspot;
  }

  if (origin == Origin::Nothing || origin != originNow() || heldMs >= kLongPressMs) {
    return result(UiAction::None);
  }
  if (origin == Origin::Pages) return result(UiAction::NextPage);
  if (origin == Origin::Setting) {
    screen_ = MenuScreen::List;
    return result(UiAction::BackToList);
  }
  close(nowMs);
  UiResult closed = result(UiAction::CloseMenu);
  closed.menuClosed = true;
  return closed;
}
