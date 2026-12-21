#include "screen_pages.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

namespace {

constexpr uint8_t kNoticeFirstRow = kScreenRows - 2;
constexpr uint8_t kFooterRow = kScreenRows - 1;

void clearLines(ScreenLines &lines) { memset(&lines, 0, sizeof(lines)); }

// Writes one formatted line. Anything beyond the screen width is cut.
void setRow(ScreenLines &lines, size_t row, const char *format, ...)
    __attribute__((format(printf, 3, 4)));

void setRow(ScreenLines &lines, size_t row, const char *format, ...) {
  if (row >= kScreenRows) return;
  va_list arguments;
  va_start(arguments, format);
  vsnprintf(lines.row[row], sizeof(lines.row[row]), format, arguments);
  va_end(arguments);
}

// Puts text in the rows firstRow to lastRow, breaking it between words at the
// screen width. What does not fit is dropped.
void wrapInto(ScreenLines &lines, size_t firstRow, size_t lastRow, const char *text) {
  size_t row = firstRow;
  size_t column = 0;
  const char *p = text;
  while (*p != '\0') {
    while (*p == ' ') p++;
    if (*p == '\0') break;
    const char *start = p;
    while (*p != '\0' && *p != ' ') p++;
    size_t length = static_cast<size_t>(p - start);
    if (length > kScreenColumns) length = kScreenColumns;

    if (column > 0 && column + 1 + length > kScreenColumns) {
      row++;
      column = 0;
    }
    if (row > lastRow) return;
    if (column > 0) lines.row[row][column++] = ' ';
    memcpy(&lines.row[row][column], start, length);
    column += length;
    lines.row[row][column] = '\0';
  }
}

const char *textOrQuestionMark(const char *text) {
  return text != nullptr ? text : "?";
}

void buildHome(const StatusData &data, ScreenLines &lines) {
  char time[kStatusTextSize];
  char temperature[kStatusTextSize];
  char humidity[kStatusTextSize];
  char radar[kStatusTextSize];
  char presence[kStatusTextSize];
  formatTime(time, sizeof(time), data.timeValid, data.wibHour, data.wibMinute);
  formatTemperature(temperature, sizeof(temperature), data.roomValid, data.temperatureTenthsC);
  formatHumidity(humidity, sizeof(humidity), data.roomValid, data.humidityPct);
  formatRadar(radar, sizeof(radar), data.radarStale, data.radarTargetState,
              data.radarMovingCm, data.radarStillCm, data.radarDetectionCm);
  formatPresence(presence, sizeof(presence), data.presenceState, data.presenceSecondsLeft,
                 data.presenceDegraded);

  setRow(lines, 0, "AURA        %s WIB", time);
  char net[kNetLineSize];
  formatNetLine(net, sizeof(net), data.net);
  setRow(lines, 1, "%s", net);
  setRow(lines, 2, "Temp  %s", temperature);
  setRow(lines, 3, "Humid %s", humidity);
  setRow(lines, 4, "Target: %s", radar);
  // "Room  " is 6 characters, so the text has 15: the longest one, "leaving 120m OUT",
  // is already cut to 15 by formatPresence().
  setRow(lines, 5, "Room  %s", presence);
  // At most 19 characters ("AC learn: press btn").
  char ac[kAcLineSize];
  formatAcLine(ac, sizeof(ac), data.acLearning, data.acPower, data.acAutoEnabled);
  setRow(lines, 6, "%s", ac);
}

void buildSensors(const StatusData &data, ScreenLines &lines) {
  char lux[kStatusTextSize];
  char probe[kStatusTextSize];
  formatLux(lux, sizeof(lux), data.lightValid, data.luxTenths);
  formatProbe(probe, sizeof(probe), data.probeValid, data.probeTenthsC);

  setRow(lines, 0, "SENSORS");
  setRow(lines, 1, "Light %s", lux);
  setRow(lines, 2, "Probe %s", probe);
  if (data.radarStale) {
    setRow(lines, 3, "Radar: no data");
  } else {
    setRow(lines, 3, "Moving %ucm e%u", static_cast<unsigned>(data.radarMovingCm),
           static_cast<unsigned>(data.radarMovingEnergy));
    setRow(lines, 4, "Still  %ucm e%u", static_cast<unsigned>(data.radarStillCm),
           static_cast<unsigned>(data.radarStillEnergy));
    const char *out = !data.radarOutKnown ? "?" : (data.radarOutHigh ? "HIGH" : "LOW");
    setRow(lines, 5, "Detect %ucm OUT %s", static_cast<unsigned>(data.radarDetectionCm), out);
  }
  setRow(lines, 6, "Room: %s", textOrQuestionMark(data.roomSensorName));
}

void buildSystem(const StatusData &data, ScreenLines &lines) {
  char uptime[kStatusTextSize];
  formatUptime(uptime, sizeof(uptime), data.uptimeSeconds);

  setRow(lines, 0, "SYSTEM");
  setRow(lines, 1, "FW %s", textOrQuestionMark(data.firmwareVersion));
  setRow(lines, 2, "Up %s", uptime);
  setRow(lines, 3, "Heap %u kB", static_cast<unsigned>(data.freeHeapBytes / 1024));
  setRow(lines, 4, "Reset: %s", textOrQuestionMark(data.resetReason));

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
  wrapInto(lines, 5, 6, errors);
}

// The whole screen while the setup hotspot is open.
void buildSetup(const StatusData &data, ScreenLines &lines) {
  // Rounded up, without the "+ 59" that would overflow near UINT32_MAX.
  const uint32_t minutes = data.setupSecondsLeft / 60 + (data.setupSecondsLeft % 60 != 0 ? 1 : 0);

  setRow(lines, 0, "WIFI SETUP");
  setRow(lines, 1, "Join this WiFi:");
  setRow(lines, 2, "%s", textOrQuestionMark(data.setupApName));
  setRow(lines, 3, "Pass: %s", textOrQuestionMark(data.setupPassword));
  setRow(lines, 4, "Open the page on your");
  setRow(lines, 5, "phone: %s", kSetupPageAddress);
  if (minutes == 0) {
    setRow(lines, 6, "Closing...");
  } else {
    setRow(lines, 6, "Closes in %lu min", static_cast<unsigned long>(minutes));
  }
  setRow(lines, kFooterRow, "Hold btn 2: cancel");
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

void buildScreen(const StatusData &data, ScreenLines &lines) {
  clearLines(lines);
  if (data.setupActive) {
    buildSetup(data, lines);
    return;
  }
  const uint8_t page = data.page < kPageCount ? data.page : 0;
  switch (page) {
    case 1:
      buildSensors(data, lines);
      break;
    case 2:
      buildSystem(data, lines);
      break;
    default:
      buildHome(data, lines);
      break;
  }

  if (data.notice != nullptr) {
    // Replaces the last two lines, the footer included.
    memset(lines.row[kNoticeFirstRow], 0, sizeof(lines.row[0]));
    memset(lines.row[kFooterRow], 0, sizeof(lines.row[0]));
    wrapInto(lines, kNoticeFirstRow, kFooterRow, data.notice);
  } else {
    setRow(lines, kFooterRow, "page %u/%u", static_cast<unsigned>(page) + 1u,
           static_cast<unsigned>(kPageCount));
  }
}

bool sameScreen(const ScreenLines &a, const ScreenLines &b) {
  return memcmp(&a, &b, sizeof(ScreenLines)) == 0;
}
