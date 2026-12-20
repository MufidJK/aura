// The sensor the application uses, chosen at build time (PRD NFR-04).

#pragma once

#include <stdint.h>

#include "temp_humidity_sensor.h"
#include "temp_sensor_config.h"

constexpr uint8_t kDht22DataPin = 4;  // ARCHITECTURE.md, section 4

// The DHT22 or the SHT31 (at 0x44 on Wire), depending on AURA_TEMP_SENSOR.
// For the SHT31, start Wire before calling begin() on the result.
TempHumiditySensor &activeTempHumiditySensor();
