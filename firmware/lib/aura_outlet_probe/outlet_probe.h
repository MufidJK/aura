// Optional DS18B20 probe at the AC air outlet (PRD FR-16; ARCHITECTURE.md,
// sensors/outlet_probe). A missing or failed probe is not an error for the rest
// of the device.
//
// It never waits for a conversion (PRD NFR-03): update() sends "convert", returns,
// and reads the value on a later call. The only 1-Wire commands sent are Search
// ROM, Skip ROM (0xCC), Convert T (0x44), Read Scratchpad (0xBE), and Read Power
// Supply (0xB4). Nothing that changes the probe's settings or EEPROM.

#pragma once

#include <Print.h>
#include <stdint.h>

#include "ds18b20_scratchpad.h"

class OneWireNg;

constexpr uint8_t kOutletProbePin = 7;  // ARCHITECTURE.md, section 4

// Proposed (to be confirmed by the team).
constexpr uint32_t kProbeReadIntervalMs = 5000;
// The datasheet allows up to 750 ms for a 12-bit conversion; plus a margin.
constexpr uint32_t kProbeConversionWaitMs = 800;
// Failed reads in a row before the status is Error, the same count as for the
// room sensor (kSensorErrorFailureCount in lib/aura_temperature/).
constexpr uint32_t kProbeErrorFailureCount = 3;

enum class ProbeStatus : uint8_t {
  Waiting,       // no result yet
  NotConnected,  // no presence pulse
  Ok,
  Error,
};

struct ProbeCounters {
  uint32_t good;
  uint32_t noPresence;                 // cycles without a presence pulse
  uint32_t failed[kProbeResultCount];  // by ProbeResult; [Ok] stays 0
  uint32_t consecutiveFailures;
};

class OutletProbe {
 public:
  // Sets up GPIO7. Needs the external 4.7 kOhm pull-up.
  void begin();

  // Call on every loop. A call that talks to the probe blocks for the 1-Wire
  // time slots only: about 2 ms to start a conversion and about 7 ms to read the
  // result, so about 9 ms per read cycle and at most about 7 ms in one call.
  void update(uint32_t nowMs);

  // Lists the devices on the bus and how the probe is powered. Blocks for about
  // 15 ms per device. A conversion in progress is dropped and started again.
  void scan(Print &out);

  ProbeStatus status() const;
  // The last good value and its age, when status() is Ok.
  float temperatureC() const { return temperatureC_; }
  uint32_t ageMs(uint32_t nowMs) const { return nowMs - lastGoodMs_; }
  const ProbeCounters &counters() const { return counters_; }
  // The reason of the last read that answered.
  ProbeResult lastResult() const { return lastResult_; }

 private:
  void noteNotConnected();

  OneWireNg *bus_ = nullptr;
  bool converting_ = false;
  bool startNow_ = true;  // do not wait for the interval
  uint32_t cycleStartMs_ = 0;

  bool notConnected_ = false;
  bool hasValue_ = false;
  float temperatureC_ = 0;
  uint32_t lastGoodMs_ = 0;
  ProbeResult lastResult_ = ProbeResult::Ok;
  ProbeCounters counters_ = {};
};
