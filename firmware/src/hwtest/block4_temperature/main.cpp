// AURA hardware test, block 4: temperature and humidity.
//
// Reads the active sensor (AURA_TEMP_SENSOR in platformio.ini) every 2.5 s and
// prints the value, errors, statistics, and the block 4 result. If the other
// sensor is also fitted, it is read and compared, as needed for the DHT22 to
// SHT31 swap.
// It only measures: it never sends anything to an AC, starts no radio, and uses
// no pin except GPIO4 (DHT22 data) and the I2C bus (Serial uses UART0).
//
// Run from the firmware/ folder:
//   pio run -e test-block4 -t upload
//   pio device monitor

#include <Arduino.h>
#include <Wire.h>
#include <string.h>

#include "active_temp_sensor.h"
#include "sht31_sensor.h"
#include "temp_humidity_tracker.h"
#if AURA_TEMP_SENSOR == AURA_TEMP_SENSOR_SHT31
#include "dht22_sensor.h"
#endif

namespace {

constexpr uint32_t kSerialBaud = 115200;
constexpr uint32_t kMonitorAttachDelayMs = 1000;

constexpr int kSdaPin = 8;
constexpr int kSclPin = 9;
constexpr uint32_t kI2cHz = 100000;
// Makes a stuck bus return an error instead of freezing the program.
constexpr uint16_t kI2cTimeoutMs = 50;

constexpr uint32_t kReadIntervalMs = 2500;
constexpr uint32_t kSearchIntervalMs = 30000;  // for the other sensor
constexpr uint32_t kStatsIntervalMs = 60000;

constexpr uint32_t kMsPerMinute = 60000;
constexpr uint32_t kPassMinutes = 10;
constexpr float kMaxJumpC = 5.0f;  // between two valid readings

constexpr uint8_t kSht31Address = 0x44;
constexpr uint8_t kSht31AltAddress = 0x45;  // ADR pin tied to 3V3

// A sensor that is not the active one. It is read once it has answered.
struct Comparison {
  const char *label;
  uint8_t i2cAddress;  // 0 for the DHT22, which is searched for by reading it
  TempHumiditySensor *sensor;
  bool found;
  TempHumidityTracker tracker;
};

#if AURA_TEMP_SENSOR == AURA_TEMP_SENSOR_DHT22
Sht31Sensor sht31(Wire, kSht31Address);
Sht31Sensor sht31Alt(Wire, kSht31AltAddress);
Comparison comparisons[] = {
    {"SHT31 0x44", kSht31Address, &sht31, false, {}},
    {"SHT31 0x45", kSht31AltAddress, &sht31Alt, false, {}},
};
#else
Sht31Sensor sht31Alt(Wire, kSht31AltAddress);
// The DHT22 object is set in setup(): it must not be built as a global.
Comparison comparisons[] = {
    {"SHT31 0x45", kSht31AltAddress, &sht31Alt, false, {}},
    {"DHT22", 0, nullptr, false, {}},
};
#endif

// Statistics of the active sensor since boot.
struct Statistics {
  uint32_t readings;
  uint32_t failed;
  uint32_t longestFailureRun;
  bool hasValues;
  float minTemperatureC;
  float maxTemperatureC;
  float minHumidityPct;
  float maxHumidityPct;
  float largestJumpC;
  float largestJumpPct;
};

TempHumiditySensor *activeSensor = nullptr;
TempHumidityTracker activeTracker;
Statistics stats = {};
uint32_t readIntervalMs = kReadIntervalMs;

bool deviceAnswers(uint8_t address) {
  Wire.beginTransmission(address);
  return Wire.endTransmission() == 0;
}

void printHealthChecklist() {
  Serial.println("Health check, by eye (do it once before you trust the sensor):");
  Serial.println("  [ ] Compare with a phone weather app: temperature within 2 C, humidity within about 10 %.");
  Serial.println("  [ ] Blow gently: humidity rises in seconds, falls back in 1 to 2 minutes.");
  Serial.println("  [ ] Hold the sensor in your hand for 30 seconds: temperature rises slowly.");
  Serial.println("  [ ] No strange jumps, such as 25 C to 80 C to 25 C.");
  Serial.println("  [ ] No long series of read errors.");
  Serial.println("Do not heat the sensor with a flame. Use a hand or a gentle breath.");
}

void printValue(float value, const char *unit) {
  if (isnan(value)) {
    Serial.printf("-- %s", unit);
  } else {
    Serial.printf("%.1f %s", value, unit);
  }
}

// Prints "label: temperature, humidity, ok or the error". The values are those
// the sensor gave, so that a rejected one can be seen.
void printReading(const char *label, const TempHumidityReading &raw,
                  const TempHumidityReading &checked) {
  Serial.printf("%s: ", label);
  printValue(raw.temperatureC, "C");
  Serial.print(", ");
  printValue(raw.humidityPct, "%");
  Serial.printf(", %s", checked.ok ? "ok" : checked.error);
}

void updateStatistics(const TempHumidityReading &checked) {
  stats.readings++;
  if (!checked.ok) {
    stats.failed++;
    stats.longestFailureRun =
        max(stats.longestFailureRun, activeTracker.consecutiveFailures());
    return;
  }

  if (!stats.hasValues) {
    stats.hasValues = true;
    stats.minTemperatureC = stats.maxTemperatureC = checked.temperatureC;
    stats.minHumidityPct = stats.maxHumidityPct = checked.humidityPct;
  }
  stats.minTemperatureC = min(stats.minTemperatureC, checked.temperatureC);
  stats.maxTemperatureC = max(stats.maxTemperatureC, checked.temperatureC);
  stats.minHumidityPct = min(stats.minHumidityPct, checked.humidityPct);
  stats.maxHumidityPct = max(stats.maxHumidityPct, checked.humidityPct);
  stats.largestJumpC = max(stats.largestJumpC, activeTracker.lastTemperatureChangeC());
  stats.largestJumpPct = max(stats.largestJumpPct, activeTracker.lastHumidityChangePct());
}

// Reads one comparison sensor and adds it to the line. With search set, a sensor
// that has not answered yet is looked for first.
void readComparison(Comparison &other, const TempHumidityReading &active, bool search) {
  if (!other.found) {
    if (!search) return;
    // Asking the address first keeps a missing SHT31 quiet.
    if (other.i2cAddress != 0 && !deviceAnswers(other.i2cAddress)) return;
    other.sensor->begin();
  }

  const TempHumidityReading raw = other.sensor->read();
  if (!other.found) {
    // The DHT22 has no address: only its reading shows whether it is there.
    if (!raw.ok && strcmp(raw.error, "no response") == 0) return;
    other.found = true;
  }
  const TempHumidityReading checked = other.tracker.update(raw, millis());

  Serial.print(" | ");
  printReading(other.label, raw, checked);
  if (active.ok && checked.ok) {
    Serial.printf(", diff %+.1f C, %+.1f %%", checked.temperatureC - active.temperatureC,
                  checked.humidityPct - active.humidityPct);
  }
  if (other.tracker.sensorError()) Serial.print(", SENSOR ERROR");
}

// Prints one line with the active sensor and any other sensor that is fitted.
void runReadCycle(uint32_t now) {
  static bool searched = false;
  static uint32_t lastSearchMs = 0;

  const bool search = !searched || now - lastSearchMs >= kSearchIntervalMs;
  if (search) {
    searched = true;
    lastSearchMs = now;
  }

  const TempHumidityReading raw = activeSensor->read();
  const TempHumidityReading checked = activeTracker.update(raw, millis());
  updateStatistics(checked);

  printReading(activeSensor->name(), raw, checked);
  Serial.printf(", failures in a row: %lu",
                static_cast<unsigned long>(activeTracker.consecutiveFailures()));
  if (activeTracker.sensorError()) Serial.print(", SENSOR ERROR");

  for (Comparison &other : comparisons) {
    readComparison(other, checked, search);
  }
  Serial.println();
}

void printResult(uint32_t minutes) {
  if (minutes < kPassMinutes) {
    Serial.printf("BLOCK 4 RESULT: RUNNING (%lu of %lu minutes)\n",
                  static_cast<unsigned long>(minutes),
                  static_cast<unsigned long>(kPassMinutes));
  } else {
    const bool errorsOk = stats.longestFailureRun < kSensorErrorFailureCount;
    const bool jumpsOk = stats.largestJumpC <= kMaxJumpC;
    if (errorsOk && jumpsOk) {
      Serial.println("BLOCK 4 RESULT: PASS");
    } else {
      Serial.print("BLOCK 4 RESULT: FAIL (");
      if (!errorsOk) {
        Serial.printf("%lu failed readings in a row",
                      static_cast<unsigned long>(stats.longestFailureRun));
      }
      if (!errorsOk && !jumpsOk) Serial.print("; ");
      if (!jumpsOk) Serial.printf("temperature jumped by %.1f C", stats.largestJumpC);
      Serial.println(")");
    }
  }
  Serial.println("Health check (phone app, breath, hand) is done by eye; this result covers read errors and jumps only.");
}

void printStatistics(uint32_t now) {
  const uint32_t minutes = now / kMsPerMinute;

  Serial.println();
  Serial.printf("Statistics of %s since boot, %lu minutes:\n", activeSensor->name(),
                static_cast<unsigned long>(minutes));
  Serial.printf("  readings: %lu, failed: %lu, longest run of failures: %lu\n",
                static_cast<unsigned long>(stats.readings),
                static_cast<unsigned long>(stats.failed),
                static_cast<unsigned long>(stats.longestFailureRun));
  if (stats.hasValues) {
    Serial.printf("  temperature: min %.1f C, max %.1f C\n", stats.minTemperatureC,
                  stats.maxTemperatureC);
    Serial.printf("  humidity: min %.1f %%, max %.1f %%\n", stats.minHumidityPct,
                  stats.maxHumidityPct);
    Serial.printf("  largest jump between two valid readings: %.1f C, %.1f %%\n",
                  stats.largestJumpC, stats.largestJumpPct);
  } else {
    Serial.println("  no valid reading yet");
  }
  printResult(minutes);
  Serial.println();
}

}  // namespace

void setup() {
  Serial.begin(kSerialBaud);
  delay(kMonitorAttachDelayMs);  // time for the serial monitor to attach

  activeSensor = &activeTempHumiditySensor();
#if AURA_TEMP_SENSOR == AURA_TEMP_SENSOR_SHT31
  static Dht22Sensor dht22(kDht22DataPin);
  comparisons[1].sensor = &dht22;
#endif

  Serial.println();
  Serial.println("AURA block 4 temperature test");
  Serial.printf("Active sensor: %s (AURA_TEMP_SENSOR in platformio.ini)\n",
                activeSensor->name());
  Serial.printf("Pins: DHT22 data GPIO%u; I2C (SHT31) SDA GPIO%d, SCL GPIO%d, %lu Hz\n",
                kDht22DataPin, kSdaPin, kSclPin, static_cast<unsigned long>(kI2cHz));
  printHealthChecklist();

  if (!Wire.begin(kSdaPin, kSclPin, kI2cHz)) {
    Serial.println("ERROR: the I2C bus could not be started");
  }
  Wire.setTimeOut(kI2cTimeoutMs);

  if (!activeSensor->begin()) {
    Serial.println("WARNING: the active sensor does not answer yet; the test keeps trying");
  }
  readIntervalMs = max(kReadIntervalMs, activeSensor->minReadIntervalMs());
}

// Nothing here waits. Only a sensor read itself blocks, for a few milliseconds
// (DHT22 protocol, SHT31 measurement time), which is acceptable.
void loop() {
  // Both start at 0, so the first read is 2.5 s after boot: a DHT22 needs about
  // 2 s after power-up.
  static uint32_t lastReadMs = 0;
  static uint32_t lastStatsMs = 0;

  const uint32_t now = millis();
  if (now - lastReadMs >= readIntervalMs) {
    lastReadMs = now;
    runReadCycle(now);
  }
  if (now - lastStatsMs >= kStatsIntervalMs) {
    lastStatsMs = now;
    printStatistics(now);
  }
}
