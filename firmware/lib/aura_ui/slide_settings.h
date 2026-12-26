// The two settings of the slides that are kept in flash: whether they stay still, and how
// long each one stays. This is the pure part (no Arduino or library headers); the flash
// itself is in slide_store.h.

#pragma once

#include <stdint.h>

// Proposed (to be confirmed by the team).
constexpr uint32_t kSlideTimesS[] = {3, 5, 10, 15, 30, 60};
constexpr uint32_t kDefaultSlideTimeMs = 5000;

struct SlideSettings {
  bool stay;        // the slides do not change by themselves
  uint32_t timeMs;  // how long each slide stays
};

// What was read from flash, checked. stayRaw: 0 or 1. seconds: one of kSlideTimesS.
// Anything else (also "could not be read") gives the default of that setting.
SlideSettings checkedSlideSettings(uint8_t stayRaw, uint32_t seconds);

// The next time of the list: the first one that is larger, or the first of the list.
uint32_t nextSlideTimeMs(uint32_t currentMs);

bool sameSlideSettings(const SlideSettings &a, const SlideSettings &b);
