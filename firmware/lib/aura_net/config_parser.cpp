#include "config_parser.h"

#include <string.h>

#include <ArduinoJson.h>

#include "reason.h"

namespace {

ParsedConfig reject(const char *badField) {
  ParsedConfig config;  // nothing set: no half-applied settings
  config.ok = false;
  config.reason = kReasonInvalid;
  config.badField = badField;
  return config;
}

bool hasKey(JsonObjectConst object, const char *key) {
  for (JsonPairConst pair : object) {
    if (strcmp(pair.key().c_str(), key) == 0) return true;
  }
  return false;
}

}  // namespace

ParsedConfig parseConfig(const char *payload, size_t length) {
  if (payload == nullptr || length == 0 || length > kMaxConfigPayloadBytes) return reject(nullptr);

  JsonDocument doc;
  if (deserializeJson(doc, payload, length) != DeserializationError::Ok) return reject(nullptr);
  if (!doc.is<JsonObjectConst>()) return reject(nullptr);
  const JsonObjectConst object = doc.as<JsonObjectConst>();

  const JsonVariantConst version = object["v"];
  if (!version.is<int>() || version.as<int>() != 1) return reject("v");

  ParsedConfig config;
  config.ok = true;

  if (hasKey(object, "empty_off")) {
    const JsonVariantConst value = object["empty_off"];
    if (!value.is<bool>()) return reject("empty_off");
    config.hasEmptyOff = true;
    config.emptyOff = value.as<bool>();
  }

  if (hasKey(object, "empty_timeout_s")) {
    const JsonVariantConst value = object["empty_timeout_s"];
    if (!value.is<int>()) return reject("empty_timeout_s");
    const int seconds = value.as<int>();
    if (seconds < static_cast<int>(kConfigEmptyTimeoutMinS) ||
        seconds > static_cast<int>(kConfigEmptyTimeoutMaxS)) {
      return reject("empty_timeout_s");
    }
    config.hasEmptyTimeout = true;
    config.emptyTimeoutS = static_cast<uint32_t>(seconds);
  }

  if (hasKey(object, "quiet_mode")) {
    const JsonVariantConst value = object["quiet_mode"];
    if (!value.is<bool>()) return reject("quiet_mode");
    config.hasQuietMode = true;
    config.quietMode = value.as<bool>();
  }

  config.ignoredScreenOffWhenDark = hasKey(object, "screen_off_when_dark");
  config.ignoredSchedules = hasKey(object, "schedules");
  return config;
}
