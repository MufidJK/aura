// History of one sensor: checks each reading and decides whether the value may
// be used. Plain C++ with the time passed in, so it can be unit-tested on a
// computer without hardware.

#pragma once

#include <stdint.h>

#include "temp_humidity_sensor.h"

// Proposed (to be confirmed by the team): a reading outside these limits counts
// as failed.
constexpr float kMinPlausibleTemperatureC = -10.0f;
constexpr float kMaxPlausibleTemperatureC = 60.0f;
constexpr float kMinPlausibleHumidityPct = 0.0f;
constexpr float kMaxPlausibleHumidityPct = 100.0f;

// Proposed (to be confirmed by the team): the sensor is in error after this many
// failed readings in a row, or when the last valid reading is older than this.
constexpr uint32_t kSensorErrorFailureCount = 3;
constexpr uint32_t kMaxValidAgeMs = 60000;

class TempHumidityTracker {
 public:
  // Takes the result of read() and the current time. Returns the reading after
  // the plausibility check, which may turn it into a failed one.
  TempHumidityReading update(const TempHumidityReading &reading, uint32_t nowMs);

  // Moves the time on without a reading, so that an old value expires even if
  // reading has stopped. Call it before asking hasUsableValue().
  void tick(uint32_t nowMs);

  bool hasValidReading() const { return hasValid_; }
  // The last valid reading; a failed reading if there was none.
  const TempHumidityReading &lastValidReading() const { return lastValid_; }
  // Age of it at the last update() or tick(); 0 if there was none.
  uint32_t lastValidAgeMs() const;
  uint32_t consecutiveFailures() const { return consecutiveFailures_; }

  bool sensorError() const;

  // SR-02, SR-03: the application may only use the temperature for AC decisions
  // when this is true.
  bool hasUsableValue() const { return hasValid_ && !sensorError(); }

  // Size of the change between the last two valid readings, 0 until there are
  // two. Used to spot strange jumps.
  float lastTemperatureChangeC() const { return lastTemperatureChangeC_; }
  float lastHumidityChangePct() const { return lastHumidityChangePct_; }

 private:
  TempHumidityReading lastValid_ = failedReading("no reading yet");
  bool hasValid_ = false;
  bool expired_ = false;
  uint32_t lastValidMs_ = 0;
  uint32_t nowMs_ = 0;
  uint32_t consecutiveFailures_ = 0;
  float lastTemperatureChangeC_ = 0;
  float lastHumidityChangePct_ = 0;
};
