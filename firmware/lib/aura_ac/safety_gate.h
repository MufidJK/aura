// The safety gate: decides whether an AC command may be sent now. Plain C++ with no
// Arduino or library headers, so it can be unit-tested on a computer. Time is
// passed in as unsigned milliseconds (millis()), and every time difference is an
// unsigned subtraction, so the millis() wrap after 49.7 days does no harm.
//
// The gate NEVER SENDS anything. The application asks it, sends the IR code only
// if the answer is Send, and then tells the gate what was sent (recordSent) or
// heard (recordHeard). Every AC command goes through requestAc() in
// src/app/main.cpp, which is the only caller of the IR send (ARCHITECTURE.md
// section 7).
//
// ======================================================================================
// GATE RULES. Proposed implementation of Decided rules (team safety notes section G,
// PRD SR-01 to SR-05 and SR-07), for Raden's review. Not merged before Raden approves.
// The same seven rules are in docs/design/ARCHITECTURE.md, section 7.
// ======================================================================================
//
// Checked in this order. The first rule that refuses gives the verdict.
//
// 1. No code. The IR code for this command was not learned.      -> RefusedNoCode
//
// 2. Too fast. Less than kMinSendGapMs (2 s) since the last transmission of any
//    command, from any source. Protects against a stuck key, a bouncing button, or
//    a loop.                                                     -> RefusedTooFast
//
// 3. Compressor rest (SR-01), every source. An ON less than kCompressorRestMs (3
//    minutes) after the last OFF.                                -> RefusedCompressorRest
//    The last OFF is the latest of: an OFF that AURA sent, an OFF heard from the
//    original remote, and BOOT. AURA cannot know whether the AC was turned off just
//    before a power cut, so after boot it assumes it was (SR-04). Open decision 10,
//    Proposed: a refused ON is NOT held and sent later; the user asks again when the
//    wait is over. The screen and the log show the time left.
//
// 4. Automation never turns the AC on in this version.           -> RefusedAutomationOn
//
// 5. Automation only (SR-02, SR-03, SR-04; open decisions 11 and 13):
//      within kBootGraceMs (2 minutes) of boot                    -> RefusedBootGrace
//      presence is Unknown                                        -> RefusedPresenceUnknown
//      presence is degraded (radar OUT pin only)                  -> RefusedPresenceDegraded
//      the radar is in error                                      -> RefusedRadarError
//      the learned OFF code is not a decoded "power off" state    -> RefusedOffCodeNotReal
//    A toggle code, or a raw code the library cannot read, could turn an AC that is
//    already off ON, so automation only sends a code that is a real off. The grace
//    period (decision 11) and the degraded rule (decision 13) are Proposed.
//
// 6. A manual OFF is always allowed (SR-05), from the button and from serial: only
//    rules 1 and 2 apply to it. No boot grace, no presence condition, no compressor
//    rest. A command from the network (AcSource::Network, MQTT) is a manual source
//    too: rules 1, 2, and 3 apply to it, rules 4 and 5 do not, and its OFF is always
//    allowed. Only AcSource::Automation gets rules 4 and 5.
//
// 7. Otherwise                                                    -> Send
// ======================================================================================

#pragma once

#include <stdint.h>

#include "ac_types.h"

// SR-01, Decided.
constexpr uint32_t kCompressorRestMs = 3UL * 60UL * 1000UL;
// Proposed: the same gap as the block 6 test.
constexpr uint32_t kMinSendGapMs = 2000;
// Proposed for open decision 11 (ARCHITECTURE.md section 12).
constexpr uint32_t kBootGraceMs = 2UL * 60UL * 1000UL;

enum class GateVerdict : uint8_t {
  Send,
  RefusedNoCode,            // no learned code for this command
  RefusedTooFast,           // less than kMinSendGapMs since the last transmission
  RefusedCompressorRest,    // ON within kCompressorRestMs of the last OFF (or of boot)
  RefusedAutomationOn,      // automation may never turn the AC on in this version
  RefusedBootGrace,         // automation within kBootGraceMs of boot
  RefusedPresenceUnknown,   // automation while presence is Unknown
  RefusedPresenceDegraded,  // automation while presence is degraded (OUT pin only)
  RefusedRadarError,        // automation while the radar is in error
  RefusedOffCodeNotReal,    // automation with an OFF code that is not a decoded "power off"
};

// Short English words for the log and the screen: "allowed", "no code learned",
// "too fast", "compressor rest", ... "?" for any other value.
const char *gateVerdictText(GateVerdict verdict);

// What the gate needs to know about the world at the moment of a request.
struct GateContext {
  uint32_t nowMs;
  bool onCodeLearned;
  bool offCodeLearned;
  bool offCodeIsRealOff;  // the learned OFF code decodes as an AC state with power off
  bool presenceUnknown;
  bool presenceDegraded;
  bool radarError;
};

struct GateDecision {
  GateVerdict verdict;
  uint32_t waitMs;  // RefusedCompressorRest and RefusedTooFast: time left; else 0
  bool allowed() const { return verdict == GateVerdict::Send; }
};

// Where the known AC power state came from.
enum class PowerSource : uint8_t {
  Boot,   // nothing known since boot
  Sent,   // AURA sent a command
  Heard,  // the original remote, with a code whose power state can be read
};

// "boot", "sent", "heard"; "?" for any other value.
const char *powerSourceText(PowerSource source);

class SafetyGate {
 public:
  // Boot counts as the last OFF (rule 3) and starts the boot grace (rule 5). Forgets
  // everything else.
  void begin(uint32_t bootMs);

  // Call on every pass of loop(). It only makes the three "time since" rules end for
  // good once their time is over, so that they cannot start again when the unsigned
  // time difference wraps after 49.7 days. Calling it is not needed for the rules to
  // be right within 49.7 days, and it never ends a rule early.
  void update(uint32_t nowMs);

  GateDecision check(AcCommand command, AcSource source, const GateContext &context) const;

  // Call after every transmission that went out.
  void recordSent(AcCommand command, uint32_t nowMs);
  // Call for a code from the original remote whose power state can be read.
  // Unknown changes nothing.
  void recordHeard(AcPowerState power, uint32_t nowMs);

  AcPowerState knownPower() const { return knownPower_; }
  PowerSource powerSource() const { return powerSource_; }
  // The time of the last OFF: AURA's, the remote's, or boot.
  uint32_t lastOffMs() const { return lastOffMs_; }
  // Transmissions since boot.
  uint32_t sentCount() const { return sentCount_; }
  // 0 when an ON would be allowed by rule 3.
  uint32_t compressorWaitLeftMs(uint32_t nowMs) const;

 private:
  void recordOff(uint32_t nowMs);

  uint32_t bootMs_ = 0;
  uint32_t lastSentMs_ = 0;
  uint32_t lastOffMs_ = 0;
  // True from the event until update() sees its time is over (see update()). A gate
  // that begin() was never called on starts with the boot rules on, at time 0.
  bool graceActive_ = true;
  bool restActive_ = true;
  bool gapActive_ = false;
  uint32_t sentCount_ = 0;
  AcPowerState knownPower_ = AcPowerState::Unknown;
  PowerSource powerSource_ = PowerSource::Boot;
};
