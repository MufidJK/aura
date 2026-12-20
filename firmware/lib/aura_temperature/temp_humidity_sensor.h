// Common interface of the room temperature and humidity sensors (PRD NFR-04).
// The rest of the firmware talks to a sensor only through this.
// No Arduino or library headers here, so it can be unit-tested on a computer.

#pragma once

#include <math.h>
#include <stdint.h>

struct TempHumidityReading {
  bool ok;
  float temperatureC;  // meaningful only when ok
  float humidityPct;   // meaningful only when ok
  const char *error;   // short static text, nullptr when ok
};

// NAN as values, so a failed reading that is used by mistake is visible.
inline TempHumidityReading failedReading(const char *error) {
  return {false, NAN, NAN, error};
}

class TempHumiditySensor {
 public:
  virtual ~TempHumiditySensor() = default;

  // Prepares the sensor. False if it does not answer; read() may still be
  // called and reports the error.
  virtual bool begin() = 0;
  virtual TempHumidityReading read() = 0;
  virtual const char *name() const = 0;
  // Do not call read() more often than this.
  virtual uint32_t minReadIntervalMs() const = 0;
};
