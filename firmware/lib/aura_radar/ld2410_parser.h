// Parser for what the HLK-LD2410C radar sends: report frames and command ACK
// frames, as in its serial communication protocol v1.00. Plain C++ with no
// Arduino headers, fed one byte at a time, so it can be unit-tested on a
// computer without hardware.

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "ld2410_commands.h"

// Longest data part accepted, for reports and ACKs. The radar's answer to
// "enable configuration" gives its buffer size as 0x0040 (64 bytes), and the
// longest frame expected here, an engineering report, has 35.
constexpr size_t kRadarMaxDataLength = 64;
// Header, length field, data, tail.
constexpr size_t kRadarMaxFrameLength = 4 + 2 + kRadarMaxDataLength + 4;
// An ACK's data without its command word and status.
constexpr size_t kRadarMaxAckReturnLength = kRadarMaxDataLength - 4;

// Gates, also called zones, are numbered 0 to 8.
constexpr uint8_t kRadarMaxGate = 8;
constexpr size_t kRadarGateCount = kRadarMaxGate + 1;

// "none", "moving", "still", "moving+still", or "unknown" for any other value.
const char *radarStateText(uint8_t targetState);

struct RadarReport {
  uint8_t targetState;  // 0 none, 1 moving, 2 still, 3 moving and still
  uint16_t movingDistanceCm;
  uint8_t movingEnergy;
  uint16_t stillDistanceCm;
  uint8_t stillEnergy;
  uint16_t detectionDistanceCm;
  bool engineeringMode;  // an engineering report, not a basic one

  // True only for an engineering report of the documented length (35 data
  // bytes). Otherwise the energies below are all 0 and mean nothing.
  bool hasZoneEnergies;
  // Energy 0 to 100 as the radar sent it, indexed by gate.
  uint8_t movingZoneEnergy[kRadarGateCount];
  uint8_t stillZoneEnergy[kRadarGateCount];

  const char *stateText() const { return radarStateText(targetState); }
  bool hasTarget() const { return targetState >= 1 && targetState <= 3; }
};

struct RadarAck {
  uint16_t commandWord;  // as received: the command word with bit 0x0100 set
  uint16_t status;       // 0 = success
  uint8_t returnLength;
  uint8_t returnData[kRadarMaxAckReturnLength];

  // The command word that was sent.
  uint16_t command() const {
    return static_cast<uint16_t>(commandWord & ~kRadarAckBit);
  }
  bool success() const { return status == 0; }
};

enum class RadarFrame : uint8_t { None, Report, Ack };

class Ld2410Parser {
 public:
  // Takes the next received byte. Says whether a good frame is now available in
  // report() or ack(). The stream may start anywhere and contain garbage.
  RadarFrame feed(uint8_t byte);

  // The last good report and ACK; all zero before the first one.
  const RadarReport &report() const { return report_; }
  const RadarAck &ack() const { return ack_; }

  uint32_t reportCount() const { return reportCount_; }
  uint32_t ackCount() const { return ackCount_; }
  // Frames that had a complete header but a bad length, content, or tail.
  uint32_t rejectedCount() const { return rejectedCount_; }

 private:
  enum class Check : uint8_t { NeedMore, Bad, Complete };

  Check check() const;
  RadarFrame take();
  void discard(size_t count);
  void skipToHeader();

  // Bytes of the frame being received. They are kept, so that after a bad frame
  // a header inside them is still found.
  uint8_t buffer_[kRadarMaxFrameLength] = {};
  size_t length_ = 0;
  RadarReport report_ = {};
  RadarAck ack_ = {};
  uint32_t reportCount_ = 0;
  uint32_t ackCount_ = 0;
  uint32_t rejectedCount_ = 0;
};
