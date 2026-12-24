# aura_radar

Reads the HLK-LD2410C radar for AURA: a parser for what the radar sends, the few commands the firmware may send, and the UART link. It is made for the test programs and, later, the application. It does **not** decide whether the room is empty: that presence logic is in [`aura_presence`](../aura_presence/presence.h) (see [ARCHITECTURE.md](../../../docs/design/ARCHITECTURE.md), section 6).

## Files

| File | Contents | Needs Arduino |
|---|---|---|
| `ld2410_parser.h/.cpp` | Finds and checks report and ACK frames, one byte at a time; reads the target data and the energy per zone | No |
| `ld2410_commands.h/.cpp` | Builds the five allowed commands | No |
| `ld2410_acks.h/.cpp` | Reads the firmware version and the parameters from an ACK | No |
| `radar_link.h/.cpp` | UART1 (RX GPIO18, TX GPIO17, 256000 baud, 8N1) | Yes |

## Frame format

From the [serial communication protocol v1.00](https://www.sudo.is/docs/esphome/components/ld2410/HLK-LD2410C_Serial_communication_protocol_v1.00.pdf). All numbers are little-endian.

| Frame | Header | Then | Tail |
|---|---|---|---|
| Report | `F4 F3 F2 F1` | 2-byte length; type (`02` basic, `01` engineering), `AA`, target data, in an engineering report also the [energy per zone](#energy-per-zone), `55 00` | `F8 F7 F6 F5` |
| Command | `FD FC FB FA` | 2-byte length; 2-byte command word, value | `04 03 02 01` |
| ACK | `FD FC FB FA` | 2-byte length; command word with bit `0x0100` set, 2-byte status (0 = success), return data | `04 03 02 01` |

Frames with more than 64 bytes of data are rejected.

## Allowed commands

| Command | Word | Does |
|---|---|---|
| Enable configuration | `0x00FF` | Comes before the others; the radar stops reporting |
| Read firmware version | `0x00A0` | Reads |
| Read parameters | `0x0061` | Reads gates, sensitivities, and the unoccupied duration |
| Engineering mode on | `0x0062` | Adds the energy per zone to the reports, until the radar loses power |
| End configuration | `0x00FE` | The radar reports again; always sent, also after an error |

Enable and end configuration, and the two reads, are sent by every `readInfo()`. Engineering mode is sent only by `readInfo(true)`, after the reads and before "end configuration". It is off by default: only the application asks for it, and `test-block5` does not.

`readInfo()` blocks, and the radar sends no reports meanwhile. A radar that never answers costs 2 s (enable and end only). The worst case is 4 s, or 5 s with engineering mode. The application calls it only at start, before the loop watchdog runs, and never from `loop()`.

## Energy per zone

A zone is what the protocol calls a distance gate, numbered 0 to 8. In engineering mode every report also has the moving and the still energy (0 to 100) of each zone. Inside the data part of such a report:

| Bytes | Meaning |
|---|---|
| 0, 1 | Type `01`, marker `AA` |
| 2 to 10 | Target data, as in a basic report |
| 11, 12 | Farthest moving zone, farthest still zone (not used) |
| 13 to 21 | Moving energy, zones 0 to 8 |
| 22 to 30 | Still energy, zones 0 to 8 |
| 31, 32 | Extra bytes (not used) |
| 33, 34 | `55 00` |

`RadarReport::hasZoneEnergies` is true only if the data part is exactly 35 bytes. An engineering report of another length is still valid, but without energies, like a basic report. The energies are then all 0, so old values never stay visible.

Without engineering mode everything else works the same. If only the radar loses power and comes back, it sends basic reports, without energies, until the device restarts. This is accepted: the firmware does not turn engineering mode on again by itself.

## Stored settings are never changed from firmware

The firmware may send the five commands above and nothing else. None of them changes a setting that the radar stores.

Engineering mode on (`0x0062`) is the only one that changes what the radar does after "end configuration". It only adds the energy per zone to the reports, and the radar forgets it when it loses power (protocol v1.00, section 2.2.5). The team approved it on 24 December 2026, on a decision card addressed to QC (Raden).

All other commands are deliberately not implemented: gates and sensitivity, baud rate, Bluetooth, resolution, factory reset, restart, and engineering mode off (`0x0063`). The radar stores some of these settings permanently. Adding another command needs a decision by the team and QC first.
