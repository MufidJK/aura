#include "ld2410_parser.h"

#include <string.h>

namespace {

constexpr uint8_t kReportHeader[4] = {0xF4, 0xF3, 0xF2, 0xF1};
constexpr uint8_t kReportTail[4] = {0xF8, 0xF7, 0xF6, 0xF5};

constexpr size_t kHeaderLength = 4;
constexpr size_t kTailLength = 4;
constexpr size_t kDataStart = kHeaderLength + 2;  // after the length field

// Report data: type, 0xAA, target data, 0x55, 0x00.
constexpr uint8_t kEngineeringType = 0x01;
constexpr uint8_t kBasicType = 0x02;
constexpr uint8_t kReportHeadMarker = 0xAA;
constexpr uint8_t kReportTailMarker = 0x55;
constexpr uint8_t kReportCheckByte = 0x00;
constexpr size_t kBasicDataLength = 13;  // engineering reports are longer

// An engineering report has more between the target data and 0x55: farthest
// moving and still zone (2 bytes), moving energies, still energies, and 2 extra
// bytes that are not used. The energies are read only if the length is exactly
// this.
constexpr size_t kEngineeringDataLength = 35;
constexpr size_t kMovingEnergiesStart = 13;
constexpr size_t kStillEnergiesStart = kMovingEnergiesStart + kRadarGateCount;
static_assert(kStillEnergiesStart + kRadarGateCount + 4 == kEngineeringDataLength,
              "the energies do not fit the engineering report");

// ACK data: command word, status, then the return data.
constexpr size_t kMinAckDataLength = 4;

uint16_t readU16(const uint8_t *bytes) {
  return static_cast<uint16_t>(bytes[0] | (bytes[1] << 8));
}

// True if the bytes are the start of this header, or all of it.
bool startsLike(const uint8_t *bytes, size_t length, const uint8_t *header) {
  const size_t count = length < kHeaderLength ? length : kHeaderLength;
  return memcmp(bytes, header, count) == 0;
}

}  // namespace

const char *radarStateText(uint8_t targetState) {
  switch (targetState) {
    case 0:
      return "none";
    case 1:
      return "moving";
    case 2:
      return "still";
    case 3:
      return "moving+still";
    default:
      return "unknown";
  }
}

RadarFrame Ld2410Parser::feed(uint8_t byte) {
  // There is always room: a frame of the longest allowed length is judged
  // complete or bad below before the buffer can overflow.
  buffer_[length_++] = byte;

  while (length_ > 0) {
    switch (check()) {
      case Check::NeedMore:
        return RadarFrame::None;
      case Check::Complete:
        return take();
      case Check::Bad:
        // Garbage that only looked like the start of a header is not counted.
        if (length_ >= kHeaderLength &&
            (startsLike(buffer_, length_, kReportHeader) ||
             startsLike(buffer_, length_, kRadarCommandHeader))) {
          rejectedCount_++;
        }
        discard(1);
        skipToHeader();
        break;
    }
  }
  return RadarFrame::None;
}

// Judges the frame at the start of the buffer, as early as its bytes allow.
Ld2410Parser::Check Ld2410Parser::check() const {
  const bool report = startsLike(buffer_, length_, kReportHeader);
  if (!report && !startsLike(buffer_, length_, kRadarCommandHeader)) {
    return Check::Bad;
  }
  if (length_ < kDataStart) return Check::NeedMore;

  const size_t dataLength = readU16(buffer_ + kHeaderLength);
  const size_t minDataLength = report ? kBasicDataLength : kMinAckDataLength;
  if (dataLength < minDataLength || dataLength > kRadarMaxDataLength) {
    return Check::Bad;
  }

  const uint8_t *data = buffer_ + kDataStart;
  if (report) {
    if (length_ > kDataStart) {
      if (data[0] != kBasicType && data[0] != kEngineeringType) return Check::Bad;
      if (data[0] == kBasicType && dataLength != kBasicDataLength) return Check::Bad;
    }
    if (length_ > kDataStart + 1 && data[1] != kReportHeadMarker) return Check::Bad;
  } else if (length_ > kDataStart + 1 && (readU16(data) & kRadarAckBit) == 0) {
    return Check::Bad;  // a command, not an answer to one
  }

  const size_t frameLength = kDataStart + dataLength + kTailLength;
  if (length_ < frameLength) return Check::NeedMore;

  const uint8_t *tail = report ? kReportTail : kRadarCommandTail;
  if (memcmp(data + dataLength, tail, kTailLength) != 0) return Check::Bad;
  if (report && (data[dataLength - 2] != kReportTailMarker ||
                 data[dataLength - 1] != kReportCheckByte)) {
    return Check::Bad;
  }
  return Check::Complete;
}

// Decodes the complete frame at the start of the buffer and removes it.
RadarFrame Ld2410Parser::take() {
  const size_t dataLength = readU16(buffer_ + kHeaderLength);
  const uint8_t *data = buffer_ + kDataStart;
  RadarFrame frame;

  if (startsLike(buffer_, length_, kReportHeader)) {
    report_ = {};  // no energies of an earlier report may stay
    report_.engineeringMode = data[0] == kEngineeringType;
    report_.targetState = data[2];
    report_.movingDistanceCm = readU16(data + 3);
    report_.movingEnergy = data[5];
    report_.stillDistanceCm = readU16(data + 6);
    report_.stillEnergy = data[8];
    report_.detectionDistanceCm = readU16(data + 9);
    if (report_.engineeringMode && dataLength == kEngineeringDataLength) {
      report_.hasZoneEnergies = true;
      memcpy(report_.movingZoneEnergy, data + kMovingEnergiesStart, kRadarGateCount);
      memcpy(report_.stillZoneEnergy, data + kStillEnergiesStart, kRadarGateCount);
    }
    reportCount_++;
    frame = RadarFrame::Report;
  } else {
    ack_.commandWord = readU16(data);
    ack_.status = readU16(data + 2);
    ack_.returnLength = static_cast<uint8_t>(dataLength - kMinAckDataLength);
    memcpy(ack_.returnData, data + kMinAckDataLength, ack_.returnLength);
    ackCount_++;
    frame = RadarFrame::Ack;
  }

  discard(kDataStart + dataLength + kTailLength);
  skipToHeader();
  return frame;
}

void Ld2410Parser::discard(size_t count) {
  length_ -= count;
  memmove(buffer_, buffer_ + count, length_);
}

// Drops bytes until the buffer starts like a header, or is empty.
void Ld2410Parser::skipToHeader() {
  size_t start = 0;
  while (start < length_ &&
         !startsLike(buffer_ + start, length_ - start, kReportHeader) &&
         !startsLike(buffer_ + start, length_ - start, kRadarCommandHeader)) {
    start++;
  }
  discard(start);
}
