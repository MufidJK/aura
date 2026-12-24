// The device ID: the short name that is part of every MQTT topic (SCHEMA.md
// section 1). Plain C++ with no Arduino or library headers, so it can be
// unit-tested on a computer.
//
// Rule: lowercase a-z, 0-9 and "-", 3 to 24 characters, starts with a letter. This
// also keeps "/", "+", "#", spaces, and control characters out of a topic.

#pragma once

#include <stddef.h>

constexpr size_t kDeviceIdMinLength = 3;
constexpr size_t kDeviceIdMaxLength = 24;
// A buffer that holds the longest ID and the terminating zero.
constexpr size_t kDeviceIdBufferSize = kDeviceIdMaxLength + 1;

// The ID of a device that was never set up (SCHEMA.md section 1).
constexpr char kDefaultDeviceId[] = "aura-01";

// True if text is a valid device ID. nullptr is not valid.
bool isValidDeviceId(const char *text);
