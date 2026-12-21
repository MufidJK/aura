#include "ds18b20_scratchpad.h"

namespace {

// 0x8C is the polynomial 0x31 with its bits reversed: 1-Wire sends the lowest
// bit first.
constexpr uint8_t kCrcPolynomialReversed = 0x8C;

constexpr int16_t kPowerOnRaw = 85 * 16;
constexpr float kDegreesPerStep = 1.0f / 16.0f;

bool allEqual(const uint8_t (&bytes)[kScratchpadSize], uint8_t value) {
  for (const uint8_t byte : bytes) {
    if (byte != value) return false;
  }
  return true;
}

ScratchpadReading failed(ProbeResult result) { return {result, 0.0f}; }

}  // namespace

uint8_t dallasCrc8(const uint8_t *data, size_t length) {
  uint8_t crc = 0;
  for (size_t i = 0; i < length; i++) {
    crc ^= data[i];
    for (uint8_t bit = 0; bit < 8; bit++) {
      crc = (crc & 1) ? static_cast<uint8_t>((crc >> 1) ^ kCrcPolynomialReversed)
                      : static_cast<uint8_t>(crc >> 1);
    }
  }
  return crc;
}

ScratchpadReading decodeScratchpad(const uint8_t (&scratchpad)[kScratchpadSize]) {
  // These two come first, so that they get their own reason.
  if (allEqual(scratchpad, 0x00)) return failed(ProbeResult::AllZero);
  if (allEqual(scratchpad, 0xFF)) return failed(ProbeResult::AllOnes);
  if (dallasCrc8(scratchpad, kScratchpadSize) != 0) return failed(ProbeResult::CrcError);

  // Below 12 bit the lowest 3, 2, or 1 bits are undefined: clear them.
  const uint8_t resolution = (scratchpad[4] >> 5) & 0x03;  // 0 = 9 bit
  const uint16_t undefinedMask = static_cast<uint16_t>((1U << (3 - resolution)) - 1);
  const uint16_t bits =
      static_cast<uint16_t>(scratchpad[0] | (static_cast<uint16_t>(scratchpad[1]) << 8));
  const int16_t raw = static_cast<int16_t>(bits & ~undefinedMask);

  if (raw == kPowerOnRaw) return failed(ProbeResult::PowerOnValue);

  const float temperatureC = raw * kDegreesPerStep;
  if (temperatureC < kMinPlausibleProbeC || temperatureC > kMaxPlausibleProbeC) {
    return failed(ProbeResult::OutOfRange);
  }
  return {ProbeResult::Ok, temperatureC};
}

const char *probeResultText(ProbeResult result) {
  switch (result) {
    case ProbeResult::Ok:           return "ok";
    case ProbeResult::CrcError:     return "CRC error";
    case ProbeResult::AllZero:      return "all zeros (DATA stuck LOW?)";
    case ProbeResult::AllOnes:      return "all ones (no answer)";
    case ProbeResult::PowerOnValue: return "85.0 C power-on value (no conversion)";
    case ProbeResult::OutOfRange:   return "out of range";
  }
  return "unknown";
}
