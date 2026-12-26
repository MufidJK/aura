// Device-only file: skipped by the native unit-test build (pio test -e native).
#ifdef ARDUINO

#include "slide_store.h"

#include <Preferences.h>

namespace {

constexpr char kNamespace[] = "aura_ui";
constexpr char kKeyStay[] = "stay";
constexpr char kKeySeconds[] = "slide_s";
// Values that checkedSlideSettings() refuses, for a key that cannot be read.
constexpr uint8_t kNoStay = 0xFF;
constexpr uint32_t kNoSeconds = 0;

}  // namespace

SlideSettings loadSlideSettings() {
  uint8_t stay = kNoStay;
  uint32_t seconds = kNoSeconds;
  Preferences preferences;
  // Read and write, so that a missing namespace is made instead of reported as an error.
  if (preferences.begin(kNamespace, false)) {
    if (preferences.isKey(kKeyStay)) stay = preferences.getUChar(kKeyStay, kNoStay);
    if (preferences.isKey(kKeySeconds)) seconds = preferences.getUInt(kKeySeconds, kNoSeconds);
    preferences.end();
  }
  return checkedSlideSettings(stay, seconds);
}

bool saveSlideSettings(const SlideSettings &settings) {
  Preferences preferences;
  if (!preferences.begin(kNamespace, false)) return false;
  // Each put returns the number of bytes written, 0 if it failed.
  const bool stayOk = preferences.putUChar(kKeyStay, settings.stay ? 1 : 0) == sizeof(uint8_t);
  const bool timeOk = preferences.putUInt(kKeySeconds, settings.timeMs / 1000) == sizeof(uint32_t);
  preferences.end();
  return stayOk && timeOk;
}

#endif  // ARDUINO
