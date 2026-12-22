// Keeps the two learned AC codes in flash (PRD FR-05): Preferences, namespace "aura_ir",
// keys "on" and "off", one blob each. The bytes are made and checked by ir_record.*.
// Arduino only: the file is empty on the computer.
//
// It only stores. It never sends anything and decides nothing about the AC.
//
// Call it ONLY from setup() and loop(): all functions share one static work buffer, and a
// flash write can take tens of milliseconds. Never from the MQTT task, the portal task,
// or an interrupt.

#pragma once

#ifdef ARDUINO

#include <stdint.h>

#include "ac_types.h"
#include "ir_code.h"

enum class IrLoadOutcome : uint8_t {
  Found,    // the code is valid
  Nothing,  // nothing is stored for this slot
  Refused,  // something is stored, but it must not be used: see the reason
};

struct IrLoadResult {
  IrLoadOutcome outcome;
  const char *reason;  // Refused: short English words. Otherwise "".
};

class IrStore {
 public:
  // Reads the code of a slot. code is empty unless the outcome is Found. A refused record
  // stays in flash, for diagnosis: the next save() replaces it.
  static IrLoadResult load(AcCommand slot, IrCode &code);

  // Stores the code of a slot, unless exactly this code is already there (this spares the
  // flash). True only if the bytes read back from flash are right.
  static bool save(AcCommand slot, const IrCode &code);

  // Removes both codes. True only if both are gone afterwards.
  static bool forget();
};

#endif  // ARDUINO
