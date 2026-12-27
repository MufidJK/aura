# firmware/test/

Unit tests for the firmware logic that does not need hardware. They run on your computer (the "host"), not on the ESP32, with the [Unity](https://github.com/ThrowTheSwitch/Unity) test framework through PlatformIO.

## What is tested

Only code that is pure C++ (no Arduino, no pins, no `millis()` call inside it). Time is always passed in as a number, so the tests control the clock.

| Folder | Code under test | What the tests pin down |
|---|---|---|
| `test_ap_password` | `lib/aura_net/ap_password` | The random setup-hotspot password: 10 characters, only from the alphabet without `0 O 1 l I`, the same random words give the same password, every character of the alphabet can come out, too few words or too small a buffer give nothing |
| `test_beep_player` | `lib/aura_buzzer/beep_player` | Beep patterns, start and stop, the `millis()` wrap |
| `test_broker_config` | `lib/aura_net/broker_config` | Which broker hosts are LAN hosts (10/8, 172.16/12, 192.168/16, and names ending in `.local`; the edges 172.15 and 172.32, an octet of 256, leading zeros, trailing dots, upper case, a 300-character name, empty and null are not), the rules that refuse a config (plain MQTT to a host that is not LAN, port 0, a custom CA without TLS), the reason texts, and the `mqtts://` or `mqtt://` URI with a buffer that is too small |
| `test_button` | `lib/aura_input/button` | Debounce, short and long press, a button stuck at boot, the `millis()` wrap |
| `test_clock_sync` | `lib/aura_net/clock_sync` | When the RTC is set from NTP: not set, or off by more than 2 s either way, never from an implausible NTP time, no wrap-around at the ends of the range, the plausible years equal those of the `time` command |
| `test_command_parser` | `lib/aura_net/command_parser` | The `cmd` message: `ac_set` on and off, `ping`, `radar_live`, a required `id` of 1 to 32 characters, `v` must be 1, `ir_send`, `ir_learn`, `mode`, `setpoint_c`, `fan` refused as `unsupported`, everything else `invalid`, the 512-byte limit, and that an id is only reported when it could be read |
| `test_config_parser` | `lib/aura_net/config_parser` | The `config` message: the three applied settings and their limits (300 to 7200 s), the ignored fields reported, all-or-nothing on any wrong value, the field named in a rejection, the 512-byte limit |
| `test_cooling_history` | `lib/aura_cooling/cooling_history` | The last 3 AC sessions: the oldest one goes, the size never grows, the exact stored bytes (so that an accidental format change fails), bytes that are refused |
| `test_cooling_recorder` | `lib/aura_cooling/cooling_recorder` | One AC session as a temperature every 5 minutes: 30 minutes known off before, at least 30 and at most 90 minutes on, a pause of up to 15 minutes, an unknown AC state, missing temperatures, the `millis()` wrap |
| `test_device_id` | `lib/aura_net/device_id` | Which device IDs are valid: lowercase letters, digits, and `-`, 3 to 24 characters, starting with a letter, and nothing else |
| `test_ds18b20_scratchpad` | `lib/aura_outlet_probe/ds18b20_scratchpad` | CRC check, temperature decoding, power-on value, out-of-range |
| `test_empty_room_automation` | `lib/aura_ac/empty_room_automation` | When the empty-room automation wants an OFF: one attempt per empty period, a retry after `too fast` only, no attempt when the AC is known off or was turned off in the period, enable and disable, the status accessors |
| `test_firmware_version` | `lib/aura_ota/firmware_version` | Firmware versions: three numbers of 0 to 999, `-dev` for a developer build, every other text refused, compared as numbers, a developer build older than its release |
| `test_health` | `src/app/health` | Loop timing record: slow loops, longest loop, step descriptions (including the IR send and receive step and the network step), short buffers |
| `test_ir_record` | `lib/aura_ir_store/ir_record` | The stored form of a learned AC code: the exact bytes of one record (so that an accidental format change fails), the CRC-32, round trips (state, value, and unknown protocols, the smallest and largest record, every allowed power value), and every reason to refuse a record: shortened, any changed byte, wrong magic, format, CRC, IR library version, or slot, a field out of range, a code that contradicts its slot. After a refusal nothing of the record is left |
| `test_ld2410_parser` | `lib/aura_radar/ld2410_*` | Radar frames, ACKs and commands, bad frames and how they are counted, the energies per zone of a 35-byte engineering report, cleared by a report without them, the `0x0062` frame (engineering mode on) |
| `test_line_reader` | `src/app/line_reader` | Serial input lines, overflow, line endings |
| `test_ota_gate` | `lib/aura_ota/ota_gate` | When a firmware update may start: the proof of the password first, 5 wrong ones lock for 15 minutes, only a release newer than the running one and than the last failed one, not while the AC is known on, not during another update, a trial, or IR work, the `millis()` wrap |
| `test_ota_proof` | `lib/aura_ota/ota_proof` | The exact text that the proof is made of, a missing part or a small buffer gives nothing, one wrong digit at any place, another length, or capitals do not match |
| `test_ota_trial` | `lib/aura_ota/ota_trial` | The 5-minute trial of a new firmware: a connection at least once, no sensor in error that worked before, the reason for going back, which failures may be tried again, the exact stored bytes, bytes that are refused, the `millis()` wrap |
| `test_page_rotation` | `lib/aura_ui/page_rotation` | Which page is shown: 5 seconds each, 15 seconds after button 2, the setting `Pages: STAY`, SYSTEM only while a sensor is in error, the AC page while learning, the wait while something covers the page, the `millis()` wrap |
| `test_payloads` | `lib/aura_net/payloads` | Every JSON message of the device (`status`, `telemetry`, `state`, `event`, `cmd/result`, `config/current`, `radar/live`, `radar/setup`, `cooling`) compared, after parsing, with the examples of SCHEMA.md v0.4: `null` for a missing value, the radar fields, every event type, the `retry_after_s` rule, buffers that are too small (the message is never cut) |
| `test_power_guard` | `src/hwtest/block6_ir/power_guard` | The 3-minute rule and `force` |
| `test_presence` | `lib/aura_presence/presence` | The room state (`unknown`, `occupied`, `leaving`, `empty`): the empty-room timeout to the millisecond, a short radar dropout, the two sources (UART and OUT pin), a changed timeout, the `millis()` wrap |
| `test_radar_live_session` | `lib/aura_net/radar_live_session` | The 60-second live radar session: start and renewal, the end at exactly 60 s, a message at once and then every 1000 ms, no extra message at a renewal, no burst after a gap, the seconds left, the `millis()` wrap |
| `test_reason` | `lib/aura_net/reason` | The SCHEMA reason of every gate verdict, `retry_after_s` rounded up and only for the two waits, and the source words (`app`, `local`, `button`, `automation`) |
| `test_safety_gate` | `lib/aura_ac/safety_gate`, `ac_types`, `ac_code_check` | The seven gate rules in their order, a command from the network (`AcSource::Network`, MQTT) treated like a manual source, with the exact waits: no code, too fast, the 3-minute compressor rest (from an OFF that was sent, an OFF heard from the remote, and boot), automation never turns the AC on, the boot grace, presence unknown or degraded, radar error, an OFF code that is not a real off, a manual OFF always allowed, the `millis()` wrap, and the checks of a learned code |
| `test_screen_pages` | `lib/aura_ui/screen_pages` | The texts, positions, and sizes of each of the seven pages for valid, missing, and extreme values, notices on the whole screen (every refusal and every waiting time is shown whole), the settings menu, and the WiFi setup page. Every screen that a test builds is also checked: each text ends inside 128 x 64 pixels, and no two texts overlap |
| `test_screen_power` | `lib/aura_ui/screen_power` | When the screen goes on and off |
| `test_settings_menu` | `lib/aura_ui/settings_menu`, `lib/aura_input/button` | What every button press means: every cell of the button table, a hold never gives a short press, a press that was meant for the menu never switches the AC (also when the menu closes while the button is down, or the loop was busy), the 20-second timeout, every value step, a timeout that is not in the list, the hotspot and learning, the `millis()` wrap. Some tests drive two real `Button` objects |
| `test_status_text` | `lib/aura_ui/status_text` | Fixed-width text of temperature, humidity, light, and other values for the screen and serial log, the AC line, and the network line (`net: online`, `net: wifi, no mqtt`, `net: no wifi`, `net: no setup`, `net: off (no secrets)`, `net: off (bad config)`, `net: mqtt ok (no TLS)`, `net: no mqtt (no TLS)`) |
| `test_temp_humidity_tracker` | `lib/aura_temperature/temp_humidity_tracker` | Valid and invalid readings, error after 3 failures, 60-second expiry, change between readings |
| `test_time_command` | `lib/aura_clock/time_command` | The `time` command: parsing, WIB to UTC, calendar and leap years |
| `test_topics` | `lib/aura_net/topics` | The topic names of SCHEMA.md for a device ID (also `radar/live`, `radar/setup`, and `cooling`), their QoS and retain flags, which incoming topic is ours (the exact `cmd` and `config` only), buffers that are too small |

Each test checks one behavior and has a name that says which. Time arithmetic uses unsigned numbers, and several tests cross the 32-bit `millis()` wrap on purpose.

### What is not tested here

Everything that talks to hardware (display, I2C sensors, radar UART, RTC, buzzer pin, IR, and the flash storage in `lib/aura_ir_store/ir_store.cpp` and `lib/aura_cooling/cooling_store.cpp`) is not covered, and neither is the network code that needs the WiFi, TLS, or the broker (the WiFi service, the setup hotspot, the SNTP client, the MQTT client in `lib/aura_net/net_*.cpp`). Only the message code of `lib/aura_net/` is tested here. It is checked on the real board with the test programs by block (see [../README.md](../README.md)). Those files are skipped in the host build: each one starts with `#ifdef ARDUINO` and a comment that says so.

## How to run

You need a **C++ compiler for your computer**, because the tests are built for the host:

- **Windows:** MinGW-w64 (provides `g++` and `gcc`). Make sure both are on `PATH`.
- **Linux:** `gcc` and `g++` (for example, `sudo apt install build-essential`).
- **macOS:** the Xcode command line tools (`xcode-select --install`).

Then, from the `firmware/` folder:

```text
pio test -e native
```

Always pass `-e native`. Without it, PlatformIO uses the default environment, which is an ESP32 one and does not build these tests for the host.

Useful variants:

```text
pio test -e native -f test_time_command    run one test folder only
pio test -e native -v                      show every test case
pio test -e native --without-testing       build only, do not run
```

The first run downloads the `native` platform, Unity, and ArduinoJson (used by the tests of `lib/aura_net/`), so it needs internet once.

A passing run ends with a table where every folder says `PASSED`. A failing test prints its file, line, and the expected and actual values.

## Automatic run on GitHub

GitHub Actions runs `pio test -e native` on every push that changes something in `firmware/`, and on every pull request to `main`. It also builds every device environment (`aura`, `test-block2` to `test-block7`). See [../../.github/workflows/firmware.yml](../../.github/workflows/firmware.yml). A pull request must show a green `firmware-ok` check before it can be merged.

## Adding a test

1. Make a folder `test/test_<module>/` with one file, `test_main.cpp`.
2. Include `<unity.h>` and the header of the code under test. Define `setUp` and `tearDown` inside `extern "C"`, write one `void test_...()` per behavior, and register each with `RUN_TEST` in `main`.
3. If the code is a new file under `src/`, add it to `build_src_filter` in the `[env:native]` section of [../platformio.ini](../platformio.ini). Files under `lib/` are found automatically from the `#include`.
4. If a new `lib/` source file needs Arduino, wrap it in `#ifdef ARDUINO` ... `#endif  // ARDUINO` like the existing device-only files, or the host build will fail on it.
