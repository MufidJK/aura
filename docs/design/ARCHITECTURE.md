# AURA Architecture

| | |
|---|---|
| Version covered | Version 1 (prototype) |
| Status | Draft for team review |
| Last updated | 20 December 2026 |
| Owner | Mufid (software) |
| Reviewers | Raden (QC and safety), Faiz (hardware) |

This document explains how AURA's parts fit together, with the focus on the firmware. What AURA must do is in [PRD.md](../specs/PRD.md). The messages between the device and the dashboard are in [SCHEMA.md](../specs/SCHEMA.md).

Every design choice below is marked:

- **Decided:** agreed by the team, with the date.
- **Proposed:** a suggestion in this draft. It becomes decided only after review.
- **Open:** not decided yet. Listed again in section 12.

## 1. System overview

```mermaid
flowchart LR
    subgraph Room["Bedroom"]
        AC["Air conditioner"]
        Remote["Original AC remote"]
        subgraph AURA["AURA device (5V)"]
            FW["ESP32-S3 firmware"]
        end
    end
    Phone["Phone"]
    Broker["MQTT broker"]
    Dash["Dashboard (Next.js)"]
    DB[("Supabase (optional)")]

    FW -- "IR signal" --> AC
    Remote -- "IR signal (heard by receiver)" --> FW
    FW <-- "MQTT over TLS" --> Broker
    Broker <--> Dash
    Dash --> Phone
    Dash -.-> DB
    Phone -. "home WiFi, internet down" .-> FW
```

| Part | What it does | Status |
|---|---|---|
| Firmware on ESP32-S3 | Reads sensors, decides, sends IR, drives screen and buttons, talks MQTT. All automation lives here. | Decided (15 Dec) |
| MQTT broker | Passes messages between the device and the dashboard. Mosquitto on a laptop for tests (same WiFi, plain MQTT allowed there only, see decision 14), EMQX Cloud Serverless as the hosted broker (decision 4). Username and password are always required; TLS is required for any hosted broker. | Decided (15 Dec); hosted broker decided 21 Dec |
| Dashboard | Web app for live data and commands, built with Next.js. | Decided (15 Dec) |
| Supabase | Only if history or login is needed. | Decided as optional (15 Dec) |
| Local path | The phone must be able to talk to the device over home WiFi, not only through an internet server. | Decided (16 Dec); method Open |
| Blynk | Not used: its server and app are closed. | Decided (15 Dec) |

## 2. Design principles

1. **The brain is on the device.** Automation never waits for the internet, the broker, or the dashboard. The network only reports and forwards commands.
2. **Safety rules sit in one place.** Every AC command, whatever its source, passes through one safety gate (section 7). No other code path may fire the IR transmitter.
3. **Hardware behind interfaces.** Each sensor has a driver behind a common interface, so a part can be swapped (DHT22 to SHT31) by changing configuration only.
4. **Never block the main loop.** Slow work (sensor conversions, reconnects) runs asynchronously or in its own task.
5. **Fail safe.** Bad data means "do nothing to the AC", not "guess".
6. **No secrets in the repository.** Credentials live in `secrets.h` (git-ignored); only `secrets.example.h` with fake values is committed.

## 3. Hardware summary

| Block | Parts | Supply | Interface |
|---|---|---|---|
| 1 Power | 5V 2A adapter, 5.5 x 2.1 mm jack, 470 uF input capacitor | 5V rail; 3V3 rail from the ESP32 board regulator | |
| 2 Controller | ESP32-S3-DevKitC-1 N16R8 | 5V pin | |
| 3 I2C bus | BH1750, OLED SSD1306, DS3231 RTC, SHT31 (later) | 3V3 | I2C |
| 4 Temperature | DHT22 module (temporary) | 3V3 | Single-wire DHT protocol |
| 5 Radar | HLK-LD2410C | 5V (signals are 3.3V) | UART, plus OUT pin |
| 6 IR | 3 x 940 nm LEDs + 2N2222, VS1838B receiver | LEDs 5V via transistor; receiver 3V3 | GPIO (38 kHz carrier) |
| 7 Input and extras | 2 push buttons, buzzer, DS18B20 (optional) | 3V3 or none | GPIO, 1-Wire |

Only the ESP32, the radar, and the IR LEDs use the 5V rail. Every module whose signal reaches an ESP32 pin runs on 3V3. ESP32-S3 pins are 3.3V only. Source: wiring guides blocks 1 to 7 (20 December 2026).

## 4. Pin map (FINAL v1, 20 December 2026)

| GPIO | Use | Notes |
|---|---|---|
| 8 | I2C SDA | BH1750 0x23, OLED 0x3C, RTC 0x68 (+ EEPROM 0x57), SHT31 0x44 later |
| 9 | I2C SCL | |
| 4 | DHT22 data (temporary) | Becomes spare after the SHT31 swap |
| 17 | UART1 TX to radar RX | Set pins explicitly in code, never rely on library defaults |
| 18 | UART1 RX from radar TX | 256000 baud, 8N1 |
| 16 | Radar OUT (HIGH = present) | Cross-check and fallback for UART data |
| 5 | IR transmitter (2N2222 base via 220 ohm) | 10k pull-down to GND; default LOW |
| 6 | IR receiver OUT | Active LOW, idle HIGH |
| 7 | DS18B20 data (optional) | 4.7k pull-up |
| 10 | Button 1: AC on/off (short press on the home screen and the slides), open or change in the tabs and lists (short press), tabs or back (held 2 s) | To GND, internal pull-up, active LOW |
| 11 | Button 2: tabs, next tab, next row, or next slide (short press), WiFi setup (held 5 s) | To GND, internal pull-up, active LOW |
| 12 | Buzzer | Type decided by Raden later |
| 13 | RTC SQW/INT (optional) | |

Never use: GPIO 35, 36, 37 (octal PSRAM), 19 and 20 (USB), 43 and 44 (UART0, upload and serial monitor), 45 (strapping, can stop boot). Avoid: 0, 3, 46 (strapping), 38 and 48 (onboard RGB LED). Spare: 1, 2, 14, 15, 21, 39 to 42, 47.

Any pin change must be made in the wiring guide block 2 first, then here and in the firmware pin configuration, in the same pull request.

## 5. Firmware structure

**Status: Proposed.** The toolchain was decided on 20 Dec 2026: PlatformIO with the Arduino framework, on the pioarduino platform (see [firmware/README.md](../../firmware/README.md)).

```mermaid
flowchart TB
    subgraph Inputs
        Radar["radar driver (LD2410C, UART1)"]
        Temp["temperature driver (DHT22 / SHT31)"]
        Light["light driver (BH1750)"]
        Probe["outlet probe driver (DS18B20, optional)"]
        IRrx["IR receiver"]
        Buttons["buttons"]
        Clock["clock (RTC + NTP)"]
    end
    subgraph Core
        Presence["presence logic"]
        Auto["automation engine (empty room, schedules)"]
        ACctl["AC controller (desired AC state)"]
        Gate["safety gate"]
    end
    subgraph Outputs
        IRtx["IR transmitter"]
        UI["screen + buzzer"]
    end
    subgraph Services
        Net["network (WiFi, MQTT, local access)"]
        Store["settings + learned IR codes (flash)"]
        OTA["OTA update"]
        Log["log"]
    end

    Radar --> Presence
    Presence --> Auto
    Temp --> Auto
    Light --> UI
    Clock --> Auto
    Auto --> ACctl
    Buttons --> ACctl
    Net --> ACctl
    IRrx --> ACctl
    ACctl --> Gate
    Gate --> IRtx
    ACctl --> UI
    ACctl --> Net
    Probe --> ACctl
    Store --> ACctl
```

| Module | Responsibility |
|---|---|
| `config` | Pin map, timeouts, sensor selection. One place to change hardware choices. Code: `firmware/src/app/app_config.h`. |
| `sensors/temperature` | Common interface: `read() -> {ok, temperatureC, humidityPct, error}`, plus a tracker that marks the sensor in error (SR-02). Implementations: DHT22 (minimum 2 s between reads), SHT31 (I2C 0x44). Selected at build time with the `AURA_TEMP_SENSOR` flag in `platformio.ini` (Proposed, 20 Dec 2026). Code: `firmware/lib/aura_temperature/`. |
| `sensors/light` | BH1750 lux reading. Drives "screen off when dark". Code: `firmware/lib/aura_light/`. |
| `sensors/radar` | Parses LD2410C frames on UART1 (target state: none, moving, still, both; distances; energy). Reads OUT on GPIO16 as a cross-check. Code: `firmware/lib/aura_radar/` (frame parser and the five allowed commands). Two of them read, and two enter and leave configuration mode. The fifth, "engineering mode on" (`0x0062`), only makes the radar add the energy per zone to its reports: it changes no stored setting, and the radar forgets it when it loses power (approved by the team on 24 Dec 2026, on a decision card addressed to QC, Raden). The stored radar settings are never changed. The presence decision is in the `presence` module below. |
| `sensors/outlet_probe` | DS18B20, non-blocking conversion (about 750 ms at 12-bit). Missing or failed probe is not an error for the rest of the system. Code: `firmware/lib/aura_outlet_probe/`. |
| `presence` | Turns raw radar data into `occupied` / `empty` with the empty-room timeout (default 15 minutes). Owns the rule that a short radar dropout does not mean "empty". Code: `firmware/lib/aura_presence/` (the rules are in section 6). |
| `automation` | Empty-room AC off, schedules using RTC time. Produces requests to the AC controller, never IR directly. Code: `firmware/lib/aura_ac/empty_room_automation.*` (empty-room AC off only; schedules come later). |
| `ac_controller` | Holds the desired and the last-known AC state (power, mode, setpoint, fan). Accepts requests from automation, buttons, network, and the IR receiver (original remote seen). Code so far: the last-known power is kept by the safety gate, and `requestAc()` in `firmware/src/app/main.cpp` is the single entry for every AC command. The desired state, mode, setpoint, and fan come later. |
| `safety_gate` | The only path to the IR transmitter. Enforces SR-01 to SR-04 (section 7). Code: `firmware/lib/aura_ac/safety_gate.*`. |
| `ir/tx` | Sends AC and other IR codes with a 38 kHz carrier (software timing: IRremoteESP8266 switches the pin and waits, no RMT or LEDC). Keeps GPIO5 LOW when idle. Code: `firmware/lib/aura_ir/` (`AcIr::send()`, called only by `requestAc()`). |
| `ir/rx` | Captures codes for learning, recognizes the original remote, ignores its own transmissions. Code: `firmware/lib/aura_ir/` (`AcIr::poll()`, which pauses the receiver during a send and for 500 ms after it). |
| `ui` | OLED home screen with an animated icon, three tabs (Settings, Features, WiFi), and slides that change after a settable time (room, presence, radar, AC, light and outlet air, network; system on request or while a sensor is in error), screen off when dark, buzzer beeps with quiet mode, buttons with debounce (30 to 50 ms) and long-press detection (button 1, 2 s: tabs or back; button 2, 5 to 10 s: WiFi setup). What a press means is decided in one tested module (`navigation`): a press in the tabs, Settings, or WiFi never switches the AC, and a press on a dark screen only wakes it. Only the changed bytes of the screen are sent, at most one 128-byte page per pass of the main loop. Code: `firmware/lib/aura_ui/` (screen), `firmware/lib/aura_input/` (buttons), `firmware/lib/aura_buzzer/` (buzzer). |
| `net` | WiFi provisioning from a phone, MQTT client with TLS and reconnect backoff, local access when the internet is down, notifications. Code so far: `firmware/lib/aura_net/` (WiFi, setup portal, NTP, MQTT client, and the pure message code that is unit-tested) and the network step in `firmware/src/app/main.cpp`. Local access and notifications come later. |
| `storage` | Settings and learned IR codes in non-volatile flash. Code so far: `firmware/lib/aura_ir_store/` keeps the learned ON and OFF codes, each as a record with a version and a checksum. A record that is damaged, was made with another IR library version, or contradicts its slot is refused at boot and must be learned again. The slide time and whether the slides stay are kept too (`firmware/lib/aura_ui/slide_store.*`). The other settings (empty-room timeout, auto on/off, quiet mode) are not stored yet: they are in RAM and are lost at reset. |
| `ota` | Password-protected firmware update over WiFi. |
| `log` | Serial log over USB, optional remote log over WiFi. |

## 6. Presence logic

**Status: Decided** (rules written 21 Dec 2026, approved by Raden on 24 Dec 2026). Based on the radar guide (block 5), SR-06, and PRD FR-08.

Code: `firmware/lib/aura_presence/`. The same eight rules are written at the top of `presence.h`, so the review can be done in one place.

```mermaid
stateDiagram-v2
    [*] --> Unknown: boot
    Unknown --> Occupied: radar sees a target
    Unknown --> Empty: no target for the full timeout
    Occupied --> Leaving: radar sees no target
    Leaving --> Occupied: target seen again
    Leaving --> Empty: no target for the full timeout (default 15 min)
    Empty --> Occupied: target seen
```

The rules, in plain words:

1. **Target seen.** A target is seen when the radar's UART data is fresh and says there is a target, or when the radar's OUT pin (GPIO16) is HIGH. Either source saying "someone is here" is enough. A room wrongly marked "occupied" only keeps the AC running. A room wrongly marked "empty" turns the AC off on a sleeping person. So every doubt goes towards occupied.
2. **Degraded.** If no UART report arrived recently, the radar is flagged as degraded, and only the OUT pin counts (a stale UART report is ignored, even one that said "target"). The state machine keeps running. The flag is passed on to the automation, which does not turn the AC off on a degraded state (decision 13 in section 12).
3. **Unknown.** After boot the state is `Unknown`. If a target is seen it becomes `Occupied`. If no target is seen for the full timeout since boot, it becomes `Empty`. Automation never acts on `Unknown` (SR-04; enforced in the later automation change).
4. **Occupied.** As soon as no target is seen, the state becomes `Leaving`, with no debounce. `Leaving` only means "the empty-room timer is running"; it is not a decision to turn anything off.
5. **Leaving.** If a target is seen again, the state becomes `Occupied`. If no target is seen for the full timeout since the last time one was seen, it becomes `Empty`. A short radar dropout (a very still sleeper) restarts nothing and empties nothing, as long as a target comes back within the timeout.
6. **Empty.** If a target is seen, the state becomes `Occupied` at once, with no debounce (a false "occupied" is the safe direction). `Empty` never goes back to `Leaving`.
7. **The timeout.** It is compared with "greater than or equal": the state becomes `Empty` at exactly the timeout, not one millisecond before. Changing the timeout applies to the timer that is already running, so a shorter timeout while `Leaving` can give `Empty` at the next check. The shortest timeout is 1 second.
8. **Default timeout.** 15 minutes (PRD FR-08 and SR-06). The timeout runs in firmware, not in the radar's own "no one" duration setting, which the firmware does not change.

The time is measured with unsigned millisecond arithmetic, so the `millis()` wrap after 49.7 days does no harm. The state names are the same as in [SCHEMA.md](../specs/SCHEMA.md): `unknown`, `occupied`, `leaving`, `empty`.

## 7. Safety gate

**Status: rules Decided (team safety notes section G); implementation approved** (written 21 Dec 2026, approved by Raden on 24 Dec 2026). The test with a real AC is still open.

Every AC command, whatever its source (button 1, a serial command, the empty-room automation; the network and the schedule later), goes through one function that asks the gate. The gate decides and never sends. If it says Send, the function sends the IR code and tells the gate what went out. Nothing else may fire the IR transmitter.

Code: the gate is `firmware/lib/aura_ac/safety_gate.*`, the empty-room automation is `firmware/lib/aura_ac/empty_room_automation.*`, the IR learn, send, and receive is `firmware/lib/aura_ir/`, and the one function is `requestAc()` in `firmware/src/app/main.cpp`. The same seven rules are written at the top of `safety_gate.h`, so the review can be done in one place.

The gate checks these rules **in this order**. The first one that refuses gives the verdict.

1. **No code.** The IR code for this command was not learned. Refused.
2. **Too fast.** Less than 2 seconds since the last transmission of any command, from any source (Proposed). This protects against a stuck key, a bouncing button, or a loop. Refused, with the time left.
3. **Compressor rest (SR-01), every source.** An ON less than 3 minutes after the last OFF is refused, with the time left. The last OFF is the latest of: an OFF that AURA sent, an OFF heard from the original remote, and **boot**. AURA cannot know whether the AC was turned off just before a power cut, so after boot it assumes it was. A refused ON is **not** held and sent later: the user asks again when the wait is over (decision 10). The screen and the log show the time left.
4. **Automation never turns the AC on** in this version. Refused.
5. **Automation only** (SR-02, SR-03, SR-04; decisions 11 and 13). Refused when: it is less than 2 minutes after boot; presence is Unknown; presence is degraded, that is the radar OUT pin only; the radar is in error; or the learned OFF code is not a decoded "power off" state. A toggle code, or a raw code that the library cannot read, could turn an AC that is already off ON, so automation sends only a real OFF code.
6. **A manual OFF is always allowed** (SR-05), from button 1 and from serial. Only rules 1 and 2 apply to it: no boot grace, no presence condition, no compressor rest.
7. **Otherwise: send.**

The empty-room automation (PRD FR-08) only asks for OFF, and only when the room is `Empty` and the AC is not known to be off. It asks at most once per empty period, whatever the answer (SR-03), except that "too fast" may be asked again a little later. It does not turn the AC off again if a person turned it on with the original remote while the room still read empty. After a power cut no AC command is sent at boot (SR-04).

| Rule | Detail |
|---|---|
| SR-01 Compressor delay | At least 3 minutes from AC off to AC on, for every source, including the physical button. The screen and the app show the remaining wait. Whether a held request is sent automatically when the wait ends, or must be repeated, is Open. |
| SR-02 Sensor error | A failed or invalid reading keeps the last valid value for a short time and flags the sensor. Automation does not switch the AC on bad data. |
| SR-03 No repeats on error | No repeated AC commands while a sensor is in error. |
| SR-04 Power restore | No AC command right after boot. Automation and schedules wait for a grace period and for presence to leave `Unknown`. The length of the grace period is Open. |
| SR-05 Manual off | Button 1 works with no network at all. Turning the AC off is always allowed. |
| SR-07 IR pin | GPIO5 LOW at boot (hardware 10k pull-down plus firmware), LOW after each transmission, LOW on error. |

## 8. Boot and power-restore sequence

**Status: Proposed.**

1. Set GPIO5 (IR) LOW before anything else.
2. Print "AURA boot OK", flash size, PSRAM size, firmware version, reset reason.
3. Load settings and learned IR codes from flash. Loading a code never sends it. (So far only the learned codes are loaded, after the sensors of step 4 have started; the settings come later.)
4. Start sensors. Presence starts as `Unknown`.
5. Read time from the RTC. Correct it from NTP when the internet is available.
6. Start the screen and buttons. The button works from this point.
7. Start WiFi and MQTT in the background. The device never waits for them.
8. Publish `online` status when connected. Send no AC command at boot (SR-04).

## 9. Connectivity

| Path | Used for | Status |
|---|---|---|
| WiFi provisioning from a phone | First setup and button 2 reset. Credentials are stored on the device, never in code. | Decided (17 Dec); method Open |
| MQTT over TLS to a broker | Telemetry, state, commands, events, and live radar data on request. Topics in [SCHEMA.md](../specs/SCHEMA.md). Implemented with esp-mqtt, clean session, retained cmd ignored. | Decided (15 Dec) |
| Local access on home WiFi | Control and monitoring when the internet is down. | Decided (16 Dec); method Open |
| NTP | Correct the RTC when online: set it if it is not set or is off by more than 2 s. Implemented in `firmware/lib/aura_net/` (21 Dec 2026). | Proposed |
| Notifications (for example Telegram) | AC on while the room is empty, room too hot. | Decided as Should (17 Dec); sender Open |
| OTA | Firmware update over WiFi with a password. | Decided (safety notes H) |

MQTT reconnects use an increasing delay so a dead broker does not keep the device busy. When the broker is unreachable, the device keeps working and keeps its latest state to publish on reconnect.

## 10. Data stored on the device

| Data | Where | Notes |
|---|---|---|
| WiFi credentials | Flash (provisioned) | Never in code or in the repository |
| MQTT and OTA credentials | `secrets.h` at build time, or provisioned | `secrets.h` is git-ignored |
| Settings (empty-room timeout, schedules, quiet mode) | Flash | Changeable from the app. Not stored yet: in RAM, lost at reset |
| Learned IR codes | Flash (NVS, namespace `aura_ir`, keys `on` and `off`) | Codes are not secret and may be exported to the repository. Not erased by `wifi forget yes`. The format is at the top of `firmware/lib/aura_ir_store/ir_record.h` |
| Last AC off time | Flash | Needed so the 3-minute rule survives a quick reboot (Proposed) |

## 11. Firmware test plan by block

The team assembles one hardware block at a time. Each block gets a small test program before the next block is added. These programs live in the firmware folder as separate test targets (Proposed).

| Block | Test program | Pass criteria (from the wiring guides) |
|---|---|---|
| 2 Controller | Boot check | Prints "AURA boot OK", 16 MB flash, 8 MB PSRAM; onboard LED blinks; works again after reset |
| 3 I2C | I2C scanner + OLED text + BH1750 lux + RTC time | Finds 0x23, 0x3C, 0x57, 0x68; OLED shows "AURA"; lux drops when covered; RTC keeps time without USB |
| 4 Temperature | Temperature read through the common interface | Reading every 2 s or more, plausible values, no error streak in 10 minutes |
| 5 Radar | Radar frame parser + OUT pin | Moving, still, lying down all "present"; empty when everyone leaves; OUT matches UART |
| 6 IR | IR receive dump, learn, and replay; QC-only "GPIO5 HIGH 2 s" mode | Remote codes printed; replayed code makes the AC react. QC mode never in release builds |
| 7 Inputs | Buttons, buzzer, DS18B20 | Debounced presses; long press on button 2; buzzer sound; DS18B20 read without blocking, device works with probe unplugged |
| All blocks | `aura` application skeleton | Part D: 30 minutes without reboot, all sensors read, no blocking warnings |

## 12. Open decisions

| # | Decision | Notes | Owner |
|---|---|---|---|
| 1 | Firmware toolchain | **Decided (20 Dec 2026):** PlatformIO with the Arduino framework, on the pioarduino platform. See [firmware/README.md](../../firmware/README.md). | Mufid |
| 2 | IR library | **Decided (20 Dec 2026):** IRremoteESP8266 (LGPL-2.1, used unmodified as a dependency). | Mufid |
| 3 | Local access method on home WiFi | For example an HTTP/WebSocket API on the device, or a broker on the home network. | Mufid |
| 4 | Hosted MQTT broker | **Decided (21 Dec 2026, Jeka, Raden, Faiz):** EMQX Cloud Serverless, free plan: TLS only (MQTT over TLS on port 8883), username and password, 1 million session minutes and 1 GB of traffic per month, and with a spend limit of 0 the deployment stops when the quota is used up ([port guide](https://docs.emqx.com/en/cloud/latest/deployments/port_guide_serverless.html)). HiveMQ Cloud was dropped because HiveMQ retires its free plan (Serverless) on 31 Dec 2026: no new clusters, and clients cannot connect after that date ([HiveMQ notice](https://docs.hivemq.com/hivemq-cloud/serverless-end-of-life.html)), and the demo is on 5 Jan 2027. | Mufid |
| 5 | WiFi provisioning method | **Decided (21 Dec 2026):** setup hotspot with a web page (WiFiManager), started by button 2 or at first boot; WPA2 with a random password shown only on the OLED; 5-minute timeout (Jeka). | Mufid |
| 6 | OTA method | Local OTA with a password, or download from a server. | Mufid |
| 7 | Notification sender | Device sends directly, or a server does. | Mufid |
| 8 | History storage | On the device or in Supabase. | Mufid |
| 9 | Buzzer type | Passive piezo (PWM), active module (sounds when LOW), or passive module (sounds when LOW, needs PWM). Firmware supports all three until decided. Firmware: one build flag `AURA_BUZZER_TYPE` in `firmware/platformio.ini`, with the values `AURA_BUZZER_PASSIVE_PIEZO` (1), `AURA_BUZZER_ACTIVE_LOW` (2), and `AURA_BUZZER_PASSIVE_MODULE_LOW` (3); tested on the board 23 Dec 2026. **Decided (24 Dec 2026, Raden): the blue passive module, sounds when LOW.** It is the default in the firmware. | Raden |
| 10 | Held "on" request after the 3-minute wait | Send automatically, or require the user to ask again. **Decided (24 Dec 2026, Raden): not held; the user asks again.** | Team |
| 11 | Boot grace period length | Time after boot before automation may act. **Decided (24 Dec 2026, Raden): 2 minutes.** | Team |
| 12 | "Too hot" threshold, energy estimate method | Needed for notifications and history. | Team |
| 13 | Presence when the radar UART is lost (OUT pin only, `degraded`) | May automation turn the AC off on a degraded `Empty`, or wait until the UART is back? **Decided (24 Dec 2026, Raden): automation does not turn the AC off on a degraded state.** | Raden |
| 14 | TLS for a LAN test broker | **Decided (21 Dec 2026, Raden, SR-10):** TLS may be off only for a LAN test broker (Mosquitto on a laptop on the same WiFi); it is required for any hosted broker. TLS is the default. The firmware enforces it: plain MQTT is refused unless the host is a private IPv4 address or a `.local` name. Order of work: test locally with Mosquitto first, then move to EMQX with TLS. | Raden |
| 15 | Settings menu on button 1 | **Replaced by decision 16.** **Decided (24 Dec 2026, Raden; proposed by Faiz):** held 2 seconds; a short press stays AC on/off; inside the menu button 1 does not switch the AC, and the menu closes by itself after 20 seconds. | Raden |
| 16 | OLED home screen and tabs | **Proposed (26 Dec 2026, team):** a home screen with the project name and an animated icon; three tabs (Settings, Features, WiFi); slides with a settable time; on the home screen and the slides a short press of button 1 switches the AC, and in the tabs, Settings, and WiFi it never does. It replaces the menu of decision 15. A press while the screen is dark only wakes it (asked for by Raden). | Raden |

## 13. Sources

- Team decisions: project context notes, 15 to 20 December 2026.
- Wiring guides blocks 1 to 7 (20 December 2026), including the "notes for software" sections.
- Team safety notes, sections G (device logic) and H (data security).
- [ESP32-S3-DevKitC-1 user guide](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html)
- [ESP32-S3 schematic checklist](https://docs.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32s3/schematic-checklist.html)
- [HLK-LD2410C manual v1.00](https://www.sudo.is/docs/esphome/components/ld2410/HLK-LD2410C_manual_v1.00.pdf) and [serial protocol v1.00](https://www.sudo.is/docs/esphome/components/ld2410/HLK-LD2410C_Serial_communication_protocol_v1.00.pdf)
