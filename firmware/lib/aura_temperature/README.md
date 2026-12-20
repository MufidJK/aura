# aura_temperature

Room temperature and humidity for AURA: one interface, a DHT22 and an SHT31 driver, and a tracker that decides whether a value may be used. It is made for the test programs and, later, the application.

## Interface

```cpp
bool begin();                        // false if the sensor does not answer
TempHumidityReading read();          // ok, temperatureC, humidityPct, error
const char *name() const;            // "DHT22" or "SHT31"
uint32_t minReadIntervalMs() const;  // do not read more often than this
virtual ~TempHumiditySensor();       // both drivers implement this interface
```

Get the sensor with `activeTempHumiditySensor()`, give each result of `read()` to a `TempHumidityTracker` with the current time, and use the temperature for AC decisions **only when `hasUsableValue()` is true** (SR-02, SR-03 in the [PRD](../../../docs/specs/PRD.md)). If reading can stop for a while, call `tick()` with the current time before asking.

For the SHT31, start `Wire` with SDA GPIO8, SCL GPIO9, 100 kHz first. The library never chooses pins or a bus speed.

## Swap the sensor

Change one line in [platformio.ini](../../platformio.ini) and build again. Any other value stops the build.

```ini
-DAURA_TEMP_SENSOR=AURA_TEMP_SENSOR_DHT22   ; or AURA_TEMP_SENSOR_SHT31
```

The steps for the hardware are in [firmware/README.md](../../README.md#swapping-dht22-for-sht31).

## Limits (Proposed, to be confirmed by the team)

| Limit | Value |
|---|---|
| Plausible temperature | -10 C to 60 C |
| Plausible humidity | 0 % to 100 % |
| Sensor error after failed readings in a row | 3 |
| Sensor error when the last valid reading is older than | 60 s |

A reading outside the plausible limits, or one that is not a number, counts as failed.
