#ifdef ARDUINO

#include "net_ntp.h"

#include <Arduino.h>
#include <esp_sntp.h>
#include <time.h>

#include "net_config.h"

std::atomic<bool> NtpSync::synced_{false};
std::atomic<uint32_t> NtpSync::syncCount_{0};

void NtpSync::onSynchronised(struct timeval *) {
  syncCount_++;
  synced_ = true;
}

void NtpSync::start() {
  sntp_set_time_sync_notification_cb(onSynchronised);
  // kNtpServer is a string literal: the SNTP client keeps the pointer. UTC offset 0,
  // no daylight saving.
  configTime(0, 0, kNtpServer);
}

uint32_t NtpSync::utcNow() { return static_cast<uint32_t>(time(nullptr)); }

#endif  // ARDUINO
