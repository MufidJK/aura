#ifdef ARDUINO

#include "net_mqtt.h"

#include <Arduino.h>
#include <stdio.h>
#include <string.h>

#include "device_id.h"
#include "broker_root_ca.h"
#include "payloads.h"

bool MqttService::begin(const MqttCredentials &credentials) {
  credentials_ = credentials;
  configCheck_ = checkBrokerConfig(credentials.host, credentials.port, credentials.tls,
                                   credentials.caPem != nullptr);
  if (configCheck_ != BrokerCheck::Ok) return false;  // refused: no queue, so MQTT stays off
  snprintf(deviceId_, sizeof(deviceId_), "%s", kDefaultDeviceId);
  sendQueue_ = xQueueCreate(kMqttSendQueueLength, sizeof(MqttOutgoing));
  if (sendQueue_ == nullptr) return false;
  if (xTaskCreate(sendTaskEntry, "mqtt_send", kMqttSendTaskStackBytes, this, kMqttSendTaskPriority,
                  nullptr) != pdPASS) {
    return false;
  }
  queue_ = xQueueCreate(kMqttQueueLength, sizeof(MqttMessage));  // last: enabled() looks at it
  return queue_ != nullptr;
}

void MqttService::setDeviceId(const char *deviceId) {
  if (deviceId == nullptr || !isValidDeviceId(deviceId)) return;
  if (client_ != nullptr && strcmp(deviceId, deviceId_) != 0) {
    idChangedAfterStart_ = true;  // the client already runs with the old ID
    return;
  }
  snprintf(deviceId_, sizeof(deviceId_), "%s", deviceId);
}

void MqttService::update(bool wifiUp) {
  if (queue_ == nullptr || client_ != nullptr || !wifiUp) return;
  startClient();  // once: after that the client reconnects by itself
}

bool MqttService::startClient() {
  if (credentials_.host == nullptr || credentials_.user == nullptr || credentials_.password == nullptr ||
      !buildBrokerUri(uri_, sizeof(uri_), credentials_.host, credentials_.port, credentials_.tls) ||
      !buildTopic(Topic::Status, deviceId_, statusTopic_, sizeof(statusTopic_)) ||
      !buildTopic(Topic::Cmd, deviceId_, cmdTopic_, sizeof(cmdTopic_)) ||
      !buildTopic(Topic::Config, deviceId_, configTopic_, sizeof(configTopic_))) {
    setError(ErrorKind::Start, 0, 0, 0, 0);
    return false;
  }
  snprintf(clientId_, sizeof(clientId_), "%s", deviceId_);

  esp_mqtt_client_config_t config = {};
  config.broker.address.uri = uri_;  // "mqtts://": TLS (the default); "mqtt://": LAN test broker
  if (credentials_.tls) {
    // The broker's certificate is checked against these roots (two roots in one PEM
    // string, or the MQTT_CA_PEM of secrets.h), and its name against the host in the URI
    // (the same name is sent as SNI). No skip flag is set anywhere: there is no way to
    // turn the check off.
    config.broker.verification.certificate =
        credentials_.caPem != nullptr ? credentials_.caPem : kBrokerRootCaPem;
    config.broker.verification.certificate_len = 0;  // PEM, terminated: the client measures it
  }
  config.credentials.username = credentials_.user;
  config.credentials.client_id = clientId_;
  config.credentials.authentication.password = credentials_.password;
  config.session.last_will.topic = statusTopic_;
  config.session.last_will.msg = kStatusOfflinePayload;
  config.session.last_will.msg_len = static_cast<int>(strlen(kStatusOfflinePayload));
  config.session.last_will.qos = topicQos(Topic::Status);
  config.session.last_will.retain = topicRetained(Topic::Status) ? 1 : 0;
  config.session.disable_clean_session = false;  // clean session: nothing is kept for us
  config.session.keepalive = kMqttKeepaliveS;
  config.session.protocol_ver = MQTT_PROTOCOL_V_3_1_1;
  config.network.reconnect_timeout_ms = kMqttReconnectMs;
  config.network.disable_auto_reconnect = false;
  config.task.priority = kMqttTaskPriority;
  config.task.stack_size = kMqttTaskStackBytes;
  config.buffer.size = kMqttBufferBytes;
  config.buffer.out_size = kMqttBufferBytes;
  config.outbox.limit = kMqttOutboxLimitBytes;

  client_ = esp_mqtt_client_init(&config);
  if (client_ == nullptr) {
    setError(ErrorKind::Start, 1, 0, 0, 0);
    return false;
  }
  if (esp_mqtt_client_register_event(client_, MQTT_EVENT_ANY, eventEntry, this) != ESP_OK ||
      esp_mqtt_client_start(client_) != ESP_OK) {
    setError(ErrorKind::Start, 2, 0, 0, 0);
    // The client exists but does not run. It is not destroyed: that could wait on its task.
    return false;
  }
  return true;
}

void MqttService::eventEntry(void *self, esp_event_base_t, int32_t, void *data) {
  static_cast<MqttService *>(self)->onEvent(static_cast<esp_mqtt_event_handle_t>(data));
}

// Runs in the client's task. Touches only this object's flags, counters, and queue.
void MqttService::onEvent(esp_mqtt_event_handle_t event) {
  switch (static_cast<esp_mqtt_event_id_t>(event->event_id)) {
    case MQTT_EVENT_CONNECTED: {
      connects_++;
      connected_ = true;
      connectedEdge_ = true;
      // Clean session: the broker forgot the subscriptions, so they are made again at
      // every connection. Only the two topics that the device listens to.
      const esp_mqtt_topic_t topics[] = {{cmdTopic_, topicQos(Topic::Cmd)},
                                         {configTopic_, topicQos(Topic::Config)}};
      if (esp_mqtt_client_subscribe_multiple(event->client, topics, 2) < 0) {
        setError(ErrorKind::Subscribe, 0, 0, 0, 0);
      }
      break;
    }
    case MQTT_EVENT_DISCONNECTED:
      connected_ = false;
      break;
    case MQTT_EVENT_ERROR:
      if (event->error_handle != nullptr) {
        const esp_mqtt_error_codes_t *error = event->error_handle;
        if (error->error_type == MQTT_ERROR_TYPE_CONNECTION_REFUSED) {
          setError(ErrorKind::Refused, static_cast<int>(error->connect_return_code), 0, 0, 0);
        } else if (error->error_type == MQTT_ERROR_TYPE_TCP_TRANSPORT) {
          setError(ErrorKind::Transport, static_cast<int>(error->esp_tls_last_esp_err),
                   error->esp_tls_stack_err, error->esp_tls_cert_verify_flags,
                   error->esp_transport_sock_errno);
        } else if (error->error_type == MQTT_ERROR_TYPE_SUBSCRIBE_FAILED) {
          setError(ErrorKind::Subscribe, 1, 0, 0, 0);
        }
      }
      break;
    case MQTT_EVENT_DATA:
      onData(event);
      break;
    default:
      break;
  }
}

// A message can arrive in several pieces. Only the first piece has the topic.
void MqttService::onData(esp_mqtt_event_handle_t event) {
  if (event->current_data_offset == 0) {
    assemblingActive_ = true;
    assemblingSkip_ = false;
    assemblingTotal_ = event->total_data_len > 0 ? static_cast<size_t>(event->total_data_len) : 0;
    assembling_.length = 0;
    assembling_.retain = event->retain;
    received_++;
    if (event->topic == nullptr || event->topic_len <= 0 ||
        static_cast<size_t>(event->topic_len) >= sizeof(assembling_.topic) ||
        assemblingTotal_ > kMqttMaxPayloadBytes) {
      assemblingSkip_ = true;  // too long to be ours: counted as dropped below
      dropped_++;
    } else {
      memcpy(assembling_.topic, event->topic, static_cast<size_t>(event->topic_len));
      assembling_.topic[event->topic_len] = '\0';
    }
  }
  if (!assemblingActive_) return;  // the rest of a message that was not started here

  if (!assemblingSkip_ && event->data_len > 0) {
    const size_t offset = static_cast<size_t>(event->current_data_offset);
    const size_t length = static_cast<size_t>(event->data_len);
    if (offset != assembling_.length || offset + length > kMqttMaxPayloadBytes) {
      assemblingSkip_ = true;  // pieces out of order, or more than announced
      dropped_++;
    } else {
      memcpy(assembling_.payload + offset, event->data, length);
      assembling_.length = static_cast<uint16_t>(offset + length);
    }
  }

  if (static_cast<size_t>(event->current_data_offset + event->data_len) >= assemblingTotal_) {
    if (!assemblingSkip_) {
      assembling_.payload[assembling_.length] = '\0';
      if (xQueueSend(queue_, &assembling_, 0) != pdTRUE) dropped_++;  // full: drop, never wait
    }
    assemblingActive_ = false;
  }
}

bool MqttService::publish(Topic topic, const char *payload) {
  if (client_ == nullptr || !connected_.load() || payload == nullptr) return false;
  const size_t length = strlen(payload);
  if (length >= sizeof(outgoing_.payload)) return false;
  const bool live = topic == Topic::RadarLive;
  if (live && livePending_.load()) {
    publishFailed_++;  // the network is behind: drop it, the next one is newer
    return false;
  }
  outgoing_.topic = topic;
  outgoing_.queuedMs = millis();
  memcpy(outgoing_.payload, payload, length + 1);
  if (live) livePending_ = true;  // before the sender can see the message
  if (xQueueSend(sendQueue_, &outgoing_, 0) != pdTRUE) {  // full: drop, never wait
    if (live) livePending_ = false;
    publishFailed_++;
    setError(ErrorKind::Outbox, 0, 0, 0, 0);
    return false;
  }
  return true;
}

void MqttService::sendTaskEntry(void *self) { static_cast<MqttService *>(self)->sendTask(); }

// The sender task: it may wait here for the network, loop() may not.
void MqttService::sendTask() {
  for (;;) {
    if (xQueueReceive(sendQueue_, &sending_, portMAX_DELAY) != pdTRUE) continue;
    send(sending_);
    if (sending_.topic == Topic::RadarLive) livePending_ = false;
  }
}

void MqttService::send(const MqttOutgoing &message) {
  char name[kTopicBufferSize];
  // The connection may be gone since publish(). These two are said only once, so they still
  // go to the client, which keeps a QoS 1 message for the next connection. All others are
  // old by then.
  const bool saidOnce = message.topic == Topic::Event || message.topic == Topic::CmdResult;
  const bool tooOld = message.topic == Topic::RadarLive &&
                      millis() - message.queuedMs >= kRadarLiveIntervalMs;
  if ((!connected_.load() && !saidOnce) || tooOld ||
      !buildTopic(message.topic, deviceId_, name, sizeof(name))) {
    publishFailed_++;
    return;
  }
  // Writes the message now. A QoS 0 message that cannot be sent is not kept by the client.
  const int id = esp_mqtt_client_publish(client_, name, message.payload,
                                         static_cast<int>(strlen(message.payload)),
                                         topicQos(message.topic),
                                         topicRetained(message.topic) ? 1 : 0);
  if (id < 0) {
    publishFailed_++;
    if (id == -2) setError(ErrorKind::Outbox, 0, 0, 0, 0);
    if (message.topic == Topic::State) stateLost_ = true;
    return;
  }
  sent_++;
}

bool MqttService::pop(MqttMessage &message) {
  return queue_ != nullptr && xQueueReceive(queue_, &message, 0) == pdTRUE;
}

void MqttService::setError(ErrorKind kind, int a, int b, int c, int d) {
  portENTER_CRITICAL(&errorLock_);
  errorKind_ = kind;
  errorA_ = a;
  errorB_ = b;
  errorC_ = c;
  errorD_ = d;
  portEXIT_CRITICAL(&errorLock_);
}

void MqttService::lastErrorText(char *out, size_t size) {
  if (out == nullptr || size == 0) return;
  portENTER_CRITICAL(&errorLock_);
  const ErrorKind kind = errorKind_;
  const int a = errorA_, b = errorB_, c = errorC_, d = errorD_;
  portEXIT_CRITICAL(&errorLock_);

  switch (kind) {
    case ErrorKind::None:
      snprintf(out, size, "none");
      break;
    case ErrorKind::Refused: {
      const char *why = "refused";
      switch (a) {
        case MQTT_CONNECTION_REFUSE_PROTOCOL:           why = "wrong protocol"; break;
        case MQTT_CONNECTION_REFUSE_ID_REJECTED:        why = "client ID rejected"; break;
        case MQTT_CONNECTION_REFUSE_SERVER_UNAVAILABLE: why = "server unavailable"; break;
        case MQTT_CONNECTION_REFUSE_BAD_USERNAME:       why = "bad user name"; break;
        case MQTT_CONNECTION_REFUSE_NOT_AUTHORIZED:     why = "wrong user name or password"; break;
        default: break;
      }
      snprintf(out, size, "broker refused the login: %s", why);
      break;
    }
    case ErrorKind::Transport:
      if (c != 0) {
        snprintf(out, size, "certificate check failed (flags 0x%x, tls 0x%x)",
                 static_cast<unsigned>(c), static_cast<unsigned>(a));
      } else {
        snprintf(out, size, "connection failed (esp 0x%x, tls %d, errno %d)",
                 static_cast<unsigned>(a), b, d);
      }
      break;
    case ErrorKind::Subscribe:
      snprintf(out, size, "subscribe failed");
      break;
    case ErrorKind::Start:
      snprintf(out, size, "the client could not be started (step %d)", a);
      break;
    case ErrorKind::Outbox:
      snprintf(out, size, "outbox full: a message was not queued");
      break;
  }
}

#endif  // ARDUINO
