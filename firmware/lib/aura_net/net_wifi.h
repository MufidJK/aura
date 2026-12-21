// The WiFi connection (station mode): connects with the login that the WiFi stack
// keeps in flash, reconnects by itself, and tells loop() what happened. Arduino
// only: the file is empty on the computer.
//
// Nothing here waits for the network. The WiFi events arrive in the WiFi task, and only
// set flags and counters that loop() reads. The WiFi password is never read by this
// code and never printed: only the SSID is.

#pragma once

#ifdef ARDUINO

#include <stddef.h>
#include <stdint.h>

#include <atomic>

class WifiService {
 public:
  // Station mode, automatic reconnect, events. Connects at once if a login is stored.
  void begin();

  // Call in loop(). When the WiFi is down and a login is stored, asks the stack to
  // connect again every kWifiRetryIntervalMs (it does not wait for the result): the
  // stack retries by itself after most losses, but not after "authentication failed".
  // Does nothing while the setup portal is open (it uses the radio).
  void update(uint32_t nowMs, bool portalOpen);

  // Connected and has an IP address.
  bool up() const { return up_.load(); }
  // True once after each time the connection came up.
  bool takeJustUp() { return justUp_.exchange(false); }
  // True once for each phone that joins the setup hotspot (restarts the portal timer).
  bool takeStationJoined() { return stationJoined_.exchange(false); }

  // A login is stored in flash.
  bool hasStoredLogin() const;
  // The stored network name (empty if none). Never the password.
  void storedSsid(char *out, size_t size) const;
  // The IP address as text ("0.0.0.0" when not connected).
  void localIp(char *out, size_t size) const;
  int8_t rssi() const;

  // Connects with the stored login (after the portal saved a new one).
  void connectNow();
  // Erases the stored login from flash and disconnects. Does not wait.
  void forget();

  // The reason of the last disconnect (the wifi_err_reason_t number, 0 = none yet), a
  // short text for it, and how many there were since boot.
  uint8_t lastDisconnectReason() const { return lastReason_.load(); }
  const char *lastDisconnectText() const;
  uint32_t disconnectCount() const { return disconnects_.load(); }

 private:
  std::atomic<bool> up_{false};
  std::atomic<bool> justUp_{false};
  std::atomic<bool> stationJoined_{false};
  std::atomic<uint8_t> lastReason_{0};
  std::atomic<uint32_t> disconnects_{0};
  uint32_t lastRetryMs_ = 0;
};

#endif  // ARDUINO
