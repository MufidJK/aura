// AURA hardware test, block 2: board check.
//
// Checks that the board has 16 MB of flash and 8 MB of PSRAM, prints a report
// on the serial monitor, and blinks the onboard RGB LED green.
// It starts no radio and drives no pin except the RGB LED (Serial uses UART0).
//
// Run from the firmware/ folder:
//   pio run -e test-block2 -t upload
//   pio device monitor

#include <Arduino.h>
#include <esp_flash.h>
#include <esp_idf_version.h>
#include <esp_mac.h>
#include <esp_system.h>

// The onboard RGB LED is on GPIO38 on board v1.1 and on GPIO48 on board v1.0.
// For a v1.0 board, add -DAURA_RGB_LED_PIN=48 to build_flags in platformio.ini.
#ifndef AURA_RGB_LED_PIN
#define AURA_RGB_LED_PIN 38
#endif

namespace {

constexpr uint32_t kSerialBaud = 115200;
constexpr uint32_t kMonitorAttachDelayMs = 1000;
constexpr uint32_t kLedToggleIntervalMs = 500;  // on + off = one blink per second
constexpr uint32_t kHeartbeatIntervalMs = 10000;
constexpr uint8_t kLedBrightness = 20;  // out of 255, full power is dazzling

constexpr uint32_t kBytesPerMiB = 1024 * 1024;
constexpr uint32_t kExpectedFlashBytes = 16 * kBytesPerMiB;
// 7.5 MiB, not 8: the usable size of an 8 MB PSRAM is slightly below 8 MiB.
constexpr uint32_t kMinPsramBytes = 15 * kBytesPerMiB / 2;

bool boardPassed = false;

const char *resultText() {
  return boardPassed ? "BLOCK 2 RESULT: PASS" : "BLOCK 2 RESULT: FAIL";
}

const char *resetReasonText(esp_reset_reason_t reason) {
  switch (reason) {
    case ESP_RST_POWERON:    return "power on or RST button";
    case ESP_RST_EXT:        return "external reset pin";
    case ESP_RST_SW:         return "software restart";
    case ESP_RST_PANIC:      return "crash (panic)";
    case ESP_RST_INT_WDT:    return "interrupt watchdog";
    case ESP_RST_TASK_WDT:   return "task watchdog";
    case ESP_RST_WDT:        return "other watchdog";
    case ESP_RST_DEEPSLEEP:  return "wake from deep sleep";
    case ESP_RST_BROWNOUT:   return "brownout (supply voltage too low)";
    case ESP_RST_SDIO:       return "SDIO";
    case ESP_RST_USB:        return "USB peripheral";
    case ESP_RST_JTAG:       return "JTAG";
    case ESP_RST_EFUSE:      return "eFuse error";
    case ESP_RST_PWR_GLITCH: return "power glitch";
    case ESP_RST_CPU_LOCKUP: return "CPU lockup";
    default:                 return "unknown";
  }
}

// Flash size from the build settings, as recorded in the firmware image header.
// Not ESP.getFlashChipSize(): in core 3.3.13 it derives the size from the chip
// ID, so it would only repeat the physical size. Returns 0 on a read error.
uint32_t configuredFlashBytes() {
  uint32_t bytes = 0;
  // nullptr selects the main flash chip.
  if (esp_flash_get_size(nullptr, &bytes) != ESP_OK) {
    return 0;
  }
  return bytes;
}

// Size read from the flash chip itself, independent of the build settings.
// Returns 0 if the chip cannot be read.
uint32_t physicalFlashBytes() {
  uint32_t bytes = 0;
  // nullptr selects the main flash chip.
  if (esp_flash_get_physical_size(nullptr, &bytes) != ESP_OK) {
    return 0;
  }
  return bytes;
}

void printSize(const char *label, uint32_t bytes) {
  Serial.printf("%s: %lu bytes (%.2f MiB)\n", label,
                static_cast<unsigned long>(bytes),
                static_cast<double>(bytes) / kBytesPerMiB);
}

void printCheck(bool passed, const char *what) {
  Serial.printf("[%s] %s\n", passed ? "PASS" : "FAIL", what);
}

void printStationMac() {
  uint8_t mac[6] = {};
  // Reads the factory address without starting WiFi.
  const esp_err_t error = esp_read_mac(mac, ESP_MAC_WIFI_STA);
  if (error != ESP_OK) {
    Serial.printf("WiFi station MAC: read failed (%s)\n", esp_err_to_name(error));
    return;
  }
  Serial.printf("WiFi station MAC: %02X:%02X:%02X:%02X:%02X:%02X\n",
                mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
}

// Prints the board report and stores the overall result for the heartbeat.
void runBoardCheck() {
  const uint32_t flashBytes = physicalFlashBytes();
  const uint32_t psramBytes = ESP.getPsramSize();
  // The revision is encoded as major * 100 + minor.
  const uint16_t revision = ESP.getChipRevision();

  Serial.println();
  Serial.println("AURA boot OK");
  Serial.printf("Chip: %s, revision v%u.%u, %u cores, %lu MHz\n",
                ESP.getChipModel(), revision / 100, revision % 100,
                ESP.getChipCores(),
                static_cast<unsigned long>(ESP.getCpuFreqMHz()));
  printSize("Flash size (build settings)", configuredFlashBytes());
  printSize("Flash size (physical chip)", flashBytes);
  printSize("PSRAM size", psramBytes);
  printSize("PSRAM free", ESP.getFreePsram());
  printSize("Free heap", ESP.getFreeHeap());
  Serial.printf("Reset reason: %s\n", resetReasonText(esp_reset_reason()));
  printStationMac();
  Serial.printf("Arduino core: %s\n", ESP_ARDUINO_VERSION_STR);
  Serial.printf("ESP-IDF: %s\n", esp_get_idf_version());

  const bool flashOk = flashBytes == kExpectedFlashBytes;
  const bool psramOk = psramBytes >= kMinPsramBytes;

  Serial.println();
  printCheck(flashOk, "physical flash size is 16 MB");
  printCheck(psramOk, "PSRAM found, at least 7.5 MiB");
  if (psramBytes == 0) {
    Serial.println(
        "PSRAM not found: check that the board in platformio.ini is "
        "esp32-s3-devkitc1-n16r8 (octal PSRAM), or the board is not an N16R8");
  }

  boardPassed = flashOk && psramOk;
  Serial.println(resultText());
}

void blinkLed(uint32_t now) {
  static uint32_t lastToggleMs = 0;
  static bool ledOn = false;

  if (now - lastToggleMs < kLedToggleIntervalMs) {
    return;
  }
  lastToggleMs = now;
  ledOn = !ledOn;
  rgbLedWrite(AURA_RGB_LED_PIN, 0, ledOn ? kLedBrightness : 0, 0);
}

// Repeats the result, so someone who opens the monitor late still sees it.
void printHeartbeat(uint32_t now) {
  static uint32_t lastBeatMs = 0;

  if (now - lastBeatMs < kHeartbeatIntervalMs) {
    return;
  }
  lastBeatMs = now;
  Serial.printf("Uptime %lu s, free heap %lu bytes, %s\n",
                static_cast<unsigned long>(now / 1000),
                static_cast<unsigned long>(ESP.getFreeHeap()), resultText());
}

}  // namespace

void setup() {
  Serial.begin(kSerialBaud);
  delay(kMonitorAttachDelayMs);  // time for the serial monitor to attach
  runBoardCheck();
}

void loop() {
  const uint32_t now = millis();
  blinkLed(now);
  printHeartbeat(now);
}
