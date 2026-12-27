#include "ota_proof.h"

namespace {

constexpr char kPurpose[] = "aura-ota";

// Adds one part, and counts what does not fit too.
void append(char *buffer, size_t size, size_t &length, const char *text) {
  for (; *text != '\0'; text++, length++) {
    if (length < size) buffer[length] = *text;
  }
}

bool missing(const char *text) { return text == nullptr || *text == '\0'; }

}  // namespace

size_t buildOtaProofText(char *buffer, size_t size, const char *deviceId, const char *version,
                         const char *commandId) {
  if (buffer == nullptr || size == 0) return 0;
  buffer[0] = '\0';
  if (missing(deviceId) || missing(version) || missing(commandId)) return 0;

  size_t length = 0;
  append(buffer, size, length, kPurpose);
  const char *const parts[] = {deviceId, version, commandId};
  for (const char *part : parts) {
    append(buffer, size, length, "\n");
    append(buffer, size, length, part);
  }
  if (length >= size) {
    buffer[0] = '\0';
    return 0;
  }
  buffer[length] = '\0';
  return length;
}

bool otaProofMatches(const char *proof, const uint8_t (&mac)[kOtaMacBytes]) {
  if (proof == nullptr) return false;
  constexpr size_t kDigits = 2 * kOtaMacBytes;
  size_t length = 0;
  while (length <= kDigits && proof[length] != '\0') length++;
  if (length != kDigits) return false;

  constexpr char kHex[] = "0123456789abcdef";
  uint8_t different = 0;
  for (size_t i = 0; i < kOtaMacBytes; i++) {
    different |= static_cast<uint8_t>(proof[2 * i] ^ kHex[mac[i] >> 4]);
    different |= static_cast<uint8_t>(proof[2 * i + 1] ^ kHex[mac[i] & 0x0F]);
  }
  return different == 0;
}
