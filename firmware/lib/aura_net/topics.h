// The MQTT topic tree of SCHEMA.md v0.4 section 2, built from a device ID into a buffer
// of the caller (no heap). Plain C++ with no Arduino or library headers, so it can
// be unit-tested on a computer.
//
//   aura/<id>/status          retained   QoS 1   device publishes (Last Will too)
//   aura/<id>/telemetry                  QoS 0   device publishes
//   aura/<id>/state           retained   QoS 1   device publishes
//   aura/<id>/event                      QoS 1   device publishes
//   aura/<id>/cmd                        QoS 1   device subscribes
//   aura/<id>/cmd/result                 QoS 1   device publishes
//   aura/<id>/config          retained   QoS 1   device subscribes
//   aura/<id>/config/current  retained   QoS 1   device publishes
//   aura/<id>/radar/live                 QoS 0   device publishes (live session only)
//   aura/<id>/radar/setup     retained   QoS 1   device publishes
//   aura/<id>/cooling         retained   QoS 1   device publishes

#pragma once

#include <stddef.h>
#include <stdint.h>

enum class Topic : uint8_t {
  Status,
  Telemetry,
  State,
  Event,
  Cmd,
  CmdResult,
  Config,
  ConfigCurrent,
  RadarLive,
  RadarSetup,
  Cooling,
  Count,  // not a topic: "none" for incomingTopic()
};

// "aura/" + 24 characters + "/config/current" + the terminating zero is 45 bytes.
constexpr size_t kTopicBufferSize = 48;

// Writes the topic into out. False (and an empty string, if size is not 0) when the
// device ID is not valid (device_id.h), the topic value is unknown, or the buffer
// is too small.
bool buildTopic(Topic topic, const char *deviceId, char *out, size_t size);

// The QoS and the retain flag of a topic, as in the SCHEMA table. QoS 0 and not
// retained for an unknown value.
int topicQos(Topic topic);
bool topicRetained(Topic topic);

// What a received topic is, for the two topics the device subscribes to:
// Topic::Cmd or Topic::Config when topic is exactly that topic of THIS device, and
// Topic::Count for anything else (another device, the device's own outgoing topics,
// "cmd/result", a bad device ID, nullptr).
Topic incomingTopic(const char *topic, const char *deviceId);
