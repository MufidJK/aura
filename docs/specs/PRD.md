# AURA Product Requirements (PRD)

| | |
|---|---|
| Product | AURA (Ambient Usage & Room Assistant) |
| Version covered | Version 1 (prototype) |
| Status | Draft for team review |
| Last updated | 27 December 2026 |
| Owner | Mufid (software) |
| Reviewers | Raden (QC and safety), Faiz (hardware) |
| Deadline | Prototype finished before 5 January 2027 |

Related documents: [ARCHITECTURE.md](../design/ARCHITECTURE.md) (how the parts fit together), [SCHEMA.md](SCHEMA.md) (data contract between the device and the dashboard), [hardware/bom/](../../hardware/bom/) (parts list), [SECURITY.md](../../SECURITY.md).

## 1. Summary

AURA is a small 5V device for one air-conditioned bedroom. It senses whether someone is in the room with an mmWave radar (no camera), measures temperature, humidity, and light, and controls the air conditioner (AC) by sending infrared (IR) signals, like the AC's own remote. The owner can watch and control it from a phone over the internet or over home WiFi. The basic automation runs on the device itself, so it keeps working when the internet is down.

Selling point: **smart without a camera**. AURA is not a voice assistant. It acts on its own from what its sensors detect (ambient intelligence). Chat (FR-22) and voice are add-ons, not the core.

## 2. Problem

- An AC is often left running in an empty room, which wastes electricity.
- Turning the AC on, off, or changing the temperature needs the remote, which is not always at hand, and is impossible when you are away from home.
- Existing smart-AC products usually depend on a cloud app. When the internet is down, they stop being smart.
- Camera-based room sensing feels like being watched, especially in a bedroom.

## 3. Target user and setting

- **Primary user:** the owner of a private bedroom with an AC, who has an Android or iOS phone.
- **Setting:** one room. Getting full function in one room matters more than supporting many rooms.
- **Test rooms:** team members' own bedrooms, rotated between members. This also tests AURA with several AC brands.
- **Use by parents:** postponed. It is noted because some parents do not have an Android phone or are not comfortable with apps, which is why AURA has a small screen and physical buttons.

## 4. Goals and non-goals

### Goals for version 1

1. Detect presence reliably, including a person who is still (sleeping, typing).
2. Control the AC by IR from a phone and automatically.
3. Turn the AC off by itself when the room has been empty for a set time.
4. Keep the core automation working with no internet, and with no WiFi at all.
5. Be safe: 5V only, no wiring to 220V mains, and AC compressor protection in firmware.
6. Be understandable for a non-technical person.

### Non-goals for version 1

- No camera. A camera may come later as a separate second device (ESP32-S3 CAM with OV3660), never built into AURA.
- No direct connection to 220V mains, no relay, no smart plug.
- AURA never decides about the AC with AI, and it does not learn when people are in the room, sleep, or come home. The temperature forecast of FR-21 is allowed.
- No Telegram chat bot with an AI model.
- No STM32 sensor co-processor.
- No support for several rooms in one dashboard.
- Not a certified product. The target is a neat, safe prototype.

## 5. Functional requirements

Priority: **Must** = needed for the version 1 demo. **Should** = planned for version 1, can slip if time runs out. The requirements come from the feature list agreed on 17 December 2026; the priorities are proposed in this draft.

| ID | Requirement | Priority |
|---|---|---|
| FR-01 | Detect whether a person is in the room, including a person who is still (sleeping, typing), using the LD2410C radar. | Must |
| FR-02 | Measure room temperature and humidity. Version 1 hardware uses a DHT22 temporarily; the final device uses an SHT31. Swapping the sensor must not change any other part of the firmware. | Must |
| FR-03 | Measure room light level (BH1750). | Must |
| FR-04 | Control the AC by IR: power on/off, set temperature, mode, and fan speed. | Must |
| FR-05 | Learn the IR codes of an AC remote of any brand with the IR receiver, and store them on the device. | Must |
| FR-06 | Keep the AC state in sync when someone uses the original AC remote (the IR receiver hears the remote). | Should |
| FR-07 | Control other IR devices (TV, fan) with learned codes. | Should |
| FR-08 | Empty-room automation: turn the AC off after the room has been empty for a set time. Default 15 minutes, adjustable. | Must |
| FR-09 | AC schedules (for example, on at a set time), kept on time without internet using the RTC module. | Should |
| FR-10 | Monitor and control from a phone over the internet (MQTT broker). | Must |
| FR-11 | Monitor and control from a phone over home WiFi when the internet is down. | Must |
| FR-12 | A short press of physical button 1 turns the AC on/off locally, with no WiFi, internet, or app needed. Holding it for 2 seconds opens a settings menu on the screen instead. | Must |
| FR-13 | Physical button 2, held for 5 to 10 seconds with a confirmation beep, resets WiFi settings or changes mode. | Must |
| FR-14 | Small OLED screen shows temperature, presence, and AC status, as large pages that change every 5 seconds. The screen turns off when the room is dark. | Must |
| FR-15 | Buzzer gives short confirmation beeps, with a quiet mode for night use. | Should |
| FR-16 | Optional DS18B20 probe at the AC air outlet confirms that the AC is really cooling. AURA works normally without it. | Should |
| FR-17 | History: hours the AC was on and an estimate of electricity use. | Should |
| FR-18 | Phone notifications (for example Telegram): AC on while the room is empty, room too hot. | Should |
| FR-19 | Set up WiFi from a phone. WiFi credentials are never written in the code. | Must |
| FR-20 | Update the firmware over WiFi (OTA), protected by a password. | Must |
| FR-21 | Cooling forecast: while the AC is on, the dashboard shows the expected room temperature 30 minutes from now, as an estimate with a range. It starts from public data and then uses the last 3 AC sessions of the same room. It shows no number during the first 3 AC sessions of a new room or in the first 10 minutes after the AC turned on, and no "minutes left" for now. It is information only and never controls the AC. The Kamar page of the dashboard shows it since 27 Dec 2026, so far only with the simulated device: the firmware does not send the sessions yet. It is not yet tested in a team member's room. See [ai/cooling](../../ai/cooling/README.md). Agreed 27 Dec 2026; Raden still has to confirm it. | Should |
| FR-22 | Assistant: on the Tanya page of the dashboard a member asks about the room, the AC, the cooling forecast, and the weather outside, and gets one or two short sentences from an AI model. It is information only: it cannot turn the AC on or off or change a setting, and it sends nothing to the device. A team code is needed. Never sent to the server or the model: whether somebody is there, the distance, light, events, email, device ID, or when the AC last changed. Agreed 28 Dec 2026; Raden still has to confirm it. | Should |

## 6. Safety requirements

These come from the team safety notes (section G "device logic" and H "data security") and the wiring guides. They are not optional. Raden (QC) must review any change to them.

| ID | Requirement |
|---|---|
| SR-01 | After the AC is turned off, AURA must wait at least 3 minutes before it may turn the AC on again (compressor protection). This applies to every source: automation, phone, schedule, and physical button. |
| SR-02 | If a sensor reading fails or is invalid, AURA marks the sensor as in error and must not turn the AC on or off based on that data. |
| SR-03 | AURA must not send the AC commands over and over while a sensor is in error. |
| SR-04 | When power comes back after an outage, AURA must not send any AC command right away. |
| SR-05 | The physical button must be able to turn the AC off even when WiFi, the internet, or the app has failed. |
| SR-06 | The "room empty" decision is made by the firmware with a timeout (default 15 minutes), not by the radar's own setting alone, because a very still sleeper can briefly go undetected. |
| SR-07 | The IR transmitter pin (GPIO5) is LOW by default and returns to LOW on error or restart. It must never stay HIGH. The "HIGH for 2 seconds" QC test mode must not exist in release firmware. |
| SR-08 | The device runs on 5V only. Nothing in AURA connects to 220V mains. Anything that would touch 220V must be reviewed by Raden first. |
| SR-09 | Secrets (WiFi password, MQTT credentials, OTA password, API tokens) live only in `secrets.h` or `.env`, which are never committed. The repository is public. |
| SR-10 | The MQTT broker connection must use a username and password and an encrypted connection (TLS). Exception (decided 21 Dec 2026, Raden): TLS may be off only for a LAN test broker (a private IPv4 address or a `.local` name); it is always required for a hosted broker. |
| SR-11 | OTA updates must require a password. |
| SR-12 | After radar setup with the phone app, the radar's Bluetooth is turned off or protected with a password, so nearby people cannot change its settings. |
| SR-13 | No AI or forecast result may turn the AC on or off, change a setting, or skip or shorten a safety rule. A forecast that is missing or wrong must not change anything the device does. Agreed 27 Dec 2026; Raden still has to confirm it. |

## 7. Non-functional requirements

| ID | Area | Requirement |
|---|---|---|
| NFR-01 | Availability | Core automation (presence, empty-room AC off, buttons, screen, schedules) keeps running with no internet and with no WiFi. See the offline table in section 8. |
| NFR-02 | Recovery | After a power cut, AURA starts again by itself and reconnects without user action. |
| NFR-03 | Responsiveness | The main loop never blocks on slow work (for example DS18B20 conversion of about 750 ms, network reconnects). |
| NFR-04 | Maintainability | Sensor drivers sit behind a common interface. Swapping DHT22 for SHT31 is a one-line configuration change. |
| NFR-05 | Usability | A non-technical person understands what AURA does and can use the button and the screen without a phone. |
| NFR-06 | Privacy | No camera, no microphone. Only sensor values and device status leave the device. The Tanya page (FR-22) sends the question, the last messages of the chat, the chosen language, and the room temperature, humidity, AC state, and forecast to the server of the page on Vercel, which sends them with the weather outside to Google (Gemini) or Groq. For the weather the server asks Open-Meteo about a place rounded to about 11 km. Never sent: the values that FR-22 lists. |
| NFR-07 | Power | Whole device stays within a 5V 2A supply. Estimated peak about 0.6 A, average about 0.25 A. |
| NFR-08 | Comfort | No fan inside the device, no bright light at night, no needless beeps at night. |

## 8. Offline behaviour

| Situation | Still works | Does not work |
|---|---|---|
| Internet down, home WiFi up | Automation, control and monitoring from a phone on the same WiFi | Control from outside the home, notifications |
| Home WiFi down completely | Automation, physical buttons, screen | Control from a phone |
| Power cut | Nothing (the AC is off too). AURA starts again by itself when power returns, without firing AC commands right away (SR-04). | Everything |

## 9. Hardware constraints (version 1)

- Controller: ESP32-S3-DevKitC-1 N16R8 (16 MB flash, 8 MB octal PSRAM).
- Sensors: HLK-LD2410C radar, DHT22 (temporary) then SHT31, BH1750, optional DS18B20.
- IR: 3 x 940 nm LEDs driven by a 2N2222 transistor, VS1838B receiver.
- Interface: OLED 0.96" SSD1306, 2 push buttons, buzzer (type to be decided by Raden), DS3231 RTC.
- Power: 5V 2A adapter through a 5.5 x 2.1 mm DC jack. No buck converter. No fan.
- Form: one portable device on a table or shelf, or hung on a wall at 1 to 1.5 m, facing the bed with the AC in view.
- The GPIO pin map is in [ARCHITECTURE.md](../design/ARCHITECTURE.md) section 4.

## 10. Acceptance criteria for the version 1 demo

Firmware is accepted block by block, following the team's assembly order (one block assembled and tested before the next). Raden signs off each block.

1. **Board:** firmware prints "AURA boot OK", 16 MB flash, and 8 MB PSRAM on the serial monitor, and survives a reset.
2. **I2C:** scanner finds 0x3C (OLED), 0x23 (BH1750), 0x68 and 0x57 (RTC), and later 0x44 (SHT31).
3. **Temperature:** readings every 2 seconds or slower, plausible against a phone weather app, no repeated errors for 10 minutes.
4. **Radar:** walking, sitting still for 2 minutes, and lying still for 2 minutes all count as "present". Leaving the room becomes "empty".
5. **IR:** a learned AC code sent by AURA makes the AC react at room distance.
6. **Buttons, buzzer, DS18B20:** button 1 toggles the AC with no WiFi; button 2 long press works with a beep; DS18B20 failure does not stop the device.
7. **Safety logic:** an "on" request within 3 minutes of "off" is delayed or refused; a simulated sensor error sends no AC command; a power cycle sends no AC command at boot.
8. **End to end:** with nobody in the room, the AC turns off by itself after the empty-room timeout; it can be controlled from a phone over the internet and over home WiFi only.

## 11. Open questions

| # | Question | Owner |
|---|---|---|
| 1 | Firmware toolchain. **Decided (20 Dec 2026):** PlatformIO with the Arduino framework, on the pioarduino platform. See [firmware/README.md](../../firmware/README.md). | Mufid |
| 2 | Buzzer type: passive piezo (PWM) or active module (sounds when LOW). | Raden |
| 3 | How the phone talks to AURA on home WiFi when the internet is down. | Mufid |
| 4 | Hosted MQTT broker for internet access. | Mufid |
| 5 | Where history (FR-17) is stored: on the device, or Supabase. | Mufid |
| 6 | Notification channel and sender for FR-18 (device directly, or a server). | Mufid |
| 7 | Threshold for "room too hot" and how the electricity estimate is calculated (AC power rating input). | Team |
| 8 | Which AC brands the team's test rooms have. | Team |
| 9 | Where the temperatures of the last 3 AC sessions of the room, which FR-21 needs, are stored. **Decided (27 Dec 2026):** on the device, in its flash memory, agreed by the team. The message is `cooling` in [SCHEMA.md](SCHEMA.md) section 3.7. The firmware parts exist (`firmware/lib/aura_cooling/`), but `main.cpp` does not use them yet. | Mufid |

## 12. Later versions (not version 1)

- Small on-device AI: learn habits (start cooling before the owner comes in), guess "sleeping" vs "active" from radar pattern, light, and time.
- AC buttons in the chat of the assistant (FR-22). A later stage: an AC command from a chat would need a confirmation by the person, the same safety gate, the agreement of Raden, and the test with the real AC.
- Certified smart plug for 220V devices without a remote.
- Separate camera device (ESP32-S3 CAM with OV3660).
- STM32 as a sensor co-processor.
