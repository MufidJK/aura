#include "screen_pages.h"

#include <stdio.h>
#include <string.h>

namespace {

constexpr uint8_t kMaxTextSize = 3;
constexpr size_t kTimeTextLength = 5;
constexpr uint8_t kTimeX = kScreenWidth - kTimeTextLength * kCharWidth;

// Three rows under the header: two large ones and a small one.
constexpr uint8_t kFirstRowY = 14;
constexpr uint8_t kSecondRowY = 34;
constexpr uint8_t kSmallRowY = 55;
// Or one very large row and a large one.
constexpr uint8_t kHugeRowY = 12;
constexpr uint8_t kUnderHugeRowY = 44;

// The largest distance that is shown is 9.9 m. The radar sees about 6 m, so a longer
// one is not believable, and "Still 10.0m" would not fit.
constexpr unsigned kMaxShownTenthsM = 99;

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

size_t columnsAt(uint8_t size) { return kScreenColumns / size; }
static_assert(kScreenColumns / 2 * 2 * kCharWidth <= kScreenWidth &&
                  kScreenColumns / kMaxTextSize * kMaxTextSize * kCharWidth <= kScreenWidth,
              "a full line of large text must fit the screen");

// Adds `length` characters of text, without the padding that status_text.h puts on the
// left, cut at the right edge of the screen. An empty text is not added.
void addPart(ScreenLayout &layout, uint8_t x, uint8_t y, uint8_t size, const char *text,
             size_t length) {
  while (length > 0 && *text == ' ') {
    text++;
    length--;
  }
  const size_t room = (kScreenWidth - x) / (kCharWidth * size);
  if (length > room) length = room;
  if (length > kScreenColumns) length = kScreenColumns;
  if (length == 0 || layout.count >= kMaxScreenItems) return;

  ScreenItem &item = layout.items[layout.count++];
  item.x = x;
  item.y = y;
  item.size = size;
  memcpy(item.text, text, length);
  item.text[length] = '\0';
}

void add(ScreenLayout &layout, uint8_t y, uint8_t size, const char *text) {
  addPart(layout, 0, y, size, text, strlen(text));
}

// "Humid 65%" from "Humid" and " 65%".
void addLabeled(ScreenLayout &layout, uint8_t y, uint8_t size, const char *label,
                const char *value) {
  char line[kScreenColumns + 1];
  while (*value == ' ') value++;
  size_t length = 0;
  for (; *label != '\0' && length < kScreenColumns; label++) line[length++] = *label;
  if (length < kScreenColumns) line[length++] = ' ';
  for (; *value != '\0' && length < kScreenColumns; value++) line[length++] = *value;
  line[length] = '\0';
  add(layout, y, size, line);
}

// Puts text in lines from firstY down, broken between words at the screen width. A word
// longer than a line goes on in the next one. True if everything fits in maxLines, and,
// at the large sizes, no word was broken; otherwise the rest is not added.
bool addWrapped(ScreenLayout &layout, uint8_t firstY, uint8_t size, size_t maxLines,
                const char *text) {
  const size_t columns = columnsAt(size);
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
    addPart(layout, 0, static_cast<uint8_t>(firstY + line * kCharHeight * size), size, text, length);
    line++;
    text += length;
    while (*text == ' ') text++;
  }
  return true;
}

const char *textOrQuestionMark(const char *text) { return text != nullptr ? text : "?"; }

void addHeader(const StatusData &data, ScreenLayout &layout, const char *title) {
  char time[kStatusTextSize];
  formatTime(time, sizeof(time), data.timeValid, data.wibHour, data.wibMinute);
  add(layout, 0, 1, title);
  addPart(layout, kTimeX, 0, 1, time, strlen(time));
}

// "1.2m" for 120 cm with the unit "m"; "--" without a target or for a distance that is
// not believable.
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

void buildRoom(const StatusData &data, ScreenLayout &layout) {
  char temperature[kStatusTextSize];
  char humidity[kStatusTextSize];
  formatTemperature(temperature, sizeof(temperature), data.roomValid, data.temperatureTenthsC);
  formatHumidity(humidity, sizeof(humidity), data.roomValid, data.humidityPct);
  addHeader(data, layout, "ROOM");
  add(layout, kHugeRowY, 3, temperature);
  addLabeled(layout, kUnderHugeRowY, 2, "Humid", humidity);
}

void buildPresence(const StatusData &data, ScreenLayout &layout) {
  const char *state = "UNKNOWN";
  if (data.presenceState == kPresenceOccupied) state = "OCCUPIED";
  if (data.presenceState == kPresenceLeaving) state = "LEAVING";
  if (data.presenceState == kPresenceEmpty) state = "EMPTY";
  addHeader(data, layout, "PRESENCE");
  add(layout, kFirstRowY, 2, state);

  char text[kStatusTextSize];
  if (data.presenceState == kPresenceLeaving) {
    // Rounded up, without the "+ 59" that would overflow near UINT32_MAX. The largest
    // timeout is 120 minutes.
    uint32_t minutes = data.presenceSecondsLeft / 60 + (data.presenceSecondsLeft % 60 != 0 ? 1 : 0);
    if (minutes < 1) minutes = 1;
    if (minutes > 999) minutes = 999;
    snprintf(text, sizeof(text), "%um left", static_cast<unsigned>(minutes));
    add(layout, kSecondRowY, 2, text);
  } else if (radarHasData(data) && data.radarTargetState != 0) {
    uint16_t cm = data.radarDetectionCm;
    if (data.radarTargetState == kTargetMoving) cm = data.radarMovingCm;
    if (data.radarTargetState == kTargetStill) cm = data.radarStillCm;
    formatDistance(text, sizeof(text), true, cm, " m");
    add(layout, kSecondRowY, 2, text);
  }
  if (data.presenceDegraded) add(layout, kSmallRowY, 1, "OUT pin only");
}

void buildRadar(const StatusData &data, ScreenLayout &layout) {
  const char *out = !data.radarOutKnown ? "?" : (data.radarOutHigh ? "HIGH" : "LOW");
  char text[kScreenColumns + 1];
  addHeader(data, layout, "RADAR");
  if (!radarHasData(data)) {
    // No old value. The OUT pin is read directly, so it is still right.
    add(layout, kFirstRowY, 2, "NO DATA");
    snprintf(text, sizeof(text), "E --/-- OUT %s", out);
    add(layout, kSmallRowY, 1, text);
    return;
  }
  const bool moving =
      data.radarTargetState == kTargetMoving || data.radarTargetState == kTargetBoth;
  const bool still = data.radarTargetState == kTargetStill || data.radarTargetState == kTargetBoth;
  char distance[kStatusTextSize];
  formatDistance(distance, sizeof(distance), moving, data.radarMovingCm, "m");
  addLabeled(layout, kFirstRowY, 2, "Move", distance);
  formatDistance(distance, sizeof(distance), still, data.radarStillCm, "m");
  addLabeled(layout, kSecondRowY, 2, "Still", distance);
  snprintf(text, sizeof(text), "E %u/%u OUT %s", static_cast<unsigned>(data.radarMovingEnergy),
           static_cast<unsigned>(data.radarStillEnergy), out);
  add(layout, kSmallRowY, 1, text);
}

void buildAc(const StatusData &data, ScreenLayout &layout) {
  addHeader(data, layout, "AC");
  if (data.acLearning) {
    add(layout, 12, 2, "LEARN");
    add(layout, 30, 2, "press the");
    add(layout, 47, 2, "remote");
    return;
  }
  const char *power = "?";
  if (data.acPower == kAcPowerOff) power = "OFF";
  if (data.acPower == kAcPowerOn) power = "ON";
  add(layout, kHugeRowY, 3, power);
  add(layout, kUnderHugeRowY, 2, data.acAutoEnabled ? "Auto on" : "Auto off");
}

void buildLightAir(const StatusData &data, ScreenLayout &layout) {
  char lux[kStatusTextSize];
  char probe[kStatusTextSize];
  formatLux(lux, sizeof(lux), data.lightValid, data.luxTenths);
  formatProbe(probe, sizeof(probe), data.probeValid, data.probeTenthsC);
  addHeader(data, layout, "LIGHT / AIR");
  add(layout, kFirstRowY, 2, lux);
  addLabeled(layout, kSecondRowY, 2, "Out", probe);
}

void buildNetwork(const StatusData &data, ScreenLayout &layout) {
  char net[kNetLineSize];
  formatNetLine(net, sizeof(net), data.net);
  addHeader(data, layout, "NETWORK");
  add(layout, kFirstRowY, 2, data.net.wifiUp ? "WiFi ok" : "WiFi --");
  // Never "ok" without WiFi: the MQTT client notices a lost connection late.
  add(layout, kSecondRowY, 2, data.net.wifiUp && data.net.mqttUp ? "MQTT ok" : "MQTT --");
  add(layout, kSmallRowY, 1, net);
}

void buildSystem(const StatusData &data, ScreenLayout &layout) {
  char text[kScreenColumns + 1];
  addHeader(data, layout, "SYSTEM");
  addLabeled(layout, 8, 1, "FW", textOrQuestionMark(data.firmwareVersion));
  formatUptime(text, sizeof(text), data.uptimeSeconds);
  addLabeled(layout, 16, 1, "Up", text);
  snprintf(text, sizeof(text), "Heap %u kB", static_cast<unsigned>(data.freeHeapBytes / 1024));
  add(layout, 24, 1, text);
  addLabeled(layout, 32, 1, "Reset:", textOrQuestionMark(data.resetReason));
  addLabeled(layout, 40, 1, "Room:", textOrQuestionMark(data.roomSensorName));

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
  addWrapped(layout, 48, 1, 2, errors);
}

// The whole screen while the setup hotspot is open. At size 1: the name and the password
// do not fit larger, and the eight lines need the whole height.
void buildSetup(const StatusData &data, ScreenLayout &layout) {
  // Rounded up, without the "+ 59" that would overflow near UINT32_MAX.
  const uint32_t minutes = data.setupSecondsLeft / 60 + (data.setupSecondsLeft % 60 != 0 ? 1 : 0);

  add(layout, 0, 1, "WIFI SETUP");
  add(layout, 8, 1, "Join this WiFi:");
  add(layout, 16, 1, textOrQuestionMark(data.setupApName));
  addLabeled(layout, 24, 1, "Pass:", textOrQuestionMark(data.setupPassword));
  add(layout, 32, 1, "Open the page on your");
  addLabeled(layout, 40, 1, "phone:", kSetupPageAddress);
  if (minutes == 0) {
    add(layout, 48, 1, "Closing...");
  } else {
    char text[32];
    snprintf(text, sizeof(text), "Closes in %lu min", static_cast<unsigned long>(minutes));
    add(layout, 48, 1, text);
  }
  add(layout, 56, 1, "Hold btn 2: cancel");
}

// The whole screen at size 2 if every word fits, else at size 1.
void buildNotice(const char *notice, ScreenLayout &layout) {
  if (addWrapped(layout, 0, 2, kScreenHeight / (2 * kCharHeight), notice)) return;
  layout.count = 0;
  addWrapped(layout, 0, 1, kScreenHeight / kCharHeight, notice);
}

void buildMenu(const StatusData &data, ScreenLayout &layout) {
  const bool editing = data.menuScreen == MenuScreen::Setting;
  char title[kScreenColumns + 1];
  snprintf(title, sizeof(title), "SETTINGS %u/%u", static_cast<unsigned>(data.menuItem) + 1u,
           static_cast<unsigned>(kMenuItemCount));
  addHeader(data, layout, title);
  add(layout, 11, 2, settingName(data.menuItem));

  char value[kSettingValueSize];
  formatSettingValue(value, sizeof(value), data.menuItem, data.settings);
  if (editing) {
    addLabeled(layout, 29, 2, ">", value);
  } else {
    add(layout, 29, 2, value);
  }
  add(layout, 48, 1, editing ? "1:change" : "1:next 1 hold:edit");
  add(layout, 56, 1, editing ? "2:back" : "2:exit");
}

void buildPage(const StatusData &data, ScreenLayout &layout) {
  switch (data.page) {
    case kPagePresence: buildPresence(data, layout); break;
    case kPageRadar:    buildRadar(data, layout); break;
    case kPageAc:       buildAc(data, layout); break;
    case kPageLightAir: buildLightAir(data, layout); break;
    case kPageNetwork:  buildNetwork(data, layout); break;
    case kPageSystem:   buildSystem(data, layout); break;
    default:            buildRoom(data, layout); break;
  }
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
  layout = {};
  if (data.setupActive) {
    buildSetup(data, layout);
  } else if (data.notice != nullptr) {
    buildNotice(data.notice, layout);
  } else if (data.menuScreen != MenuScreen::Closed) {
    buildMenu(data, layout);
  } else {
    buildPage(data, layout);
  }
}

bool sameScreen(const ScreenLayout &a, const ScreenLayout &b) {
  if (a.count != b.count) return false;
  for (size_t i = 0; i < a.count; i++) {
    const ScreenItem &p = a.items[i];
    const ScreenItem &q = b.items[i];
    if (p.x != q.x || p.y != q.y || p.size != q.size || strcmp(p.text, q.text) != 0) return false;
  }
  return true;
}
