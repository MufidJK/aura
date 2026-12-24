// The SNTP client (pool.ntp.org, UTC). It only keeps the system clock right; whether
// the RTC is corrected is decided by clock_sync.h and done by the application. Arduino
// only: the file is empty on the computer.
//
// The "synchronised" callback runs in the network stack's task and only sets a flag.

#pragma once

#ifdef ARDUINO

#include <stdint.h>

#include <atomic>

class NtpSync {
 public:
  // (Re)starts the SNTP client. Call it from loop() when the WiFi comes up: a restart
  // sends the first request at once instead of waiting out the retry delay of a client
  // that started while there was no network.
  void start();

  // True once for each completed synchronisation.
  bool takeSynced() { return synced_.exchange(false); }
  uint32_t syncCount() const { return syncCount_.load(); }

  // The system clock in Unix seconds (UTC). Only meaningful after a synchronisation.
  static uint32_t utcNow();

 private:
  static void onSynchronised(struct timeval *);
  static std::atomic<bool> synced_;
  static std::atomic<uint32_t> syncCount_;
};

#endif  // ARDUINO
