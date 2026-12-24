#include "ap_password.h"

bool makeApPassword(const uint32_t *words, size_t wordCount, char *out, size_t size) {
  if (out == nullptr || size == 0) return false;
  out[0] = '\0';
  if (words == nullptr || wordCount < kApPasswordLength || size < kApPasswordSize) return false;
  const uint32_t alphabetSize = static_cast<uint32_t>(sizeof(kApPasswordAlphabet) - 1);
  for (size_t i = 0; i < kApPasswordLength; i++) {
    out[i] = kApPasswordAlphabet[words[i] % alphabetSize];
  }
  out[kApPasswordLength] = '\0';
  return true;
}
