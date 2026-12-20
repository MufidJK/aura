// The values of the AURA_TEMP_SENSOR build flag, set in platformio.ini.

#pragma once

// Not 0 or 1: a misspelled value counts as 0 and a flag without a value as 1,
// and both must stop the build.
#define AURA_TEMP_SENSOR_DHT22 22
#define AURA_TEMP_SENSOR_SHT31 31

#ifndef AURA_TEMP_SENSOR
#error "AURA_TEMP_SENSOR is not set: add it to build_flags in platformio.ini"
#elif AURA_TEMP_SENSOR != AURA_TEMP_SENSOR_DHT22 && AURA_TEMP_SENSOR != AURA_TEMP_SENSOR_SHT31
#error "AURA_TEMP_SENSOR must be AURA_TEMP_SENSOR_DHT22 or AURA_TEMP_SENSOR_SHT31"
#endif
