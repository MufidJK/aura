// The rules for the MQTT broker settings, as plain C++ (no Arduino, no library
// headers) so they can be unit-tested on a computer.
//
// The rule (PRD SR-10, with the exception decided 21 Dec 2026 by Raden): TLS may be off
// only for a LAN test broker (for example Mosquitto on a laptop on the same WiFi); it
// is required for any hosted broker. TLS is the default. What counts as a LAN broker is
// decided here, by the host in secrets.h, so a mistake in secrets.h can never send the
// password in clear text over the internet: the settings are refused and MQTT stays off.

#pragma once

#include <stddef.h>
#include <stdint.h>

// The longest host name that is looked at (the DNS limit). Longer is never a LAN host.
constexpr size_t kMaxHostLength = 253;

// True only for:
//   - an IPv4 address in 10.0.0.0/8, 172.16.0.0/12, or 192.168.0.0/16, written as four
//     decimal numbers with no leading zeros (some parsers read "010" as octal);
//   - a name that ends in ".local" (upper or lower case), made of letters, digits, "-",
//     "_" and dots, with no empty label and no trailing dot.
// Everything else is false: public addresses, other names, "localhost", 127.x, an empty
// string, a name longer than 253 characters, and nullptr.
bool isLanHost(const char *host);

// Why the settings are refused. Ok is 0.
enum class BrokerCheck : uint8_t {
  Ok = 0,
  PlainToNonLan,        // plain MQTT to a host that is not a LAN host
  PortZero,             // port 0
  CustomCaWithoutTls,   // MQTT_CA_PEM with MQTT_TLS 0
};

// Checks the settings of secrets.h. The first rule that fails wins, in the order of the
// enum. Ok means the client may be started.
BrokerCheck checkBrokerConfig(const char *host, uint16_t port, bool tls, bool hasCustomCa);

// The reason as a short text (for the boot log, the "mqtt" command, and the net line).
// Never contains a credential. "ok" for Ok.
const char *brokerCheckText(BrokerCheck check);

// Builds "mqtts://host:port" (tls) or "mqtt://host:port" into out. False, with an empty
// string in out when there is room for it, if a pointer is null, the host is empty or
// too long, the port is 0, or the result does not fit.
bool buildBrokerUri(char *out, size_t size, const char *host, uint16_t port, bool tls);
