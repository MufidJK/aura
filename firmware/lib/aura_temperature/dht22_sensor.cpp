// Device-only file: skipped by the native unit-test build (pio test -e native).
#ifdef ARDUINO

#include "dht22_sensor.h"

namespace {

// DHT22 datasheet: at least 2 s between two reads. DHTNEW enforces it too.
constexpr uint32_t kMinReadIntervalMs = 2000;
constexpr uint8_t kDht22Type = 22;

const char *errorText(int code) {
  switch (code) {
    case DHTLIB_ERROR_SENSOR_NOT_READY:   return "no response";
    case DHTLIB_ERROR_CHECKSUM:           return "checksum";
    case DHTLIB_ERROR_TIMEOUT_A:
    case DHTLIB_ERROR_TIMEOUT_B:
    case DHTLIB_ERROR_TIMEOUT_C:
    case DHTLIB_ERROR_TIMEOUT_D:          return "timeout";
    case DHTLIB_ERROR_BIT_SHIFT:          return "bit shift";
    case DHTLIB_WAITING_FOR_READ:         return "read too soon";
    case DHTLIB_HUMIDITY_OUT_OF_RANGE:
    case DHTLIB_TEMPERATURE_OUT_OF_RANGE: return "out of range";
    default:                              return "unknown error";
  }
}

}  // namespace

Dht22Sensor::Dht22Sensor(uint8_t dataPin) : dht_(dataPin) {
  // Set explicitly: with auto-detect, a sensor that fails its first read could
  // be taken for a DHT11 and then give wrong values.
  dht_.setType(kDht22Type);
}

bool Dht22Sensor::begin() {
  // The DHT protocol cannot probe the sensor without a full read, and the
  // sensor needs about 2 s after power-up. The first read() shows if it answers.
  return true;
}

TempHumidityReading Dht22Sensor::read() {
  // Blocks for a few milliseconds, with interrupts off while the bits arrive:
  // the DHT protocol is timed by the pulse length.
  const int result = dht_.read();
  if (result != DHTLIB_OK) return failedReading(errorText(result));
  return {true, dht_.getTemperature(), dht_.getHumidity(), nullptr};
}

const char *Dht22Sensor::name() const { return "DHT22"; }

uint32_t Dht22Sensor::minReadIntervalMs() const { return kMinReadIntervalMs; }

#endif  // ARDUINO
