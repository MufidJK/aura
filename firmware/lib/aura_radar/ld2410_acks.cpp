#include "ld2410_acks.h"

#include <stdio.h>

namespace {

// Firmware type (2 bytes), major version (2 bytes), minor version (4 bytes).
constexpr size_t kVersionReturnLength = 8;

// Before the sensitivities: 0xAA, highest gate N, highest moving gate, highest
// still gate. After the two lists of N+1 sensitivities: 2-byte duration.
constexpr uint8_t kParametersMarker = 0xAA;
constexpr size_t kParametersFixedStart = 4;
constexpr size_t kDurationLength = 2;

uint16_t readU16(const uint8_t *bytes) {
  return static_cast<uint16_t>(bytes[0] | (bytes[1] << 8));
}

uint32_t readU32(const uint8_t *bytes) {
  return static_cast<uint32_t>(readU16(bytes)) |
         (static_cast<uint32_t>(readU16(bytes + 2)) << 16);
}

}  // namespace

bool parseFirmwareVersionAck(const RadarAck &ack, RadarFirmwareVersion &version) {
  if (ack.command() != kRadarCmdReadFirmwareVersion || !ack.success() ||
      ack.returnLength != kVersionReturnLength) {
    return false;
  }
  version.type = readU16(ack.returnData);
  version.major = readU16(ack.returnData + 2);
  version.minor = readU32(ack.returnData + 4);
  return true;
}

bool parseParametersAck(const RadarAck &ack, RadarParameters &parameters) {
  const uint8_t *data = ack.returnData;
  if (ack.command() != kRadarCmdReadParameters || !ack.success() ||
      ack.returnLength < kParametersFixedStart || data[0] != kParametersMarker ||
      data[1] > kRadarMaxGate) {
    return false;
  }
  const size_t gates = static_cast<size_t>(data[1]) + 1;
  if (ack.returnLength != kParametersFixedStart + 2 * gates + kDurationLength) {
    return false;
  }

  parameters = {};
  parameters.maxDistanceGate = data[1];
  parameters.maxMovingGate = data[2];
  parameters.maxStillGate = data[3];
  for (size_t gate = 0; gate < gates; gate++) {
    parameters.movingSensitivity[gate] = data[kParametersFixedStart + gate];
    parameters.stillSensitivity[gate] = data[kParametersFixedStart + gates + gate];
  }
  parameters.unoccupiedDurationS = readU16(data + kParametersFixedStart + 2 * gates);
  return true;
}

void formatFirmwareVersion(const RadarFirmwareVersion &version, char *text,
                           size_t size) {
  snprintf(text, size, "V%u.%02X.%08lX", static_cast<unsigned>(version.major >> 8),
           static_cast<unsigned>(version.major & 0xFF),
           static_cast<unsigned long>(version.minor));
}
