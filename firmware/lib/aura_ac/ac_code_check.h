// Checks of a learned IR code. Plain C++ with no Arduino or library headers, so it
// can be unit-tested on a computer. The device code (lib/aura_ir) reads the power
// state out of a capture with IRremoteESP8266 and passes it in as an AcPowerState.

#pragma once

#include <stdint.h>

#include "ac_types.h"

// What to do with a code that was just learned for a slot.
enum class LearnCheck : uint8_t {
  Accept,            // the code says what the slot needs (ON reads as on, OFF reads as off)
  AcceptUnreadable,  // the power state cannot be read from this code: accept, with a note
  RejectIsOff,       // learning ON, but the code reads as power OFF
  RejectIsOn,        // learning OFF, but the code reads as power ON
};

// slot is the command the code is learned for; decodedPower what the library can
// read from the code (Unknown if it cannot read a power state).
LearnCheck checkLearnedCode(AcCommand slot, AcPowerState decodedPower);

// Gate rule 5: only a code that reads as power OFF is a "real off". A toggle code
// or a raw code could turn an AC that is already off ON.
bool isRealOff(AcPowerState decodedPower);

// Two raw codes are "the same" when they have the same length and every timing is
// within this many percent of the larger one. The same as IRremoteESP8266's
// default tolerance (kTolerance, 25), which the block 6 test also uses (it sets
// none); lib/aura_ir does not depend on that constant, so a test pins this one.
constexpr uint8_t kRawMatchTolerancePercent = 25;

// True if both timing lists have the same length (more than 0) and every pair
// differs by at most tolerancePercent of the larger of the two.
bool rawTimingsMatch(const uint16_t *a, uint16_t aLength, const uint16_t *b, uint16_t bLength,
                     uint8_t tolerancePercent);
