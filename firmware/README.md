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
- Plug the USB cable into the port labeled **UART**. Some cables only charge: if no COM port appears, try another cable.
- The upload port is detected automatically. To check that the board is connected, open **PIO Home > Devices**, or run `pio device list` in the terminal. The board shows up as a COM port, for example COM5. If it does not appear, it is not connected.
- **Never plug in the DC adapter and the laptop USB at the same time.** Unplug the adapter before uploading.

## Test programs by block

The hardware is assembled one block at a time. Each block gets a small test program before the next block is added (see [ARCHITECTURE.md](../docs/design/ARCHITECTURE.md), section 11).

| Block | Test | Environment |
|---|---|---|
| 2 Controller | Board check | `test-block2` |
| 3 I2C | I2C scanner, OLED, light, clock | not written yet |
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

## Folder layout

```text
firmware/
  platformio.ini                     build settings and environments
  src/
    hwtest/
      block2_board_check/main.cpp    test program for block 2
```

Each new test program goes in its own folder under `src/hwtest/`. The application code (`src/app/` or similar) comes later.
