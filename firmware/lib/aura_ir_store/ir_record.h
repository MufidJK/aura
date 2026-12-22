// The stored form of one learned IR code: a record of bytes with a checksum, and back.
// Plain C++ with no Arduino, IRremoteESP8266, or Preferences headers, so it can be
// unit-tested on a computer. ir_store.* puts these bytes in flash.
//
// The bytes (format version 1), little endian, written field by field. A struct is
// never copied as a whole: padding and compiler changes would break stored data.
//
//   offset  size  field
//        0     4  magic, the letters "AIRC"
//        4     2  format version (1)
//        6     4  version number of the IR library that decoded the code
//       10     1  slot (AcCommand)
//       11     1  power that the code says (AcPowerState)
//       12     2  protocol, signed (-1 = UNKNOWN)
//       14     2  bits
//       16     8  value
//       24     1  S, the number of state bytes (0 to 53)
//       25     2  R, the number of raw timings (12 to 1024)
//       27     1  D, the size of the description with its ending zero (1 to 200)
//       28     S  state bytes
//     28+S    2R  raw timings, in microseconds
//  28+S+2R     D  description
//     then     4  CRC-32 (IEEE) of everything before it
//
// These bytes outlive a firmware update. If the format changes, raise
// kIrRecordFormatVersion: an old record is then refused, not misread.

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "ac_types.h"

// The limits of lib/aura_ir and IRremoteESP8266. ir_store.cpp checks at build time that
// they are equal to the constants there.
constexpr uint16_t kIrRecordMinTimings = 12;
constexpr uint16_t kIrRecordMaxTimings = 1024;
constexpr size_t kIrRecordStateSize = 53;
constexpr size_t kIrRecordDescriptionSize = 200;  // with the ending zero

constexpr uint16_t kIrRecordFormatVersion = 1;
constexpr size_t kIrRecordHeaderSize = 28;
constexpr size_t kIrRecordCrcSize = 4;
// 2333 bytes.
constexpr size_t kIrRecordMaxSize = kIrRecordHeaderSize + kIrRecordStateSize +
                                    2u * kIrRecordMaxTimings + kIrRecordDescriptionSize +
                                    kIrRecordCrcSize;

// One learned code. About 2.3 kB: do not put it on the stack of loop().
struct IrRecord {
  bool used = false;
  AcCommand slot = AcCommand::Off;
  int16_t protocol = -1;  // decode_type_t of the IR library, -1 = UNKNOWN
  uint16_t bits = 0;
  uint64_t value = 0;
  uint8_t stateLength = 0;
  uint8_t state[kIrRecordStateSize] = {};
  uint16_t rawLength = 0;
  uint16_t raw[kIrRecordMaxTimings] = {};
  AcPowerState power = AcPowerState::Unknown;
  char description[kIrRecordDescriptionSize] = {};
};

enum class IrRecordResult : uint8_t {
  Ok,
  BadLength,        // too short, or not the length that its own fields say
  BadMagic,         // not an IR code record
  UnknownFormat,    // another format version
  BadCrc,           // damaged
  OtherLibrary,     // decoded by another IR library version: protocol numbers can differ
  WrongSlot,        // an ON record in the OFF key, or the reverse
  BadRawLength,     // fewer than kIrRecordMinTimings or more than kIrRecordMaxTimings
  BadStateLength,   // more than kIrRecordStateSize
  BadPower,         // not an AcPowerState
  BadDescription,   // too long, or its ending zero is not where it must be
  ContradictsSlot,  // checkLearnedCode() rejects it, such as an ON code that says "off"
};

// Short English words for the log; "?" for any other value.
const char *irRecordResultText(IrRecordResult result);

// CRC-32 (IEEE 802.3, as in zip and Ethernet).
uint32_t irRecordCrc32(const uint8_t *bytes, size_t length);

// Empties the record (used = false).
void irRecordClear(IrRecord &record);

// Turns the record into bytes and sets length. False, with length 0 and the buffer
// untouched, if the record is not valid (decodeIrRecord() would refuse it) or does not
// fit in capacity. kIrRecordMaxSize is always enough.
bool encodeIrRecord(const IrRecord &record, uint32_t libraryVersion, uint8_t *bytes,
                    size_t capacity, size_t &length);

// True if encodeIrRecord() would give exactly these bytes. Needs no second buffer.
bool irRecordMatches(const IrRecord &record, uint32_t libraryVersion, const uint8_t *bytes,
                     size_t length);

// Turns bytes back into a record, after checking everything. Returns the first reason to
// refuse, in the order of the enum; out is then empty. Never reads outside the bytes.
IrRecordResult decodeIrRecord(const uint8_t *bytes, size_t length, AcCommand expectedSlot,
                              uint32_t expectedLibraryVersion, IrRecord &out);
