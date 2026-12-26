#include "slide_settings.h"

SlideSettings checkedSlideSettings(uint8_t stayRaw, uint32_t seconds) {
  SlideSettings settings = {stayRaw == 1, kDefaultSlideTimeMs};
  for (const uint32_t allowed : kSlideTimesS) {
    if (seconds == allowed) settings.timeMs = allowed * 1000;
  }
  return settings;
}

uint32_t nextSlideTimeMs(uint32_t currentMs) {
  for (const uint32_t seconds : kSlideTimesS) {
    if (seconds * 1000 > currentMs) return seconds * 1000;
  }
  return kSlideTimesS[0] * 1000;
}

bool sameSlideSettings(const SlideSettings &a, const SlideSettings &b) {
  return a.stay == b.stay && a.timeMs == b.timeMs;
}
