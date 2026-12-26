#include "screen_pages.h"

#include <stdio.h>
#include <string.h>

#include "icons.h"
#include "mascot.h"

namespace {

// The numbers of PresenceState (lib/aura_presence), RadarReport::targetState
// (lib/aura_radar), and AcPowerState (lib/aura_ac), as in status_text.cpp.
constexpr uint8_t kPresenceOccupied = 1;
constexpr uint8_t kPresenceLeaving = 2;
constexpr uint8_t kPresenceEmpty = 3;
constexpr uint8_t kTargetMoving = 1;
constexpr uint8_t kTargetStill = 2;
constexpr uint8_t kTargetBoth = 3;
constexpr uint8_t kAcPowerOff = 1;
constexpr uint8_t kAcPowerOn = 2;

// The largest distance that is shown is 9.9 m. The radar sees about 6 m, so a longer
// one is not believable.
constexpr unsigned kMaxShownTenthsM = 99;

// The hint line of Tabs and of the lists.
constexpr int kHintY = 56;
// Lists: a row is 11 pixels, and four fit.
constexpr int kListY = 12;
constexpr int kListRowHeight = 11;
constexpr int kListRows = 4;
constexpr int kListValueRight = 119;
// A longer network name is cut and ends in "..".
constexpr size_t kSsidColumns = 14;

const char *textOrQuestionMark(const char *text) { return text != nullptr ? text : "?"; }

// status_text.h pads its values on the left to a fixed width; here each text is placed
// by itself, so the spaces go.
void trimLeft(char *text) {
  const size_t spaces = strspn(text, " ");
  if (spaces > 0) memmove(text, text + spaces, strlen(text + spaces) + 1);
}

void addHeader(const StatusData &data, ScreenLayout &layout, const char *title,
               bool line = true) {
  char time[kStatusTextSize];
  formatTime(time, sizeof(time), data.timeValid, data.wibHour, data.wibMinute);
  addText(layout, 0, 0, title);
  addTextRight(layout, kScreenWidth, 0, time);
  if (line) addShape(layout, DrawKind::Line, 0, 9, kScreenWidth - 1, 9);
}

// Puts classic text in lines from firstY down, broken between words. A word longer than
// a line goes on in the next one. True if everything fits in maxLines, and, at size 2,
// no word was broken; otherwise the rest is not added. Without a layout it only checks.
bool addWrapped(ScreenLayout *layout, int x, int firstY, uint8_t size, size_t columns,
                size_t maxLines, const char *text) {
  size_t line = 0;
  while (*text == ' ') text++;
  while (*text != '\0') {
    if (line >= maxLines) return false;
    // The longest part that ends at the end of a word.
    size_t length = 0;
    size_t i = 0;
    for (; text[i] != '\0' && i <= columns; i++) {
      if (text[i] == ' ') length = i;
    }
    if (text[i] == '\0' && i <= columns) length = i;
    if (length == 0) {
      if (size > 1) return false;
      length = columns;
    }
    if (layout != nullptr) {
      addTextPart(*layout, x, firstY + static_cast<int>(line) * kCharHeight * size, text, length,
                  true, size);
    }
    line++;
    text += length;
    while (*text == ' ') text++;
  }
  return true;
}

// "1.2 m" for 120 cm; "--" without a target or for a distance that is not believable.
void formatDistance(char *out, size_t size, bool valid, uint16_t cm, const char *unit) {
  const unsigned tenthsM = (static_cast<unsigned>(cm) + 5) / 10;  // rounded half up
  if (valid && tenthsM <= kMaxShownTenthsM) {
    snprintf(out, size, "%u.%u%s", tenthsM / 10, tenthsM % 10, unit);
  } else {
    snprintf(out, size, "--");
  }
}

bool radarHasData(const StatusData &data) {
  return !data.radarStale && data.radarTargetState <= kTargetBoth;
}

// --- Home ------------------------------------------------------------------------------

void buildHome(const StatusData &data, ScreenLayout &layout) {
  addMascot(layout, data.mascotFrame,
            mascotState(data.presenceState, data.radarStale, data.acPower));
  addBold(layout, 58, 30, kBold12, "AURA");
  addText(layout, 59, 35, "by BIPANG");
  addShape(layout, DrawKind::Line, 59, 47, 126, 47);

  // Whole degrees, rounded half away from zero.
  char temperature[kStatusTextSize] = "--";
  if (data.roomValid && data.temperatureTenthsC >= kMinShownTenthsC &&
      data.temperatureTenthsC <= kMaxShownTenthsC) {
    const int tenths = static_cast<int>(data.temperatureTenthsC);
    snprintf(temperature, sizeof(temperature), "%dC", (tenths + (tenths < 0 ? -5 : 5)) / 10);
  }
  addText(layout, 59, 53, temperature);
  const char *ac = "AC ?";
  if (data.acPower == kAcPowerOff) ac = "AC OFF";
  if (data.acPower == kAcPowerOn) ac = "AC ON";
  addTextRight(layout, kScreenWidth, 53, ac);
}

// --- Tabs ------------------------------------------------------------------------------

void buildTabs(const StatusData &data, ScreenLayout &layout) {
  static const char *const kNames[kTabCount] = {"Settings", "Features", "WiFi"};
  static const uint8_t *const kIcons[kTabCount] = {kIconGear, kIconBars, kIconWifi};
  static_assert(kIconGearWidth == kIconBarsWidth && kIconGearWidth == kIconWifiWidth &&
                    kIconGearHeight == kIconBarsHeight && kIconGearHeight == kIconWifiHeight,
                "the tab icons have one size");
  const uint8_t selected = static_cast<uint8_t>(data.tab) % kTabCount;
  for (uint8_t i = 0; i < kTabCount; i++) {
    const int x = 6 + i * 41;
    const bool on = i == selected;
    addShape(layout, on ? DrawKind::FillRoundRect : DrawKind::RoundRect, x, 1, 35, 29, true, 5);
    addBitmap(layout, x + 6, 4, kIconGearWidth, kIconGearHeight, kIcons[i], !on);
  }
  addBoldCentred(layout, 47, kBold9, kNames[selected]);
  addText(layout, 1, kHintY, "1:open");
  addTextRight(layout, kScreenWidth, kHintY, "2:next");
}

// --- Lists: Settings and WiFi ------------------------------------------------------------

void addListRow(ScreenLayout &layout, int y, const char *name, const char *value,
                bool selected) {
  if (selected) {
    addShape(layout, DrawKind::FillRoundRect, 0, y - 1, 122, kListRowHeight, true, 2);
  }
  addText(layout, 4, y + 1, name, !selected);
  if (value[0] != '\0') addTextRight(layout, kListValueRight, y + 1, value, !selected);
}

void addHint(ScreenLayout &layout, const char *first) {
  addText(layout, 1, kHintY, first);
  addTextRight(layout, kScreenWidth, kHintY, "2:next");
}

void buildSettings(const StatusData &data, ScreenLayout &layout) {
  addHeader(data, layout, "SETTINGS");
  const int selected = data.row % kSettingRowCount;
  const int most = kSettingRowCount - kListRows;
  int top = selected - (kListRows - 1);
  if (top < 0) top = 0;
  if (top > most) top = most;
  for (int k = 0; k < kListRows; k++) {
    const SettingRow row = static_cast<SettingRow>(top + k);
    char value[kSettingValueSize];
    formatSettingValue(value, sizeof(value), row, data.settings);
    addListRow(layout, kListY + k * kListRowHeight, settingName(row), value, top + k == selected);
  }
  // The scroll bar: there are more rows than fit.
  constexpr int kBarHeight = 43;
  const int thumb = kBarHeight * kListRows / kSettingRowCount;
  const int thumbY = kListY + (kBarHeight - thumb) * top / most;
  addShape(layout, DrawKind::DotLine, 125, kListY, 125, kListY + kBarHeight - 1, true, 3);
  addShape(layout, DrawKind::FillRect, 124, thumbY, 3, thumb);
  addHint(layout, selected == static_cast<int>(SettingRow::Back) ? "1:back" : "1:change");
}

// The stored network name with anything outside printable ASCII as "?".
void formatSsid(char *out, size_t size, const char *ssid) {
  if (ssid == nullptr || ssid[0] == '\0') {
    snprintf(out, size, "--");
    return;
  }
  const size_t length = strlen(ssid);
  size_t n = 0;
  for (; n < length && n < kSsidColumns && n + 1 < size; n++) {
    out[n] = (ssid[n] >= 0x20 && ssid[n] < 0x7F) ? ssid[n] : '?';
  }
  out[n] = '\0';
  if (length > kSsidColumns && n >= 2) out[n - 1] = out[n - 2] = '.';
}

void buildWifi(const StatusData &data, ScreenLayout &layout) {
  addHeader(data, layout, "WIFI");
  const char *status = "No server";
  if (data.net.wifiUp && data.net.mqttUp) status = "Online";
  if (!data.net.wifiUp) status = data.net.wifiStored ? "No WiFi" : "Not set";
  char name[kSsidColumns + 1];
  formatSsid(name, sizeof(name), data.wifiSsid);
  // Two lines of information: they cannot be selected.
  addText(layout, 4, 13, "Status");
  addTextRight(layout, kListValueRight, 13, status);
  addText(layout, 4, 23, "Name");
  addTextRight(layout, kListValueRight, 23, name);
  addShape(layout, DrawKind::DotLine, 0, 32, kScreenWidth - 1, 32, true, 3);

  const bool back = data.row % kWifiRowCount == static_cast<uint8_t>(WifiRow::Back);
  addListRow(layout, 35, "Change WiFi", ">", !back);
  addListRow(layout, 46, "< Back", "", back);
  addHint(layout, back ? "1:back" : "1:open");
}

// --- The slides ----------------------------------------------------------------------------

// Seven dots for the position, and the time of the slide or STAY.
void addSlideFoot(const StatusData &data, ScreenLayout &layout, uint8_t page) {
  for (uint8_t k = 0; k < kPageCount; k++) {
    const int x = 41 + k * 7;
    if (k == page) {
      addShape(layout, DrawKind::FillRect, x - 1, 59, 5, 4);
    } else {
      addShape(layout, DrawKind::FillRect, x, 60, 2, 2);
    }
  }
  if (data.settings.slidesStay) {
    addText(layout, 104, 56, "STAY");
    return;
  }
  const int permille = data.slideProgressPermille > 1000 ? 1000 : data.slideProgressPermille;
  addShape(layout, DrawKind::DotLine, 102, 61, 126, 61, true, 2);
  addShape(layout, DrawKind::FillRect, 102, 60, 1 + 25 * permille / 1000, 2);
}

void buildRoom(const StatusData &data, ScreenLayout &layout) {
  char temperature[kStatusTextSize];
  char humidity[kStatusTextSize];
  formatTemperature(temperature, sizeof(temperature), data.roomValid, data.temperatureTenthsC);
  formatHumidity(humidity, sizeof(humidity), data.roomValid, data.humidityPct);
  trimLeft(temperature);
  trimLeft(humidity);
  // The unit is drawn by itself, small.
  const size_t length = strlen(temperature);
  if (length > 0) temperature[length - 1] = '\0';

  addHeader(data, layout, "ROOM");
  // A thermometer.
  addShape(layout, DrawKind::RoundRect, 7, 18, 7, 23, true, 3);
  addShape(layout, DrawKind::FillCircle, 10, 42, 0, 0, true, 6);
  addShape(layout, DrawKind::FillRect, 9, 26, 3, 13);
  addBold(layout, 22, 43, kBold18, temperature);
  addText(layout, 102, 18, "C");
  addText(layout, 100, 30, "RH");
  addText(layout, 100, 40, humidity);
}

void buildPresence(const StatusData &data, ScreenLayout &layout) {
  const char *state = "Unknown";
  if (data.presenceState == kPresenceOccupied) state = "Occupied";
  if (data.presenceState == kPresenceLeaving) state = "Leaving";
  if (data.presenceState == kPresenceEmpty) state = "Empty";
  addHeader(data, layout, "PRESENCE");
  // A person.
  addShape(layout, DrawKind::FillCircle, 16, 21, 0, 0, true, 5);
  addShape(layout, DrawKind::FillRoundRect, 6, 29, 21, 19, true, 7);
  addShape(layout, DrawKind::FillRect, 6, 42, 21, 6, false);
  addBold(layout, 36, 30, kBold9, state);

  char text[kScreenColumns + 1] = "--";
  if (data.presenceState == kPresenceLeaving) {
    // Rounded up, without the "+ 59" that would overflow near UINT32_MAX. The largest
    // timeout is 120 minutes.
    uint32_t minutes = data.presenceSecondsLeft / 60 + (data.presenceSecondsLeft % 60 != 0 ? 1 : 0);
    if (minutes < 1) minutes = 1;
    if (minutes > 999) minutes = 999;
    snprintf(text, sizeof(text), "%um left", static_cast<unsigned>(minutes));
  } else if (radarHasData(data) && data.radarTargetState != 0) {
    const char *kind = "Both";
    uint16_t cm = data.radarDetectionCm;
    if (data.radarTargetState == kTargetMoving) {
      kind = "Move";
      cm = data.radarMovingCm;
    }
    if (data.radarTargetState == kTargetStill) {
      kind = "Still";
      cm = data.radarStillCm;
    }
    char distance[kStatusTextSize];
    formatDistance(distance, sizeof(distance), true, cm, " m");
    snprintf(text, sizeof(text), "%s %s", kind, distance);
  }
  addText(layout, 37, 37, text);
  if (data.presenceDegraded) addText(layout, 37, 48, "OUT pin only");
}

void buildRadar(const StatusData &data, ScreenLayout &layout) {
  const char *out = !data.radarOutKnown ? "?" : (data.radarOutHigh ? "HIGH" : "LOW");
  const bool hasData = radarHasData(data);
  const bool moving =
      hasData && (data.radarTargetState == kTargetMoving || data.radarTargetState == kTargetBoth);
  const bool still =
      hasData && (data.radarTargetState == kTargetStill || data.radarTargetState == kTargetBoth);
  char text[kScreenColumns + 1];

  addHeader(data, layout, "RADAR");
  addBitmap(layout, 2, 17, kIconRadarWidth, kIconRadarHeight, kIconRadar);
  if (hasData) {
    // A dot for each kind of target that is there.
    if (moving) addShape(layout, DrawKind::FillCircle, 21, 34, 0, 0, true, 3);
    if (still) addShape(layout, DrawKind::FillCircle, 14, 43, 0, 0, true, 2);
    char distance[kStatusTextSize];
    formatDistance(distance, sizeof(distance), moving, data.radarMovingCm, "m");
    addText(layout, 44, 15, "Move");
    addBold(layout, 84, 24, kBold9, distance);
    formatDistance(distance, sizeof(distance), still, data.radarStillCm, "m");
    addText(layout, 44, 29, "Still");
    addBold(layout, 84, 38, kBold9, distance);
    snprintf(text, sizeof(text), "Energy %u/%u", static_cast<unsigned>(data.radarMovingEnergy),
             static_cast<unsigned>(data.radarStillEnergy));
  } else {
    // No old value. The OUT pin is read directly, so it is still right.
    addBold(layout, 44, 30, kBold9, "NO DATA");
    snprintf(text, sizeof(text), "Energy --/--");
  }
  addText(layout, 44, 40, text);
  snprintf(text, sizeof(text), "OUT %s", out);
  addText(layout, 44, 49, text);
}

void addAcIcon(ScreenLayout &layout) {
  addShape(layout, DrawKind::RoundRect, 4, 17, 33, 14, true, 3);
  addShape(layout, DrawKind::RoundRect, 5, 18, 31, 12, true, 2);
  addShape(layout, DrawKind::Line, 9, 26, 31, 26);
  addBitmap(layout, 9, 34, kIconWavesWidth, kIconWavesHeight, kIconWaves);
}

void buildAc(const StatusData &data, ScreenLayout &layout) {
  const char *power = "?";
  if (data.acPower == kAcPowerOff) power = "OFF";
  if (data.acPower == kAcPowerOn) power = "ON";
  addHeader(data, layout, "AC");
  addAcIcon(layout);
  addBold(layout, 48, 37, kBold12, power);
  addText(layout, 49, 45, data.acAutoEnabled ? "Auto on" : "Auto off");
}

void buildLearning(const StatusData &data, ScreenLayout &layout) {
  addHeader(data, layout, "AC");
  addBoldCentred(layout, 34, kBold12, "LEARN");
  addText(layout, 16, 44, "press the remote");
}

void buildLightAir(const StatusData &data, ScreenLayout &layout) {
  char lux[kStatusTextSize];
  char probe[kStatusTextSize];
  formatLux(lux, sizeof(lux), data.lightValid, data.luxTenths);
  formatProbe(probe, sizeof(probe), data.probeValid, data.probeTenthsC);
  trimLeft(lux);
  trimLeft(probe);
  // "24.9C" reads better with a space in the bold font: "24.9 C".
  const size_t length = strlen(probe);
  if (length > 0 && length + 2 <= sizeof(probe) && probe[length - 1] == 'C') {
    probe[length - 1] = ' ';
    probe[length] = 'C';
    probe[length + 1] = '\0';
  }
  addHeader(data, layout, "LIGHT / AIR");
  addBitmap(layout, 5, 14, kIconSunWidth, kIconSunHeight, kIconSun);
  addBold(layout, 36, 30, kBold9, lux);
  addText(layout, 4, 43, "AC air");
  addBold(layout, 48, 50, kBold9, probe);
}

void buildNetwork(const StatusData &data, ScreenLayout &layout) {
  char net[kNetLineSize];
  formatNetLine(net, sizeof(net), data.net);
  addHeader(data, layout, "NETWORK");
  addBitmap(layout, 6, 16, kIconWifiWidth, kIconWifiHeight, kIconWifi);
  addText(layout, 44, 17, "WiFi");
  addBold(layout, 76, 25, kBold9, data.net.wifiUp ? "OK" : "--");
  // Never "OK" without WiFi: the MQTT client notices a lost connection late.
  addText(layout, 44, 37, "Server");
  addBold(layout, 86, 45, kBold9, data.net.wifiUp && data.net.mqttUp ? "OK" : "--");
  addText(layout, 0, 48, net);
}

void buildSystem(const StatusData &data, ScreenLayout &layout) {
  char text[64];
  // No line under the header: the six lines need the height.
  addHeader(data, layout, "SYSTEM", false);
  snprintf(text, sizeof(text), "FW %s", textOrQuestionMark(data.firmwareVersion));
  // The room sensor name is at the right end of the first line.
  const char *sensor = textOrQuestionMark(data.roomSensorName);
  const size_t sensorLength = strlen(sensor) < 7 ? strlen(sensor) : 7;
  char sensorText[8] = {};
  memcpy(sensorText, sensor, sensorLength);
  addTextPart(layout, 0, 8, text, strlen(text) < kScreenColumns - sensorLength - 1
                                      ? strlen(text)
                                      : kScreenColumns - sensorLength - 1,
              true, 1);
  addTextRight(layout, kScreenColumns * kCharWidth, 8, sensorText);

  char uptime[kStatusTextSize];
  formatUptime(uptime, sizeof(uptime), data.uptimeSeconds);
  snprintf(text, sizeof(text), "Up %s", uptime);
  addText(layout, 0, 16, text);
  snprintf(text, sizeof(text), "Heap %u kB", static_cast<unsigned>(data.freeHeapBytes / 1024));
  addText(layout, 0, 24, text);
  snprintf(text, sizeof(text), "Reset: %s", textOrQuestionMark(data.resetReason));
  addText(layout, 0, 32, text);

  // "In error: room light radar", broken between words over two lines.
  char errors[64] = "In error:";
  if (data.errorMask == 0) {
    strncat(errors, " none", sizeof(errors) - strlen(errors) - 1);
  } else {
    for (uint8_t bit = 0; bit < kErrorBitCount; bit++) {
      if ((data.errorMask & (1u << bit)) == 0) continue;
      strncat(errors, " ", sizeof(errors) - strlen(errors) - 1);
      strncat(errors, sensorErrorName(bit), sizeof(errors) - strlen(errors) - 1);
    }
  }
  addWrapped(&layout, 0, 40, 1, kScreenColumns, 2, errors);
}

void buildSlide(const StatusData &data, ScreenLayout &layout) {
  const uint8_t page = data.page < kPageCount ? data.page : kPageRoom;
  switch (page) {
    case kPagePresence: buildPresence(data, layout); break;
    case kPageRadar:    buildRadar(data, layout); break;
    case kPageAc:       buildAc(data, layout); break;
    case kPageLightAir: buildLightAir(data, layout); break;
    case kPageNetwork:  buildNetwork(data, layout); break;
    case kPageSystem:   buildSystem(data, layout); break;
    default:            buildRoom(data, layout); break;
  }
  addSlideFoot(data, layout, page);
}

// --- The setup page and the notice ------------------------------------------------------

// The whole screen while the setup hotspot is open.
void buildSetup(const StatusData &data, ScreenLayout &layout) {
  // Rounded up, without the "+ 59" that would overflow near UINT32_MAX.
  uint32_t minutes = data.setupSecondsLeft / 60 + (data.setupSecondsLeft % 60 != 0 ? 1 : 0);
  if (minutes > 99) minutes = 99;
  char text[32];
  if (minutes == 0) {
    snprintf(text, sizeof(text), "closing");
  } else {
    snprintf(text, sizeof(text), "%lu min", static_cast<unsigned long>(minutes));
  }
  addShape(layout, DrawKind::FillRect, 0, 0, kScreenWidth, 10);
  addText(layout, 3, 1, "WIFI SETUP", false);
  addTextRight(layout, 126, 1, text, false);
  addText(layout, 0, 13, "1 Join on your phone");
  addText(layout, 12, 22, textOrQuestionMark(data.setupApName));
  snprintf(text, sizeof(text), "Pass %s", textOrQuestionMark(data.setupPassword));
  addText(layout, 12, 31, text);
  snprintf(text, sizeof(text), "2 Open %s", kSetupPageAddress);
  addText(layout, 0, 43, text);
  addText(layout, 0, 56, "Hold 1: cancel");
}

// Main words in bold and the rest below in the classic font, in a frame. The main words
// are those before ": ". False, with nothing added, if they do not fit.
bool buildBoldNotice(const char *notice, ScreenLayout &layout) {
  constexpr int kMaxWidth = 120;
  constexpr size_t kTailColumns = 20;
  const char *colon = strstr(notice, ": ");
  const size_t headLength = colon != nullptr ? static_cast<size_t>(colon - notice) : strlen(notice);
  const char *tail = colon != nullptr ? colon + 2 : "";
  char head[kScreenColumns + 1] = {};
  if (headLength == 0 || headLength >= sizeof(head)) return false;
  memcpy(head, notice, headLength);
  if (!addWrapped(nullptr, 0, 0, 1, kTailColumns, 2, tail)) return false;

  // One bold line, or else two, split at a space: the largest font that fits.
  const char *first = head;
  const char *second = nullptr;
  uint8_t font = kBold12;
  if (boldWidth(kBold12, head) > kMaxWidth) {
    char *space = strrchr(head, ' ');
    if (space == nullptr) return false;
    *space = '\0';
    second = space + 1;
    if (boldWidth(kBold12, first) > kMaxWidth || boldWidth(kBold12, second) > kMaxWidth) {
      font = kBold9;
      if (boldWidth(font, first) > kMaxWidth || boldWidth(font, second) > kMaxWidth) return false;
    }
  }

  addShape(layout, DrawKind::RoundRect, 0, 0, kScreenWidth, kScreenHeight, true, 4);
  int tailY = 42;
  if (second == nullptr) {
    addBoldCentred(layout, 30, font, first);
  } else {
    addBoldCentred(layout, 20, font, first);
    addBoldCentred(layout, 39, font, second);
    tailY = 45;
  }
  // Each line of the rest is centred.
  while (*tail != '\0') {
    size_t length = strlen(tail);
    if (length > kTailColumns) {
      length = kTailColumns;
      while (length > 0 && tail[length] != ' ') length--;
      if (length == 0) length = kTailColumns;
    }
    addTextPart(layout, 64 - static_cast<int>(length) * kCharWidth / 2, tailY, tail, length, true,
                1);
    tailY += 9;
    tail += length;
    while (*tail == ' ') tail++;
  }
  return true;
}

// In bold if it fits, else the whole screen at size 2 if every word fits, else at size 1.
void buildNotice(const char *notice, ScreenLayout &layout) {
  if (buildBoldNotice(notice, layout)) return;
  if (addWrapped(nullptr, 0, 0, 2, kScreenColumns / 2, kScreenHeight / (2 * kCharHeight),
                 notice)) {
    addWrapped(&layout, 0, 0, 2, kScreenColumns / 2, kScreenHeight / (2 * kCharHeight), notice);
    return;
  }
  addWrapped(&layout, 0, 0, 1, kScreenColumns, kScreenHeight / kCharHeight, notice);
}

}  // namespace

const char *sensorErrorName(uint8_t bit) {
  switch (bit) {
    case 0: return "room";
    case 1: return "light";
    case 2: return "radar";
    case 3: return "probe";
    case 4: return "clock";
    default: return "?";
  }
}

void buildScreen(const StatusData &data, ScreenLayout &layout) {
  layout.count = 0;
  layout.dropped = 0;
  if (data.setupActive) {
    buildSetup(data, layout);
  } else if (data.notice != nullptr) {
    buildNotice(data.notice, layout);
  } else if (data.acLearning) {
    buildLearning(data, layout);
  } else {
    switch (data.screen) {
      case Screen::Tabs:     buildTabs(data, layout); break;
      case Screen::Settings: buildSettings(data, layout); break;
      case Screen::Features: buildSlide(data, layout); break;
      case Screen::Wifi:     buildWifi(data, layout); break;
      case Screen::Home:     buildHome(data, layout); break;
    }
  }
}
