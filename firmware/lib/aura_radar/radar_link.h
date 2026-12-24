// The radar on UART1 of the ESP32. This is the only part of aura_radar that
// needs Arduino. It reads, asks for information, and can turn on the energy per
// zone in the reports (engineering mode), which the radar forgets when it loses
// power. It never changes a stored radar setting. The team approved engineering
// mode on 24 December 2026, on a decision card addressed to QC (Raden).

#pragma once

#include <Arduino.h>

#include "ld2410_acks.h"
#include "ld2410_parser.h"

constexpr int8_t kRadarRxPin = 18;  // from the radar's TX
constexpr int8_t kRadarTxPin = 17;  // to the radar's RX
// Stored permanently in the radar. The firmware must never change it.
constexpr uint32_t kRadarBaud = 256000;
// Larger than the default of 256 bytes, so reports are not lost while the
// program is busy printing.
constexpr size_t kRadarRxBufferSize = 1024;
// Proposed (to be confirmed by the team): the link is stale when no valid report
// arrived for this long.
constexpr uint32_t kRadarStaleMs = 2000;
// How long to wait for the answer to one command.
constexpr uint32_t kRadarAckTimeoutMs = 1000;

enum class RadarStep : uint8_t {
  NotSent,   // an earlier step failed, or the step was not asked for
  NoAnswer,  // no ACK within kRadarAckTimeoutMs
  Refused,   // the radar answered with a failure, or with unreadable data
  Ok,
};

// Result of readInfo(). version and parameters are valid only if their step is
// Ok.
struct RadarInfo {
  RadarStep enableStep;
  RadarStep versionStep;
  RadarStep parametersStep;
  // Turning on the energy per zone. NotSent if that was not asked for.
  // complete() and unanswered() do not look at it.
  RadarStep zoneEnergiesStep;
  RadarStep endStep;
  RadarFirmwareVersion version;
  RadarParameters parameters;

  bool complete() const {
    return enableStep == RadarStep::Ok && versionStep == RadarStep::Ok &&
           parametersStep == RadarStep::Ok && endStep == RadarStep::Ok;
  }
  bool unanswered() const {
    return enableStep == RadarStep::NoAnswer || versionStep == RadarStep::NoAnswer ||
           parametersStep == RadarStep::NoAnswer || endStep == RadarStep::NoAnswer;
  }
};

class RadarLink {
 public:
  // Starts UART1. False if the driver could not be started.
  bool begin();

  // Takes in received bytes without waiting. Returns true as soon as a new
  // report is complete, so call it until it returns false to see every report.
  bool poll();

  // Asks for the firmware version and the parameters. With turnOnZoneEnergies it
  // also turns on engineering mode, so that the reports have the energy per zone
  // until the radar loses power. If that fails, the other results are still good.
  //
  // BLOCKS, and the radar sends no reports meanwhile. Each command waits up to
  // kRadarAckTimeoutMs. A radar that never answers costs 2 s, because then only
  // "enable" and "end configuration" are sent. The worst case, a radar that
  // answers late or stops answering after "enable", is 4 commands (4 s), or 5
  // commands (5 s) with turnOnZoneEnergies.
  //
  // The application calls this only at start, before the loop watchdog runs.
  // Never call it from the application's loop(). (test-block5, which has no loop
  // watchdog, also calls it on request.)
  RadarInfo readInfo(bool turnOnZoneEnergies = false);

  bool hasReport() const { return parser_.reportCount() > 0; }
  // The latest report, and millis() when it arrived.
  const RadarReport &report() const { return parser_.report(); }
  uint32_t lastReportMs() const { return lastReportMs_; }
  // True if there is no report from the last kRadarStaleMs.
  bool stale() const;

  uint32_t reportCount() const { return parser_.reportCount(); }
  uint32_t rejectedCount() const { return parser_.rejectedCount(); }

 private:
  RadarFrame readFrame();
  RadarStep sendAndWait(const uint8_t *command, size_t length, uint16_t commandWord);

  HardwareSerial &uart_ = Serial1;  // UART1
  Ld2410Parser parser_;
  uint32_t lastReportMs_ = 0;
};
