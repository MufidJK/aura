# firmware/test/

Unit tests for the firmware logic that does not need hardware. They run on your computer (the "host"), not on the ESP32, with the [Unity](https://github.com/ThrowTheSwitch/Unity) test framework through PlatformIO.

## What is tested

Only code that is pure C++ (no Arduino, no pins, no `millis()` call inside it). Time is always passed in as a number, so the tests control the clock.

| Folder | Code under test | What the tests pin down |
|---|---|---|
| `test_beep_player` | `lib/aura_buzzer/beep_player` | Beep patterns, start and stop, the `millis()` wrap |
| `test_button` | `lib/aura_input/button` | Debounce, short and long press, a button stuck at boot, the `millis()` wrap |
| `test_ds18b20_scratchpad` | `lib/aura_outlet_probe/ds18b20_scratchpad` | CRC check, temperature decoding, power-on value, out-of-range |
| `test_empty_room_automation` | `lib/aura_ac/empty_room_automation` | When the empty-room automation wants an OFF: one attempt per empty period, a retry after `too fast` only, no attempt when the AC is known off or was turned off in the period, enable and disable, the status accessors |
| `test_health` | `src/app/health` | Loop timing record: slow loops, longest loop, step descriptions (including the IR send and receive step), short buffers |
| `test_ld2410_parser` | `lib/aura_radar/ld2410_*` | Radar frames, ACKs and commands, bad frames and how they are counted |
| `test_line_reader` | `src/app/line_reader` | Serial input lines, overflow, line endings |
| `test_power_guard` | `src/hwtest/block6_ir/power_guard` | The 3-minute rule and `force` |
| `test_presence` | `lib/aura_presence/presence` | The room state (`unknown`, `occupied`, `leaving`, `empty`): the empty-room timeout to the millisecond, a short radar dropout, the two sources (UART and OUT pin), a changed timeout, the `millis()` wrap |
| `test_safety_gate` | `lib/aura_ac/safety_gate`, `ac_types`, `ac_code_check` | The seven gate rules in their order, with the exact waits: no code, too fast, the 3-minute compressor rest (from an OFF that was sent, an OFF heard from the remote, and boot), automation never turns the AC on, the boot grace, presence unknown or degraded, radar error, an OFF code that is not a real off, a manual OFF always allowed, the `millis()` wrap, and the checks of a learned code |
| `test_screen_pages` | `lib/aura_ui/screen_pages` | Text of each screen page, line cutting, and the AC line on the home page |
| `test_screen_power` | `lib/aura_ui/screen_power` | When the screen goes on and off |
| `test_status_text` | `lib/aura_ui/status_text` | Fixed-width text of temperature, humidity, light, and other values for the screen and serial log, and the AC line |
| `test_temp_humidity_tracker` | `lib/aura_temperature/temp_humidity_tracker` | Valid and invalid readings, error after 3 failures, 60-second expiry, change between readings |
| `test_time_command` | `lib/aura_clock/time_command` | The `time` command: parsing, WIB to UTC, calendar and leap years |

Each test checks one behavior and has a name that says which. Time arithmetic uses unsigned numbers, and several tests cross the 32-bit `millis()` wrap on purpose.

### What is not tested here

Everything that talks to hardware (display, I2C sensors, radar UART, RTC, buzzer pin, IR) is not covered. It is checked on the real board with the test programs by block (see [../README.md](../README.md)). Those files are skipped in the host build: each one starts with `#ifdef ARDUINO` and a comment that says so.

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

The first run downloads the `native` platform and Unity, so it needs internet once.

A passing run ends with a table where every folder says `PASSED`. A failing test prints its file, line, and the expected and actual values.

## Automatic run on GitHub

GitHub Actions runs `pio test -e native` on every push that changes something in `firmware/`, and on every pull request to `main`. It also builds every device environment (`aura`, `test-block2` to `test-block7`). See [../../.github/workflows/firmware.yml](../../.github/workflows/firmware.yml). A pull request must show a green `firmware-ok` check before it can be merged.

## Adding a test

1. Make a folder `test/test_<module>/` with one file, `test_main.cpp`.
2. Include `<unity.h>` and the header of the code under test. Define `setUp` and `tearDown` inside `extern "C"`, write one `void test_...()` per behavior, and register each with `RUN_TEST` in `main`.
3. If the code is a new file under `src/`, add it to `build_src_filter` in the `[env:native]` section of [../platformio.ini](../platformio.ini). Files under `lib/` are found automatically from the `#include`.
4. If a new `lib/` source file needs Arduino, wrap it in `#ifdef ARDUINO` ... `#endif  // ARDUINO` like the existing device-only files, or the host build will fail on it.
