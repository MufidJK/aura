// The words of AC control: power state, command, and who asks. Plain C++ with no
// Arduino or library headers, so it can be unit-tested on a computer.

#pragma once

#include <stdint.h>

// What AURA believes about the AC power. Unknown until AURA sends a command or
// hears the original remote with a code whose power state can be read. The numbers
// are repeated in lib/aura_ui/status_text (formatAcLine) and pinned in a test.
enum class AcPowerState : uint8_t { Unknown = 0, Off = 1, On = 2 };

enum class AcCommand : uint8_t { Off = 0, On = 1 };

// Who asks for a command. Network is a command that came over MQTT: the safety gate
// treats it like a manual source (button, serial), not like the automation. The
// schedule comes in a later version.
enum class AcSource : uint8_t { Button = 0, Serial = 1, Automation = 2, Network = 3 };

// "unknown", "off", "on"; "?" for any other value.
const char *acPowerStateText(AcPowerState power);
// "off", "on"; "?" for any other value.
const char *acCommandText(AcCommand command);
// "button", "serial", "automation", "app" (Network: the value of ac.source in
// SCHEMA.md); "?" for any other value.
const char *acSourceText(AcSource source);
