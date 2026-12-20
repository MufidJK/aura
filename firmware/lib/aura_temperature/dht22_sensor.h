// DHT22 (AM2302) behind the common sensor interface.

#pragma once

#include <dhtnew.h>

#include "temp_humidity_sensor.h"

// Create it inside a function, not as a global object: the library drives the
// data pin as soon as the object is built, which must wait until Arduino runs.
class Dht22Sensor : public TempHumiditySensor {
 public:
  explicit Dht22Sensor(uint8_t dataPin);

  bool begin() override;
  TempHumidityReading read() override;
  const char *name() const override;
  uint32_t minReadIntervalMs() const override;

 private:
  DHTNEW dht_;
};
