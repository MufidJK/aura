#ifdef ARDUINO

#include "net_wifi.h"

#include <Arduino.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <stdio.h>
#include <string.h>

#include "net_config.h"

void WifiService::begin() {
  WiFi.persistent(true);  // the login is kept in flash by the WiFi stack
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  // Runs in the WiFi event task: only sets flags (the lambda does not outlive *this).
  WiFi.onEvent([this](arduino_event_id_t event, arduino_event_info_t info) {
    switch (event) {
      case ARDUINO_EVENT_WIFI_STA_GOT_IP:
        up_ = true;
        justUp_ = true;
        break;
      case ARDUINO_EVENT_WIFI_STA_LOST_IP:
        up_ = false;
        break;
      case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
        up_ = false;
        lastReason_ = info.wifi_sta_disconnected.reason;
        disconnects_++;
        break;
      case ARDUINO_EVENT_WIFI_AP_STACONNECTED:
        stationJoined_ = true;
        break;
      default:
        break;
    }
  });
  if (hasStoredLogin()) WiFi.begin();  // no arguments: the stored login
}

void WifiService::update(uint32_t nowMs, bool portalOpen) {
  if (portalOpen || up_.load()) {
    lastRetryMs_ = nowMs;
    return;
  }
  if (nowMs - lastRetryMs_ < kWifiRetryIntervalMs) return;
  lastRetryMs_ = nowMs;
  if ((WiFi.getMode() & WIFI_MODE_STA) == 0 || !hasStoredLogin()) return;
  WiFi.reconnect();  // esp_wifi_connect(): returns at once, the result comes as an event
}

bool WifiService::hasStoredLogin() const {
  wifi_config_t config;
  memset(&config, 0, sizeof(config));
  const bool has = esp_wifi_get_config(WIFI_IF_STA, &config) == ESP_OK && config.sta.ssid[0] != 0;
  memset(&config, 0, sizeof(config));  // the password was in it: do not leave it on the stack
  return has;
}

void WifiService::storedSsid(char *out, size_t size) const {
  if (out == nullptr || size == 0) return;
  out[0] = '\0';
  wifi_config_t config;
  memset(&config, 0, sizeof(config));
  if (esp_wifi_get_config(WIFI_IF_STA, &config) == ESP_OK) {
    // The SSID is up to 32 bytes and not necessarily terminated.
    size_t length = 0;
    while (length < sizeof(config.sta.ssid) && config.sta.ssid[length] != 0) length++;
    if (length >= size) length = size - 1;
    memcpy(out, config.sta.ssid, length);
    out[length] = '\0';
  }
  memset(&config, 0, sizeof(config));
}

void WifiService::localIp(char *out, size_t size) const {
  if (out == nullptr || size == 0) return;
  snprintf(out, size, "%s", WiFi.localIP().toString().c_str());
}

int8_t WifiService::rssi() const { return up_.load() ? WiFi.RSSI() : 0; }

void WifiService::connectNow() {
  if ((WiFi.getMode() & WIFI_MODE_STA) == 0) WiFi.mode(WIFI_STA);
  if (hasStoredLogin()) WiFi.begin();
}

void WifiService::forget() {
  up_ = false;
  WiFi.disconnectAsync(false, true);  // eraseap: the stored login is erased from flash
}

const char *WifiService::lastDisconnectText() const {
  switch (lastReason_.load()) {
    case 0:                                       return "none yet";
    case WIFI_REASON_AUTH_EXPIRE:
    case WIFI_REASON_AUTH_LEAVE:                  return "authentication expired or left";
    case WIFI_REASON_ASSOC_LEAVE:                 return "router dropped us";
    case WIFI_REASON_BEACON_TIMEOUT:              return "router out of range (beacon timeout)";
    case WIFI_REASON_NO_AP_FOUND:
    case WIFI_REASON_NO_AP_FOUND_W_COMPATIBLE_SECURITY:
    case WIFI_REASON_NO_AP_FOUND_IN_AUTHMODE_THRESHOLD: return "network not found";
    case WIFI_REASON_AUTH_FAIL:
    case WIFI_REASON_HANDSHAKE_TIMEOUT:           return "wrong password, or the router refused";
    case WIFI_REASON_ASSOC_FAIL:
    case WIFI_REASON_CONNECTION_FAIL:             return "could not join the network";
    default:                                      return "other reason";
  }
}

#endif  // ARDUINO
