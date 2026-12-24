#include "ac_code_check.h"

LearnCheck checkLearnedCode(AcCommand slot, AcPowerState decodedPower) {
  switch (slot) {
    case AcCommand::On:
      if (decodedPower == AcPowerState::Off) return LearnCheck::RejectIsOff;
      return decodedPower == AcPowerState::On ? LearnCheck::Accept : LearnCheck::AcceptUnreadable;
    case AcCommand::Off:
      if (decodedPower == AcPowerState::On) return LearnCheck::RejectIsOn;
      return decodedPower == AcPowerState::Off ? LearnCheck::Accept : LearnCheck::AcceptUnreadable;
  }
  return LearnCheck::AcceptUnreadable;
}

bool isRealOff(AcPowerState decodedPower) { return decodedPower == AcPowerState::Off; }

bool rawTimingsMatch(const uint16_t *a, uint16_t aLength, const uint16_t *b, uint16_t bLength,
                     uint8_t tolerancePercent) {
  if (a == nullptr || b == nullptr || aLength == 0 || aLength != bLength) return false;
  for (uint16_t i = 0; i < aLength; i++) {
    const uint32_t larger = a[i] > b[i] ? a[i] : b[i];
    const uint32_t difference = larger - (a[i] > b[i] ? b[i] : a[i]);
    // At most 65535 * 100 = 6553500 and 255 * 65535: both fit in 32 bits.
    if (difference * 100u > static_cast<uint32_t>(tolerancePercent) * larger) return false;
  }
  return true;
}
