#include "status_text.h"

#include <stdio.h>
#include <string.h>

namespace {

constexpr int32_t kMaxShownLuxWhole = 99999;
constexpr uint8_t kRadarNone = 0;
constexpr uint8_t kRadarMoving = 1;
constexpr uint8_t kRadarStill = 2;
constexpr uint8_t kRadarBoth = 3;
// The numbers of PresenceState in lib/aura_presence/presence.h (a test pins them).
constexpr uint8_t kPresenceUnknown = 0;
constexpr uint8_t kPresenceOccupied = 1;
constexpr uint8_t kPresenceLeaving = 2;
constexpr uint8_t kPresenceEmpty = 3;

// The numbers of AcPowerState in lib/aura_ac/ac_types.h (a test pins them).
constexpr uint8_t kAcPowerOff = 1;
constexpr uint8_t kAcPowerOn = 2;

// Copies text into out, with spaces on the left up to width. Always terminated.
void putRightAligned(char *out, size_t size, const char *text, size_t width) {
  if (out == nullptr || size == 0) return;
  const size_t length = strlen(text);
  const size_t padding = length < width ? width - length : 0;
  size_t position = 0;
  for (size_t i = 0; i < padding && position + 1 < size; i++) out[position++] = ' ';
  for (size_t i = 0; i < length && position + 1 < size; i++) out[position++] = text[i];
  out[position] = '\0';
}

// Copies text into out as it is. Always terminated.
void putText(char *out, size_t size, const char *text) {
  putRightAligned(out, size, text, 0);
}

// "27.4" or "-2.5" from tenths. The value is within kMinShownTenthsC to
// kMaxShownTenthsC, so the text is at most 5 characters.
void tenthsText(char *text, size_t size, int32_t tenths) {
  const bool negative = tenths < 0;
  uint32_t magnitude = static_cast<uint32_t>(negative ? -tenths : tenths);
  // Never reached for a value that was checked, but it keeps the text short for
  // any input (and lets the compiler see that).
  if (magnitude > 999) magnitude = 999;
  snprintf(text, size, "%s%u.%u", negative ? "-" : "", static_cast<unsigned>(magnitude / 10),
           static_cast<unsigned>(magnitude % 10));
}

bool temperatureShown(bool valid, int32_t tenthsC) {
  return valid && tenthsC >= kMinShownTenthsC && tenthsC <= kMaxShownTenthsC;
}

}  // namespace

void formatTemperature(char *out, size_t size, bool valid, int32_t tenthsC) {
  char text[16];
  if (temperatureShown(valid, tenthsC)) {
    char number[12];
    tenthsText(number, sizeof(number), tenthsC);
    snprintf(text, sizeof(text), "%sC", number);
  } else {
    snprintf(text, sizeof(text), "--.-C");
  }
  putRightAligned(out, size, text, kTemperatureTextWidth);
}

void formatHumidity(char *out, size_t size, bool valid, int32_t percent) {
  char text[16];
  if (valid && percent >= 0 && percent <= 100) {
    snprintf(text, sizeof(text), "%u%%", static_cast<unsigned>(percent));
  } else {
    snprintf(text, sizeof(text), "--%%");
  }
  putRightAligned(out, size, text, kHumidityTextWidth);
}

void formatLux(char *out, size_t size, bool valid, int32_t tenthsLux) {
  char text[16];
  if (!valid || tenthsLux < 0) {
    snprintf(text, sizeof(text), "-- lx");
  } else if (tenthsLux < 100) {
    snprintf(text, sizeof(text), "%u.%u lx", static_cast<unsigned>(tenthsLux / 10),
             static_cast<unsigned>(tenthsLux % 10));
  } else {
    int32_t whole = tenthsLux / 10;
    if (whole > kMaxShownLuxWhole) whole = kMaxShownLuxWhole;
    snprintf(text, sizeof(text), "%u lx", static_cast<unsigned>(whole));
  }
  putRightAligned(out, size, text, kLuxTextWidth);
}

void formatProbe(char *out, size_t size, bool valid, int32_t tenthsC) {
  char text[16];
  if (temperatureShown(valid, tenthsC)) {
    char number[12];
    tenthsText(number, sizeof(number), tenthsC);
    snprintf(text, sizeof(text), "%sC", number);
  } else {
    snprintf(text, sizeof(text), "--");
  }
  putRightAligned(out, size, text, kProbeTextWidth);
}

void formatRadar(char *out, size_t size, bool stale, uint8_t targetState,
                 uint16_t movingCm, uint16_t stillCm, uint16_t detectionCm) {
  const char *name = nullptr;
  uint16_t distanceCm = 0;
  switch (targetState) {
    case kRadarNone:
      break;
    case kRadarMoving:
      name = "moving";
      distanceCm = movingCm;
      break;
    case kRadarStill:
      name = "still";
      distanceCm = stillCm;
      break;
    case kRadarBoth:
      name = "both";
      distanceCm = detectionCm;
      break;
    default:
      stale = true;  // a state code this firmware does not know
      break;
  }

  char text[24];
  if (stale) {
    snprintf(text, sizeof(text), "radar ?");
  } else if (name == nullptr) {
    snprintf(text, sizeof(text), "none");
  } else {
    // Centimetres to tenths of a metre, rounded half up.
    const unsigned tenthsM = (static_cast<unsigned>(distanceCm) + 5) / 10;
    snprintf(text, sizeof(text), "%s %u.%um", name, tenthsM / 10, tenthsM % 10);
  }
  putText(out, size, text);
}

void formatPresence(char *out, size_t size, uint8_t state, uint32_t secondsLeft, bool degraded) {
  const char *suffix = degraded ? " OUT" : "";
  char text[32];
  switch (state) {
    case kPresenceUnknown:
      snprintf(text, sizeof(text), "unknown%s", suffix);
      break;
    case kPresenceOccupied:
      snprintf(text, sizeof(text), "occupied%s", suffix);
      break;
    case kPresenceLeaving: {
      // Rounded up, without the "+ 59" that would overflow near UINT32_MAX.
      uint32_t minutes = secondsLeft / 60 + (secondsLeft % 60 != 0 ? 1 : 0);
      if (minutes < 1) minutes = 1;
      snprintf(text, sizeof(text), "leaving %lum%s", static_cast<unsigned long>(minutes), suffix);
      break;
    }
    case kPresenceEmpty:
      snprintf(text, sizeof(text), "empty%s", suffix);
      break;
    default:
      snprintf(text, sizeof(text), "?%s", suffix);
      break;
  }
  putText(out, size, text);
}

void formatAcLine(char *out, size_t size, bool learning, uint8_t power, bool autoEnabled) {
  char text[32];
  if (learning) {
    snprintf(text, sizeof(text), "AC learn: press btn");
  } else {
    // The numbers of AcPowerState in lib/aura_ac/ac_types.h (a test pins them). The
    // auto text starts in column 9, so the lines of the three states line up.
    const char *name = "AC ?   ";
    if (power == kAcPowerOff) name = "AC off ";
    if (power == kAcPowerOn) name = "AC on  ";
    snprintf(text, sizeof(text), "%s %s", name, autoEnabled ? "auto on" : "auto off");
  }
  putText(out, size, text);
}

void formatNetLine(char *out, size_t size, const NetStatus &status) {
  const char *text = "net: wifi, no mqtt";
  if (!status.wifiUp) {
    text = status.wifiStored ? "net: no wifi" : "net: no setup";
  } else if (!status.mqttConfigured) {
    text = "net: off (no secrets)";
  } else if (status.mqttRefused) {
    text = "net: off (bad config)";
  } else if (status.mqttUp) {
    text = status.mqttPlain ? "net: mqtt ok (no TLS)" : "net: online";
  } else if (status.mqttPlain) {
    text = "net: no mqtt (no TLS)";
  }
  putText(out, size, text);
}

void formatTime(char *out, size_t size, bool valid, uint8_t hour, uint8_t minute) {
  char text[16];
  if (valid && hour <= 23 && minute <= 59) {
    snprintf(text, sizeof(text), "%02u:%02u", static_cast<unsigned>(hour),
             static_cast<unsigned>(minute));
  } else {
    snprintf(text, sizeof(text), "--:--");
  }
  putRightAligned(out, size, text, kTimeTextWidth);
}

void formatUptime(char *out, size_t size, uint32_t seconds) {
  const unsigned days = static_cast<unsigned>(seconds / 86400);
  const unsigned hours = static_cast<unsigned>(seconds % 86400 / 3600);
  const unsigned minutes = static_cast<unsigned>(seconds % 3600 / 60);
  char text[24];
  snprintf(text, sizeof(text), "%ud %02u:%02u", days, hours, minutes);
  putText(out, size, text);
}
