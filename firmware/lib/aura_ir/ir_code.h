// One learned IR code, and how a capture becomes a code and a code becomes a
// transmission. Device-only (IRremoteESP8266 2.9.0).
//
// This is a copy of the parts of src/hwtest/block6_ir/ir_codes.* that the application
// needs, with names that do not clash with the block 6 test (which is not changed:
// the team tests it on its own). Later cleanup: make the block 6 test use this
// library, and delete the duplicate.

#pragma once

#include <Arduino.h>

#include <IRrecv.h>
#include <IRremoteESP8266.h>
#include <IRsend.h>

#include "ac_types.h"

// Capture buffer entries. The library's IRrecvDumpV3 example uses 1024 so that long
// air conditioner messages fit (same as the block 6 test).
constexpr uint16_t kIrCaptureBufferSize = 1024;

// Unknown messages with fewer timings are noise (same limit as block 6, which
// applies it through setUnknownThreshold()). AURA applies it to every capture.
constexpr uint16_t kIrMinTimings = 12;

// Silence that ends a message: IRremoteESP8266 2.9.0 on Arduino core 3 always uses
// 50 ms (see the block 6 test), so another value would have no effect.
constexpr uint8_t kIrCaptureTimeoutMs = 50;

// Used to replay raw timings. Protocol encoders use their own carrier.
constexpr uint16_t kIrRawCarrierKhz = 38;

// The library's description of an AC state ("Power: On, Mode: 1 (Cool), ..."), cut
// to fit. Empty if the library has none.
constexpr size_t kIrDescriptionSize = 200;

struct IrCode {
  bool used = false;
  decode_type_t protocol = decode_type_t::UNKNOWN;
  uint16_t bits = 0;
  uint64_t value = 0;                 // if the protocol has no state bytes
  uint8_t state[kStateSizeMax] = {};  // if it has (most AC protocols)
  uint16_t rawLength = 0;
  uint16_t raw[kIrCaptureBufferSize] = {};  // mark and space times in microseconds
  AcPowerState power = AcPowerState::Unknown;
  char description[kIrDescriptionSize] = {};
};

// The AC power state a captured code asks for. Unknown unless the library decodes
// it as an AC state that says on or off by itself. Protocols whose power bit only
// flips the current state, or that the library does not read, are Unknown
// (checked in toCommon() of IRremoteESP8266 2.9.0; check again when upgrading).
AcPowerState irPowerOf(const decode_results &results);

// Copies the capture into code. False, and code unchanged, if the raw timings do not
// fit.
bool irCodeFromCapture(IrCode &code, const decode_results &results);

// Empties the code.
void irCodeClear(IrCode &code);

// True if both codes are the same message: the same protocol and the same state or
// value, or (unknown protocol) raw timings within kRawMatchTolerancePercent.
bool irCodesSame(const IrCode &a, const IrCode &b);

// Sends with the protocol encoder. False, and nothing sent, if the protocol is
// unknown or the library cannot send it.
bool irSendWithEncoder(IRsend &sender, const IrCode &code);

// One line about a code: "AC state, 112 bits, 227 raw timings, power off: ...".
void irPrintCode(Print &out, const IrCode &code);
