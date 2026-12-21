// Device-only file: skipped by the native unit-test build (pio test -e native).
#ifdef ARDUINO

#include "light_sensor.h"

#include <Arduino.h>
#include <BH1750.h>

bool LightSensor::begin(TwoWire &wire, uint8_t address) {
  address_ = address;
  started_ = false;
  hasValue_ = false;

  // Built here, not as a global, and only once.
  static BH1750 meter;
  meter_ = &meter;
  // Same call as in the block 3 test: the library takes the bus and the address,
  // and prints its own error if the sensor does not answer.
  started_ = meter_->begin(BH1750::CONTINUOUS_HIGH_RES_MODE, address, &wire);

  lastReadMs_ = millis();  // the first read is one interval from now
  lastRetryMs_ = lastReadMs_;
  return started_;
}

void LightSensor::update(uint32_t nowMs) {
  if (meter_ == nullptr || !started_) return;

  if (status() == LightStatus::Error && !reconfigured_) {
    // The sensor may have lost its power: configure it again from time to time.
    if (nowMs - lastRetryMs_ < kLightRetryIntervalMs) return;
    lastRetryMs_ = nowMs;
    // The next read, one interval later at the latest, shows if it worked.
    reconfigured_ = meter_->configure(BH1750::CONTINUOUS_HIGH_RES_MODE);
    return;
  }

  if (nowMs - lastReadMs_ < kLightReadIntervalMs) return;
  // Does not wait: the library only compares times. The maximum measurement time
  // is used, to be sure. If the value is not ready yet, the next call tries again.
  if (!meter_->measurementReady(true)) return;
  lastReadMs_ = nowMs;
  reconfigured_ = false;

  const float lux = meter_->readLightLevel();
  // Negative values are the library's error codes: -1 no data, -2 not configured.
  if (lux < 0) {
    failedReads_++;
    if (consecutiveFailures_ < UINT32_MAX) consecutiveFailures_++;
    return;
  }
  lux_ = lux;
  lastGoodMs_ = nowMs;
  hasValue_ = true;
  consecutiveFailures_ = 0;
  goodReads_++;
}

LightStatus LightSensor::status() const {
  if (!started_) return LightStatus::NotStarted;
  if (consecutiveFailures_ >= kLightErrorFailureCount) return LightStatus::Error;
  return hasValue_ ? LightStatus::Ok : LightStatus::Waiting;
}

#endif  // ARDUINO
