#include "temp_humidity_tracker.h"

namespace {

bool isWithin(float value, float low, float high) {
  return value >= low && value <= high;
}

// The one place where readings are checked for plausibility.
TempHumidityReading checkPlausibility(const TempHumidityReading &reading) {
  if (!reading.ok) {
    return failedReading(reading.error != nullptr ? reading.error : "read failed");
  }
  if (isnan(reading.temperatureC) || isnan(reading.humidityPct)) {
    return failedReading("NaN");
  }
  if (!isWithin(reading.temperatureC, kMinPlausibleTemperatureC,
                kMaxPlausibleTemperatureC) ||
      !isWithin(reading.humidityPct, kMinPlausibleHumidityPct,
                kMaxPlausibleHumidityPct)) {
    return failedReading("out of range");
  }
  return reading;
}

}  // namespace

TempHumidityReading TempHumidityTracker::update(const TempHumidityReading &reading,
                                                uint32_t nowMs) {
  tick(nowMs);

  const TempHumidityReading checked = checkPlausibility(reading);
  if (!checked.ok) {
    // Stops counting at the maximum instead of wrapping back to 0.
    if (consecutiveFailures_ < UINT32_MAX) consecutiveFailures_++;
    return checked;
  }

  if (hasValid_) {
    lastTemperatureChangeC_ = fabsf(checked.temperatureC - lastValid_.temperatureC);
    lastHumidityChangePct_ = fabsf(checked.humidityPct - lastValid_.humidityPct);
  }
  lastValid_ = checked;
  lastValidMs_ = nowMs;
  hasValid_ = true;
  expired_ = false;
  consecutiveFailures_ = 0;
  return checked;
}

void TempHumidityTracker::tick(uint32_t nowMs) {
  nowMs_ = nowMs;
  // Remembered until the next valid reading, so that the millisecond counter
  // wrapping around (every 49 days) cannot make an old value look new again.
  if (hasValid_ && nowMs_ - lastValidMs_ > kMaxValidAgeMs) expired_ = true;
}

uint32_t TempHumidityTracker::lastValidAgeMs() const {
  return hasValid_ ? nowMs_ - lastValidMs_ : 0;
}

bool TempHumidityTracker::sensorError() const {
  return consecutiveFailures_ >= kSensorErrorFailureCount || expired_;
}
