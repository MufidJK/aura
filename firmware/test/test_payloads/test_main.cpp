// Unit tests of the MQTT payloads of the device (lib/aura_net/payloads). Run on the
// computer: pio test -e native
//
// SCHEMA.md v0.4: status, telemetry, state, event, cmd/result, config/current,
// radar/live, radar/setup, cooling. Most messages are compared with the SCHEMA example AFTER
// PARSING (ArduinoJson compares objects without regard to key order), so the exact
// order of keys does not matter. The two radar messages, and one telemetry message, are
// compared as text.
// Other rules pinned here: "v" is 1, `ts` is null when the clock is not set, a value
// that is missing is null with its ok flag false (never a made-up value), and a
// buffer that is too small gives false.

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <ArduinoJson.h>
#include <unity.h>

#include "ac_types.h"
#include "payloads.h"
#include "presence.h"

extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

namespace {

constexpr Timestamp kClockSet = {true, 1798790400};
constexpr Timestamp kClockNotSet = {false, 0};

// The actual text is the failure message, so a failing test shows what was built.
void assertJson(const char *expected, const char *actual) {
  JsonDocument want;
  JsonDocument got;
  TEST_ASSERT_TRUE_MESSAGE(deserializeJson(want, expected) == DeserializationError::Ok,
                           "the expected text in the test is not valid JSON");
  TEST_ASSERT_TRUE_MESSAGE(deserializeJson(got, actual) == DeserializationError::Ok, actual);
  TEST_ASSERT_TRUE_MESSAGE(want.as<JsonVariantConst>() == got.as<JsonVariantConst>(), actual);
}

// Parses the output of a builder for tests that look at single fields.
struct Built {
  char text[kPayloadBufferSize];
  JsonDocument doc;
};

void parseInto(Built &built) {
  TEST_ASSERT_TRUE(deserializeJson(built.doc, built.text) == DeserializationError::Ok);
}

TelemetryData schemaTelemetry() {
  TelemetryData data = {};
  data.ts = kClockSet;
  data.tempOk = true;
  data.tempTenthsC = 295;
  data.humidityPct = 78;
  data.tempSensor = "dht22";
  data.luxOk = true;
  data.luxTenths = 1200;
  data.outletOk = false;
  data.presence = PresenceState::Occupied;
  data.radarOk = true;
  data.radarTarget = RadarTarget::Still;
  data.radarMovingCm = 0;
  data.radarStillCm = 180;
  return data;
}

StateData schemaState() {
  StateData data = {};
  data.ts = kClockSet;
  data.power = AcPowerState::On;
  data.source = "button";
  data.compressorWaitS = 0;
  data.emptyOff = true;
  data.emptyTimeoutS = 900;
  data.quietMode = false;
  return data;
}

RadarLiveData schemaRadarLive() {
  RadarLiveData data = {};
  data.ts = kClockSet;
  data.radarOk = true;
  data.radarTarget = RadarTarget::Still;
  data.radarMovingCm = 0;
  data.radarStillCm = 180;
  data.energiesOk = true;
  const uint8_t moveEnergy[kRadarZoneCount] = {12, 9, 14, 8, 6, 5, 3, 2, 2};
  const uint8_t stillEnergy[kRadarZoneCount] = {0, 0, 72, 65, 20, 11, 8, 6, 5};
  memcpy(data.moveEnergy, moveEnergy, sizeof(moveEnergy));
  memcpy(data.stillEnergy, stillEnergy, sizeof(stillEnergy));
  data.luxOk = true;
  data.luxTenths = 1200;
  return data;
}

RadarSetupData schemaRadarSetup() {
  RadarSetupData data = {};
  data.ok = true;
  data.maxMoveZone = 8;
  data.maxStillZone = 8;
  const uint8_t moveLimits[kRadarZoneCount] = {50, 50, 40, 30, 20, 15, 15, 15, 15};
  const uint8_t stillLimits[kRadarZoneCount] = {0, 0, 40, 40, 30, 30, 20, 20, 20};
  memcpy(data.moveLimits, moveLimits, sizeof(moveLimits));
  memcpy(data.stillLimits, stillLimits, sizeof(stillLimits));
  data.unoccupiedS = 5;
  return data;
}

}  // namespace

// --- Constants ----------------------------------------------------------------------

void test_the_buffer_size_is_512_bytes() {
  TEST_ASSERT_EQUAL_UINT32(512, kPayloadBufferSize);
}

void test_the_last_will_is_the_offline_status() {
  assertJson("{\"v\":1,\"online\":false}", kStatusOfflinePayload);
}

// --- status -------------------------------------------------------------------------

void test_status_online_is_the_schema_example() {
  char out[kPayloadBufferSize];
  DeviceStatusData data = {"0.1.0", kClockSet};
  TEST_ASSERT_TRUE(buildStatus(data, out, sizeof(out)));
  assertJson("{ \"v\": 1, \"online\": true, \"fw\": \"0.1.0\", \"ts\": 1798790400 }", out);
}

void test_status_ts_is_null_when_the_clock_is_not_set() {
  char out[kPayloadBufferSize];
  DeviceStatusData data = {"0.1.0", kClockNotSet};
  TEST_ASSERT_TRUE(buildStatus(data, out, sizeof(out)));
  assertJson("{\"v\":1,\"online\":true,\"fw\":\"0.1.0\",\"ts\":null}", out);
}

void test_status_without_a_firmware_text_has_a_null_fw() {
  char out[kPayloadBufferSize];
  DeviceStatusData data = {nullptr, kClockSet};
  TEST_ASSERT_TRUE(buildStatus(data, out, sizeof(out)));
  assertJson("{\"v\":1,\"online\":true,\"fw\":null,\"ts\":1798790400}", out);
}

// --- telemetry ----------------------------------------------------------------------

void test_telemetry_is_the_schema_example() {
  char out[kPayloadBufferSize];
  TEST_ASSERT_TRUE(buildTelemetry(schemaTelemetry(), out, sizeof(out)));
  assertJson(
      "{ \"v\": 1, \"ts\": 1798790400, \"temp_c\": 29.5, \"humidity_pct\": 78, "
      "\"temp_sensor\": \"dht22\", \"temp_ok\": true, \"lux\": 120, \"lux_ok\": true, "
      "\"outlet_temp_c\": null, \"outlet_ok\": false, \"presence\": \"occupied\", "
      "\"radar\": { \"target\": \"still\", \"moving_cm\": null, \"still_cm\": 180, \"ok\": true } }",
      out);
}

void test_the_telemetry_text_is_pinned_with_its_key_order() {
  char out[kPayloadBufferSize];
  TelemetryData data = schemaTelemetry();
  TEST_ASSERT_TRUE(buildTelemetry(data, out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING(
      "{\"v\":1,\"ts\":1798790400,\"temp_c\":29.5,\"humidity_pct\":78,"
      "\"temp_sensor\":\"dht22\",\"temp_ok\":true,\"lux\":120,\"lux_ok\":true,"
      "\"outlet_temp_c\":null,\"outlet_ok\":false,\"presence\":\"occupied\","
      "\"radar\":{\"target\":\"still\",\"moving_cm\":null,\"still_cm\":180,"
      "\"ok\":true}}",
      out);
}

void test_telemetry_ts_is_null_when_the_clock_is_not_set() {
  char out[kPayloadBufferSize];
  TelemetryData data = schemaTelemetry();
  data.ts = kClockNotSet;
  TEST_ASSERT_TRUE(buildTelemetry(data, out, sizeof(out)));
  Built built;
  strcpy(built.text, out);
  parseInto(built);
  TEST_ASSERT_TRUE(built.doc["ts"].isNull());
  TEST_ASSERT_TRUE(built.doc["temp_ok"].as<bool>());
}

void test_a_room_sensor_in_error_gives_null_temperature_and_humidity_and_ok_false() {
  char out[kPayloadBufferSize];
  TelemetryData data = schemaTelemetry();
  data.tempOk = false;
  data.tempTenthsC = 999;  // must not be sent
  data.humidityPct = 99;   // must not be sent
  TEST_ASSERT_TRUE(buildTelemetry(data, out, sizeof(out)));
  Built built;
  strcpy(built.text, out);
  parseInto(built);
  TEST_ASSERT_TRUE(built.doc["temp_c"].isNull());
  TEST_ASSERT_TRUE(built.doc["humidity_pct"].isNull());
  TEST_ASSERT_FALSE(built.doc["temp_ok"].as<bool>());
  TEST_ASSERT_TRUE(built.doc["temp_ok"].is<bool>());
  TEST_ASSERT_EQUAL_STRING("dht22", built.doc["temp_sensor"].as<const char *>());
}

void test_a_light_sensor_in_error_gives_null_lux_and_ok_false() {
  char out[kPayloadBufferSize];
  TelemetryData data = schemaTelemetry();
  data.luxOk = false;
  data.luxTenths = 5000;
  TEST_ASSERT_TRUE(buildTelemetry(data, out, sizeof(out)));
  Built built;
  strcpy(built.text, out);
  parseInto(built);
  TEST_ASSERT_TRUE(built.doc["lux"].isNull());
  TEST_ASSERT_FALSE(built.doc["lux_ok"].as<bool>());
  TEST_ASSERT_TRUE(built.doc["lux_ok"].is<bool>());
}

void test_the_outlet_probe_value_is_sent_when_it_is_ok() {
  char out[kPayloadBufferSize];
  TelemetryData data = schemaTelemetry();
  data.outletOk = true;
  data.outletTenthsC = 123;
  TEST_ASSERT_TRUE(buildTelemetry(data, out, sizeof(out)));
  Built built;
  strcpy(built.text, out);
  parseInto(built);
  TEST_ASSERT_TRUE(built.doc["outlet_ok"].as<bool>());
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 12.3f, built.doc["outlet_temp_c"].as<float>());
}

void test_temperature_is_sent_with_one_decimal_from_tenths() {
  char out[kPayloadBufferSize];
  TelemetryData data = schemaTelemetry();
  const int32_t tenths[] = {295, 287, 201, -25, 0, 999};
  const float expected[] = {29.5f, 28.7f, 20.1f, -2.5f, 0.0f, 99.9f};
  for (size_t i = 0; i < sizeof(tenths) / sizeof(tenths[0]); i++) {
    data.tempTenthsC = tenths[i];
    TEST_ASSERT_TRUE(buildTelemetry(data, out, sizeof(out)));
    Built built;
    strcpy(built.text, out);
    parseInto(built);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, expected[i], built.doc["temp_c"].as<float>());
  }
}

void test_lux_is_sent_from_tenths_of_a_lux() {
  char out[kPayloadBufferSize];
  TelemetryData data = schemaTelemetry();
  data.luxTenths = 34;  // 3.4 lux
  TEST_ASSERT_TRUE(buildTelemetry(data, out, sizeof(out)));
  Built built;
  strcpy(built.text, out);
  parseInto(built);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 3.4f, built.doc["lux"].as<float>());
}

void test_every_presence_state_has_its_schema_word() {
  const PresenceState states[] = {PresenceState::Unknown, PresenceState::Occupied,
                                  PresenceState::Leaving, PresenceState::Empty};
  const char *words[] = {"unknown", "occupied", "leaving", "empty"};
  for (size_t i = 0; i < 4; i++) {
    char out[kPayloadBufferSize];
    TelemetryData data = schemaTelemetry();
    data.presence = states[i];
    TEST_ASSERT_TRUE(buildTelemetry(data, out, sizeof(out)));
    Built built;
    strcpy(built.text, out);
    parseInto(built);
    TEST_ASSERT_EQUAL_STRING(words[i], built.doc["presence"].as<const char *>());
  }
}

void test_an_unknown_presence_value_is_null_not_a_guess() {
  char out[kPayloadBufferSize];
  TelemetryData data = schemaTelemetry();
  data.presence = static_cast<PresenceState>(9);
  TEST_ASSERT_TRUE(buildTelemetry(data, out, sizeof(out)));
  Built built;
  strcpy(built.text, out);
  parseInto(built);
  TEST_ASSERT_TRUE(built.doc["presence"].isNull());
}

void test_radar_target_moving_has_only_the_moving_distance() {
  char out[kPayloadBufferSize];
  TelemetryData data = schemaTelemetry();
  data.radarTarget = RadarTarget::Moving;
  data.radarMovingCm = 75;
  data.radarStillCm = 999;  // not a target of this kind: must not be sent
  TEST_ASSERT_TRUE(buildTelemetry(data, out, sizeof(out)));
  Built built;
  strcpy(built.text, out);
  parseInto(built);
  TEST_ASSERT_EQUAL_STRING("moving", built.doc["radar"]["target"].as<const char *>());
  TEST_ASSERT_EQUAL_INT(75, built.doc["radar"]["moving_cm"].as<int>());
  TEST_ASSERT_TRUE(built.doc["radar"]["still_cm"].isNull());
  TEST_ASSERT_TRUE(built.doc["radar"]["ok"].as<bool>());
}

void test_radar_target_both_has_both_distances() {
  char out[kPayloadBufferSize];
  TelemetryData data = schemaTelemetry();
  data.radarTarget = RadarTarget::Both;
  data.radarMovingCm = 75;
  data.radarStillCm = 120;
  TEST_ASSERT_TRUE(buildTelemetry(data, out, sizeof(out)));
  Built built;
  strcpy(built.text, out);
  parseInto(built);
  TEST_ASSERT_EQUAL_STRING("both", built.doc["radar"]["target"].as<const char *>());
  TEST_ASSERT_EQUAL_INT(75, built.doc["radar"]["moving_cm"].as<int>());
  TEST_ASSERT_EQUAL_INT(120, built.doc["radar"]["still_cm"].as<int>());
}

void test_radar_target_none_has_no_distance() {
  char out[kPayloadBufferSize];
  TelemetryData data = schemaTelemetry();
  data.radarTarget = RadarTarget::None;
  data.radarMovingCm = 75;
  data.radarStillCm = 120;
  TEST_ASSERT_TRUE(buildTelemetry(data, out, sizeof(out)));
  Built built;
  strcpy(built.text, out);
  parseInto(built);
  TEST_ASSERT_EQUAL_STRING("none", built.doc["radar"]["target"].as<const char *>());
  TEST_ASSERT_TRUE(built.doc["radar"]["moving_cm"].isNull());
  TEST_ASSERT_TRUE(built.doc["radar"]["still_cm"].isNull());
  TEST_ASSERT_TRUE(built.doc["radar"]["ok"].as<bool>());
}

void test_a_radar_in_error_has_a_null_target_null_distances_and_ok_false() {
  char out[kPayloadBufferSize];
  TelemetryData data = schemaTelemetry();
  data.radarOk = false;
  TEST_ASSERT_TRUE(buildTelemetry(data, out, sizeof(out)));
  assertJson(
      "{\"v\":1,\"ts\":1798790400,\"temp_c\":29.5,\"humidity_pct\":78,\"temp_sensor\":\"dht22\","
      "\"temp_ok\":true,\"lux\":120,\"lux_ok\":true,\"outlet_temp_c\":null,\"outlet_ok\":false,"
      "\"presence\":\"occupied\",\"radar\":{\"target\":null,\"moving_cm\":null,\"still_cm\":null,"
      "\"ok\":false}}",
      out);
}

void test_telemetry_with_everything_missing_still_is_valid_json_and_never_invents_a_value() {
  char out[kPayloadBufferSize];
  TelemetryData data = {};
  data.ts = kClockNotSet;
  data.tempSensor = nullptr;
  data.presence = PresenceState::Unknown;
  data.radarTarget = RadarTarget::None;
  TEST_ASSERT_TRUE(buildTelemetry(data, out, sizeof(out)));
  assertJson(
      "{\"v\":1,\"ts\":null,\"temp_c\":null,\"humidity_pct\":null,\"temp_sensor\":null,"
      "\"temp_ok\":false,\"lux\":null,\"lux_ok\":false,\"outlet_temp_c\":null,\"outlet_ok\":false,"
      "\"presence\":\"unknown\",\"radar\":{\"target\":null,\"moving_cm\":null,\"still_cm\":null,"
      "\"ok\":false}}",
      out);
}

void test_the_largest_telemetry_fits_the_buffer() {
  char out[kPayloadBufferSize];
  TelemetryData data = schemaTelemetry();
  data.ts = {true, 4294967295u};
  data.tempTenthsC = -99;
  data.humidityPct = 100;
  data.luxTenths = 999999;
  data.outletOk = true;
  data.outletTenthsC = -99;
  data.radarTarget = RadarTarget::Both;
  data.radarMovingCm = 65535;
  data.radarStillCm = 65535;
  data.tempSensor = "sht31";
  TEST_ASSERT_TRUE(buildTelemetry(data, out, sizeof(out)));
  TEST_ASSERT_TRUE(strlen(out) < kPayloadBufferSize);
}

// --- state --------------------------------------------------------------------------

void test_state_is_the_schema_example_with_null_mode_setpoint_and_fan() {
  char out[kPayloadBufferSize];
  TEST_ASSERT_TRUE(buildState(schemaState(), out, sizeof(out)));
  assertJson(
      "{ \"v\": 1, \"ts\": 1798790400, \"ac\": { \"power\": \"on\", \"mode\": null, "
      "\"setpoint_c\": null, \"fan\": null, \"source\": \"button\", \"confirmed\": false }, "
      "\"compressor_wait_s\": 0, \"automation\": { \"empty_off\": true, \"empty_timeout_s\": 900 }, "
      "\"quiet_mode\": false }",
      out);
}

void test_state_power_words_follow_the_schema() {
  const AcPowerState powers[] = {AcPowerState::Unknown, AcPowerState::Off, AcPowerState::On};
  const char *words[] = {"unknown", "off", "on"};
  for (size_t i = 0; i < 3; i++) {
    char out[kPayloadBufferSize];
    StateData data = schemaState();
    data.power = powers[i];
    TEST_ASSERT_TRUE(buildState(data, out, sizeof(out)));
    Built built;
    strcpy(built.text, out);
    parseInto(built);
    TEST_ASSERT_EQUAL_STRING(words[i], built.doc["ac"]["power"].as<const char *>());
  }
}

void test_state_with_an_unknown_power_value_says_unknown() {
  char out[kPayloadBufferSize];
  StateData data = schemaState();
  data.power = static_cast<AcPowerState>(9);
  TEST_ASSERT_TRUE(buildState(data, out, sizeof(out)));
  Built built;
  strcpy(built.text, out);
  parseInto(built);
  TEST_ASSERT_EQUAL_STRING("unknown", built.doc["ac"]["power"].as<const char *>());
}

void test_state_source_is_null_when_nothing_has_changed_the_ac_yet() {
  char out[kPayloadBufferSize];
  StateData data = schemaState();
  data.source = nullptr;
  TEST_ASSERT_TRUE(buildState(data, out, sizeof(out)));
  Built built;
  strcpy(built.text, out);
  parseInto(built);
  TEST_ASSERT_TRUE(built.doc["ac"]["source"].isNull());
}

void test_state_ac_confirmed_is_always_false_in_this_version() {
  char out[kPayloadBufferSize];
  TEST_ASSERT_TRUE(buildState(schemaState(), out, sizeof(out)));
  Built built;
  strcpy(built.text, out);
  parseInto(built);
  TEST_ASSERT_TRUE(built.doc["ac"]["confirmed"].is<bool>());
  TEST_ASSERT_FALSE(built.doc["ac"]["confirmed"].as<bool>());
}

void test_state_shows_the_compressor_wait_and_the_settings() {
  char out[kPayloadBufferSize];
  StateData data = schemaState();
  data.power = AcPowerState::Off;
  data.source = "automation";
  data.compressorWaitS = 95;
  data.emptyOff = false;
  data.emptyTimeoutS = 300;
  data.quietMode = true;
  data.ts = kClockNotSet;
  TEST_ASSERT_TRUE(buildState(data, out, sizeof(out)));
  assertJson(
      "{\"v\":1,\"ts\":null,\"ac\":{\"power\":\"off\",\"mode\":null,\"setpoint_c\":null,"
      "\"fan\":null,\"source\":\"automation\",\"confirmed\":false},\"compressor_wait_s\":95,"
      "\"automation\":{\"empty_off\":false,\"empty_timeout_s\":300},\"quiet_mode\":true}",
      out);
}

// --- event --------------------------------------------------------------------------

void test_event_auto_off_is_the_schema_example() {
  char out[kPayloadBufferSize];
  EventData data = {};
  data.ts = kClockSet;
  data.type = EventType::AutoOff;
  data.emptyForS = 900;
  TEST_ASSERT_TRUE(buildEvent(data, out, sizeof(out)));
  assertJson("{ \"v\": 1, \"ts\": 1798790400, \"type\": \"auto_off\", \"detail\": { \"empty_for_s\": 900 } }",
             out);
}

void test_event_boot_has_the_reset_reason() {
  char out[kPayloadBufferSize];
  EventData data = {};
  data.ts = kClockNotSet;
  data.type = EventType::Boot;
  data.resetReason = "power on";
  TEST_ASSERT_TRUE(buildEvent(data, out, sizeof(out)));
  assertJson("{\"v\":1,\"ts\":null,\"type\":\"boot\",\"detail\":{\"reset_reason\":\"power on\"}}", out);
}

void test_event_remote_seen_has_the_power_that_was_heard() {
  char out[kPayloadBufferSize];
  EventData data = {};
  data.ts = kClockSet;
  data.type = EventType::RemoteSeen;
  data.power = "off";
  TEST_ASSERT_TRUE(buildEvent(data, out, sizeof(out)));
  assertJson("{\"v\":1,\"ts\":1798790400,\"type\":\"remote_seen\",\"detail\":{\"power\":\"off\"}}", out);
}

void test_event_cmd_refused_for_a_network_command_has_reason_source_id_and_retry() {
  char out[kPayloadBufferSize];
  EventData data = {};
  data.ts = kClockSet;
  data.type = EventType::CmdRefused;
  data.reason = "compressor_wait";
  data.source = "app";
  data.id = "c-7f3a";
  data.retryAfterS = 95;
  TEST_ASSERT_TRUE(buildEvent(data, out, sizeof(out)));
  assertJson(
      "{\"v\":1,\"ts\":1798790400,\"type\":\"cmd_refused\",\"detail\":{\"reason\":\"compressor_wait\","
      "\"source\":\"app\",\"id\":\"c-7f3a\",\"retry_after_s\":95}}",
      out);
}

void test_event_cmd_refused_for_the_automation_has_no_id_and_no_retry() {
  char out[kPayloadBufferSize];
  EventData data = {};
  data.ts = kClockSet;
  data.type = EventType::CmdRefused;
  data.reason = "presence_unknown";
  data.source = "automation";
  TEST_ASSERT_TRUE(buildEvent(data, out, sizeof(out)));
  assertJson(
      "{\"v\":1,\"ts\":1798790400,\"type\":\"cmd_refused\",\"detail\":{\"reason\":\"presence_unknown\","
      "\"source\":\"automation\"}}",
      out);
}

void test_event_cmd_refused_for_a_config_names_the_field() {
  char out[kPayloadBufferSize];
  EventData data = {};
  data.ts = kClockSet;
  data.type = EventType::CmdRefused;
  data.reason = "invalid";
  data.source = "app";
  data.field = "empty_timeout_s";
  TEST_ASSERT_TRUE(buildEvent(data, out, sizeof(out)));
  assertJson(
      "{\"v\":1,\"ts\":1798790400,\"type\":\"cmd_refused\",\"detail\":{\"reason\":\"invalid\","
      "\"source\":\"app\",\"field\":\"empty_timeout_s\"}}",
      out);
}

void test_event_sensor_error_and_ok_name_the_sensor() {
  char out[kPayloadBufferSize];
  EventData data = {};
  data.ts = kClockSet;
  data.type = EventType::SensorError;
  data.sensor = "radar";
  TEST_ASSERT_TRUE(buildEvent(data, out, sizeof(out)));
  assertJson("{\"v\":1,\"ts\":1798790400,\"type\":\"sensor_error\",\"detail\":{\"sensor\":\"radar\"}}", out);
  data.type = EventType::SensorOk;
  TEST_ASSERT_TRUE(buildEvent(data, out, sizeof(out)));
  assertJson("{\"v\":1,\"ts\":1798790400,\"type\":\"sensor_ok\",\"detail\":{\"sensor\":\"radar\"}}", out);
}

void test_an_event_type_outside_the_list_is_not_built() {
  char out[kPayloadBufferSize];
  EventData data = {};
  data.type = static_cast<EventType>(99);
  TEST_ASSERT_FALSE(buildEvent(data, out, sizeof(out)));
  TEST_ASSERT_EQUAL_CHAR('\0', out[0]);
}

// --- cmd/result ---------------------------------------------------------------------

void test_result_refused_is_the_schema_example() {
  char out[kPayloadBufferSize];
  ResultData data = {};
  data.id = "c-7f3a";
  data.ok = false;
  data.reason = "compressor_wait";
  data.retryAfterS = 95;
  TEST_ASSERT_TRUE(buildResult(data, out, sizeof(out)));
  assertJson("{ \"v\": 1, \"id\": \"c-7f3a\", \"ok\": false, \"reason\": \"compressor_wait\", \"retry_after_s\": 95 }",
             out);
}

void test_result_ok_has_no_reason_and_no_retry() {
  char out[kPayloadBufferSize];
  ResultData data = {};
  data.id = "c-1";
  data.ok = true;
  data.reason = "ignored when ok";
  data.retryAfterS = 5;
  TEST_ASSERT_TRUE(buildResult(data, out, sizeof(out)));
  assertJson("{\"v\":1,\"id\":\"c-1\",\"ok\":true}", out);
}

void test_result_refused_without_a_wait_has_no_retry_field() {
  char out[kPayloadBufferSize];
  ResultData data = {};
  data.id = "c-2";
  data.ok = false;
  data.reason = "no_code";
  TEST_ASSERT_TRUE(buildResult(data, out, sizeof(out)));
  assertJson("{\"v\":1,\"id\":\"c-2\",\"ok\":false,\"reason\":\"no_code\"}", out);
}

void test_result_without_an_id_is_not_built() {
  char out[kPayloadBufferSize];
  ResultData data = {};
  data.ok = true;
  data.id = nullptr;
  TEST_ASSERT_FALSE(buildResult(data, out, sizeof(out)));
  data.id = "";
  TEST_ASSERT_FALSE(buildResult(data, out, sizeof(out)));
}

void test_result_refused_without_a_reason_says_invalid() {
  char out[kPayloadBufferSize];
  ResultData data = {};
  data.id = "c-3";
  data.ok = false;
  data.reason = nullptr;
  TEST_ASSERT_TRUE(buildResult(data, out, sizeof(out)));
  assertJson("{\"v\":1,\"id\":\"c-3\",\"ok\":false,\"reason\":\"invalid\"}", out);
}

void test_result_echoes_special_characters_of_the_id_as_valid_json() {
  char out[kPayloadBufferSize];
  ResultData data = {};
  data.id = "a\"b\\c\n";
  data.ok = true;
  TEST_ASSERT_TRUE(buildResult(data, out, sizeof(out)));
  JsonDocument doc;
  TEST_ASSERT_TRUE(deserializeJson(doc, out) == DeserializationError::Ok);
  TEST_ASSERT_EQUAL_STRING("a\"b\\c\n", doc["id"].as<const char *>());
}

// --- config/current -----------------------------------------------------------------

void test_config_current_lists_the_settings_in_use() {
  char out[kPayloadBufferSize];
  ConfigCurrentData data = {};
  data.emptyOff = true;
  data.emptyTimeoutS = 900;
  data.quietMode = false;
  TEST_ASSERT_TRUE(buildConfigCurrent(data, out, sizeof(out)));
  assertJson("{\"v\":1,\"empty_off\":true,\"empty_timeout_s\":900,\"quiet_mode\":false,\"ignored\":[]}",
             out);
}

void test_config_current_reports_the_ignored_fields() {
  char out[kPayloadBufferSize];
  ConfigCurrentData data = {};
  data.emptyOff = false;
  data.emptyTimeoutS = 7200;
  data.quietMode = true;
  data.ignoredScreenOffWhenDark = true;
  data.ignoredSchedules = true;
  TEST_ASSERT_TRUE(buildConfigCurrent(data, out, sizeof(out)));
  assertJson(
      "{\"v\":1,\"empty_off\":false,\"empty_timeout_s\":7200,\"quiet_mode\":true,"
      "\"ignored\":[\"screen_off_when_dark\",\"schedules\"]}",
      out);
}

void test_config_current_reports_one_ignored_field() {
  char out[kPayloadBufferSize];
  ConfigCurrentData data = {};
  data.emptyTimeoutS = 900;
  data.ignoredSchedules = true;
  TEST_ASSERT_TRUE(buildConfigCurrent(data, out, sizeof(out)));
  assertJson(
      "{\"v\":1,\"empty_off\":false,\"empty_timeout_s\":900,\"quiet_mode\":false,"
      "\"ignored\":[\"schedules\"]}",
      out);
}

// --- radar/live -------------------------------------------------------------------------

// The messages of this part are compared as text: the keys are in the order of the SCHEMA.

void test_radar_live_is_the_schema_example() {
  char out[kPayloadBufferSize];
  RadarLiveData data = schemaRadarLive();
  TEST_ASSERT_TRUE(buildRadarLive(data, out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING(
      "{\"v\":1,\"ts\":1798790400,\"ok\":true,\"target\":\"still\",\"moving_cm\":null,"
      "\"still_cm\":180,\"move_energy\":[12,9,14,8,6,5,3,2,2],\"still_energy\":[0,0,72,"
      "65,20,11,8,6,5],\"lux\":120,\"lux_ok\":true}",
      out);
}

void test_radar_live_with_a_stale_radar_has_null_values_and_null_energies() {
  char out[kPayloadBufferSize];
  RadarLiveData data = schemaRadarLive();
  data.radarOk = false;
  // Old numbers that must not be sent; energiesOk stays true and must not matter.
  data.radarTarget = RadarTarget::Both;
  data.radarMovingCm = 75;
  data.radarStillCm = 120;
  TEST_ASSERT_TRUE(buildRadarLive(data, out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING(
      "{\"v\":1,\"ts\":1798790400,\"ok\":false,\"target\":null,\"moving_cm\":null,"
      "\"still_cm\":null,\"move_energy\":null,\"still_energy\":null,\"lux\":120,"
      "\"lux_ok\":true}",
      out);
}

void test_radar_live_without_energies_has_both_lists_null() {
  char out[kPayloadBufferSize];
  RadarLiveData data = schemaRadarLive();
  data.energiesOk = false;  // the numbers in the lists must not be sent
  TEST_ASSERT_TRUE(buildRadarLive(data, out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING(
      "{\"v\":1,\"ts\":1798790400,\"ok\":true,\"target\":\"still\",\"moving_cm\":null,"
      "\"still_cm\":180,\"move_energy\":null,\"still_energy\":null,\"lux\":120,"
      "\"lux_ok\":true}",
      out);
}

void test_radar_live_with_a_light_sensor_in_error_has_a_null_lux() {
  char out[kPayloadBufferSize];
  RadarLiveData data = schemaRadarLive();
  data.luxOk = false;
  data.luxTenths = 5000;  // must not be sent
  TEST_ASSERT_TRUE(buildRadarLive(data, out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING(
      "{\"v\":1,\"ts\":1798790400,\"ok\":true,\"target\":\"still\",\"moving_cm\":null,"
      "\"still_cm\":180,\"move_energy\":[12,9,14,8,6,5,3,2,2],\"still_energy\":[0,0,72,"
      "65,20,11,8,6,5],\"lux\":null,\"lux_ok\":false}",
      out);
}

void test_radar_live_ts_is_null_when_the_clock_is_not_set() {
  char out[kPayloadBufferSize];
  RadarLiveData data = schemaRadarLive();
  data.ts = kClockNotSet;
  TEST_ASSERT_TRUE(buildRadarLive(data, out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING(
      "{\"v\":1,\"ts\":null,\"ok\":true,\"target\":\"still\",\"moving_cm\":null,"
      "\"still_cm\":180,\"move_energy\":[12,9,14,8,6,5,3,2,2],\"still_energy\":[0,0,72,"
      "65,20,11,8,6,5],\"lux\":120,\"lux_ok\":true}",
      out);
}

void test_radar_live_distances_follow_the_target_as_in_telemetry() {
  const RadarTarget targets[] = {RadarTarget::None, RadarTarget::Moving, RadarTarget::Still,
                                 RadarTarget::Both};
  const char *words[] = {"none", "moving", "still", "both"};
  const bool movingShown[] = {false, true, false, true};
  const bool stillShown[] = {false, false, true, true};
  for (size_t i = 0; i < 4; i++) {
    char out[kPayloadBufferSize];
    RadarLiveData data = schemaRadarLive();
    data.radarTarget = targets[i];
    data.radarMovingCm = 75;
    data.radarStillCm = 120;
    TEST_ASSERT_TRUE(buildRadarLive(data, out, sizeof(out)));
    Built built;
    strcpy(built.text, out);
    parseInto(built);
    TEST_ASSERT_EQUAL_STRING(words[i], built.doc["target"].as<const char *>());
    TEST_ASSERT_TRUE(built.doc["moving_cm"].isNull() != movingShown[i]);
    TEST_ASSERT_TRUE(built.doc["still_cm"].isNull() != stillShown[i]);
    if (movingShown[i]) TEST_ASSERT_EQUAL_INT(75, built.doc["moving_cm"].as<int>());
    if (stillShown[i]) TEST_ASSERT_EQUAL_INT(120, built.doc["still_cm"].as<int>());
  }
}

void test_radar_live_with_the_largest_numbers_fits_the_buffer() {
  char out[kPayloadBufferSize];
  RadarLiveData data = schemaRadarLive();
  data.ts = {true, 4294967295u};
  data.radarTarget = RadarTarget::Both;
  data.radarMovingCm = 65535;
  data.radarStillCm = 65535;
  for (size_t i = 0; i < kRadarZoneCount; i++) {
    data.moveEnergy[i] = 255;
    data.stillEnergy[i] = 255;
  }
  data.luxTenths = 999999;
  TEST_ASSERT_TRUE(buildRadarLive(data, out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING(
      "{\"v\":1,\"ts\":4294967295,\"ok\":true,\"target\":\"both\",\"moving_cm\":65535,"
      "\"still_cm\":65535,\"move_energy\":[255,255,255,255,255,255,255,255,255],"
      "\"still_energy\":[255,255,255,255,255,255,255,255,255],\"lux\":99999.9,"
      "\"lux_ok\":true}",
      out);
  TEST_ASSERT_TRUE(strlen(out) < kPayloadBufferSize);
}

// --- radar/setup ------------------------------------------------------------------------

void test_radar_setup_is_the_schema_example() {
  char out[kPayloadBufferSize];
  RadarSetupData data = schemaRadarSetup();
  TEST_ASSERT_TRUE(buildRadarSetup(data, out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING(
      "{\"v\":1,\"ok\":true,\"max_move_zone\":8,\"max_still_zone\":8,"
      "\"move_limits\":[50,50,40,30,20,15,15,15,15],\"still_limits\":[0,0,40,40,30,30,"
      "20,20,20],\"unoccupied_s\":5}",
      out);
}

void test_radar_setup_without_an_answer_of_the_radar_has_only_null_values() {
  char out[kPayloadBufferSize];
  RadarSetupData data = schemaRadarSetup();
  data.ok = false;  // the numbers of the example are still in data: must not be sent
  TEST_ASSERT_TRUE(buildRadarSetup(data, out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING(
      "{\"v\":1,\"ok\":false,\"max_move_zone\":null,\"max_still_zone\":null,"
      "\"move_limits\":null,\"still_limits\":null,\"unoccupied_s\":null}",
      out);
}

void test_radar_setup_with_the_largest_numbers_fits_the_buffer() {
  char out[kPayloadBufferSize];
  RadarSetupData data = schemaRadarSetup();
  data.maxMoveZone = 255;
  data.maxStillZone = 255;
  for (size_t i = 0; i < kRadarZoneCount; i++) {
    data.moveLimits[i] = 255;
    data.stillLimits[i] = 255;
  }
  data.unoccupiedS = 65535;
  TEST_ASSERT_TRUE(buildRadarSetup(data, out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING(
      "{\"v\":1,\"ok\":true,\"max_move_zone\":255,\"max_still_zone\":255,"
      "\"move_limits\":[255,255,255,255,255,255,255,255,255],\"still_limits\":[255,255,"
      "255,255,255,255,255,255,255],\"unoccupied_s\":65535}",
      out);
  TEST_ASSERT_TRUE(strlen(out) < kPayloadBufferSize);
}

// --- Every message: version and buffers -------------------------------------------

void test_every_message_has_v_1() {
  const char *texts[6];
  char buffers[6][kPayloadBufferSize];

  DeviceStatusData status = {"0.1.0", kClockSet};
  TEST_ASSERT_TRUE(buildStatus(status, buffers[0], sizeof(buffers[0])));
  TEST_ASSERT_TRUE(buildTelemetry(schemaTelemetry(), buffers[1], sizeof(buffers[1])));
  TEST_ASSERT_TRUE(buildState(schemaState(), buffers[2], sizeof(buffers[2])));
  EventData event = {};
  event.type = EventType::Boot;
  TEST_ASSERT_TRUE(buildEvent(event, buffers[3], sizeof(buffers[3])));
  ResultData result = {};
  result.id = "x";
  result.ok = true;
  TEST_ASSERT_TRUE(buildResult(result, buffers[4], sizeof(buffers[4])));
  ConfigCurrentData config = {};
  TEST_ASSERT_TRUE(buildConfigCurrent(config, buffers[5], sizeof(buffers[5])));
  for (size_t i = 0; i < 6; i++) texts[i] = buffers[i];
  for (size_t i = 0; i < 6; i++) {
    JsonDocument doc;
    TEST_ASSERT_TRUE(deserializeJson(doc, texts[i]) == DeserializationError::Ok);
    TEST_ASSERT_TRUE_MESSAGE(doc["v"].is<int>(), texts[i]);
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, doc["v"].as<int>(), texts[i]);
  }
}

void test_a_buffer_of_exactly_the_needed_size_works_and_one_byte_less_fails() {
  char big[kPayloadBufferSize];
  TEST_ASSERT_TRUE(buildState(schemaState(), big, sizeof(big)));
  const size_t length = strlen(big);

  char exact[kPayloadBufferSize];
  TEST_ASSERT_TRUE(buildState(schemaState(), exact, length + 1));
  TEST_ASSERT_EQUAL_STRING(big, exact);

  char small[kPayloadBufferSize];
  memset(small, 'x', sizeof(small));
  TEST_ASSERT_FALSE(buildState(schemaState(), small, length));
  TEST_ASSERT_EQUAL_CHAR('\0', small[0]);
}

void test_every_builder_fails_on_a_buffer_that_is_too_small() {
  char tiny[8];
  DeviceStatusData status = {"0.1.0", kClockSet};
  TEST_ASSERT_FALSE(buildStatus(status, tiny, sizeof(tiny)));
  TEST_ASSERT_FALSE(buildTelemetry(schemaTelemetry(), tiny, sizeof(tiny)));
  TEST_ASSERT_FALSE(buildState(schemaState(), tiny, sizeof(tiny)));
  EventData event = {};
  event.type = EventType::Boot;
  TEST_ASSERT_FALSE(buildEvent(event, tiny, sizeof(tiny)));
  ResultData result = {};
  result.id = "x";
  result.ok = true;
  TEST_ASSERT_FALSE(buildResult(result, tiny, sizeof(tiny)));
  ConfigCurrentData config = {};
  TEST_ASSERT_FALSE(buildConfigCurrent(config, tiny, sizeof(tiny)));
}

void test_the_radar_messages_need_a_buffer_for_the_whole_message() {
  char big[kPayloadBufferSize];
  char other[kPayloadBufferSize];

  TEST_ASSERT_TRUE(buildRadarLive(schemaRadarLive(), big, sizeof(big)));
  const size_t liveLength = strlen(big);
  TEST_ASSERT_TRUE(buildRadarLive(schemaRadarLive(), other, liveLength + 1));
  TEST_ASSERT_EQUAL_STRING(big, other);
  TEST_ASSERT_FALSE(buildRadarLive(schemaRadarLive(), other, liveLength));
  TEST_ASSERT_EQUAL_CHAR('\0', other[0]);
  TEST_ASSERT_FALSE(buildRadarLive(schemaRadarLive(), nullptr, 100));

  TEST_ASSERT_TRUE(buildRadarSetup(schemaRadarSetup(), big, sizeof(big)));
  const size_t setupLength = strlen(big);
  TEST_ASSERT_TRUE(buildRadarSetup(schemaRadarSetup(), other, setupLength + 1));
  TEST_ASSERT_EQUAL_STRING(big, other);
  TEST_ASSERT_FALSE(buildRadarSetup(schemaRadarSetup(), other, setupLength));
  TEST_ASSERT_EQUAL_CHAR('\0', other[0]);
  TEST_ASSERT_FALSE(buildRadarSetup(schemaRadarSetup(), nullptr, 100));
}

// --- cooling ---

namespace {

// Three sessions: a whole one, one that ended after 30 minutes, one with a missing value.
CoolingData schemaCooling() {
  CoolingData data = {};
  data.onTs = kClockSet;
  CoolingSession session = {};
  for (size_t i = 0; i < kCoolingPoints; i++) session.tenthsC[i] = static_cast<int16_t>(316 - 3 * static_cast<int>(i));
  addCoolingSession(data.history, session);
  for (size_t i = 7; i < kCoolingPoints; i++) session.tenthsC[i] = kNoTemperature;
  addCoolingSession(data.history, session);
  session.tenthsC[2] = kNoTemperature;
  addCoolingSession(data.history, session);
  return data;
}

}  // namespace

void test_cooling_is_the_schema_example() {
  char out[kPayloadBufferSize];
  TEST_ASSERT_TRUE(buildCooling(schemaCooling(), out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING(
      "{\"v\":1,\"on_ts\":1798790400,\"step_min\":5,\"sessions\":["
      "[31.6,31.3,31,30.7,30.4,30.1,29.8,29.5,29.2,28.9,28.6,28.3,28,27.7,27.4,27.1,26.8,26.5,26.2],"
      "[31.6,31.3,31,30.7,30.4,30.1,29.8],"
      "[31.6,31.3,null,30.7,30.4,30.1,29.8]]}",
      out);
}

void test_cooling_without_a_running_session_or_any_session() {
  char out[kPayloadBufferSize];
  TEST_ASSERT_TRUE(buildCooling(CoolingData{}, out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING("{\"v\":1,\"on_ts\":null,\"step_min\":5,\"sessions\":[]}", out);
}

void test_the_largest_cooling_message_fits_the_buffer() {
  CoolingData data = {};
  data.onTs = {true, UINT32_MAX};
  CoolingSession session = {};
  for (int16_t &tenths : session.tenthsC) tenths = -101;
  for (size_t i = 0; i < kCoolingSessionsKept; i++) addCoolingSession(data.history, session);
  char out[kPayloadBufferSize];
  TEST_ASSERT_TRUE(buildCooling(data, out, sizeof(out)));
}

void test_a_null_or_empty_buffer_fails() {
  char out[kPayloadBufferSize];
  DeviceStatusData status = {"0.1.0", kClockSet};
  TEST_ASSERT_FALSE(buildStatus(status, nullptr, 100));
  TEST_ASSERT_FALSE(buildStatus(status, out, 0));
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_the_buffer_size_is_512_bytes);
  RUN_TEST(test_the_last_will_is_the_offline_status);
  RUN_TEST(test_status_online_is_the_schema_example);
  RUN_TEST(test_status_ts_is_null_when_the_clock_is_not_set);
  RUN_TEST(test_status_without_a_firmware_text_has_a_null_fw);
  RUN_TEST(test_telemetry_is_the_schema_example);
  RUN_TEST(test_the_telemetry_text_is_pinned_with_its_key_order);
  RUN_TEST(test_telemetry_ts_is_null_when_the_clock_is_not_set);
  RUN_TEST(test_a_room_sensor_in_error_gives_null_temperature_and_humidity_and_ok_false);
  RUN_TEST(test_a_light_sensor_in_error_gives_null_lux_and_ok_false);
  RUN_TEST(test_the_outlet_probe_value_is_sent_when_it_is_ok);
  RUN_TEST(test_temperature_is_sent_with_one_decimal_from_tenths);
  RUN_TEST(test_lux_is_sent_from_tenths_of_a_lux);
  RUN_TEST(test_every_presence_state_has_its_schema_word);
  RUN_TEST(test_an_unknown_presence_value_is_null_not_a_guess);
  RUN_TEST(test_radar_target_moving_has_only_the_moving_distance);
  RUN_TEST(test_radar_target_both_has_both_distances);
  RUN_TEST(test_radar_target_none_has_no_distance);
  RUN_TEST(test_a_radar_in_error_has_a_null_target_null_distances_and_ok_false);
  RUN_TEST(test_telemetry_with_everything_missing_still_is_valid_json_and_never_invents_a_value);
  RUN_TEST(test_the_largest_telemetry_fits_the_buffer);
  RUN_TEST(test_state_is_the_schema_example_with_null_mode_setpoint_and_fan);
  RUN_TEST(test_state_power_words_follow_the_schema);
  RUN_TEST(test_state_with_an_unknown_power_value_says_unknown);
  RUN_TEST(test_state_source_is_null_when_nothing_has_changed_the_ac_yet);
  RUN_TEST(test_state_ac_confirmed_is_always_false_in_this_version);
  RUN_TEST(test_state_shows_the_compressor_wait_and_the_settings);
  RUN_TEST(test_event_auto_off_is_the_schema_example);
  RUN_TEST(test_event_boot_has_the_reset_reason);
  RUN_TEST(test_event_remote_seen_has_the_power_that_was_heard);
  RUN_TEST(test_event_cmd_refused_for_a_network_command_has_reason_source_id_and_retry);
  RUN_TEST(test_event_cmd_refused_for_the_automation_has_no_id_and_no_retry);
  RUN_TEST(test_event_cmd_refused_for_a_config_names_the_field);
  RUN_TEST(test_event_sensor_error_and_ok_name_the_sensor);
  RUN_TEST(test_an_event_type_outside_the_list_is_not_built);
  RUN_TEST(test_result_refused_is_the_schema_example);
  RUN_TEST(test_result_ok_has_no_reason_and_no_retry);
  RUN_TEST(test_result_refused_without_a_wait_has_no_retry_field);
  RUN_TEST(test_result_without_an_id_is_not_built);
  RUN_TEST(test_result_refused_without_a_reason_says_invalid);
  RUN_TEST(test_result_echoes_special_characters_of_the_id_as_valid_json);
  RUN_TEST(test_config_current_lists_the_settings_in_use);
  RUN_TEST(test_config_current_reports_the_ignored_fields);
  RUN_TEST(test_config_current_reports_one_ignored_field);
  RUN_TEST(test_radar_live_is_the_schema_example);
  RUN_TEST(test_radar_live_with_a_stale_radar_has_null_values_and_null_energies);
  RUN_TEST(test_radar_live_without_energies_has_both_lists_null);
  RUN_TEST(test_radar_live_with_a_light_sensor_in_error_has_a_null_lux);
  RUN_TEST(test_radar_live_ts_is_null_when_the_clock_is_not_set);
  RUN_TEST(test_radar_live_distances_follow_the_target_as_in_telemetry);
  RUN_TEST(test_radar_live_with_the_largest_numbers_fits_the_buffer);
  RUN_TEST(test_radar_setup_is_the_schema_example);
  RUN_TEST(test_radar_setup_without_an_answer_of_the_radar_has_only_null_values);
  RUN_TEST(test_radar_setup_with_the_largest_numbers_fits_the_buffer);
  RUN_TEST(test_every_message_has_v_1);
  RUN_TEST(test_a_buffer_of_exactly_the_needed_size_works_and_one_byte_less_fails);
  RUN_TEST(test_every_builder_fails_on_a_buffer_that_is_too_small);
  RUN_TEST(test_the_radar_messages_need_a_buffer_for_the_whole_message);
  RUN_TEST(test_cooling_is_the_schema_example);
  RUN_TEST(test_cooling_without_a_running_session_or_any_session);
  RUN_TEST(test_the_largest_cooling_message_fits_the_buffer);
  RUN_TEST(test_a_null_or_empty_buffer_fails);
  return UNITY_END();
}
