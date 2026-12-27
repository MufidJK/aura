// The JSON messages the device publishes (SCHEMA.md v0.4): status, telemetry, state,
// event, cmd/result, config/current, radar/live, radar/setup, and cooling. Plain C++ with
// no Arduino headers (it uses ArduinoJson, which is header-only), so it can be unit-tested
// on a computer.
//
// Every builder takes plain values and writes the JSON into a buffer of the caller.
// Rules, all from SCHEMA.md section 1:
//   - every message has "v": 1
//   - "ts" is Unix time in seconds (UTC), and null when the clock is not set
//   - a value that is not available is null and its ok flag is false: a builder never
//     invents a value, and it ignores the number it is given when the ok flag is false
// A builder returns false, and writes an empty string when the buffer has room for at
// least one byte, if the buffer is too small for the whole message (the message is
// never cut), the buffer is nullptr, or a required field is missing.

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "ac_types.h"
#include "cooling_history.h"
#include "presence.h"

// Large enough for the largest message (a telemetry message is about 260 bytes).
constexpr size_t kPayloadBufferSize = 512;

// The Last Will of the status topic (SCHEMA.md section 3.1).
constexpr char kStatusOfflinePayload[] = "{\"v\":1,\"online\":false}";

struct Timestamp {
  bool valid;  // false: the clock is not set, "ts" is null
  uint32_t unixSeconds;
};

// --- status (retained) ---

struct DeviceStatusData {
  const char *firmware;  // "fw"; null in the message if nullptr
  Timestamp ts;
};
// {"v":1,"online":true,"fw":"0.1.0","ts":1798790400}
bool buildStatus(const DeviceStatusData &data, char *out, size_t size);

// --- telemetry ---

// The radar's target state. The numbers are those of the radar (RadarReport::targetState).
enum class RadarTarget : uint8_t { None = 0, Moving = 1, Still = 2, Both = 3 };

struct TelemetryData {
  Timestamp ts;

  bool tempOk;             // false: temp_c and humidity_pct are null
  int32_t tempTenthsC;     // tenths of a degree
  int32_t humidityPct;
  const char *tempSensor;  // "dht22" or "sht31"; null in the message if nullptr

  bool luxOk;
  int32_t luxTenths;       // tenths of a lux

  bool outletOk;           // the DS18B20 probe is optional
  int32_t outletTenthsC;

  PresenceState presence;  // null in the message for a value outside the four states

  // radarOk false: target, moving_cm, and still_cm are null. Otherwise moving_cm is
  // sent only for Moving and Both, and still_cm only for Still and Both.
  bool radarOk;
  RadarTarget radarTarget;
  uint16_t radarMovingCm;
  uint16_t radarStillCm;
};
bool buildTelemetry(const TelemetryData &data, char *out, size_t size);

// --- state (retained) ---

struct StateData {
  Timestamp ts;
  AcPowerState power;       // "unknown" for a value outside the three
  // ac.source: "app", "local", "button", "automation", "remote" (SCHEMA.md); nullptr
  // when nothing has changed the AC since boot. A static or caller-owned text.
  const char *source;
  uint32_t compressorWaitS;
  bool emptyOff;
  uint32_t emptyTimeoutS;
  bool quietMode;
};
// ac.mode, ac.setpoint_c, and ac.fan are always null in this version (learned codes
// only), and ac.confirmed is always false (no confirmation from the outlet probe yet).
bool buildState(const StateData &data, char *out, size_t size);

// --- event ---

enum class EventType : uint8_t {
  Boot,         // detail.reset_reason
  AutoOff,      // detail.empty_for_s
  RemoteSeen,   // detail.power ("on" or "off")
  CmdRefused,   // detail.reason, source, id, retry_after_s, field
  SensorError,  // detail.sensor
  SensorOk,     // detail.sensor
};

struct EventData {
  Timestamp ts;
  EventType type;
  const char *resetReason;  // Boot
  uint32_t emptyForS;       // AutoOff
  const char *power;        // RemoteSeen
  const char *reason;       // CmdRefused: a reason of reason.h
  const char *source;       // CmdRefused: optional, schemaSource()
  const char *id;           // CmdRefused: optional, the id of a network command
  uint32_t retryAfterS;     // CmdRefused: optional, 0 = not sent
  const char *field;        // CmdRefused: optional, the field of a refused config
  const char *sensor;       // SensorError, SensorOk: "room", "light", "radar", "clock"
};
// Optional fields that are nullptr (or 0 for retryAfterS) are left out. A type outside
// the list is not built.
bool buildEvent(const EventData &data, char *out, size_t size);

// --- cmd/result ---

struct ResultData {
  const char *id;  // required: the id of the command; not built without it
  bool ok;
  const char *reason;     // when !ok; "invalid" if nullptr; not sent when ok
  uint32_t retryAfterS;   // when !ok: sent only if above 0; not sent when ok
};
bool buildResult(const ResultData &data, char *out, size_t size);

// --- config/current (retained) ---

struct ConfigCurrentData {
  bool emptyOff;
  uint32_t emptyTimeoutS;
  bool quietMode;
  // Fields of the last `config` that this version ignores: reported in "ignored".
  bool ignoredScreenOffWhenDark;
  bool ignoredSchedules;
};
bool buildConfigCurrent(const ConfigCurrentData &data, char *out, size_t size);

// --- radar/live ---

// The zones 0 to 8 of the radar: every list of the two radar messages has 9 numbers.
constexpr size_t kRadarZoneCount = 9;

struct RadarLiveData {
  Timestamp ts;

  // As in TelemetryData.
  bool radarOk;
  RadarTarget radarTarget;
  uint16_t radarMovingCm;
  uint16_t radarStillCm;

  // The energy (0 to 100) of each zone. energiesOk false (the last report of the radar
  // had none): both lists are null. They are null too when radarOk is false.
  bool energiesOk;
  uint8_t moveEnergy[kRadarZoneCount];
  uint8_t stillEnergy[kRadarZoneCount];

  bool luxOk;
  int32_t luxTenths;       // tenths of a lux
};
bool buildRadarLive(const RadarLiveData &data, char *out, size_t size);

// --- radar/setup (retained) ---

// What the radar said about its own settings when the device started.
struct RadarSetupData {
  bool ok;                 // false: the radar did not answer, every other field is null
  uint8_t maxMoveZone;
  uint8_t maxStillZone;
  uint8_t moveLimits[kRadarZoneCount];
  uint8_t stillLimits[kRadarZoneCount];
  uint16_t unoccupiedS;
};
bool buildRadarSetup(const RadarSetupData &data, char *out, size_t size);

// --- cooling (retained) ---

struct CoolingData {
  // When the AC of the session that is running now turned on. Not valid: no session is
  // running, or the clock is not set.
  Timestamp onTs;
  CoolingHistory history;
};
// {"v":1,"on_ts":1798790400,"step_min":5,"sessions":[[31.6,31.0,null, ...], ...]}
// A session that ended early is sent without the missing temperatures at its end.
bool buildCooling(const CoolingData &data, char *out, size_t size);
