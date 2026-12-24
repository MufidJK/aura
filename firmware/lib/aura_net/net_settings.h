// The device ID, kept in flash (Preferences, namespace "aura", key "device_id").
// This and the WiFi login (kept by the WiFi stack in its own NVS area) are the only
// things this version writes to flash. Arduino only: the file is empty on the computer.
//
// The ID is the second level of every MQTT topic (aura/<id>/...) and the MQTT client
// ID. It is not a secret.

#pragma once

#ifdef ARDUINO

#include <stddef.h>

#include "device_id.h"

class NetSettings {
 public:
  // Reads the stored ID. Uses kDefaultDeviceId when there is none, or when the stored
  // text is not a valid ID.
  void load();

  const char *deviceId() const { return deviceId_; }
  // True if the ID came from flash (setup was done), false for the default.
  bool stored() const { return stored_; }

  // Writes an ID to flash. False if it is not valid or the write failed. It does not
  // change deviceId(): call load() afterwards. Safe to call from another task.
  static bool write(const char *id);

  // Removes the stored ID (the next load() gives the default). False if it failed.
  static bool forget();

 private:
  char deviceId_[kDeviceIdBufferSize] = {};
  bool stored_ = false;
};

#endif  // ARDUINO
