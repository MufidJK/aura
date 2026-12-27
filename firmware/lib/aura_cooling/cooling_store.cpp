// Arduino only: this file is empty on the computer.
#ifdef ARDUINO

#include "cooling_store.h"

#include <Preferences.h>
#include <string.h>

namespace {

constexpr char kNamespace[] = "aura_cool";
constexpr char kKey[] = "sessions";

}  // namespace

CoolingHistory CoolingStore::load() {
  CoolingHistory history;
  Preferences preferences;
  if (!preferences.begin(kNamespace, false)) return history;
  if (preferences.isKey(kKey)) {
    uint8_t bytes[kCoolingBytesMax];
    const size_t length = preferences.getBytes(kKey, bytes, sizeof(bytes));
    decodeCoolingHistory(bytes, length, history);
  }
  preferences.end();
  return history;
}

bool CoolingStore::save(const CoolingHistory &history) {
  uint8_t bytes[kCoolingBytesMax];
  const size_t length = encodeCoolingHistory(history, bytes);
  Preferences preferences;
  if (!preferences.begin(kNamespace, false)) return false;
  bool ok = preferences.putBytes(kKey, bytes, length) == length;
  if (ok) {
    // What counts is what is in flash now, not what the write said.
    uint8_t stored[kCoolingBytesMax];
    ok = preferences.getBytes(kKey, stored, sizeof(stored)) == length &&
         memcmp(stored, bytes, length) == 0;
  }
  preferences.end();
  return ok;
}

bool CoolingStore::forget() {
  Preferences preferences;
  if (!preferences.begin(kNamespace, false)) return false;
  if (preferences.isKey(kKey)) preferences.remove(kKey);
  const bool gone = !preferences.isKey(kKey);
  preferences.end();
  return gone;
}

#endif  // ARDUINO
