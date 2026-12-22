# aura_radar

Reads the HLK-LD2410C radar for AURA: a parser for what the radar sends, the few commands the firmware may send, and the UART link. It is made for the test programs and, later, the application. It does **not** decide whether the room is empty: that presence logic is in [`aura_presence`](../aura_presence/presence.h) (see [ARCHITECTURE.md](../../../docs/design/ARCHITECTURE.md), section 6).

## Files

| File | Contents | Needs Arduino |
|---|---|---|
| `ld2410_parser.h/.cpp` | Finds and checks report and ACK frames, one byte at a time | No |
| `ld2410_commands.h/.cpp` | Builds the four allowed commands | No |
| `ld2410_acks.h/.cpp` | Reads the firmware version and the parameters from an ACK | No |
| `radar_link.h/.cpp` | UART1 (RX GPIO18, TX GPIO17, 256000 baud, 8N1) | Yes |

## Frame format

From the [serial communication protocol v1.00](https://www.sudo.is/docs/esphome/components/ld2410/HLK-LD2410C_Serial_communication_protocol_v1.00.pdf). All numbers are little-endian.

| Frame | Header | Then | Tail |
|---|---|---|---|
| Report | `F4 F3 F2 F1` | 2-byte length; type (`02` basic, `01` engineering), `AA`, target data, `55 00` | `F8 F7 F6 F5` |
| Command | `FD FC FB FA` | 2-byte length; 2-byte command word, value | `04 03 02 01` |
| ACK | `FD FC FB FA` | 2-byte length; command word with bit `0x0100` set, 2-byte status (0 = success), return data | `04 03 02 01` |

Frames with more than 64 bytes of data are rejected.

## Allowed commands

| Command | Word | Does |
|---|---|---|
| Enable configuration | `0x00FF` | Comes before the others; the radar stops reporting |
| Read firmware version | `0x00A0` | Reads |
| Read parameters | `0x0061` | Reads gates, sensitivities, and the unoccupied duration |
| End configuration | `0x00FE` | The radar reports again; always sent, also after an error |

## Settings are never changed from firmware

Commands that change radar settings (baud rate, Bluetooth, sensitivity, factory reset, restart) are deliberately not implemented. The radar stores some of them permanently. Adding one needs a decision by the team and QC review first.
