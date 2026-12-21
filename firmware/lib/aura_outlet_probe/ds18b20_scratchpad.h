// Checks and decodes the 9 bytes of a DS18B20 scratchpad. Plain C++ with no
// Arduino or library headers, so it can be unit-tested on a computer.
//
// Source: Analog Devices (Maxim) DS18B20 datasheet.
//   Bytes 0, 1  temperature, signed 16 bit, little-endian, 1/16 degrees C
//   Bytes 2, 3  alarm limits TH and TL
//   Byte 4      configuration: bits 6 and 5 are the resolution,
//               00 = 9 bit, 01 = 10, 10 = 11, 11 = 12 (the factory setting)
//   Bytes 5..7  reserved
//   Byte 8      CRC-8 of bytes 0..7

#pragma once

#include <stddef.h>
#include <stdint.h>

constexpr size_t kScratchpadSize = 9;

// Proposed (to be confirmed by the team): the same plausible range as the room
// temperature sensor. The DS18B20 itself measures -55 to 125 degrees C.
constexpr float kMinPlausibleProbeC = -10.0f;
constexpr float kMaxPlausibleProbeC = 60.0f;

enum class ProbeResult : uint8_t {
  Ok,
  CrcError,
  AllZero,       // DATA stuck LOW; all zeros would pass the CRC
  AllOnes,       // nothing answered
  PowerOnValue,  // 85.0 degrees C, the value after power-up: no conversion ran
  OutOfRange,
};

constexpr size_t kProbeResultCount = 6;

struct ScratchpadReading {
  ProbeResult result;
  float temperatureC;  // meaningful only when result is Ok
};

// Dallas/Maxim CRC-8, polynomial x^8 + x^5 + x^4 + 1. The CRC of a block that
// ends with its own correct CRC is 0.
uint8_t dallasCrc8(const uint8_t *data, size_t length);

ScratchpadReading decodeScratchpad(const uint8_t (&scratchpad)[kScratchpadSize]);

const char *probeResultText(ProbeResult result);
