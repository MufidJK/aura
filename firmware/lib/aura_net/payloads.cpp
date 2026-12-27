#include "payloads.h"

#include <ArduinoJson.h>

#include "reason.h"

namespace {

constexpr int kSchemaVersion = 1;  // "v"

// Writes the document into out, only if all of it fits.
bool finish(const JsonDocument &doc, char *out, size_t size) {
  if (out == nullptr || size == 0) return false;
  out[0] = '\0';
  if (doc.overflowed()) return false;
  if (measureJson(doc) >= size) return false;
  serializeJson(doc, out, size);
  return true;
}

void setTs(JsonDocument &doc, const Timestamp &ts) {
  if (ts.valid) {
    doc["ts"] = ts.unixSeconds;
  } else {
    doc["ts"] = nullptr;
  }
}

// A text, or null for nullptr. Takes the member proxy itself (doc["key"]), not a
// JsonVariant: a JsonVariant made from the proxy of a missing key is unbound, so
// set() on it would silently add nothing.
template <typename Target>
void setText(Target target, const char *text) {
  if (text != nullptr) {
    target.set(text);
  } else {
    target.set(nullptr);
  }
}

double fromTenths(int32_t tenths) { return static_cast<double>(tenths) / 10.0; }

const char *radarTargetText(RadarTarget target) {
  switch (target) {
    case RadarTarget::None:   return "none";
    case RadarTarget::Moving: return "moving";
    case RadarTarget::Still:  return "still";
    case RadarTarget::Both:   return "both";
  }
  return nullptr;
}

// target, moving_cm, and still_cm, the same in telemetry (in "radar") and in radar/live.
// A distance is sent only when the target has that part; all three are null when !ok.
void setRadarTarget(JsonObject object, bool ok, RadarTarget target, uint16_t movingCm,
                    uint16_t stillCm) {
  const bool movingShown = ok && (target == RadarTarget::Moving || target == RadarTarget::Both);
  const bool stillShown = ok && (target == RadarTarget::Still || target == RadarTarget::Both);
  setText(object["target"], ok ? radarTargetText(target) : nullptr);
  if (movingShown) {
    object["moving_cm"] = movingCm;
  } else {
    object["moving_cm"] = nullptr;
  }
  if (stillShown) {
    object["still_cm"] = stillCm;
  } else {
    object["still_cm"] = nullptr;
  }
}

// lux and lux_ok, the same in telemetry and in radar/live.
void setLux(JsonDocument &doc, bool ok, int32_t tenths) {
  if (ok) {
    doc["lux"] = fromTenths(tenths);
  } else {
    doc["lux"] = nullptr;
  }
  doc["lux_ok"] = ok;
}

// A list with one number per radar zone, or null when !ok.
void setZones(JsonDocument &doc, const char *key, bool ok,
              const uint8_t (&values)[kRadarZoneCount]) {
  if (!ok) {
    doc[key] = nullptr;
    return;
  }
  JsonArray list = doc[key].to<JsonArray>();
  for (const uint8_t value : values) list.add(value);
}

// The words of PresenceState in SCHEMA.md, or nullptr for a value outside the four.
const char *presenceText(PresenceState state) {
  switch (state) {
    case PresenceState::Unknown:
    case PresenceState::Occupied:
    case PresenceState::Leaving:
    case PresenceState::Empty:    return presenceStateText(state);
  }
  return nullptr;
}

const char *powerText(AcPowerState power) {
  switch (power) {
    case AcPowerState::Off:
    case AcPowerState::On:      return acPowerStateText(power);
    case AcPowerState::Unknown: break;
  }
  return "unknown";
}

const char *eventTypeText(EventType type) {
  switch (type) {
    case EventType::Boot:        return "boot";
    case EventType::AutoOff:     return "auto_off";
    case EventType::RemoteSeen:  return "remote_seen";
    case EventType::CmdRefused:  return "cmd_refused";
    case EventType::SensorError: return "sensor_error";
    case EventType::SensorOk:    return "sensor_ok";
  }
  return nullptr;
}

}  // namespace

bool buildStatus(const DeviceStatusData &data, char *out, size_t size) {
  JsonDocument doc;
  doc["v"] = kSchemaVersion;
  doc["online"] = true;
  setText(doc["fw"], data.firmware);
  setTs(doc, data.ts);
  return finish(doc, out, size);
}

bool buildTelemetry(const TelemetryData &data, char *out, size_t size) {
  JsonDocument doc;
  doc["v"] = kSchemaVersion;
  setTs(doc, data.ts);

  if (data.tempOk) {
    doc["temp_c"] = fromTenths(data.tempTenthsC);
    doc["humidity_pct"] = data.humidityPct;
  } else {
    doc["temp_c"] = nullptr;
    doc["humidity_pct"] = nullptr;
  }
  setText(doc["temp_sensor"], data.tempSensor);
  doc["temp_ok"] = data.tempOk;

  setLux(doc, data.luxOk, data.luxTenths);

  if (data.outletOk) {
    doc["outlet_temp_c"] = fromTenths(data.outletTenthsC);
  } else {
    doc["outlet_temp_c"] = nullptr;
  }
  doc["outlet_ok"] = data.outletOk;

  setText(doc["presence"], presenceText(data.presence));

  JsonObject radar = doc["radar"].to<JsonObject>();
  setRadarTarget(radar, data.radarOk, data.radarTarget, data.radarMovingCm, data.radarStillCm);
  radar["ok"] = data.radarOk;

  return finish(doc, out, size);
}

bool buildState(const StateData &data, char *out, size_t size) {
  JsonDocument doc;
  doc["v"] = kSchemaVersion;
  setTs(doc, data.ts);

  JsonObject ac = doc["ac"].to<JsonObject>();
  ac["power"] = powerText(data.power);
  ac["mode"] = nullptr;        // learned codes only in this version
  ac["setpoint_c"] = nullptr;  // idem
  ac["fan"] = nullptr;         // idem
  setText(ac["source"], data.source);
  ac["confirmed"] = false;     // nothing confirms the state yet

  doc["compressor_wait_s"] = data.compressorWaitS;

  JsonObject automation = doc["automation"].to<JsonObject>();
  automation["empty_off"] = data.emptyOff;
  automation["empty_timeout_s"] = data.emptyTimeoutS;

  doc["quiet_mode"] = data.quietMode;
  return finish(doc, out, size);
}

bool buildEvent(const EventData &data, char *out, size_t size) {
  const char *type = eventTypeText(data.type);
  if (type == nullptr) {
    if (out != nullptr && size > 0) out[0] = '\0';
    return false;
  }

  JsonDocument doc;
  doc["v"] = kSchemaVersion;
  setTs(doc, data.ts);
  doc["type"] = type;

  JsonObject detail = doc["detail"].to<JsonObject>();
  switch (data.type) {
    case EventType::Boot:
      setText(detail["reset_reason"], data.resetReason);
      break;
    case EventType::AutoOff:
      detail["empty_for_s"] = data.emptyForS;
      break;
    case EventType::RemoteSeen:
      setText(detail["power"], data.power);
      break;
    case EventType::CmdRefused:
      setText(detail["reason"], data.reason != nullptr ? data.reason : kReasonInvalid);
      if (data.source != nullptr) detail["source"] = data.source;
      if (data.id != nullptr) detail["id"] = data.id;
      if (data.retryAfterS > 0) detail["retry_after_s"] = data.retryAfterS;
      if (data.field != nullptr) detail["field"] = data.field;
      break;
    case EventType::SensorError:
    case EventType::SensorOk:
      setText(detail["sensor"], data.sensor);
      break;
  }
  return finish(doc, out, size);
}

bool buildResult(const ResultData &data, char *out, size_t size) {
  if (data.id == nullptr || data.id[0] == '\0') {
    if (out != nullptr && size > 0) out[0] = '\0';
    return false;
  }
  JsonDocument doc;
  doc["v"] = kSchemaVersion;
  doc["id"] = data.id;
  doc["ok"] = data.ok;
  if (!data.ok) {
    doc["reason"] = data.reason != nullptr ? data.reason : kReasonInvalid;
    if (data.retryAfterS > 0) doc["retry_after_s"] = data.retryAfterS;
  }
  return finish(doc, out, size);
}

bool buildConfigCurrent(const ConfigCurrentData &data, char *out, size_t size) {
  JsonDocument doc;
  doc["v"] = kSchemaVersion;
  doc["empty_off"] = data.emptyOff;
  doc["empty_timeout_s"] = data.emptyTimeoutS;
  doc["quiet_mode"] = data.quietMode;
  JsonArray ignored = doc["ignored"].to<JsonArray>();
  if (data.ignoredScreenOffWhenDark) ignored.add("screen_off_when_dark");
  if (data.ignoredSchedules) ignored.add("schedules");
  return finish(doc, out, size);
}

bool buildRadarLive(const RadarLiveData &data, char *out, size_t size) {
  JsonDocument doc;
  doc["v"] = kSchemaVersion;
  setTs(doc, data.ts);
  doc["ok"] = data.radarOk;
  setRadarTarget(doc.as<JsonObject>(), data.radarOk, data.radarTarget, data.radarMovingCm,
                 data.radarStillCm);
  const bool energiesShown = data.radarOk && data.energiesOk;
  setZones(doc, "move_energy", energiesShown, data.moveEnergy);
  setZones(doc, "still_energy", energiesShown, data.stillEnergy);
  setLux(doc, data.luxOk, data.luxTenths);
  return finish(doc, out, size);
}

bool buildRadarSetup(const RadarSetupData &data, char *out, size_t size) {
  JsonDocument doc;
  doc["v"] = kSchemaVersion;
  doc["ok"] = data.ok;
  if (data.ok) {
    doc["max_move_zone"] = data.maxMoveZone;
    doc["max_still_zone"] = data.maxStillZone;
  } else {
    doc["max_move_zone"] = nullptr;
    doc["max_still_zone"] = nullptr;
  }
  setZones(doc, "move_limits", data.ok, data.moveLimits);
  setZones(doc, "still_limits", data.ok, data.stillLimits);
  if (data.ok) {
    doc["unoccupied_s"] = data.unoccupiedS;
  } else {
    doc["unoccupied_s"] = nullptr;
  }
  return finish(doc, out, size);
}

bool buildCooling(const CoolingData &data, char *out, size_t size) {
  JsonDocument doc;
  doc["v"] = kSchemaVersion;
  if (data.onTs.valid) {
    doc["on_ts"] = data.onTs.unixSeconds;
  } else {
    doc["on_ts"] = nullptr;
  }
  doc["step_min"] = kCoolingStepMinutes;
  JsonArray sessions = doc["sessions"].to<JsonArray>();
  for (size_t i = 0; i < data.history.count && i < kCoolingSessionsKept; i++) {
    const int16_t(&tenths)[kCoolingPoints] = data.history.sessions[i].tenthsC;
    size_t length = kCoolingPoints;
    while (length > 0 && tenths[length - 1] == kNoTemperature) length--;
    JsonArray temperatures = sessions.add<JsonArray>();
    for (size_t k = 0; k < length; k++) {
      if (tenths[k] == kNoTemperature) {
        temperatures.add(nullptr);
      } else {
        temperatures.add(fromTenths(tenths[k]));
      }
    }
  }
  return finish(doc, out, size);
}
