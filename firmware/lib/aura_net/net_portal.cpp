#ifdef ARDUINO

#include "net_portal.h"

#include <Arduino.h>
#include <IPAddress.h>
#include <WiFi.h>
#include <WiFiManager.h>
#include <esp_mac.h>
#include <esp_random.h>
#include <esp_system.h>
#include <stdio.h>
#include <string.h>

#include "device_id.h"
#include "net_settings.h"
#include "screen_pages.h"

namespace {

// Pages of WiFiManager that setup does not need. See the header: these include the
// unauthenticated firmware upload.
constexpr const char *kDeniedPages[] = {
    "/info", "/param", "/paramsave", "/restart", "/exit", "/close", "/erase", "/status", "/update",
    "/u",
};

// Answers 403 on the pages above. WiFiManager calls this before it registers its own
// handlers, and the web server uses the first handler that matches, so these win. A
// request that has a file upload on them is not handed to WiFiManager's upload code
// either, because this handler has none.
void denyUnneededPages(WiFiManager &manager) {
  for (const char *uri : kDeniedPages) {
    manager.server->on(uri, [&manager]() { manager.server->send(403, "text/plain", "Not available"); });
  }
}

}  // namespace

bool SetupPortal::start(uint32_t nowMs, const char *currentDeviceId) {
  if (active()) return false;

  // "AURA-Setup-A1B2": the last two bytes of the station MAC address.
  uint8_t mac[6] = {};
  esp_read_mac(mac, ESP_MAC_WIFI_STA);
  snprintf(apName_, sizeof(apName_), "%s%02X%02X", kPortalApNamePrefix, mac[4], mac[5]);

  // A new password every time, from the hardware random generator (truly random while
  // the radio is on, which it is: the WiFi service has started). Never printed.
  uint32_t words[kApPasswordLength];
  for (uint32_t &word : words) word = esp_random();
  const bool made = makeApPassword(words, kApPasswordLength, password_, sizeof(password_));
  memset(words, 0, sizeof(words));
  if (!made) {
    memset(password_, 0, sizeof(password_));
    return false;
  }

  snprintf(deviceId_, sizeof(deviceId_), "%s", currentDeviceId != nullptr ? currentDeviceId : "");
  closeRequested_ = false;
  closeReason_ = PortalEnd::Cancelled;
  saved_ = false;
  deviceIdSaved_ = false;
  deviceIdRejected_ = false;
  end_ = PortalEnd::None;
  lastUseMs_ = nowMs;
  state_ = State::Starting;

  const BaseType_t created =
      xTaskCreatePinnedToCore(taskEntry, "aura_portal", kPortalTaskStackBytes, this,
                              kPortalTaskPriority, nullptr, kPortalTaskCore);
  if (created != pdPASS) {
    state_ = State::Idle;
    memset(password_, 0, sizeof(password_));
    return false;
  }
  return true;
}

void SetupPortal::requestClose(PortalEnd why) {
  if (!active()) return;
  closeReason_ = why;
  closeRequested_ = true;
}

void SetupPortal::update(uint32_t nowMs) {
  const State state = state_.load();
  if (state == State::Open && nowMs - lastUseMs_.load() >= kPortalIdleTimeoutMs) {
    requestClose(PortalEnd::TimedOut);
  }
  if (state == State::Ended) {
    // The task is gone and WiFiManager is destroyed: wipe the password, publish the result.
    memset(password_, 0, sizeof(password_));
    result_.ready = true;
    result_.end = end_.load();
    result_.deviceIdSaved = deviceIdSaved_.load();
    result_.deviceIdRejected = deviceIdRejected_.load();
    state_ = State::Idle;
  }
}

bool SetupPortal::takeResult(PortalResult &result) {
  if (!result_.ready) return false;
  result = result_;
  result_ = PortalResult();
  return true;
}

uint32_t SetupPortal::secondsLeft(uint32_t nowMs) const {
  if (!active()) return 0;
  const uint32_t used = nowMs - lastUseMs_.load();
  if (used >= kPortalIdleTimeoutMs) return 0;
  return (kPortalIdleTimeoutMs - used + 999) / 1000;
}

void SetupPortal::taskEntry(void *self) {
  static_cast<SetupPortal *>(self)->run();
  vTaskDelete(nullptr);
}

void SetupPortal::run() {
  {
    WiFiManager manager;
    manager.setDebugOutput(false);
    manager.setConfigPortalBlocking(false);  // process() below, no blocking loop inside
    manager.setConfigPortalTimeout(0);       // the idle time is kept by update(), which also shows it
    manager.setCaptivePortalEnable(false);   // no 2 s wait on save; the OLED gives the address
    manager.setSaveConnect(false);           // store the login only: connect after the portal closes
    manager.setSaveConnectTimeout(kPortalSaveConnectTimeoutS);
    manager.setShowPassword(false);          // never show the stored password on a page
    manager.setShowInfoErase(false);
    manager.setShowInfoUpdate(false);
    manager.setTitle("AURA setup");
    static const char *const kMenu[] = {"wifi"};
    manager.setMenu(const_cast<const char **>(kMenu), 1);
    // The address that the OLED shows (kSetupPageAddress).
    IPAddress address;
    address.fromString(kSetupPageAddress);
    manager.setAPStaticIPConfig(address, address, IPAddress(255, 255, 255, 0));
    manager.setWebServerCallback([&manager]() { denyUnneededPages(manager); });

    // The one extra field. The HTML pattern is a convenience; the real check is
    // isValidDeviceId() in the callback below.
    WiFiManagerParameter deviceIdField(
        "device_id", "Device ID (3 to 24 characters: a to z, 0 to 9, -)", deviceId_,
        static_cast<int>(kDeviceIdMaxLength),
        "pattern=\"[a-z][a-z0-9\\-]{2,23}\" required autocapitalize=\"none\" autocorrect=\"off\"");
    manager.addParameter(&deviceIdField);
    manager.setSaveParamsCallback([this, &deviceIdField]() {
      const char *value = deviceIdField.getValue();
      if (isValidDeviceId(value)) {
        if (strcmp(value, deviceId_) != 0 && NetSettings::write(value)) deviceIdSaved_ = true;
      } else {
        deviceIdRejected_ = true;
      }
      saved_ = true;  // closes the portal, also when the form had no WiFi name
    });
    manager.setSaveConfigCallback([this]() { saved_ = true; });

    // Non-blocking: returns false even when the hotspot started, so ask it.
    manager.startConfigPortal(apName_, password_);
    if (!manager.getConfigPortalActive()) {
      end_ = PortalEnd::Failed;
    } else {
      state_ = State::Open;
      while (!closeRequested_.load() && !saved_.load()) {
        manager.process();  // may wait inside (scan, save): this task only
        vTaskDelay(pdMS_TO_TICKS(kPortalTaskPollMs));
      }
      state_ = State::Closing;
      end_ = saved_.load() ? PortalEnd::Saved : closeReason_.load();
      manager.stopConfigPortal();  // waits about 1 s
    }
  }  // WiFiManager is destroyed here: its copy of the WiFi login is freed
  state_ = State::Ended;
}

#endif  // ARDUINO
