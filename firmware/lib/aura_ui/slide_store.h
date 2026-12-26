// The slide settings in flash (Preferences, namespace "aura_ui", keys "stay" and
// "slide_s"). Arduino only: the file is empty on the computer. What is read is checked by
// checkedSlideSettings() (slide_settings.h).

#pragma once

#ifdef ARDUINO

#include "slide_settings.h"

// The stored settings; the default for each one that is missing or unreadable.
SlideSettings loadSlideSettings();

// Writes both values. False if the flash could not be written.
bool saveSlideSettings(const SlideSettings &settings);

#endif  // ARDUINO
