// Settings of the network code in one place (WiFi, setup portal, NTP, MQTT). Plain
// C++ with no Arduino headers. Each value says where it comes from, or that it is
// Proposed (to be confirmed by the team). The topic names and the message fields are
// in docs/specs/SCHEMA.md (v0.3).

#pragma once

#include <stddef.h>
#include <stdint.h>

// ---------------------------------------------------------------- WiFi

// Proposed: when the WiFi stack has given up (for example after a wrong password, a
// reason the stack does not retry by itself), the application asks it to try again
// this often. The call does not wait for the result.
constexpr uint32_t kWifiRetryIntervalMs = 30000;

// ---------------------------------------------------------------- Setup portal

// Decided (ARCHITECTURE.md decision 5, 21 Dec 2026): the setup hotspot closes after
// 5 minutes without use. "Use" is a phone joining the hotspot (a phone that joins
// restarts the 5 minutes), and the hotspot closes at once after the WiFi is saved.
constexpr uint32_t kPortalIdleTimeoutMs = 5UL * 60UL * 1000UL;

// Decided (decision 5): the hotspot is named "AURA-Setup-XXXX", XXXX = the last two
// bytes of the MAC address in hex (upper case).
constexpr char kPortalApNamePrefix[] = "AURA-Setup-";
constexpr size_t kPortalApNameSize = 16;  // "AURA-Setup-A1B2" and the terminating zero

// The portal runs in its own task, because WiFiManager waits inside its calls (a
// WiFi scan when the page is opened, a short wait when the WiFi is saved, and a
// 1 s wait when it closes). Proposed values.
constexpr uint32_t kPortalTaskStackBytes = 10240;
constexpr uint8_t kPortalTaskPriority = 1;  // the same as loop(): never above it
constexpr int8_t kPortalTaskCore = 0;       // the WiFi core: loop() runs on core 1
constexpr uint32_t kPortalTaskPollMs = 10;  // pause between two process() calls

// Proposed: the WiFi save waits at most this long for the connection (seconds). The
// device does not connect inside the portal: it stores the login and connects after
// the portal has closed.
constexpr unsigned long kPortalSaveConnectTimeoutS = 1;

// ---------------------------------------------------------------- NTP

// Decided: pool.ntp.org, UTC (the RTC keeps UTC; the screen shows WIB).
constexpr char kNtpServer[] = "pool.ntp.org";

// ---------------------------------------------------------------- MQTT

// Decided (21 Dec 2026): keepalive 60 s, clean session, TLS on the port of the broker
// credential, never a skipped certificate check.
constexpr int kMqttKeepaliveS = 60;
// Decided: at least 10 s between two connection attempts.
constexpr int kMqttReconnectMs = 10000;

// Decided: the largest cmd or config payload that the device accepts (SCHEMA.md).
constexpr size_t kMqttMaxPayloadBytes = 512;
// Proposed: messages waiting for loop(). A full queue drops the new message and counts it.
constexpr size_t kMqttQueueLength = 8;
// Proposed: messages of loop() waiting for the sender task (net_mqtt.h). There is room for
// all messages of one new connection (six) and as many more. A full queue drops the new one.
constexpr size_t kMqttSendQueueLength = 12;
// The TLS write runs in the sender task, so it gets as much stack as the client's task.
constexpr uint32_t kMqttSendTaskStackBytes = 8192;
constexpr uint8_t kMqttSendTaskPriority = 1;  // the same as loop(): never above it

// Proposed: the client's task (it runs the TLS handshake, which needs stack). The
// priority is above loop() (1) but far below the WiFi tasks; the task is not pinned
// to a core by the library.
constexpr int kMqttTaskStackBytes = 8192;
constexpr int kMqttTaskPriority = 2;
// Proposed: the send and receive buffers of the client. A longer message is
// delivered in pieces, which the event handler puts together.
constexpr int kMqttBufferBytes = 1024;
// Proposed: a limit for the messages waiting to be sent, so that a long outage cannot
// fill the heap.
constexpr uint64_t kMqttOutboxLimitBytes = 8192;

// ---------------------------------------------------------------- Messages

// SCHEMA.md section 3.2. Decided (24 Dec 2026): telemetry every 15 s, a middle way between
// data for analysis and the 1 GB per month of the broker.
constexpr uint32_t kTelemetryIntervalMs = 15000;
// Decided (24 Dec 2026): one `radar_live` command gives 60 s of live radar data. There is
// no stop command: without a renewal the session ends by itself.
constexpr uint32_t kRadarLiveSessionMs = 60000;
// Decided (24 Dec 2026): `radar/live` once per second while a session runs.
constexpr uint32_t kRadarLiveIntervalMs = 1000;
// Decided: the compressor wait in `state` changes every second while it counts down.
// It is published, in whole seconds, at most this often.
constexpr uint32_t kStateCountdownIntervalMs = 5000;
