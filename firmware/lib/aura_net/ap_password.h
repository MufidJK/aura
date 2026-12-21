// The password of the setup hotspot "AURA-Setup-XXXX". Plain C++ with no Arduino or
// library headers, so it can be unit-tested on a computer.
//
// The caller passes random 32-bit words (on the device: esp_random(), called after
// the WiFi radio is on, which is when the ESP32 hardware generator is truly random).
// One word makes one character. The password is shown only on the OLED, never in
// the serial log.
//
// The alphabet has no characters that look alike: no 0, O, 1, l, I. It has 57
// characters, so a password has about 58 bits. A word is reduced with "% 57"; the
// bias of that is below 57 / 2^32 for each character, which does not matter here.

#pragma once

#include <stddef.h>
#include <stdint.h>

// WPA2 needs 8 to 63 characters; WiFiManager refuses anything else.
constexpr size_t kApPasswordLength = 10;
// A buffer for the password and the terminating zero.
constexpr size_t kApPasswordSize = kApPasswordLength + 1;

// 2-9, A-Z without I and O, a-z without l.
constexpr char kApPasswordAlphabet[] =
    "23456789ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz";

// Writes kApPasswordLength characters and the terminating zero into out, from the
// first kApPasswordLength words (more are ignored). False, with an empty string in
// out when size is not 0, if there are fewer words, the buffer is smaller than
// kApPasswordSize, or a pointer is nullptr.
bool makeApPassword(const uint32_t *words, size_t wordCount, char *out, size_t size);
