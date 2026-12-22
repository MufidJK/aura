// Device-only file: skipped by the native unit-test build (pio test -e native).
#ifdef ARDUINO

#include "ac_ir.h"

#include <IRutils.h>

AcIr::AcIr(uint32_t learnWindowMs, uint32_t pauseAfterSendMs)
    : learnWindowMs_(learnWindowMs),
      pauseAfterSendMs_(pauseAfterSendMs),
      sender_(kIrTransmitPin),  // not inverted: HIGH = LEDs on
      // Same arguments as the block 6 test; true = keep a copy of each capture, so that
      // decode() can re-arm the receiver at once.
      receiver_(kIrReceivePin, kIrCaptureBufferSize, kIrCaptureTimeoutMs, true) {}

void AcIr::begin() {
  sender_.begin();  // the pin becomes an output, and is set LOW
  digitalWrite(kIrTransmitPin, LOW);
  receiver_.setUnknownThreshold(kIrMinTimings);
  receiver_.enableIRIn();
}

void AcIr::startLearning(AcCommand slot, uint32_t nowMs) {
  learning_ = true;
  learnSlot_ = slot;
  learnStartMs_ = nowMs;
}

void AcIr::restoreCode(AcCommand slot, const IrCode &code) {
  (slot == AcCommand::On ? on_ : off_) = code;
}

void AcIr::forget() {
  learning_ = false;
  irCodeClear(on_);
  irCodeClear(off_);
}

IrEvent AcIr::poll(uint32_t nowMs) {
  IrEvent event;

  if (learning_ && nowMs - learnStartMs_ >= learnWindowMs_) {
    learning_ = false;
    event.learn = LearnResult::TimedOut;
    event.slot = learnSlot_;
    return event;
  }

  if (paused_) {
    // While the receiver is paused it must not be asked to decode: decode() with a
    // saved copy re-arms the receiver (IRrecv::resume()), and AURA would hear itself.
    const uint32_t since = nowMs - pausedSinceMs_;
    // A "now" that is a little older than the end of the send counts as still paused.
    if (since >= 0x80000000UL || since < pauseAfterSendMs_) return event;
    receiver_.resume();
    paused_ = false;
  }

  if (!receiver_.decode(&results_)) return event;

  const bool fits = irCodeFromCapture(scratch_, results_);
  const bool tooShort = getCorrectedRawLength(&results_) < kIrMinTimings;
  event.captured = fits;
  if (fits && !tooShort && scratch_.power != AcPowerState::Unknown) {
    event.heard = true;
    event.heardPower = scratch_.power;
  }

  if (!learning_) return event;  // everything that is not a readable AC power is ignored

  event.slot = learnSlot_;
  if (results_.overflow) {
    event.learn = LearnResult::Rejected;
    event.reject = LearnReject::Overflow;
  } else if (results_.repeat) {
    event.learn = LearnResult::Rejected;
    event.reject = LearnReject::Repeat;
  } else if (tooShort) {
    event.learn = LearnResult::Rejected;
    event.reject = LearnReject::TooShort;
  } else if (!fits) {
    event.learn = LearnResult::Rejected;
    event.reject = LearnReject::DoesNotFit;
  } else {
    const LearnCheck check = checkLearnedCode(learnSlot_, scratch_.power);
    if (check == LearnCheck::RejectIsOff || check == LearnCheck::RejectIsOn) {
      event.learn = LearnResult::Rejected;
      event.reject =
          check == LearnCheck::RejectIsOff ? LearnReject::IsOffCode : LearnReject::IsOnCode;
    } else {
      IrCode &slot = learnSlot_ == AcCommand::On ? on_ : off_;
      slot = scratch_;
      learning_ = false;
      event.learn = LearnResult::Stored;
      event.check = check;
      event.toggleOnly = irCodesSame(on_, off_);
    }
  }
  return event;
}

IrSendResult AcIr::send(AcCommand slot) {
  const IrCode &code = slot == AcCommand::On ? on_ : off_;
  if (!code.used || code.rawLength == 0) return IrSendResult::NoCode;

  receiver_.pause();  // AURA must not hear itself
  paused_ = true;

  IrSendResult result = IrSendResult::SentEncoder;
  if (!irSendWithEncoder(sender_, code)) {
    sender_.sendRaw(code.raw, code.rawLength, kIrRawCarrierKhz);
    result = IrSendResult::SentRaw;
  }

  // SR-07: the pin is LOW now. The library's own LED-off first, then the pin itself,
  // on every path. See the comment at the top of ac_ir.h.
  sender_.ledOff();
  digitalWrite(kIrTransmitPin, LOW);

  pausedSinceMs_ = millis();  // the 500 ms count from the end of the send
  if (sendCount_ < UINT32_MAX) sendCount_++;
  return result;
}

#endif  // ARDUINO
