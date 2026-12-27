#include "cooling_history.h"

void addCoolingSession(CoolingHistory &history, const CoolingSession &session) {
  if (history.count >= kCoolingSessionsKept) {
    for (size_t i = 1; i < kCoolingSessionsKept; i++) history.sessions[i - 1] = history.sessions[i];
    history.count = kCoolingSessionsKept - 1;
  }
  history.sessions[history.count] = session;
  history.count++;
}

size_t encodeCoolingHistory(const CoolingHistory &history, uint8_t (&bytes)[kCoolingBytesMax]) {
  const size_t count = history.count < kCoolingSessionsKept ? history.count : kCoolingSessionsKept;
  size_t length = 0;
  bytes[length++] = kCoolingFormatVersion;
  bytes[length++] = static_cast<uint8_t>(count);
  for (size_t i = 0; i < count; i++) {
    for (const int16_t tenths : history.sessions[i].tenthsC) {
      const uint16_t value = static_cast<uint16_t>(tenths);
      bytes[length++] = static_cast<uint8_t>(value & 0xFFu);
      bytes[length++] = static_cast<uint8_t>(value >> 8);
    }
  }
  return length;
}

bool decodeCoolingHistory(const uint8_t *bytes, size_t length, CoolingHistory &history) {
  history = CoolingHistory();
  if (bytes == nullptr || length < 2 || bytes[0] != kCoolingFormatVersion) return false;
  const size_t count = bytes[1];
  if (count > kCoolingSessionsKept || length != 2 + count * kCoolingPoints * 2) return false;

  size_t at = 2;
  for (size_t i = 0; i < count; i++) {
    for (int16_t &tenths : history.sessions[i].tenthsC) {
      tenths = static_cast<int16_t>(static_cast<uint16_t>(bytes[at] | (bytes[at + 1] << 8)));
      at += 2;
    }
  }
  history.count = static_cast<uint8_t>(count);
  return true;
}
