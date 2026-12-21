// The MQTT client: ESP-IDF esp-mqtt over TLS (HiveMQ Cloud), clean session, a Last
// Will on the status topic, and a queue of incoming messages for loop(). Arduino only:
// the file is empty on the computer.
//
// THE RULE OF THIS FILE: the client's own task (and so the event handler) touches
// nothing of the application. It copies each incoming message (topic, payload up to 512
// bytes, retain flag) into a FreeRTOS queue, sets a few flags and counters, and, on
// connect, subscribes. loop() reads the queue and decides what to do. A full queue drops
// the new message and counts it.
//
// Publishing from loop() uses esp_mqtt_client_enqueue(), which hands the message to the
// client's task and returns: it does not wait for the network.
//
// The certificate of the broker is always checked, against the root certificate in
// hivemq_root_ca.h. Nothing here skips or weakens that check.

#pragma once

#ifdef ARDUINO

#include <stddef.h>
#include <stdint.h>

#include <atomic>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "mqtt_client.h"
#include "net_config.h"
#include "topics.h"

// What the broker credential of HiveMQ Cloud needs. All four come from secrets.h and
// must stay valid for the life of the program (string literals).
struct MqttCredentials {
  const char *host;      // "xxxxxxxx.s1.eu.hivemq.cloud"
  uint16_t port;         // 8883
  const char *user;
  const char *password;  // never printed
};

// One incoming message, copied by the client's task.
struct MqttMessage {
  char topic[kTopicBufferSize];
  char payload[kMqttMaxPayloadBytes + 1];  // terminated, so it can be logged safely
  uint16_t length;
  bool retain;
};

class MqttService {
 public:
  // Keeps the credentials and makes the queue. Starts nothing: the connection is made by
  // update() when the WiFi is up. False if the queue could not be made.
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

  // Publishes with the QoS and retain flag of the topic (topics.h). False if the client
  // is not connected or the outbox is full. Does not wait.
  bool publish(Topic topic, const char *payload);

  // Takes one incoming message, if there is one. Never waits.
  bool pop(MqttMessage &message);

  const char *host() const { return credentials_.host; }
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

  MqttCredentials credentials_ = {};
  char deviceId_[32] = {};
  bool idChangedAfterStart_ = false;
  char uri_[96] = {};
  char clientId_[32] = {};
  char statusTopic_[kTopicBufferSize] = {};
  char cmdTopic_[kTopicBufferSize] = {};
  char configTopic_[kTopicBufferSize] = {};
  esp_mqtt_client_handle_t client_ = nullptr;
  QueueHandle_t queue_ = nullptr;

  std::atomic<bool> connected_{false};
  std::atomic<bool> connectedEdge_{false};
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
