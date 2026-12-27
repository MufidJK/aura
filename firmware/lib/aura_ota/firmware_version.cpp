#include "firmware_version.h"

namespace {

// Reads one number and moves `text` behind it.
bool readNumber(const char *&text, uint16_t &number) {
  if (*text < '0' || *text > '9') return false;
  if (text[0] == '0' && text[1] >= '0' && text[1] <= '9') return false;
  uint16_t value = 0;
  for (size_t digits = 0; *text >= '0' && *text <= '9'; digits++, text++) {
    if (digits == 3) return false;
    value = static_cast<uint16_t>(value * 10 + (*text - '0'));
  }
  number = value;
  return true;
}

bool readDot(const char *&text) {
  if (*text != '.') return false;
  text++;
  return true;
}

int compareNumbers(uint16_t a, uint16_t b) { return static_cast<int>(a) - static_cast<int>(b); }

}  // namespace

bool parseFirmwareVersion(const char *text, FirmwareVersion &version) {
  if (text == nullptr) return false;
  FirmwareVersion read = kNoVersion;
  if (!readNumber(text, read.major) || !readDot(text)) return false;
  if (!readNumber(text, read.minor) || !readDot(text)) return false;
  if (!readNumber(text, read.patch)) return false;
  if (*text != '\0') {
    for (const char *dev = "-dev"; *dev != '\0'; dev++, text++) {
      if (*text != *dev) return false;
    }
    if (*text != '\0') return false;
    read.dev = true;
  }
  version = read;
  return true;
}

int compareVersions(const FirmwareVersion &a, const FirmwareVersion &b) {
  if (a.major != b.major) return compareNumbers(a.major, b.major);
  if (a.minor != b.minor) return compareNumbers(a.minor, b.minor);
  if (a.patch != b.patch) return compareNumbers(a.patch, b.patch);
  if (a.dev == b.dev) return 0;
  return a.dev ? -1 : 1;
}
