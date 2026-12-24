#include "ir_record.h"

#include "ac_code_check.h"

namespace {

constexpr uint8_t kMagic[4] = {'A', 'I', 'R', 'C'};
constexpr uint32_t kCrcStart = 0xFFFFFFFFu;

uint32_t crcAdd(uint32_t crc, uint8_t byte) {
  crc ^= byte;
  for (int bit = 0; bit < 8; bit++) crc = (crc >> 1) ^ ((crc & 1u) != 0 ? 0xEDB88320u : 0u);
  return crc;
}

// Takes the bytes of a record one by one. Writes them to out, or (out is nullptr)
// compares them with expected. The caller has checked that there is room.
class ByteSink {
 public:
  ByteSink(uint8_t *out, const uint8_t *expected) : out_(out), expected_(expected) {}

  void put(uint64_t value, size_t size) {
    for (size_t i = 0; i < size; i++) {
      const uint8_t byte = static_cast<uint8_t>(value >> (8 * i));
      crc_ = crcAdd(crc_, byte);
      if (out_ != nullptr) {
        out_[at_] = byte;
      } else if (expected_[at_] != byte) {
        same_ = false;
      }
      at_++;
    }
  }

  uint32_t crc() const { return ~crc_; }
  bool same() const { return same_; }

 private:
  uint8_t *out_;
  const uint8_t *expected_;
  size_t at_ = 0;
  uint32_t crc_ = kCrcStart;
  bool same_ = true;
};

uint64_t readNumber(const uint8_t *bytes, size_t size) {
  uint64_t value = 0;
  for (size_t i = 0; i < size; i++) value |= static_cast<uint64_t>(bytes[i]) << (8 * i);
  return value;
}

size_t recordLength(size_t stateLength, size_t rawLength, size_t descriptionLength) {
  return kIrRecordHeaderSize + stateLength + 2u * rawLength + descriptionLength + kIrRecordCrcSize;
}

// The size of the text with its ending zero. More than size if there is no zero.
size_t textSize(const char *text, size_t size) {
  size_t length = 0;
  while (length < size && text[length] != '\0') length++;
  return length + 1;
}

// The checks of the fields that the encoder and the decoder share.
IrRecordResult checkFields(uint8_t slot, uint8_t power, size_t stateLength, size_t rawLength,
                           size_t descriptionLength) {
  if (rawLength < kIrRecordMinTimings || rawLength > kIrRecordMaxTimings) {
    return IrRecordResult::BadRawLength;
  }
  if (stateLength > kIrRecordStateSize) return IrRecordResult::BadStateLength;
  if (power > static_cast<uint8_t>(AcPowerState::On)) return IrRecordResult::BadPower;
  if (descriptionLength == 0 || descriptionLength > kIrRecordDescriptionSize) {
    return IrRecordResult::BadDescription;
  }
  const LearnCheck check =
      checkLearnedCode(static_cast<AcCommand>(slot), static_cast<AcPowerState>(power));
  if (check == LearnCheck::RejectIsOff || check == LearnCheck::RejectIsOn) {
    return IrRecordResult::ContradictsSlot;
  }
  return IrRecordResult::Ok;
}

// The length of the record in bytes, or 0 if it is not valid.
size_t encodedLength(const IrRecord &record) {
  if (!record.used) return 0;
  if (record.slot != AcCommand::Off && record.slot != AcCommand::On) return 0;
  const size_t descriptionLength = textSize(record.description, kIrRecordDescriptionSize);
  if (checkFields(static_cast<uint8_t>(record.slot), static_cast<uint8_t>(record.power),
                  record.stateLength, record.rawLength, descriptionLength) != IrRecordResult::Ok) {
    return 0;
  }
  return recordLength(record.stateLength, record.rawLength, descriptionLength);
}

// record must be valid (encodedLength() is not 0).
void putRecord(ByteSink &sink, const IrRecord &record, uint32_t libraryVersion) {
  const size_t descriptionLength = textSize(record.description, kIrRecordDescriptionSize);
  for (uint8_t letter : kMagic) sink.put(letter, 1);
  sink.put(kIrRecordFormatVersion, 2);
  sink.put(libraryVersion, 4);
  sink.put(static_cast<uint8_t>(record.slot), 1);
  sink.put(static_cast<uint8_t>(record.power), 1);
  sink.put(static_cast<uint16_t>(record.protocol), 2);
  sink.put(record.bits, 2);
  sink.put(record.value, 8);
  sink.put(record.stateLength, 1);
  sink.put(record.rawLength, 2);
  sink.put(descriptionLength, 1);
  for (size_t i = 0; i < record.stateLength; i++) sink.put(record.state[i], 1);
  for (size_t i = 0; i < record.rawLength; i++) sink.put(record.raw[i], 2);
  for (size_t i = 0; i < descriptionLength; i++) {
    sink.put(static_cast<uint8_t>(record.description[i]), 1);
  }
  sink.put(sink.crc(), kIrRecordCrcSize);
}

}  // namespace

const char *irRecordResultText(IrRecordResult result) {
  switch (result) {
    case IrRecordResult::Ok:              return "ok";
    case IrRecordResult::BadLength:       return "wrong length";
    case IrRecordResult::BadMagic:        return "not an IR code record";
    case IrRecordResult::UnknownFormat:   return "unknown format version";
    case IrRecordResult::BadCrc:          return "damaged (CRC mismatch)";
    case IrRecordResult::OtherLibrary:    return "made with another IR library version";
    case IrRecordResult::WrongSlot:       return "it belongs to the other slot";
    case IrRecordResult::BadRawLength:    return "number of raw timings out of range";
    case IrRecordResult::BadStateLength:  return "state too long";
    case IrRecordResult::BadPower:        return "unknown power value";
    case IrRecordResult::BadDescription:  return "description without a correct end";
    case IrRecordResult::ContradictsSlot: return "its power state contradicts the slot";
  }
  return "?";
}

uint32_t irRecordCrc32(const uint8_t *bytes, size_t length) {
  uint32_t crc = kCrcStart;
  for (size_t i = 0; i < length; i++) crc = crcAdd(crc, bytes[i]);
  return ~crc;
}

// Field by field: "record = IrRecord()" could put 2.3 kB on the stack.
void irRecordClear(IrRecord &record) {
  record.used = false;
  record.slot = AcCommand::Off;
  record.protocol = -1;
  record.bits = 0;
  record.value = 0;
  record.stateLength = 0;
  for (uint8_t &byte : record.state) byte = 0;
  record.rawLength = 0;
  for (uint16_t &timing : record.raw) timing = 0;
  record.power = AcPowerState::Unknown;
  for (char &letter : record.description) letter = '\0';
}

bool encodeIrRecord(const IrRecord &record, uint32_t libraryVersion, uint8_t *bytes,
                    size_t capacity, size_t &length) {
  length = 0;
  const size_t needed = encodedLength(record);
  if (bytes == nullptr || needed == 0 || needed > capacity) return false;
  ByteSink sink(bytes, nullptr);
  putRecord(sink, record, libraryVersion);
  length = needed;
  return true;
}

bool irRecordMatches(const IrRecord &record, uint32_t libraryVersion, const uint8_t *bytes,
                     size_t length) {
  const size_t needed = encodedLength(record);
  if (bytes == nullptr || needed == 0 || needed != length) return false;
  ByteSink sink(nullptr, bytes);
  putRecord(sink, record, libraryVersion);
  return sink.same();
}

IrRecordResult decodeIrRecord(const uint8_t *bytes, size_t length, AcCommand expectedSlot,
                              uint32_t expectedLibraryVersion, IrRecord &out) {
  irRecordClear(out);
  if (bytes == nullptr || length < kIrRecordHeaderSize + kIrRecordCrcSize) {
    return IrRecordResult::BadLength;
  }
  for (size_t i = 0; i < sizeof(kMagic); i++) {
    if (bytes[i] != kMagic[i]) return IrRecordResult::BadMagic;
  }
  // Before anything else is read: another version may have other fields.
  if (readNumber(bytes + 4, 2) != kIrRecordFormatVersion) return IrRecordResult::UnknownFormat;

  // The record must be exactly as long as its fields say. After this, everything below
  // stays inside the bytes. At most 28 + 255 + 131070 + 255 + 4: no overflow.
  const uint8_t stateLength = bytes[24];
  const uint16_t rawLength = static_cast<uint16_t>(readNumber(bytes + 25, 2));
  const uint8_t descriptionLength = bytes[27];
  if (length != recordLength(stateLength, rawLength, descriptionLength)) {
    return IrRecordResult::BadLength;
  }
  const size_t crcAt = length - kIrRecordCrcSize;
  if (readNumber(bytes + crcAt, kIrRecordCrcSize) != irRecordCrc32(bytes, crcAt)) {
    return IrRecordResult::BadCrc;
  }

  if (readNumber(bytes + 6, 4) != expectedLibraryVersion) return IrRecordResult::OtherLibrary;
  const uint8_t slot = bytes[10];
  const uint8_t power = bytes[11];
  if (slot != static_cast<uint8_t>(expectedSlot)) return IrRecordResult::WrongSlot;
  const IrRecordResult fields =
      checkFields(slot, power, stateLength, rawLength, descriptionLength);
  if (fields != IrRecordResult::Ok) return fields;

  const uint8_t *state = bytes + kIrRecordHeaderSize;
  const uint8_t *raw = state + stateLength;
  const uint8_t *description = raw + 2u * rawLength;
  // The first zero must be the last byte.
  for (size_t i = 0; i < descriptionLength; i++) {
    const bool last = i + 1u == descriptionLength;
    if ((description[i] == 0) != last) return IrRecordResult::BadDescription;
  }

  out.slot = expectedSlot;
  out.power = static_cast<AcPowerState>(power);
  out.protocol = static_cast<int16_t>(readNumber(bytes + 12, 2));
  out.bits = static_cast<uint16_t>(readNumber(bytes + 14, 2));
  out.value = readNumber(bytes + 16, 8);
  out.stateLength = stateLength;
  for (size_t i = 0; i < stateLength; i++) out.state[i] = state[i];
  out.rawLength = rawLength;
  for (size_t i = 0; i < rawLength; i++) {
    out.raw[i] = static_cast<uint16_t>(readNumber(raw + 2u * i, 2));
  }
  for (size_t i = 0; i < descriptionLength; i++) {
    out.description[i] = static_cast<char>(description[i]);
  }
  out.used = true;
  return IrRecordResult::Ok;
}
