// The MQTT client: ESP-IDF esp-mqtt over TLS (EMQX Cloud Serverless), clean session, a Last
// Will on the status topic, and a queue of incoming messages for loop(). Arduino only:
// the file is empty on the computer.
//
// THE RULE OF THIS FILE: the client's own task (and so the event handler) touches
// nothing of the application. It copies each incoming message (topic, payload up to 512
// bytes, retain flag) into a FreeRTOS queue, sets a few flags and counters, and, on
// connect, subscribes. loop() reads the queue and decides what to do. A full queue drops
// the new message and counts it.
//
// Publishing from loop() puts the message in a second queue and returns at once. A small
// sender task takes it from there and calls esp_mqtt_client_publish(), which may wait.
// loop() must not call the client itself, not even esp_mqtt_client_enqueue(): every call
// waits for the client's lock, and that lock is held while a message is written to the
// network. When the internet is gone but the WiFi is still up, such a write can hang for
// 10 s (the network timeout of the client), which is longer than the loop watchdog (5 s).
// With one live radar message per second the send buffer fills in some seconds, so this
// would really happen. (enqueue() is also too slow for live data: the client's own task
// sends only about one waiting message per second.)
//
// With TLS (the default) the certificate of the broker is always checked, against the
// roots in broker_root_ca.h (or the MQTT_CA_PEM of secrets.h). Nothing here skips or
// weakens that check. Plain MQTT is possible only for a LAN test broker, and only when
// broker_config.h accepts the settings: otherwise MQTT stays off.

#pragma once

#ifdef ARDUINO

#include <stddef.h>
#include <stdint.h>

#include <atomic>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "mqtt_client.h"
#include "broker_config.h"
#include "net_config.h"
#include "payloads.h"
#include "topics.h"

// What the broker needs. All of it comes from secrets.h and must stay valid for the life
// of the program (string literals).
struct MqttCredentials {
  const char *host;      // "xxxxxxxx.xxx.emqxsl.com", or "laptop.local" for a test broker
  uint16_t port;         // 8883 (TLS) or 1883 (plain, LAN test broker)
  const char *user;
  const char *password;  // never printed
  bool tls = true;       // false: plain mqtt:// (checkBrokerConfig allows it for a LAN host only)
  const char *caPem = nullptr;  // MQTT_CA_PEM; nullptr: the embedded roots
};

// One incoming message, copied by the client's task.
struct MqttMessage {
  char topic[kTopicBufferSize];
  char payload[kMqttMaxPayloadBytes + 1];  // terminated, so it can be logged safely
  uint16_t length;
  bool retain;
};

// One outgoing message, waiting for the sender task.
struct MqttOutgoing {
  Topic topic;
  uint32_t queuedMs;  // millis() when loop() handed it over
  char payload[kPayloadBufferSize];
};

class MqttService {
 public:
  // Checks the broker settings (broker_config.h), keeps the credentials, and makes the
  // queues and the sender task. Starts no connection: update() does that when the WiFi is
  // up. False, with enabled() false, if the settings were refused (configCheck() says why)
  // or a queue or the task could not be made.
  bool begin(const MqttCredentials &credentials);

  // The ID that names the topics and the client. Call before the first update(); a
  // later change only takes effect after a restart (changedAfterStart() says so).
  void setDeviceId(const char *deviceId);
  bool changedAfterStart() const { return idChangedAfterStart_; }

  // Call in loop(). Starts the client the first time the WiFi is up. Never waits.
  void update(bool wifiUp);

  bool enabled() const { return queue_ != nullptr; }
  bool started() const { return client_ != nullptr; }
  bool connected() const { return connected_.load(); }
  // True once after each connection: loop() then publishes the retained messages.
  bool takeConnected() { return connectedEdge_.exchange(false); }

  // Hands a message to the sender task, which publishes it with the QoS and retain flag of
  // the topic (topics.h). Only for loop(). Never waits. False if the client is not connected
  // or the queue is full. True means "handed over", not "sent". If the connection is lost
  // in between, an event or a cmd/result is kept by the client for the next connection,
  // and the others are dropped: loop() sends the retained ones again at every connection.
  // Of radar/live there is never more than one on its way: while the last one still waits,
  // or when it waited for a whole interval, it is dropped. An old one is of no use.
  bool publish(Topic topic, const char *payload);

  // True once after a `state` message that was handed over could not be sent: loop() then
  // sends the state again, so that the retained one cannot stay old.
  bool takeStateLost() { return stateLost_.exchange(false); }

  // Takes one incoming message, if there is one. Never waits.
  bool pop(MqttMessage &message);

  const char *host() const { return credentials_.host; }
  bool tls() const { return credentials_.tls; }
  // Ok, or why the broker settings were refused. The reason never has a credential.
  BrokerCheck configCheck() const { return configCheck_; }
  uint32_t sentCount() const { return sent_.load(); }
  uint32_t receivedCount() const { return received_.load(); }
  uint32_t droppedCount() const { return dropped_.load(); }
  uint32_t publishFailedCount() const { return publishFailed_.load(); }
  uint32_t connectCount() const { return connects_.load(); }
  // The last problem as text ("none" if there was none). Never contains a credential.
  void lastErrorText(char *out, size_t size);

 private:
  enum class ErrorKind : uint8_t { None, Transport, Refused, Subscribe, Start, Outbox };

  static void eventEntry(void *self, esp_event_base_t base, int32_t id, void *data);
  void onEvent(esp_mqtt_event_handle_t event);
  void onData(esp_mqtt_event_handle_t event);
  void setError(ErrorKind kind, int a, int b, int c, int d);
  bool startClient();
  static void sendTaskEntry(void *self);
  void sendTask();
  void send(const MqttOutgoing &message);

  MqttCredentials credentials_ = {};
  BrokerCheck configCheck_ = BrokerCheck::Ok;
  char deviceId_[32] = {};
  bool idChangedAfterStart_ = false;
  char uri_[96] = {};
  char clientId_[32] = {};
  char statusTopic_[kTopicBufferSize] = {};
  char cmdTopic_[kTopicBufferSize] = {};
  char configTopic_[kTopicBufferSize] = {};
  esp_mqtt_client_handle_t client_ = nullptr;
  QueueHandle_t queue_ = nullptr;
  QueueHandle_t sendQueue_ = nullptr;
  MqttOutgoing outgoing_ = {};  // used only by publish(), so only by loop()
  MqttOutgoing sending_ = {};   // used only by the sender task

  std::atomic<bool> connected_{false};
  std::atomic<bool> connectedEdge_{false};
  std::atomic<bool> livePending_{false};  // a radar/live message is in the queue or being sent
  std::atomic<bool> stateLost_{false};
  std::atomic<uint32_t> sent_{0};
  std::atomic<uint32_t> received_{0};
  std::atomic<uint32_t> dropped_{0};
  std::atomic<uint32_t> publishFailed_{0};
  std::atomic<uint32_t> connects_{0};

  // The message being put together from the pieces of the client. Used only by the
  // client's task.
  MqttMessage assembling_ = {};
  bool assemblingActive_ = false;
  bool assemblingSkip_ = false;
  size_t assemblingTotal_ = 0;

  portMUX_TYPE errorLock_ = portMUX_INITIALIZER_UNLOCKED;
  ErrorKind errorKind_ = ErrorKind::None;
  int errorA_ = 0, errorB_ = 0, errorC_ = 0, errorD_ = 0;
};

#endif  // ARDUINO
