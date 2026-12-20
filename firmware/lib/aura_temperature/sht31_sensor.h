// SHT31 (I2C) behind the common sensor interface.

#pragma once

#include <Adafruit_SHT31.h>
#include <Wire.h>

#include "temp_humidity_sensor.h"

// The application owns the bus: start it with its pins and speed (100 kHz)
// before calling begin() or read().
class Sht31Sensor : public TempHumiditySensor {
 public:
  static constexpr uint8_t kDefaultAddress = 0x44;  // 0x45 if ADR is on 3V3

  explicit Sht31Sensor(TwoWire &wire, uint8_t address = kDefaultAddress);

  bool begin() override;
  TempHumidityReading read() override;
  const char *name() const override;
  uint32_t minReadIntervalMs() const override;

 private:
  bool answers();

  TwoWire &wire_;
  uint8_t address_;
  Adafruit_SHT31 sht_;
  bool started_ = false;
};
