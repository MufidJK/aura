// Device-only file: skipped by the native unit-test build (pio test -e native).
#ifdef ARDUINO

#include "radar_link.h"

#include "ld2410_commands.h"

bool RadarLink::begin() {
  // The RX buffer can only be sized before begin().
  uart_.setRxBufferSize(kRadarRxBufferSize);
  // The pins are always given: the default TX pin of UART1 is GPIO16, which is
  // where the radar's OUT wire is.
  uart_.begin(kRadarBaud, SERIAL_8N1, kRadarRxPin, kRadarTxPin);
  return static_cast<bool>(uart_);
}

// Feeds received bytes to the parser until a frame is complete or none are left.
RadarFrame RadarLink::readFrame() {
  while (uart_.available() > 0) {
    const RadarFrame frame = parser_.feed(static_cast<uint8_t>(uart_.read()));
    if (frame == RadarFrame::Report) lastReportMs_ = millis();
    if (frame != RadarFrame::None) return frame;
  }
  return RadarFrame::None;
}

bool RadarLink::poll() {
  RadarFrame frame = readFrame();
  // An ACK here is a late answer to a command: nothing waits for it any more.
  while (frame == RadarFrame::Ack) frame = readFrame();
  return frame == RadarFrame::Report;
}

bool RadarLink::stale() const {
  return !hasReport() || millis() - lastReportMs_ >= kRadarStaleMs;
}

RadarStep RadarLink::sendAndWait(const uint8_t *command, size_t length,
                                 uint16_t commandWord) {
  // Take in what has already arrived, so that a late ACK of an earlier command
  // is not mistaken for the answer to this one.
  while (readFrame() != RadarFrame::None) {
  }
  uart_.write(command, length);

  const uint32_t startMs = millis();
  while (millis() - startMs < kRadarAckTimeoutMs) {
    const RadarFrame frame = readFrame();
    if (frame == RadarFrame::Ack && parser_.ack().command() == commandWord) {
      return parser_.ack().success() ? RadarStep::Ok : RadarStep::Refused;
    }
    if (frame == RadarFrame::None) delay(1);  // lets other tasks run
  }
  return RadarStep::NoAnswer;
}

RadarInfo RadarLink::readInfo(bool turnOnZoneEnergies) {
  RadarInfo info = {};
  uint8_t command[kRadarMaxCommandLength];

  size_t length = buildEnableConfigCommand(command, sizeof(command));
  info.enableStep = sendAndWait(command, length, kRadarCmdEnableConfig);

  // The radar ignores other commands unless configuration was enabled.
  if (info.enableStep == RadarStep::Ok) {
    length = buildReadFirmwareVersionCommand(command, sizeof(command));
    info.versionStep = sendAndWait(command, length, kRadarCmdReadFirmwareVersion);
    if (info.versionStep == RadarStep::Ok &&
        !parseFirmwareVersionAck(parser_.ack(), info.version)) {
      info.versionStep = RadarStep::Refused;
    }

    length = buildReadParametersCommand(command, sizeof(command));
    info.parametersStep = sendAndWait(command, length, kRadarCmdReadParameters);
    if (info.parametersStep == RadarStep::Ok &&
        !parseParametersAck(parser_.ack(), info.parameters)) {
      info.parametersStep = RadarStep::Refused;
    }

    // Also sent when the version or the parameters failed: it does not need them.
    if (turnOnZoneEnergies) {
      length = buildEnableEngineeringModeCommand(command, sizeof(command));
      info.zoneEnergiesStep =
          sendAndWait(command, length, kRadarCmdEnableEngineeringMode);
    }
  }

  // Always sent, also after a timeout or an error: the radar may have entered
  // configuration mode even if its answer was lost, and it sends no reports
  // until it leaves that mode.
  length = buildEndConfigCommand(command, sizeof(command));
  info.endStep = sendAndWait(command, length, kRadarCmdEndConfig);
  return info;
}

#endif  // ARDUINO
