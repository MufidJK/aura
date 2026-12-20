#include "ir_codes.h"

#include <ctype.h>
#include <string.h>

#include <IRac.h>
#include <IRutils.h>

namespace {

// These protocols do not say "on" or "off": their power bit flips the current
// state, or (York) the library does not read the power at all. Checked in
// toCommon() of IRremoteESP8266 2.9.0; check again when upgrading.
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

bool validName(const char *name) {
  const size_t length = strlen(name);
  if (length == 0 || length > kMaxNameLength) return false;
  for (size_t i = 0; i < length; i++) {
    const char c = name[i];
    if (!isalnum(static_cast<unsigned char>(c)) && c != '-' && c != '_') return false;
  }
  return true;
}

AcPower acPowerOf(const decode_results &results) {
  if (results.decode_type == decode_type_t::UNKNOWN || results.overflow || results.repeat) {
    return AcPower::Unknown;
  }
  if (powerNotReadable(results.decode_type)) return AcPower::Unknown;

  stdAc::state_t state;
  if (!IRAcUtils::decodeToState(&results, &state)) return AcPower::Unknown;
  return state.power ? AcPower::On : AcPower::Off;
}

LearnedCode *CodeStore::find(const char *name) {
  for (LearnedCode &code : slots_) {
    if (code.used && strcmp(code.name, name) == 0) return &code;
  }
  return nullptr;
}

LearnedCode *CodeStore::slotFor(const char *name) {
  LearnedCode *existing = find(name);
  if (existing != nullptr) return existing;
  for (LearnedCode &code : slots_) {
    if (!code.used) return &code;
  }
  return nullptr;
}

bool storeCapture(LearnedCode &code, const char *name, const decode_results &results) {
  const uint16_t rawLength = getCorrectedRawLength(&results);
  if (rawLength == 0 || rawLength > kCaptureBufferSize) return false;
  uint16_t *raw = resultToRawArray(&results);
  if (raw == nullptr) return false;
  memcpy(code.raw, raw, rawLength * sizeof(raw[0]));
  delete[] raw;
  code.rawLength = rawLength;

  snprintf(code.name, sizeof(code.name), "%s", name);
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
  code.power = acPowerOf(results);
  code.description = IRAcUtils::resultAcToString(&results);
  code.used = true;
  return true;
}

bool sendWithEncoder(IRsend &sender, const LearnedCode &code) {
  if (code.protocol == decode_type_t::UNKNOWN || code.bits == 0) return false;
  if (hasACState(code.protocol)) {
    return sender.send(code.protocol, code.state, static_cast<uint16_t>(code.bits / 8));
  }
  return sender.send(code.protocol, code.value, code.bits);
}
