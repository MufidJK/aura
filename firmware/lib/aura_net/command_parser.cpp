#include "command_parser.h"

#include <string.h>

#include <ArduinoJson.h>

#include "reason.h"

namespace {

ParsedCommand reject(ParsedCommand command, const char *reason) {
  command.ok = false;
  command.reason = reason;
  return command;
}

// True if the object has this key, whatever its value (null included).
bool hasKey(JsonObjectConst object, const char *key) {
  for (JsonPairConst pair : object) {
    if (strcmp(pair.key().c_str(), key) == 0) return true;
  }
  return false;
}

}  // namespace

ParsedCommand parseCommand(const char *payload, size_t length) {
  ParsedCommand command;
  if (payload == nullptr || length == 0 || length > kMaxCommandPayloadBytes) {
    return reject(command, kReasonInvalid);
  }

  JsonDocument doc;
  if (deserializeJson(doc, payload, length) != DeserializationError::Ok) {
    return reject(command, kReasonInvalid);
  }
  if (!doc.is<JsonObjectConst>()) return reject(command, kReasonInvalid);
  const JsonObjectConst object = doc.as<JsonObjectConst>();

  // The id first, so that every later refusal can be answered.
  const JsonVariantConst idValue = object["id"];
  if (!idValue.is<const char *>()) return reject(command, kReasonInvalid);
  const char *id = idValue.as<const char *>();
  const size_t idLength = id != nullptr ? strlen(id) : 0;
  if (idLength == 0 || idLength > kMaxCommandIdLength) return reject(command, kReasonInvalid);
  memcpy(command.id, id, idLength);
  command.id[idLength] = '\0';
  command.hasId = true;

  const JsonVariantConst version = object["v"];
  if (!version.is<int>() || version.as<int>() != 1) return reject(command, kReasonInvalid);

  const JsonVariantConst typeValue = object["type"];
  if (!typeValue.is<const char *>()) return reject(command, kReasonInvalid);
  const char *type = typeValue.as<const char *>();

  if (strcmp(type, "ping") == 0) {
    command.ok = true;
    command.type = CommandType::Ping;
    return command;
  }
  if (strcmp(type, "radar_live") == 0) {
    command.ok = true;
    command.type = CommandType::RadarLive;
    return command;
  }
  if (strcmp(type, "ir_send") == 0 || strcmp(type, "ir_learn") == 0) {
    return reject(command, kReasonUnsupported);
  }
  if (strcmp(type, "ac_set") != 0) return reject(command, kReasonInvalid);

  const JsonVariantConst power = object["power"];
  if (!power.is<const char *>()) return reject(command, kReasonInvalid);
  const char *powerText = power.as<const char *>();
  bool powerOn = false;
  if (strcmp(powerText, "on") == 0) {
    powerOn = true;
  } else if (strcmp(powerText, "off") != 0) {
    return reject(command, kReasonInvalid);
  }

  if (hasKey(object, "mode") || hasKey(object, "setpoint_c") || hasKey(object, "fan")) {
    return reject(command, kReasonUnsupported);
  }

  command.ok = true;
  command.type = CommandType::AcSet;
  command.powerOn = powerOn;
  return command;
}
