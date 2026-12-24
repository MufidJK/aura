#include "broker_config.h"

#include <stdio.h>
#include <string.h>

namespace {

char lower(char c) { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c; }

bool isDigit(char c) { return c >= '0' && c <= '9'; }

// Reads exactly "a.b.c.d": decimal, 1 to 3 digits per number, no leading zero, 0..255.
bool parseIpv4(const char *text, size_t length, unsigned octet[4]) {
  size_t pos = 0;
  for (int part = 0; part < 4; part++) {
    const size_t start = pos;
    unsigned value = 0;
    while (pos < length && isDigit(text[pos])) {
      value = value * 10 + static_cast<unsigned>(text[pos] - '0');
      pos++;
      if (pos - start > 3) return false;
    }
    const size_t digits = pos - start;
    if (digits == 0) return false;
    if (digits > 1 && text[start] == '0') return false;  // leading zero
    if (value > 255) return false;
    octet[part] = value;
    if (part < 3) {
      if (pos >= length || text[pos] != '.') return false;
      pos++;
    }
  }
  return pos == length;
}

bool isLanName(const char *host, size_t length) {
  static const char kSuffix[] = ".local";
  const size_t suffixLength = sizeof(kSuffix) - 1;
  if (length <= suffixLength) return false;  // ".local" alone is not a name
  for (size_t i = 0; i < suffixLength; i++) {
    if (lower(host[length - suffixLength + i]) != kSuffix[i]) return false;
  }
  bool labelStart = true;  // an empty label (a leading dot or two dots) is refused
  for (size_t i = 0; i < length; i++) {
    const char c = host[i];
    if (c == '.') {
      if (labelStart) return false;
      labelStart = true;
      continue;
    }
    const bool ok = isDigit(c) || (lower(c) >= 'a' && lower(c) <= 'z') || c == '-' || c == '_';
    if (!ok) return false;
    labelStart = false;
  }
  return !labelStart;  // false for a trailing dot
}

}  // namespace

bool isLanHost(const char *host) {
  if (host == nullptr) return false;
  // strnlen is not in every C library; the limit is checked by hand.
  size_t length = 0;
  while (length <= kMaxHostLength && host[length] != '\0') length++;
  if (length == 0 || length > kMaxHostLength) return false;

  unsigned octet[4];
  if (parseIpv4(host, length, octet)) {
    if (octet[0] == 10) return true;
    if (octet[0] == 172 && octet[1] >= 16 && octet[1] <= 31) return true;
    if (octet[0] == 192 && octet[1] == 168) return true;
    return false;
  }
  return isLanName(host, length);
}

BrokerCheck checkBrokerConfig(const char *host, uint16_t port, bool tls, bool hasCustomCa) {
  if (!tls && !isLanHost(host)) return BrokerCheck::PlainToNonLan;
  if (port == 0) return BrokerCheck::PortZero;
  if (hasCustomCa && !tls) return BrokerCheck::CustomCaWithoutTls;
  return BrokerCheck::Ok;
}

const char *brokerCheckText(BrokerCheck check) {
  switch (check) {
    case BrokerCheck::Ok:                 return "ok";
    case BrokerCheck::PlainToNonLan:      return "plain MQTT is only allowed to a LAN broker";
    case BrokerCheck::PortZero:           return "the broker port is 0";
    case BrokerCheck::CustomCaWithoutTls: return "a custom CA needs MQTT_TLS 1";
  }
  return "unknown problem";
}

bool buildBrokerUri(char *out, size_t size, const char *host, uint16_t port, bool tls) {
  if (out == nullptr || size == 0) return false;
  out[0] = '\0';
  if (host == nullptr || host[0] == '\0' || port == 0) return false;
  const int written = snprintf(out, size, "%s://%s:%u", tls ? "mqtts" : "mqtt", host,
                               static_cast<unsigned>(port));
  if (written < 0 || static_cast<size_t>(written) >= size) {
    out[0] = '\0';
    return false;
  }
  return true;
}
