// Device-only file: skipped by the native unit-test build (pio test -e native).
#ifdef ARDUINO

#include "outlet_probe.h"

#include <Arduino.h>
#include <OneWireNg_CurrentPlatform.h>

namespace {

// DS18B20 datasheet. Skip ROM (0xCC) is sent by OneWireNg::addressAll().
constexpr uint8_t kCmdConvertT = 0x44;
constexpr uint8_t kCmdReadScratchpad = 0xBE;
constexpr uint8_t kCmdReadPowerSupply = 0xB4;

constexpr uint8_t kDs18b20Family = 0x28;
// Ends the search even if a noisy bus keeps inventing devices.
constexpr unsigned kMaxListedDevices = 8;

}  // namespace

void OutletProbe::begin() {
  // No internal pull-up, on purpose: the probe needs the external 4.7 kOhm. The
  // weak internal one could make a missing resistor look fine on the desk and
  // fail later. Built here, not as a global: it drives the pin at once.
  static OneWireNg_CurrentPlatform bus(kOutletProbePin, false);
  bus_ = &bus;
}

void OutletProbe::noteNotConnected() {
  notConnected_ = true;
  hasValue_ = false;  // a value from before must not look current later
  counters_.consecutiveFailures = 0;
  counters_.noPresence++;
}

void OutletProbe::update(uint32_t nowMs) {
  if (bus_ == nullptr) return;

  if (!converting_) {
    if (!startNow_ && nowMs - cycleStartMs_ < kProbeReadIntervalMs) return;
    startNow_ = false;
    cycleStartMs_ = nowMs;
    // Reset, then Skip ROM: valid because there is only one probe.
    if (bus_->addressAll() != OneWireNg::EC_SUCCESS) {
      noteNotConnected();
      return;
    }
    notConnected_ = false;
    bus_->writeByte(kCmdConvertT);
    converting_ = true;
    return;
  }

  if (nowMs - cycleStartMs_ < kProbeConversionWaitMs) return;
  converting_ = false;
  if (bus_->addressAll() != OneWireNg::EC_SUCCESS) {
    noteNotConnected();
    return;
  }
  uint8_t scratchpad[kScratchpadSize];
  bus_->writeByte(kCmdReadScratchpad);
  bus_->readBytes(scratchpad, kScratchpadSize);

  const ScratchpadReading reading = decodeScratchpad(scratchpad);
  lastResult_ = reading.result;
  if (reading.result == ProbeResult::Ok) {
    temperatureC_ = reading.temperatureC;
    lastGoodMs_ = nowMs;
    hasValue_ = true;
    counters_.consecutiveFailures = 0;
    counters_.good++;
    return;
  }
  counters_.failed[static_cast<size_t>(reading.result)]++;
  if (counters_.consecutiveFailures < UINT32_MAX) counters_.consecutiveFailures++;
}

ProbeStatus OutletProbe::status() const {
  if (notConnected_) return ProbeStatus::NotConnected;
  if (counters_.consecutiveFailures >= kProbeErrorFailureCount) return ProbeStatus::Error;
  return hasValue_ ? ProbeStatus::Ok : ProbeStatus::Waiting;
}

void OutletProbe::scan(Print &out) {
  if (bus_ == nullptr) return;
  converting_ = false;
  startNow_ = true;

  out.printf("1-Wire search on GPIO%u:\n", kOutletProbePin);
  OneWireNg::Id id;
  unsigned found = 0;
  bool otherFamily = false;
  OneWireNg::ErrorCode error = OneWireNg::EC_SUCCESS;

  bus_->searchReset();
  while (found < kMaxListedDevices) {
    error = bus_->search(id);
    if (error != OneWireNg::EC_MORE) break;
    found++;
    out.print("  ROM ID ");
    for (const uint8_t byte : id) out.printf("%02X", byte);
    out.printf(", family code 0x%02X%s\n", id[0],
               id[0] == kDs18b20Family ? " (DS18B20)" : "");
    if (id[0] != kDs18b20Family) otherFamily = true;
  }

  if (error == OneWireNg::EC_BUS_ERROR) {
    out.println("  WARNING: bus error. Check the DATA wire and the 4.7 kOhm pull-up.");
  } else if (error == OneWireNg::EC_CRC_ERROR) {
    out.println("  WARNING: CRC error in a ROM ID. Check the wiring.");
  }
  if (found == 0) {
    out.println("  WARNING: 0 devices found. Without a probe this is normal.");
    return;
  }
  out.printf("  %u device(s) found\n", found);
  if (found > 1) {
    out.println("  WARNING: more than 1 device. Skip ROM is only valid with one: keep one probe.");
  }
  if (otherFamily) {
    out.println("  WARNING: a device is not a DS18B20 (family code 0x28).");
  }

  if (bus_->addressAll() != OneWireNg::EC_SUCCESS) {
    out.println("  WARNING: no answer when asking about the power supply.");
    return;
  }
  bus_->writeByte(kCmdReadPowerSupply);
  // A parasite-powered probe pulls the bus LOW in the next read slot.
  out.println(bus_->readBit() != 0
                  ? "  external power"
                  : "  PARASITE power: check that the red VCC wire goes to 3V3");
}

#endif  // ARDUINO
