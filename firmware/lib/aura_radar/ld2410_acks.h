// Reads the two answers AURA needs from a parsed ACK: the radar's firmware
// version and its parameters. Plain C++ with no Arduino headers, so it can be
// unit-tested on a computer without hardware.

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "ld2410_parser.h"

struct RadarFirmwareVersion {
  uint16_t type;
  uint16_t major;  // 0x0107 is version 1.07
  uint32_t minor;  // 0x22091516 is build 22091516
};

// Room for the longest text of formatFirmwareVersion(), "V255.FF.FFFFFFFF".
constexpr size_t kRadarVersionTextSize = 20;

// Gates are numbered 0 to 8.
constexpr uint8_t kRadarMaxGate = 8;
constexpr size_t kRadarGateCount = kRadarMaxGate + 1;

struct RadarParameters {
  uint8_t maxDistanceGate;  // highest gate the radar has
  uint8_t maxMovingGate;    // highest gate set for moving targets
  uint8_t maxStillGate;     // highest gate set for still targets
  // Indexed by gate, filled up to maxDistanceGate.
  uint8_t movingSensitivity[kRadarGateCount];
  uint8_t stillSensitivity[kRadarGateCount];
  // How long the radar keeps reporting a target after the last detection.
  uint16_t unoccupiedDurationS;
};

// Each returns false, and leaves the result untouched, unless the ACK is a
// successful answer to its command with data of the expected form.
bool parseFirmwareVersionAck(const RadarAck &ack, RadarFirmwareVersion &version);
bool parseParametersAck(const RadarAck &ack, RadarParameters &parameters);

// Writes the version as the HLKRadarTool app shows it, such as V1.07.22091516.
void formatFirmwareVersion(const RadarFirmwareVersion &version, char *text,
                           size_t size);
