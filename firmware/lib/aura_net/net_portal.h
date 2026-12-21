// The WiFi setup hotspot (decision 5 in docs/design/ARCHITECTURE.md): tzapu WiFiManager
// with a random WPA2 password that is shown only on the OLED. Arduino only: the file is
// empty on the computer.
//
// WHY A TASK. WiFiManager waits inside its own calls: a WiFi scan whenever the page is
// opened, a short wait when the WiFi is saved, and a 1 s wait when it closes. Called
// from loop() these would stall it for seconds (NFR-03, and the 5 s loop watchdog). So
// the portal lives in its own low-priority task on the WiFi core. loop() only starts
// it, asks it to close, and reads atomic flags: it never calls WiFiManager.
//
// SAFETY OF THE PAGE. WiFiManager registers more pages than setup needs, among them an
// unauthenticated firmware upload (/update, /u), /erase, /restart, /exit, and /close.
// They are all answered with 403 here, and the menu shows only the WiFi page. What
// still protects the rest is the WPA2 password of the hotspot (10 random characters, a
// new one each time) and the short time the hotspot is open.
//
// The WiFi password that the user types goes straight to the WiFi stack, which stores
// it. This code never reads it, never prints it, and WiFiManager's copy is freed when
// the task ends.
//
// WiFiManager debug output (which can print the hotspot password) is compiled out with
// -DWM_NODEBUG in platformio.ini, and also switched off at run time.

#pragma once

#ifdef ARDUINO

#include <stddef.h>
#include <stdint.h>

#include <atomic>

#include "ap_password.h"
#include "net_config.h"

enum class PortalEnd : uint8_t {
  None,       // still open, or nothing happened yet
  Saved,      // the user saved the form: the WiFi login and the device ID are stored
  TimedOut,   // closed after kPortalIdleTimeoutMs
  Cancelled,  // closed on request (a long press of button 2, or "wifi setup" again)
  Failed,     // the hotspot could not be started
};

struct PortalResult {
  bool ready = false;  // false: no portal has ended since the last takeResult()
  PortalEnd end = PortalEnd::None;
  bool deviceIdSaved = false;     // a valid device ID was stored in flash
  bool deviceIdRejected = false;  // the form had a device ID that is not valid: ignored
};

class SetupPortal {
 public:
  // Opens the hotspot: makes the name and a new random password (call after the WiFi
  // is started, so that esp_random() is truly random), and starts the task. False if
  // it is already open or the task could not be made. Does not wait.
  bool start(uint32_t nowMs, const char *currentDeviceId);

  // Asks the task to close the hotspot (it closes within about 1 to 2 s). Does not wait.
  void requestClose(PortalEnd why);

  // Call in loop(): closes after the idle time, and, once the task has ended, wipes the
  // password and makes the result available.
  void update(uint32_t nowMs);

  // A phone joined the hotspot: restart the idle time.
  void noteUse(uint32_t nowMs) { lastUseMs_ = nowMs; }

  // Starting, open, or closing: the hotspot or its task still exists. The screen
  // shows the setup page, and the WiFi service does not reconnect.
  bool active() const { return state_.load() != State::Idle && state_.load() != State::Ended; }

  // The result of the portal that has just ended, once.
  bool takeResult(PortalResult &result);

  // Seconds until it closes for being idle (0 when not active).
  uint32_t secondsLeft(uint32_t nowMs) const;

  // The hotspot name, "AURA-Setup-A1B2": printing it is fine.
  const char *apName() const { return apName_; }
  // The hotspot password: only while active, only for the OLED. nullptr otherwise.
  const char *password() const { return active() ? password_ : nullptr; }

 private:
  enum class State : uint8_t { Idle, Starting, Open, Closing, Ended };

  static void taskEntry(void *self);
  void run();

  std::atomic<State> state_{State::Idle};
  std::atomic<bool> closeRequested_{false};
  std::atomic<PortalEnd> closeReason_{PortalEnd::Cancelled};
  std::atomic<bool> saved_{false};
  std::atomic<bool> deviceIdSaved_{false};
  std::atomic<bool> deviceIdRejected_{false};
  std::atomic<PortalEnd> end_{PortalEnd::None};
  std::atomic<uint32_t> lastUseMs_{0};
  PortalResult result_;
  char apName_[kPortalApNameSize] = {};
  char password_[kApPasswordSize] = {};
  char deviceId_[32] = {};  // the ID shown in the form when it opens
};

#endif  // ARDUINO
