// Parser of the `cmd` message (SCHEMA.md v0.3 section 4.1). Plain C++ with no Arduino
// headers (it uses ArduinoJson, which is header-only), so it can be unit-tested on a
// computer.
//
// The parser only decides whether a message is a command this firmware may act on.
// It never touches the AC: an accepted ac_set is still asked of the safety gate by
// requestAc() in src/app/main.cpp, with the source AcSource::Network.
//
// Accepted:
//   {"v":1,"id":"...","type":"ac_set","power":"on"|"off"}
//   {"v":1,"id":"...","type":"ping"}
//   {"v":1,"id":"...","type":"radar_live"}   starts or renews the live radar data; it
//                                            never touches the AC
// Other fields are ignored, except mode, setpoint_c, and fan of an ac_set (see below).
//
// Rejected, each with a reason of SCHEMA.md v0.3 (reason.h):
//   invalid      not JSON, not an object, longer than 512 bytes, `v` is not the number
//                1, `id` missing / not a string / empty / longer than 32 bytes, `type`
//                missing or unknown, an ac_set with no `power` or a `power` that is not
//                "on" or "off"
//   unsupported  an ac_set that has `mode`, `setpoint_c`, or `fan` (even as null: this
//                version has learned ON and OFF codes only), and the types ir_send and
//                ir_learn (never over the network in this version)
// The checks are made in this order: size, JSON, object, id, v, type, power, then the
// unsupported fields.

#pragma once

#include <stddef.h>
#include <stdint.h>

constexpr size_t kMaxCommandPayloadBytes = 512;
constexpr size_t kMaxCommandIdLength = 32;

enum class CommandType : uint8_t { AcSet, Ping, RadarLive };

struct ParsedCommand {
  bool ok = false;
  // Static text (reason.h) when !ok; nullptr when ok.
  const char *reason = nullptr;
  // An id was read, so that an answer can be sent. True for a rejected message whose
  // id was fine; false when the id itself was the problem or the message was not read.
  bool hasId = false;
  char id[kMaxCommandIdLength + 1] = {};
  // Valid when ok.
  CommandType type = CommandType::Ping;
  bool powerOn = false;  // ac_set: true for "on"; false for the other types
};

// payload does not need a terminating zero. Never reads more than `length` bytes, and
// does not read at all when length is above kMaxCommandPayloadBytes.
ParsedCommand parseCommand(const char *payload, size_t length);
