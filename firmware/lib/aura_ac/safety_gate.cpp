#include "safety_gate.h"

const char *gateVerdictText(GateVerdict verdict) {
  switch (verdict) {
    case GateVerdict::Send:                    return "allowed";
    case GateVerdict::RefusedNoCode:           return "no code learned";
    case GateVerdict::RefusedTooFast:          return "too fast";
    case GateVerdict::RefusedCompressorRest:   return "compressor rest";
    case GateVerdict::RefusedAutomationOn:     return "automation never turns on";
    case GateVerdict::RefusedBootGrace:        return "boot grace";
    case GateVerdict::RefusedPresenceUnknown:  return "presence unknown";
    case GateVerdict::RefusedPresenceDegraded: return "presence degraded";
    case GateVerdict::RefusedRadarError:       return "radar error";
    case GateVerdict::RefusedOffCodeNotReal:   return "off code not a real off";
  }
  return "?";
}

const char *powerSourceText(PowerSource source) {
  switch (source) {
    case PowerSource::Boot:  return "boot";
    case PowerSource::Sent:  return "sent";
    case PowerSource::Heard: return "heard";
  }
  return "?";
}

void SafetyGate::begin(uint32_t bootMs) {
  bootMs_ = bootMs;
  lastSentMs_ = 0;
  lastOffMs_ = bootMs;  // rule 3: boot counts as an OFF
  graceActive_ = true;
  restActive_ = true;
  gapActive_ = false;
  sentCount_ = 0;
  knownPower_ = AcPowerState::Unknown;
  powerSource_ = PowerSource::Boot;
}

void SafetyGate::update(uint32_t nowMs) {
  if (graceActive_ && nowMs - bootMs_ >= kBootGraceMs) graceActive_ = false;
  if (restActive_ && nowMs - lastOffMs_ >= kCompressorRestMs) restActive_ = false;
  if (gapActive_ && nowMs - lastSentMs_ >= kMinSendGapMs) gapActive_ = false;
}

GateDecision SafetyGate::check(AcCommand command, AcSource source,
                               const GateContext &context) const {
  const uint32_t now = context.nowMs;

  // Rule 1: no code.
  const bool codeLearned =
      command == AcCommand::On ? context.onCodeLearned : context.offCodeLearned;
  if (!codeLearned) return {GateVerdict::RefusedNoCode, 0};

  // Rule 2: too fast.
  if (gapActive_ && now - lastSentMs_ < kMinSendGapMs) {
    return {GateVerdict::RefusedTooFast, kMinSendGapMs - (now - lastSentMs_)};
  }

  // Rule 3: compressor rest, every source.
  if (command == AcCommand::On && restActive_ && now - lastOffMs_ < kCompressorRestMs) {
    return {GateVerdict::RefusedCompressorRest, kCompressorRestMs - (now - lastOffMs_)};
  }

  if (source == AcSource::Automation) {
    // Rule 4: automation never turns the AC on.
    if (command == AcCommand::On) return {GateVerdict::RefusedAutomationOn, 0};

    // Rule 5: automation only, in the written order.
    if (graceActive_ && now - bootMs_ < kBootGraceMs) return {GateVerdict::RefusedBootGrace, 0};
    if (context.presenceUnknown) return {GateVerdict::RefusedPresenceUnknown, 0};
    if (context.presenceDegraded) return {GateVerdict::RefusedPresenceDegraded, 0};
    if (context.radarError) return {GateVerdict::RefusedRadarError, 0};
    if (!context.offCodeIsRealOff) return {GateVerdict::RefusedOffCodeNotReal, 0};
  }

  // Rule 6: a manual OFF falls through to here: only rules 1 and 2 applied to it.
  // Rule 7.
  return {GateVerdict::Send, 0};
}

void SafetyGate::recordOff(uint32_t nowMs) {
  lastOffMs_ = nowMs;
  restActive_ = true;
}

void SafetyGate::recordSent(AcCommand command, uint32_t nowMs) {
  lastSentMs_ = nowMs;
  gapActive_ = true;
  if (sentCount_ < UINT32_MAX) sentCount_++;
  powerSource_ = PowerSource::Sent;
  if (command == AcCommand::Off) {
    knownPower_ = AcPowerState::Off;
    recordOff(nowMs);
  } else {
    knownPower_ = AcPowerState::On;
  }
}

void SafetyGate::recordHeard(AcPowerState power, uint32_t nowMs) {
  if (power == AcPowerState::Unknown) return;
  knownPower_ = power;
  powerSource_ = PowerSource::Heard;
  if (power == AcPowerState::Off) recordOff(nowMs);
}

uint32_t SafetyGate::compressorWaitLeftMs(uint32_t nowMs) const {
  if (!restActive_ || nowMs - lastOffMs_ >= kCompressorRestMs) return 0;
  return kCompressorRestMs - (nowMs - lastOffMs_);
}
