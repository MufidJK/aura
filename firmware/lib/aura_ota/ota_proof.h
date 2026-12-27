// The proof that somebody knows the update password (docs/design/OTA.md section 4). The password
// itself is never sent. Plain C++, so it can be unit-tested on a computer.
//
// proof = HMAC-SHA256(key: the password, text: the text below), written as 64 lowercase
// hexadecimal digits. The HMAC is not here: the device takes it from mbedTLS and the app from
// the browser. Raden agreed to it on 27 December 2026 (section 9 of the design).

#pragma once

#include <stddef.h>
#include <stdint.h>

constexpr size_t kOtaMacBytes = 32;

// "aura-ota\n<device id>\n<version>\n<command id>". The command id is last, because it is the
// only part that may hold any character. Returns the length without the terminating zero, or 0
// when a part is missing or the buffer is too small (nothing is cut).
size_t buildOtaProofText(char *buffer, size_t size, const char *deviceId, const char *version,
                         const char *commandId);

// Whether `proof` is `mac` in hexadecimal. The time it takes does not depend on where the first
// wrong digit is.
bool otaProofMatches(const char *proof, const uint8_t (&mac)[kOtaMacBytes]);
