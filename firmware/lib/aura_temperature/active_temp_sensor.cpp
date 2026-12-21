// Device-only file: skipped by the native unit-test build (pio test -e native).
#ifdef ARDUINO

#include "active_temp_sensor.h"

#if AURA_TEMP_SENSOR == AURA_TEMP_SENSOR_DHT22
#include "dht22_sensor.h"
#else
#include <Wire.h>

#include "sht31_sensor.h"
#endif

TempHumiditySensor &activeTempHumiditySensor() {
  // Built on the first call, after Arduino has started.
#if AURA_TEMP_SENSOR == AURA_TEMP_SENSOR_DHT22
  static Dht22Sensor sensor(kDht22DataPin);
#else
  static Sht31Sensor sensor(Wire);
#endif
  return sensor;
}

#endif  // ARDUINO
