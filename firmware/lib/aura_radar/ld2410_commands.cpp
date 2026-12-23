#include "ld2410_commands.h"

namespace {

// Frame: header, 2-byte length of the data, data (2-byte command word, then the
// command value), tail. All numbers are little-endian.
size_t buildCommand(uint16_t command, const uint8_t *value, size_t valueLength,
                    uint8_t *buffer, size_t size) {
  const size_t dataLength = 2 + valueLength;
  const size_t frameLength =
      sizeof(kRadarCommandHeader) + 2 + dataLength + sizeof(kRadarCommandTail);
  if (buffer == nullptr || size < frameLength) return 0;

  size_t at = 0;
  for (uint8_t byte : kRadarCommandHeader) buffer[at++] = byte;
  buffer[at++] = static_cast<uint8_t>(dataLength & 0xFF);
  buffer[at++] = static_cast<uint8_t>(dataLength >> 8);
  buffer[at++] = static_cast<uint8_t>(command & 0xFF);
  buffer[at++] = static_cast<uint8_t>(command >> 8);
  for (size_t i = 0; i < valueLength; i++) buffer[at++] = value[i];
  for (uint8_t byte : kRadarCommandTail) buffer[at++] = byte;
  return at;
}

}  // namespace

size_t buildEnableConfigCommand(uint8_t *buffer, size_t size) {
  const uint8_t value[] = {0x01, 0x00};  // 0x0001
  return buildCommand(kRadarCmdEnableConfig, value, sizeof(value), buffer, size);
}

size_t buildEndConfigCommand(uint8_t *buffer, size_t size) {
  return buildCommand(kRadarCmdEndConfig, nullptr, 0, buffer, size);
}

size_t buildReadFirmwareVersionCommand(uint8_t *buffer, size_t size) {
  return buildCommand(kRadarCmdReadFirmwareVersion, nullptr, 0, buffer, size);
}

size_t buildReadParametersCommand(uint8_t *buffer, size_t size) {
  return buildCommand(kRadarCmdReadParameters, nullptr, 0, buffer, size);
}

size_t buildEnableEngineeringModeCommand(uint8_t *buffer, size_t size) {
  return buildCommand(kRadarCmdEnableEngineeringMode, nullptr, 0, buffer, size);
}
