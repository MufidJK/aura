// The version of a firmware, "0.2.0". Plain C++, so it can be unit-tested on a computer.

#pragma once

#include <stddef.h>
#include <stdint.h>

struct FirmwareVersion {
  uint16_t major;
  uint16_t minor;
  uint16_t patch;
  // A build of a developer ("0.2.0-dev"). It is older than the release with the same numbers.
  bool dev;
};

constexpr FirmwareVersion kNoVersion = {0, 0, 0, false};

// "1.2.3" or "1.2.3-dev": three numbers of 0 to 999 without leading zeros, and nothing else.
// false: `version` is not touched.
bool parseFirmwareVersion(const char *text, FirmwareVersion &version);

// Below 0: a is older. 0: the same. Above 0: a is newer.
int compareVersions(const FirmwareVersion &a, const FirmwareVersion &b);
