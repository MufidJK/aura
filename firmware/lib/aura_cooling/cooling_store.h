// Keeps the last 3 AC sessions in flash: Preferences, namespace "aura_cool", key "sessions",
// one blob of at most 116 bytes made by cooling_history.*. Arduino only: the file is empty on
// the computer.
//
// Call it ONLY from setup() and loop(), and not while an IR code is being learned or sent: a
// flash write can take tens of milliseconds. One write for each AC session is all it needs.

#pragma once

#ifdef ARDUINO

#include "cooling_history.h"

class CoolingStore {
 public:
  // An empty history when nothing valid is stored.
  static CoolingHistory load();

  // True only if the bytes read back from flash are right.
  static bool save(const CoolingHistory &history);

  // For a device that moves to another room. True only if the sessions are gone afterwards.
  static bool forget();
};

#endif  // ARDUINO
