// The IR side of AC control: learns the ON and OFF codes of the AC remote, sends
// them, and listens to the original remote. Device-only (IRremoteESP8266 2.9.0).
//
// This library decides NOTHING about whether a code may be sent: send() is the
// transmitter, and the only thing that may call it is requestAc() in
// src/app/main.cpp, after the safety gate (lib/aura_ac/safety_gate.h) said Send.
//
// Two slots only, ON and OFF. This library works on its copy in RAM and knows nothing
// about flash: the application saves a learned code with lib/aura_ir_store, and puts it
// back with restoreCode() at boot.
//
// SR-07, the IR pin. IRsend (not inverted) drives GPIO5 HIGH only inside mark(), and
// its mark(), space() and sendRaw() all end with ledOff(), which writes the pin LOW
// (IRremoteESP8266 2.9.0, IRsend.cpp: mark() at line 157 calls ledOff() after every
// pulse, space() at 196 starts with it, sendRaw() at 552 ends with it, ledOff() at
// 53 is digitalWrite(IRpin, outputOff) with outputOff = LOW when not inverted).
// send() still calls ledOff() once more, and then writes the pin LOW itself, on every
// path, so that the pin is LOW whatever the library did.
//
// A send blocks the caller: the carrier is made in software (a loop with
// microsecond waits), so one pass of loop() lasts as long as the message. An
// estimate, not measured: an AC message of 150 to 350 bits takes about 0.2 to 0.6 s
// (about 1.0 to 1.2 ms per bit, with its header, and some protocols send two frames);
// the longest raw replay that fits in a slot (1024 timings, at about 0.6 to 1.0 ms
// each) takes about 0.6 to 1.0 s. The loop watchdog is 5 s.

#pragma once

#include <Arduino.h>

#include <IRrecv.h>
#include <IRsend.h>

#include "ac_code_check.h"
#include "ac_types.h"
#include "ir_code.h"

// ARCHITECTURE.md, section 4. src/app/app_config.h checks them against its pin map.
constexpr uint8_t kIrTransmitPin = 5;  // drives the 2N2222: HIGH = IR LEDs on
constexpr uint8_t kIrReceivePin = 6;   // receiver module output, active LOW

// IRsend with the LED-off function made public, so that the application's SR-07 step
// can call the library's own.
class AuraIrSend : public IRsend {
 public:
  using IRsend::IRsend;
  using IRsend::ledOff;
};

enum class LearnResult : uint8_t {
  None,
  Stored,    // the code was accepted and stored in its slot; learning is over
  Rejected,  // this capture was not stored; learning goes on until the time is up
  TimedOut,  // nothing valid in the learn window; the slot is not changed
};

enum class LearnReject : uint8_t {
  None,
  Overflow,    // longer than the capture buffer, cut off
  Repeat,      // only a repeat signal
  TooShort,    // fewer timings than kIrMinTimings: noise
  DoesNotFit,  // the raw timings do not fit in a slot
  IsOffCode,   // learning ON, but this code reads as power OFF
  IsOnCode,    // learning OFF, but this code reads as power ON
};

enum class IrSendResult : uint8_t {
  NoCode,       // the slot is empty: nothing was sent
  SentEncoder,  // sent with the protocol encoder
  SentRaw,      // sent as raw timings at 38 kHz
};

// What poll() saw. lastCapture() describes the capture when captured is true.
struct IrEvent {
  bool captured = false;
  // The capture is an AC code with a readable power state, and not a repeat or
  // overflow: the original remote was heard (FR-06). Also true while learning.
  bool heard = false;
  AcPowerState heardPower = AcPowerState::Unknown;

  LearnResult learn = LearnResult::None;
  LearnReject reject = LearnReject::None;
  AcCommand slot = AcCommand::Off;      // the slot of a learn result
  LearnCheck check = LearnCheck::Accept;  // Stored: Accept or AcceptUnreadable
  bool toggleOnly = false;              // Stored: ON and OFF are now the same code
};

class AcIr {
 public:
  // learnWindowMs: how long a learn command listens. pauseAfterSendMs: how long the
  // receiver stays paused after a send, so that AURA does not hear its own
  // transmission (or its reflection) as the remote. Both are set in app_config.h.
  AcIr(uint32_t learnWindowMs, uint32_t pauseAfterSendMs);

  // Starts the sender (GPIO5, set LOW) and the receiver (GPIO6).
  void begin();

  // Listens for up to the learn window. A new call replaces a running one.
  void startLearning(AcCommand slot, uint32_t nowMs);
  void cancelLearning() { learning_ = false; }
  bool learning() const { return learning_; }
  AcCommand learningSlot() const { return learnSlot_; }

  // Call on every pass of loop(). Never waits. Finishes learning, and reports what the
  // receiver heard.
  IrEvent poll(uint32_t nowMs);

  // The latest capture that poll() reported. Valid after an event with captured set.
  const IrCode &lastCapture() const { return scratch_; }

  bool hasCode(AcCommand slot) const { return code(slot).used; }
  const IrCode &code(AcCommand slot) const { return slot == AcCommand::On ? on_ : off_; }
  // The learned OFF code decodes as an AC state with power off (gate rule 5).
  bool offCodeIsRealOff() const { return off_.used && isRealOff(off_.power); }
  // Both slots are learned and are the same message.
  bool codesAreTheSame() const { return irCodesSame(on_, off_); }
  // Puts a code that was learned before (loaded from flash) in its slot. Sends nothing.
  // The caller has checked the code (lib/aura_ir_store). An unused code empties the slot.
  void restoreCode(AcCommand slot, const IrCode &code);
  // Empties both slots and stops learning.
  void forget();

  // Transmits the code of the slot, with the receiver paused. Blocks for the length of
  // the message. Leaves GPIO5 LOW (SR-07). ONLY requestAc() may call this.
  IrSendResult send(AcCommand slot);
  uint32_t sendCount() const { return sendCount_; }
  bool receiverPaused() const { return paused_; }

 private:
  const uint32_t learnWindowMs_;
  const uint32_t pauseAfterSendMs_;
  AuraIrSend sender_;
  IRrecv receiver_;
  decode_results results_;
  IrCode on_;
  IrCode off_;
  IrCode scratch_;  // the latest capture
  bool learning_ = false;
  AcCommand learnSlot_ = AcCommand::Off;
  uint32_t learnStartMs_ = 0;
  bool paused_ = false;
  uint32_t pausedSinceMs_ = 0;  // the end of the last send
  uint32_t sendCount_ = 0;
};
