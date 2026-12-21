// What the chip can tell about itself, for the boot lines and the system page.
// (Copied from the block 2 test, which stays unchanged: a later cleanup can move
// both to one library.)

#pragma once

#include <esp_system.h>
#include <stdint.h>

// Short text for the reset reason, at most 13 characters so that it fits the
// system page: "power-on", "software", "panic", "task watchdog", "brownout", and
// so on. On the ESP32-S3 the RST button gives "power-on" too.
const char *resetReasonText(esp_reset_reason_t reason);

// Size of the flash chip itself, read from the chip, not from the build
// settings. 0 if it cannot be read.
uint32_t physicalFlashBytes();
