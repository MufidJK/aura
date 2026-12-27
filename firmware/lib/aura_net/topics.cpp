#include "topics.h"

#include <stdio.h>
#include <string.h>

#include "device_id.h"

namespace {

// The part after "aura/<id>", by Topic number. Keep in step with enum class Topic.
const char *suffix(Topic topic) {
  switch (topic) {
    case Topic::Status:        return "/status";
    case Topic::Telemetry:     return "/telemetry";
    case Topic::State:         return "/state";
    case Topic::Event:         return "/event";
    case Topic::Cmd:           return "/cmd";
    case Topic::CmdResult:     return "/cmd/result";
    case Topic::Config:        return "/config";
    case Topic::ConfigCurrent: return "/config/current";
    case Topic::RadarLive:     return "/radar/live";
    case Topic::RadarSetup:    return "/radar/setup";
    case Topic::Cooling:       return "/cooling";
    case Topic::Count:         break;
  }
  return nullptr;
}

}  // namespace

bool buildTopic(Topic topic, const char *deviceId, char *out, size_t size) {
  if (out == nullptr || size == 0) return false;
  out[0] = '\0';
  const char *tail = suffix(topic);
  if (tail == nullptr || !isValidDeviceId(deviceId)) return false;
  const int written = snprintf(out, size, "aura/%s%s", deviceId, tail);
  if (written < 0 || static_cast<size_t>(written) >= size) {
    out[0] = '\0';
    return false;
  }
  return true;
}

int topicQos(Topic topic) {
  switch (topic) {
    case Topic::Status:
    case Topic::State:
    case Topic::Event:
    case Topic::Cmd:
    case Topic::CmdResult:
    case Topic::Config:
    case Topic::ConfigCurrent:
    case Topic::RadarSetup:
    case Topic::Cooling:       return 1;
    case Topic::Telemetry:
    case Topic::RadarLive:
    case Topic::Count:         break;
  }
  return 0;
}

bool topicRetained(Topic topic) {
  switch (topic) {
    case Topic::Status:
    case Topic::State:
    case Topic::Config:
    case Topic::ConfigCurrent:
    case Topic::RadarSetup:
    case Topic::Cooling:       return true;
    case Topic::Telemetry:
    case Topic::Event:
    case Topic::Cmd:
    case Topic::CmdResult:
    case Topic::RadarLive:
    case Topic::Count:         break;
  }
  return false;
}

Topic incomingTopic(const char *topic, const char *deviceId) {
  if (topic == nullptr) return Topic::Count;
  char expected[kTopicBufferSize];
  const Topic wanted[] = {Topic::Cmd, Topic::Config};
  for (const Topic candidate : wanted) {
    if (buildTopic(candidate, deviceId, expected, sizeof(expected)) &&
        strcmp(topic, expected) == 0) {
      return candidate;
    }
  }
  return Topic::Count;
}
