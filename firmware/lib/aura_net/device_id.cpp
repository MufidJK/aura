#include "device_id.h"

namespace {

bool isLowerLetter(char c) { return c >= 'a' && c <= 'z'; }
bool isDigit(char c) { return c >= '0' && c <= '9'; }

}  // namespace

bool isValidDeviceId(const char *text) {
  if (text == nullptr) return false;
  size_t length = 0;
  // Stops at the first character beyond the limit: a long text is not read to its end.
  for (; text[length] != '\0' && length <= kDeviceIdMaxLength; length++) {
    const char c = text[length];
    const bool allowed = isLowerLetter(c) || isDigit(c) || c == '-';
    if (!allowed) return false;
    if (length == 0 && !isLowerLetter(c)) return false;
  }
  return length >= kDeviceIdMinLength && length <= kDeviceIdMaxLength;
}
