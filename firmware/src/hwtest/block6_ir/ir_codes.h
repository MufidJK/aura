// Learned IR codes, kept in RAM only, and how a capture becomes a code and a
// code becomes a transmission.

#pragma once

#include <Arduino.h>

#include <IRrecv.h>
#include <IRremoteESP8266.h>
#include <IRsend.h>

#include "power_guard.h"

// Capture buffer entries. The library's IRrecvDumpV3 example uses 1024 so that
// long air conditioner messages fit.
constexpr uint16_t kCaptureBufferSize = 1024;

constexpr size_t kMaxSlots = 8;
constexpr size_t kMaxNameLength = 12;

// Used to replay raw timings. Protocol encoders use their own carrier.
constexpr uint16_t kRawCarrierKhz = 38;

struct LearnedCode {
  bool used = false;
  char name[kMaxNameLength + 1] = {};
  decode_type_t protocol = decode_type_t::UNKNOWN;
  uint16_t bits = 0;
  uint64_t value = 0;                  // if the protocol has no state bytes
  uint8_t state[kStateSizeMax] = {};  // if it has (most AC protocols)
  uint16_t rawLength = 0;
  uint16_t raw[kCaptureBufferSize] = {};  // mark and space times in microseconds
  AcPower power = AcPower::Unknown;
  String description;  // AC state in words, empty if the library has none
};

// Letters, digits, '-' and '_', 1 to kMaxNameLength characters.
bool validName(const char *name);

// The AC power state a captured code asks for. Unknown unless the library
// decodes it as an AC state that says on or off by itself.
AcPower acPowerOf(const decode_results &results);

class CodeStore {
 public:
  // The code with this name, or nullptr.
  LearnedCode *find(const char *name);
  // The slot for this name: the one that has it, else a free one, else nullptr.
  LearnedCode *slotFor(const char *name);

  const LearnedCode &slot(size_t index) const { return slots_[index]; }

 private:
  LearnedCode slots_[kMaxSlots];
};

// Copies the capture into code. False, and code unchanged, if the raw timings
// do not fit.
bool storeCapture(LearnedCode &code, const char *name, const decode_results &results);

// Sends with the protocol encoder. False, and nothing sent, if the protocol is
// unknown or the library cannot send it.
bool sendWithEncoder(IRsend &sender, const LearnedCode &code);
