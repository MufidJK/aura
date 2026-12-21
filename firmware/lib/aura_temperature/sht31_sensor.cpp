// Device-only file: skipped by the native unit-test build (pio test -e native).
#ifdef ARDUINO

#include "sht31_sensor.h"

namespace {

// The SHT3x-DIS datasheet (version 7) sets no minimum interval for single
// measurements; one takes at most 15.5 ms. It offers 1 measurement per second
// as a periodic rate and warns of self-heating only for the highest rate (10 per
// second), so 1 s is safe. The library itself waits 20 ms per measurement.
constexpr uint32_t kMinReadIntervalMs = 1000;

}  // namespace

Sht31Sensor::Sht31Sensor(TwoWire &wire, uint8_t address)
    : wire_(wire), address_(address), sht_(&wire) {}

bool Sht31Sensor::begin() {
  // The library calls Wire.begin() without pins. On a bus that is already
  // started the ESP32 core does nothing then, so pins and speed stay as the
  // application set them.
  started_ = sht_.begin(address_);
  return started_;
}

TempHumidityReading Sht31Sensor::read() {
  // The library must not be read before a successful begin(). Trying here also
  // picks up a sensor that did not answer at boot.
  if (!started_ && !begin()) return failedReading("no response");

  float temperatureC = 0;
  float humidityPct = 0;
  if (!sht_.readBoth(&temperatureC, &humidityPct)) {
    // The library does not say why, so check if the address still answers.
    return failedReading(answers() ? "read failed" : "no response");
  }
  return {true, temperatureC, humidityPct, nullptr};
}

bool Sht31Sensor::answers() {
  wire_.beginTransmission(address_);
  return wire_.endTransmission() == 0;
}

const char *Sht31Sensor::name() const { return "SHT31"; }

uint32_t Sht31Sensor::minReadIntervalMs() const { return kMinReadIntervalMs; }

#endif  // ARDUINO
