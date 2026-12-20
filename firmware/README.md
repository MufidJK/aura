# firmware/

Code that runs on the microcontroller of the AURA device: an ESP32-S3-DevKitC-1 N16R8. An STM32 sensor co-processor is not part of version 1 (see the PRD, later versions).

What the device must do is in the [PRD](../docs/specs/PRD.md). The pin map, firmware structure, and test plan are in [ARCHITECTURE.md](../docs/design/ARCHITECTURE.md).

## Rules

- Put secrets (WiFi password, MQTT credentials) in `secrets.h`, which is **not committed**. Only commit `secrets.example.h` with fake values. See [SECURITY.md](../SECURITY.md).
- Build output files (`.pio/`, `build/`, `*.bin`) are already ignored. Do not commit them.
- Maintainer: Mufid.

## Toolchain

We use **PlatformIO with the Arduino framework**, through the community platform **pioarduino** (decided 20 Dec 2026).

The platform is pinned to release 55.03.313 (Arduino-ESP32 core 3.3.13 on ESP-IDF 5.5) in `platformio.ini`, so everyone builds with the same versions and an upgrade happens only after a test on real hardware.

## Setup (every team member, once)

1. Install **Python 3.10 or newer** (the pinned platform stops on older versions). Avoid Python 3.14: there are reports of PlatformIO failing to start with it.
2. In VS Code or Antigravity, install the extension **pioarduino IDE** (publisher: pioarduino). Do **not** install the official PlatformIO IDE extension next to it.
3. Restart the editor and let it finish installing pioarduino Core the first time.
4. Open the `firmware/` folder itself as the editor folder (**File > Open Folder**), so the extension finds `platformio.ini`.

The first build downloads the platform and compiler, which takes several minutes. On Windows, build from the toolbar or a PowerShell terminal, not Git Bash: the compiler cannot be installed from Git Bash (`MSys/Mingw is not supported`).

## Board and port

- The board is set once in `platformio.ini` (`esp32-s3-devkitc1-n16r8`), so nobody picks a board by hand.
- The device clock keeps UTC; screens show WIB (UTC+7).
- Plug the USB cable into the port labeled **UART**. Some cables only charge: if no COM port appears, try another cable.
- The upload port is detected automatically. To check that the board is connected, open **PIO Home > Devices**, or run `pio device list` in the terminal. The board shows up as a COM port, for example COM5. If it does not appear, it is not connected.
- **Never plug in the DC adapter and the laptop USB at the same time.** Unplug the adapter before uploading.

## Test programs by block

The hardware is assembled one block at a time. Each block gets a small test program before the next block is added (see [ARCHITECTURE.md](../docs/design/ARCHITECTURE.md), section 11).

| Block | Test | Environment |
|---|---|---|
| 2 Controller | Board check | `test-block2` |
| 3 I2C | I2C scanner, OLED, light, clock | `test-block3` |
| 4 Temperature | Temperature reading | not written yet |
| 5 Radar | Radar frame parser and OUT pin | not written yet |
| 6 IR | IR receive, learn, and replay | not written yet |
| 7 Inputs | Buttons, buzzer, DS18B20 | not written yet |

To run one environment, use the buttons in the bar at the bottom of the editor or type the commands. To get a terminal where `pio` works, click the **New Terminal** button (terminal icon) in that bar.

| Step | Button | Command |
|---|---|---|
| Pick the environment | Environment name in the bottom bar | (the `-e` option below) |
| Build | **Build** (check mark) | `pio run -e test-block2` |
| Upload | **Upload** (right arrow) | `pio run -e test-block2 -t upload` |
| Open the serial monitor | **Serial Monitor** (plug) | `pio device monitor` |

Press `Ctrl+C` to close the monitor. If an upload says the port is busy, close the monitor first.

## Block 2 pass criteria

- The serial monitor shows `AURA boot OK`.
- Physical flash size is 16 MB.
- PSRAM is about 8 MB.
- The report ends with `BLOCK 2 RESULT: PASS`.
- The onboard RGB LED blinks green.
- After you press the **RST** button, the report appears again.

If the LED does not blink but everything else passes, the board is probably v1.0: add `-DAURA_RGB_LED_PIN=48` to `build_flags` in your local copy of `platformio.ini` and tell Mufid.

## Block 3 pass criteria

The modules share one I2C bus: **SDA = GPIO8, SCL = GPIO9**, all powered from **3V3**. The RTC module must never get 5V. The CR2032 battery must not get warm or swell; if it does, unplug at once and tell Raden.

Fit the modules one at a time, and **unplug USB before every change**: first the OLED, then the BH1750 light sensor, then the RTC. Run the test after each one:

```text
pio run -e test-block3 -t upload
pio device monitor
```

The test scans the bus every 5 seconds and prints what it found. The block passes when:

1. **Scanner:** with only the OLED it finds address 0x3C (some OLEDs use 0x3D). With the BH1750 added it finds 0x23 and 0x3C. With the RTC added it finds 0x23, 0x3C, 0x57, and 0x68, and the report ends with `BLOCK 3 RESULT: PASS`. (0x57 is a memory chip on the RTC module; any address from 0x50 to 0x57 is normal. 0x23 is 0x5C if the sensor's ADDR pin is tied to 3V3.)
2. **OLED:** the screen shows `AURA`.
3. **Light:** the lux value drops when you cover the BH1750 with your hand and rises under a phone flashlight.
4. **Clock:** after you set the time, it is still correct after 1 minute without USB (see below).
5. **Later, with the SHT31:** address 0x44 is found too. It is not part of the result for now.

Until all three modules are fitted, the report ends with `BLOCK 3 RESULT: INCOMPLETE` and names what is missing. That is expected.

### Set the clock

In the serial monitor, type the time in **WIB** in this form, then press **Enter**:

```text
time 2026-12-22 14:30:00
```

The monitor answers `Time set:` with the time in WIB and UTC. Other lines keep appearing while you type; that is fine, finish the line and press **Enter**.

If the RTC lost power, the test sets it from the time the program was compiled and prints a warning. That time can be old, so always set the clock with the command above. If the warning appears again after a normal unplug, the CR2032 is flat or missing.

### Check that it keeps time without USB

1. Set the clock and compare it with a phone clock. Note the difference.
2. Unplug USB, wait 1 minute, and plug it back in.
3. Compare again with the phone. The difference must be the same, and there must be no "lost power" warning.

### No devices found

Check, with USB unplugged:

1. SDA and SCL are not swapped (the most common mistake).
2. GND is connected.
3. Each module's VCC is connected to 3V3.
4. The wires are on GPIO8 (SDA) and GPIO9 (SCL).

If the monitor says `I2C bus error`, look for a short on SDA or SCL.

## Libraries

Used by `test-block3`. Versions are pinned in `platformio.ini` and upgraded only in their own PR.

| Library | Version | License | Used for |
|---|---|---|---|
| Adafruit SSD1306 | 2.5.18 | BSD (3-clause) | OLED display driver |
| Adafruit GFX Library | 2.0.1 | BSD (2-clause) | Text and drawing on the OLED |
| Adafruit BusIO | 1.17.4 | MIT | I2C helper used by the Adafruit libraries |
| RTClib (Adafruit) | 2.1.4 | MIT | DS3231 clock |
| BH1750 (claws) | 1.3.0 | MIT | Light sensor |

## Folder layout

```text
firmware/
  platformio.ini                     build settings and environments
  src/
    hwtest/
      block2_board_check/main.cpp    test program for block 2
      block3_i2c/                    test program for block 3
```

Each new test program goes in its own folder under `src/hwtest/`. The application code (`src/app/` or similar) comes later.
