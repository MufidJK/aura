// Commands for the HLK-LD2410C radar, as in its serial communication protocol
// v1.00. Plain C++ with no Arduino headers, so it can be unit-tested on a
// computer without hardware.
//
// Only five commands are built here: two that read, entering and leaving
// configuration mode, and turning on engineering mode. The last one makes the
// radar add the energy per zone to its reports. It changes no stored setting, and
// the radar forgets it when it loses power (protocol section 2.2.5). The team
// approved it on 24 December 2026, on a decision card addressed to QC (Raden).
//
// Commands that change stored radar settings (baud rate, Bluetooth, gates,
// sensitivity, resolution, factory reset) and the restart command are
// deliberately not implemented. Adding any other command needs a decision by the
// team and QC first.

#pragma once

#include <stddef.h>
#include <stdint.h>

// Command and ACK frames start and end with these bytes.
constexpr uint8_t kRadarCommandHeader[4] = {0xFD, 0xFC, 0xFB, 0xFA};
constexpr uint8_t kRadarCommandTail[4] = {0x04, 0x03, 0x02, 0x01};

constexpr uint16_t kRadarCmdEnableConfig = 0x00FF;
constexpr uint16_t kRadarCmdEndConfig = 0x00FE;
constexpr uint16_t kRadarCmdReadFirmwareVersion = 0x00A0;
constexpr uint16_t kRadarCmdReadParameters = 0x0061;
constexpr uint16_t kRadarCmdEnableEngineeringMode = 0x0062;

// The radar's ACK repeats the command word with this bit set.
constexpr uint16_t kRadarAckBit = 0x0100;

// Length of the longest of the five commands (enable configuration).
constexpr size_t kRadarMaxCommandLength = 14;

// Each function writes one complete command frame into the buffer and returns
// its length, or 0 if the buffer is too small.

// Must be sent before any other command. The radar sends no reports until the
// configuration mode is ended again.
size_t buildEnableConfigCommand(uint8_t *buffer, size_t size);
size_t buildEndConfigCommand(uint8_t *buffer, size_t size);
size_t buildReadFirmwareVersionCommand(uint8_t *buffer, size_t size);
size_t buildReadParametersCommand(uint8_t *buffer, size_t size);
// Adds the energy per zone to the reports, until the radar loses power.
size_t buildEnableEngineeringModeCommand(uint8_t *buffer, size_t size);
