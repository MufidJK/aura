// Device-only file: skipped by the native unit-test build (pio test -e native).
#ifdef ARDUINO

#include "ir_code.h"

#include <string.h>

#include <IRac.h>
#include <IRutils.h>

#include "ac_code_check.h"

namespace {

// These protocols do not say "on" or "off": their power bit flips the current
// state, or (York) the library does not read the power at all. The same list as
// the block 6 test (ir_codes.cpp). Checked in toCommon() of IRremoteESP8266 2.9.0;
// check again when upgrading.
bool powerNotReadable(decode_type_t protocol) {
  switch (protocol) {
    case decode_type_t::AIRWELL:
    case decode_type_t::DAIKIN128:
    case decode_type_t::DAIKIN64:
    case decode_type_t::KELON:
    case decode_type_t::PANASONIC_AC32:
    case decode_type_t::WHIRLPOOL_AC:
    case decode_type_t::YORK:
      return true;
    default:
      return false;
  }
}

}  // namespace

AcPowerState irPowerOf(const decode_results &results) {
  if (results.decode_type == decode_type_t::UNKNOWN || results.overflow || results.repeat) {
    return AcPowerState::Unknown;
  }
  if (powerNotReadable(results.decode_type)) return AcPowerState::Unknown;

  stdAc::state_t state;
  if (!IRAcUtils::decodeToState(&results, &state)) return AcPowerState::Unknown;
  return state.power ? AcPowerState::On : AcPowerState::Off;
}

bool irCodeFromCapture(IrCode &code, const decode_results &results) {
  const uint16_t rawLength = getCorrectedRawLength(&results);
  if (rawLength == 0 || rawLength > kIrCaptureBufferSize) return false;
  uint16_t *raw = resultToRawArray(&results);
  if (raw == nullptr) return false;
  memcpy(code.raw, raw, rawLength * sizeof(raw[0]));
  delete[] raw;
  code.rawLength = rawLength;

  code.protocol = results.decode_type;
  code.bits = results.bits;
  // value and state share memory in decode_results: copy the one that is used.
  code.value = 0;
  memset(code.state, 0, sizeof(code.state));
  if (hasACState(results.decode_type)) {
    memcpy(code.state, results.state, sizeof(code.state));
  } else {
    code.value = results.value;
  }
  code.power = irPowerOf(results);
  const String description = IRAcUtils::resultAcToString(&results);
  snprintf(code.description, sizeof(code.description), "%s", description.c_str());
  code.used = true;
  return true;
}

void irCodeClear(IrCode &code) {
  code.used = false;
  code.protocol = decode_type_t::UNKNOWN;
  code.bits = 0;
  code.value = 0;
  memset(code.state, 0, sizeof(code.state));
  code.rawLength = 0;
  code.power = AcPowerState::Unknown;
  code.description[0] = '\0';
}

bool irCodesSame(const IrCode &a, const IrCode &b) {
  if (!a.used || !b.used || a.protocol != b.protocol) return false;
  if (a.protocol == decode_type_t::UNKNOWN) {
    return rawTimingsMatch(a.raw, a.rawLength, b.raw, b.rawLength, kRawMatchTolerancePercent);
  }
  if (a.bits != b.bits) return false;
  if (hasACState(a.protocol)) {
    size_t bytes = a.bits / 8;
    if (bytes > sizeof(a.state)) bytes = sizeof(a.state);
    return memcmp(a.state, b.state, bytes) == 0;
  }
  return a.value == b.value;
}

bool irSendWithEncoder(IRsend &sender, const IrCode &code) {
  if (code.protocol == decode_type_t::UNKNOWN || code.bits == 0) return false;
  if (hasACState(code.protocol)) {
    return sender.send(code.protocol, code.state, static_cast<uint16_t>(code.bits / 8));
  }
  return sender.send(code.protocol, code.value, code.bits);
}

void irPrintCode(Print &out, const IrCode &code) {
  if (!code.used) {
    out.print("not learned");
    return;
  }
  out.print(typeToString(code.protocol));
  out.printf(", %u bits, %u raw timings, power in this code: %s", code.bits, code.rawLength,
             acPowerStateText(code.power));
  if (code.protocol == decode_type_t::UNKNOWN) {
    out.print(" (UNKNOWN protocol: raw timings only)");
  }
  if (code.description[0] != '\0') {
    out.print(", ");
    out.print(code.description);
  }
}

#endif  // ARDUINO
