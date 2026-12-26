#include "navigation.h"

#include <stdio.h>

#include "slide_settings.h"

// All times are compared with unsigned subtraction, so that the millisecond counter
// wrapping around (every 49 days) does not break anything.

namespace {

constexpr uint32_t kMsPerMinute = 60000;
constexpr uint32_t kEmptyTimeoutMinutes[] = {5, 10, 15, 30, 60, 120};

// The screens where button 1 does not switch the AC.
bool isMenuScreen(Screen screen) {
  return screen == Screen::Tabs || screen == Screen::Settings || screen == Screen::Wifi;
}

}  // namespace

const char *settingName(SettingRow row) {
  switch (row) {
    case SettingRow::Slides:    return "Slides";
    case SettingRow::SlideTime: return "Slide time";
    case SettingRow::AutoOff:   return "Auto off";
    case SettingRow::EmptyTime: return "Empty time";
    case SettingRow::Quiet:     return "Quiet";
    case SettingRow::Back:      return "< Back";
  }
  return "?";
}

void formatSettingValue(char *out, size_t size, SettingRow row, const SettingsValues &values) {
  switch (row) {
    case SettingRow::Slides:
      snprintf(out, size, "%s", values.slidesStay ? "STAY" : "AUTO");
      return;
    case SettingRow::SlideTime:
      snprintf(out, size, "%lu s", static_cast<unsigned long>(values.slideTimeMs / 1000));
      return;
    case SettingRow::AutoOff:
      snprintf(out, size, "%s", values.autoOff ? "ON" : "OFF");
      return;
    case SettingRow::EmptyTime:
      if (values.emptyTimeoutMs % kMsPerMinute == 0) {
        snprintf(out, size, "%lu min",
                 static_cast<unsigned long>(values.emptyTimeoutMs / kMsPerMinute));
      } else {
        snprintf(out, size, "%lu s", static_cast<unsigned long>(values.emptyTimeoutMs / 1000));
      }
      return;
    case SettingRow::Quiet:
      snprintf(out, size, "%s", values.quiet ? "ON" : "OFF");
      return;
    case SettingRow::Back:
      break;
  }
  if (size > 0) out[0] = '\0';
}

uint32_t nextEmptyTimeoutMs(uint32_t currentMs) {
  for (const uint32_t minutes : kEmptyTimeoutMinutes) {
    if (minutes * kMsPerMinute > currentMs) return minutes * kMsPerMinute;
  }
  return kEmptyTimeoutMinutes[0] * kMsPerMinute;
}

UiResult Navigation::result(UiAction action) {
  UiResult result = {};
  result.action = action;
  return result;
}

Navigation::Shown Navigation::shownNow(const UiBlock &block) const {
  if (block.hotspot) return Shown::SetupPage;  // it covers everything
  if (block.learning) return Shown::LearnPage;
  switch (screen_) {
    case Screen::Tabs:     return Shown::Tabs;
    case Screen::Settings: return Shown::Settings;
    case Screen::Features: return Shown::Features;
    case Screen::Wifi:     return Shown::Wifi;
    case Screen::Home:     break;
  }
  return Shown::Home;
}

Navigation::Shown Navigation::originOfNewPress(uint32_t nowMs, const UiBlock &block,
                                               bool wakeOnly) const {
  if (wakeOnly) return Shown::Nothing;
  // The finger went down while the old screen was still shown.
  if (justClosed_ && nowMs - closedMs_ < kMenuCloseGraceMs) return Shown::Nothing;
  return shownNow(block);
}

void Navigation::go(Screen screen, uint32_t nowMs) {
  if (isMenuScreen(screen_) && !isMenuScreen(screen)) {
    justClosed_ = true;
    closedMs_ = nowMs;
  }
  screen_ = screen;
}

UiResult Navigation::openTabs(uint32_t nowMs) {
  tab_ = usedTab_;
  go(Screen::Tabs, nowMs);
  return result(UiAction::OpenTabs);
}

void Navigation::showFeatures(uint32_t nowMs) {
  usedTab_ = Tab::Features;
  tab_ = Tab::Features;
  go(Screen::Features, nowMs);
}

UiUpdate Navigation::update(uint32_t nowMs, const UiBlock &block) {
  if (justClosed_ && nowMs - closedMs_ >= kMenuCloseGraceMs) justClosed_ = false;
  if (!isMenuScreen(screen_)) return UiUpdate::None;
  const bool blocked = block.hotspot || block.learning;
  if (!blocked && nowMs - lastEventMs_ < kMenuTimeoutMs) return UiUpdate::None;
  go(Screen::Home, nowMs);
  return blocked ? UiUpdate::Blocked : UiUpdate::TimedOut;
}

UiResult Navigation::shortPress1(uint32_t nowMs, const SettingsValues &values) {
  if (screen_ == Screen::Tabs) {
    usedTab_ = tab_;
    row_ = 0;
    if (tab_ == Tab::Features) {
      go(Screen::Features, nowMs);
    } else {
      go(tab_ == Tab::Settings ? Screen::Settings : Screen::Wifi, nowMs);
    }
    return result(UiAction::OpenTab);
  }
  if (screen_ == Screen::Wifi) {
    if (row_ == static_cast<uint8_t>(WifiRow::Back)) return openTabs(nowMs);
    go(Screen::Home, nowMs);
    return result(UiAction::OpenHotspot);
  }
  if (screen_ != Screen::Settings) return result(UiAction::ToggleAc);

  const SettingRow row = static_cast<SettingRow>(row_);
  if (row == SettingRow::Back) return openTabs(nowMs);
  UiResult change = result(UiAction::ChangeValue);
  change.row = row;
  change.values = values;
  switch (row) {
    case SettingRow::Slides:
      change.values.slidesStay = !values.slidesStay;
      break;
    case SettingRow::SlideTime:
      change.values.slideTimeMs = nextSlideTimeMs(values.slideTimeMs);
      break;
    case SettingRow::AutoOff:
      change.values.autoOff = !values.autoOff;
      break;
    case SettingRow::EmptyTime:
      change.values.emptyTimeoutMs = nextEmptyTimeoutMs(values.emptyTimeoutMs);
      break;
    case SettingRow::Quiet:
      change.values.quiet = !values.quiet;
      break;
    case SettingRow::Back:
      break;
  }
  return change;
}

UiResult Navigation::button1(ButtonEvent event, uint32_t heldMs, uint32_t nowMs,
                             const SettingsValues &values, const UiBlock &block, bool wakeOnly) {
  if (event == ButtonEvent::None || event == ButtonEvent::StuckAtStart) {
    return result(UiAction::None);
  }
  lastEventMs_ = nowMs;
  if (event == ButtonEvent::Pressed) {
    origin1_ = originOfNewPress(nowMs, block, wakeOnly);
    return result(UiAction::None);
  }

  // LongPress or Released: the press has its one meaning now, and none afterwards. It
  // has none at all if the screen is not the one that it began on.
  const Shown origin = origin1_;
  origin1_ = Shown::Nothing;
  if (origin == Shown::Nothing || origin != shownNow(block)) return result(UiAction::None);

  if (event == ButtonEvent::LongPress) {
    if (block.hotspot) return result(UiAction::CloseHotspot);
    if (block.learning) return result(UiAction::None);
    if (screen_ == Screen::Tabs) {
      go(Screen::Home, nowMs);
      return result(UiAction::Home);
    }
    return openTabs(nowMs);
  }

  // Held for 2 s, but the loop was too slow to report the long press: not a short press.
  if (heldMs >= kMenuHoldMs) return result(UiAction::None);
  // Under the setup or the learning page only Home or Features can be: the AC.
  if (block.hotspot || block.learning) return result(UiAction::ToggleAc);
  return shortPress1(nowMs, values);
}

UiResult Navigation::button2(ButtonEvent event, uint32_t heldMs, uint32_t nowMs,
                             const UiBlock &block, bool wakeOnly) {
  if (event == ButtonEvent::None || event == ButtonEvent::StuckAtStart) {
    return result(UiAction::None);
  }
  lastEventMs_ = nowMs;
  if (event == ButtonEvent::Pressed) {
    origin2_ = originOfNewPress(nowMs, block, wakeOnly);
    return result(UiAction::None);
  }

  const Shown origin = origin2_;
  origin2_ = Shown::Nothing;

  if (event == ButtonEvent::LongPress) {
    // FR-13: works from everywhere, also with the screen off.
    go(Screen::Home, nowMs);
    return result(UiAction::Hotspot);
  }

  if (origin == Shown::Nothing || origin != shownNow(block) || heldMs >= kMenuHoldMs) {
    return result(UiAction::None);
  }
  switch (screen_) {
    case Screen::Home:
      if (block.hotspot || block.learning) break;
      return openTabs(nowMs);
    case Screen::Tabs:
      tab_ = static_cast<Tab>((static_cast<uint8_t>(tab_) + 1) % kTabCount);
      return result(UiAction::NextTab);
    case Screen::Settings:
      row_ = (row_ + 1) % kSettingRowCount;
      return result(UiAction::NextRow);
    case Screen::Features:
      return result(UiAction::NextSlide);
    case Screen::Wifi:
      row_ = (row_ + 1) % kWifiRowCount;
      return result(UiAction::NextRow);
  }
  return result(UiAction::None);
}
