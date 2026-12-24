#ifdef ARDUINO

#include "net_settings.h"

#include <Preferences.h>
#include <string.h>

namespace {
constexpr char kNamespace[] = "aura";
constexpr char kKeyDeviceId[] = "device_id";  // 9 characters: the NVS limit is 15
}  // namespace

void NetSettings::load() {
  strncpy(deviceId_, kDefaultDeviceId, sizeof(deviceId_) - 1);
  deviceId_[sizeof(deviceId_) - 1] = '\0';
  stored_ = false;

  Preferences preferences;
  if (!preferences.begin(kNamespace, false)) return;
  if (preferences.isKey(kKeyDeviceId)) {
    // A little larger than an ID, so that a too long stored text is read whole and
    // then rejected by isValidDeviceId() instead of being cut into a valid one.
    char text[kDeviceIdBufferSize + 8] = {};
    preferences.getString(kKeyDeviceId, text, sizeof(text));
    if (isValidDeviceId(text)) {
      strncpy(deviceId_, text, sizeof(deviceId_) - 1);
      deviceId_[sizeof(deviceId_) - 1] = '\0';
      stored_ = true;
    }
  }
  preferences.end();
}

bool NetSettings::write(const char *id) {
  if (!isValidDeviceId(id)) return false;
  Preferences preferences;
  if (!preferences.begin(kNamespace, false)) return false;
  const size_t length = strlen(id);
  const bool ok = preferences.putString(kKeyDeviceId, id) == length;
  preferences.end();
  return ok;
}

bool NetSettings::forget() {
  Preferences preferences;
  if (!preferences.begin(kNamespace, false)) return false;
  const bool ok = !preferences.isKey(kKeyDeviceId) || preferences.remove(kKeyDeviceId);
  preferences.end();
  return ok;
}

#endif  // ARDUINO
