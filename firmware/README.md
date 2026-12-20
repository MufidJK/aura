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
| 4 Temperature | Temperature reading | `test-block4` |
| 5 Radar | Radar frame parser and OUT pin | `test-block5` |
| 6 IR | IR receive, learn, and replay | `test-block6` |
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

## Block 4 pass criteria

The temperature sensor for now is the DHT22 module with 3 pins. Its program only measures: it never sends anything to the AC.

**Never use a flame to heat the sensor.** Use your hand or a gentle breath.

### 1. Check the wiring

**Unplug USB before every change.** Compare with the team wiring guide, block 4:

1. The DHT22 module is **type B** in the guide.
2. **+** goes to **3V3**, **out** to **GPIO4**, **-** to **GND**.
3. There is **no extra 10k resistor**: the module has its own pull-up.
4. With USB plugged in again, a multimeter between **+** and **-** shows **3.2 to 3.4 V**.

### 2. Run the test

```text
pio run -e test-block4 -t upload
pio device monitor
```

A line with the temperature and humidity appears every 2.5 seconds. Every minute the program prints statistics and a result line.

### 3. Do the health check

The DHT22's case once melted a little, so check it before you trust it:

1. Compare with a phone weather app: temperature within 2 C, humidity within about 10 %.
2. Blow gently on it: humidity rises in seconds and falls back in 1 to 2 minutes.
3. Hold it in your hand for 30 seconds: temperature rises slowly.
4. There are no strange jumps, such as 25 C to 80 C to 25 C.
5. There is no long series of read errors.

### 4. The block passes when

- every point of the health check is true,
- after 10 minutes the report says `BLOCK 4 RESULT: PASS`, and
- block 3 still passes afterwards: upload `test-block3` again and look for `BLOCK 3 RESULT: PASS`.

`BLOCK 4 RESULT: PASS` covers only read errors (never 3 in a row) and jumps (none above 5 C). The health check is done by eye.

## Block 5 pass criteria

The radar is the HLK-LD2410C. Its program only reads: it never changes a radar setting, never sends anything to the AC, and does not yet decide that the room is empty (see [lib/aura_radar](lib/aura_radar/README.md)).

### 1. Check the wiring

**Unplug USB before every change.** Compare with the team wiring guide, block 5:

| Radar pin | Goes to |
|---|---|
| VCC | **5V** |
| GND | **GND** |
| TX | **GPIO18** |
| RX | **GPIO17** |
| OUT | **GPIO16** |

Warnings:

- **TX and RX are crossed:** the radar's TX goes to GPIO18 (the ESP32 receives there), and its RX goes to GPIO17.
- **Never connect the radar to the pins labeled TX and RX on the ESP32 board** (GPIO43 and 44). They are used for upload and the serial monitor.
- **Never change the radar's baud rate** in the HLKRadarTool app. The radar stores it permanently, and the firmware needs 256000.
- **No metal in front of the radar.**

### 2. Run the test

```text
pio run -e test-block5 -t upload
pio device monitor
```

At start the program prints the radar's firmware version and its settings. Note the **unoccupied duration**: the radar waits that long after the last detection before it reports `none`. Then a status line appears every second, and an extra line with the time since start (`[t=... s]`) each time the radar's state or the OUT pin changes.

Type `help` and press **Enter** for the commands. `version` and `params` ask the radar again.

### 3. Electrical checks (with a multimeter)

Set the multimeter to DC volts and put the black probe on GND. The program cannot check these.

1. Radar **VCC** is **4.8 to 5.25 V**.
2. **OUT** is about **3.3 V** with someone present, and always **below 3.6 V**. **If it is about 5 V, stop and unplug the OUT wire** (with USB unplugged first), and tell Raden.
3. After 10 minutes the radar is only warm, not hot.

### 4. Checks in the room

1. **Walk** in front of the radar: the state is `moving`, and the distance changes.
2. **Sit still** for 2 minutes: you are still detected.
3. **Lie still** for 2 minutes: you are still detected.
4. **Everyone leaves:** the state becomes `none`. Note how many seconds it took.
5. **OUT matches** the UART state: the status line says `(agrees)`. A short `(DIFFERS)` right after a change is normal.

### 5. Interference checks

With nobody in the room, try each of these and note anything that shows a false "present". Leave the program running and read the lines when you come back.

- Fan on.
- AC swing on.
- Curtain moving.

### 6. The block passes when

- the three electrical checks are true,
- the five checks in the room are true,
- the interference results are written down, and
- the report that appears every minute says `BLOCK 5 RESULT: PASS (automatic checks)`.

`BLOCK 5 RESULT: PASS` covers only that reports arrive and that the radar answers commands. Everything else is checked by eye and with the multimeter.

Turning the radar's Bluetooth off, or setting a Bluetooth password, is a later team decision. This test does not do it.

## Block 6 pass criteria

Block 6 is the infrared (IR) part: a transmitter (three IR LEDs, switched by a 2N2222 transistor) and a receiver. The test program shows the codes it hears, keeps a few of them in memory, and sends them back **only when you type a command**. It has no automation, stores nothing permanently, and is not the AC controller.

| Part | Goes to |
|---|---|
| 2N2222 base, through 220 Ohm, with 10 kOhm from the base to GND | **GPIO5** |
| IR LEDs, one resistor per LED, switched by the 2N2222 | **5V** |
| Receiver module (VS1838B type) VCC | **3V3** |
| Receiver module output | **GPIO6** |

Warnings:

- **LED resistors:** use **220 Ohm** for the desk test on USB. Use **56 Ohm only with the adapter** (about 60 mA per LED). With 56 Ohm the LEDs must never stay on: the resistors are close to their 1/4 W limit.
- **The receiver gets 3V3 only**, never 5V.
- **Do not stare at the IR LEDs from close up.** The light is invisible; look at them through a phone camera.
- **Wait at least 3 minutes between turning the AC off and on again** (compressor protection).

Do the four steps in order. Compare with the team wiring guide, block 6.

### A. Checks with the power off

**Unplug USB before every change.**

1. The 2N2222 legs (E, B, C) are where you expect them. Check the part you have: not every 2N2222 has the same order.
2. The collector is not shorted to GND.
3. The LEDs are the right way round.
4. The receiver is on **3V3**.

### B. Checks with the power on

```text
pio run -e test-block6 -t upload
pio device monitor
```

The program keeps GPIO5 LOW from its first line. Until you type a command:

1. There is **no voltage** across the LED resistors.
2. A phone camera sees **no light** from the IR LEDs.
3. The receiver output is **about 3.3 V**, and below **3.6 V**.

### C. LED test (QC)

Type `qc-led` and press **Enter**. GPIO5 goes HIGH for 2 seconds and then LOW again. Meanwhile, measure the voltage across **each** LED resistor with a multimeter. Repeat the command as often as you need.

| LED resistor | Expected voltage across each | Current per LED |
|---|---|---|
| 220 Ohm (desk, USB) | about 3.3 to 3.5 V | about 15 mA |
| 56 Ohm (adapter) | about 3.4 V (calculated from 60 mA) | about 60 mA |

| You measure | Probable cause |
|---|---|
| 0 V on one LED | That LED is reversed or broken |
| Much lower on all three | The transistor is not fully on, or E and C are swapped |

Then run `qc-led` again and look through a phone camera: all three LEDs light up.

`qc-led` exists only in this test program. It must never be in the application firmware.

### D. Function

1. Press a button on a **TV remote** pointed at the receiver: the monitor shows a code.
2. Press a button on the **AC remote**: the monitor shows the code, and for many brands the AC settings in words. Learn it (see below).
3. `send` makes the **AC beep** at 1 m, at 3 m, and at the farthest distance in the room. Try several angles.
4. After **20 sends**, the transistor and the resistors are only warm.

### Learn and send a code

```text
learn on24
(press the button on the AC remote within 15 seconds)
send on24
```

| Command | Does |
|---|---|
| `learn <name>` | Stores the next code received within 15 seconds. Names: letters, digits, `-`, `_`, at most 12 characters; at most 8 codes. The same name replaces the old code. |
| `list` | Shows the stored codes. |
| `send <name>` | Sends the code with its protocol when the library knows it, else the raw timings. |
| `sendraw <name>` | Always sends the raw timings. Try it when `send` does not work. |
| `help` | Lists the commands. |

Learned codes are kept in RAM only: **they are lost at reset** or upload. At most one send every 2 seconds is accepted.

### The 3-minute rule, and `force`

- A code that turns the AC **on** is refused for 3 minutes after the last **off** that AURA sent or heard from the remote. The monitor says how many seconds are left. `force` does not change this.
- Right after a reset AURA does not know when the AC was last off. It sends, and reminds you to check.
- For some codes AURA **cannot tell** whether they turn the AC on: unknown protocols, most TV and fan remotes, and AC remotes that only toggle the power. These are refused unless you add `force`, for example `send on24 force`. **Before you use `force`, make sure yourself that the AC has been off for at least 3 minutes.**
- AURA only knows what it sent or heard since the last reset. It cannot see the AC.

The block passes when A, B, C, and D are all true. The program does not judge this: there is no `BLOCK 6 RESULT` line.

## Swapping DHT22 for SHT31

The other parts of the firmware do not change (see [lib/aura_temperature](lib/aura_temperature/README.md)).

1. With USB unplugged, fit the SHT31 **next to** the DHT22, on the I2C bus of block 3: SDA = GPIO8, SCL = GPIO9, powered from **3V3**. Keep its ADR pin off 3V3, so that its address is 0x44.
2. Run `test-block4`. It reads both sensors and prints the difference on each line. Let them run for a day and compare (wiring guide, section 8).
3. Change the one `AURA_TEMP_SENSOR` line in [platformio.ini](platformio.ini) to `-DAURA_TEMP_SENSOR=AURA_TEMP_SENSOR_SHT31`, and upload `test-block4` again. The statistics and the result are for the active sensor only, so wait for a new `BLOCK 4 RESULT: PASS`.
4. With USB unplugged, remove the DHT22, and update the pin map in the wiring guide (GPIO4 becomes spare).

## Libraries

Used by `test-block3`, `test-block4`, and `test-block6`. Versions are pinned in `platformio.ini` and upgraded only in their own PR.

| Library | Version | License | Used for |
|---|---|---|---|
| Adafruit SSD1306 | 2.5.18 | BSD (3-clause) | OLED display driver |
| Adafruit GFX Library | 2.0.1 | BSD (2-clause) | Text and drawing on the OLED |
| Adafruit BusIO | 1.17.4 | MIT | I2C helper used by the Adafruit libraries |
| RTClib (Adafruit) | 2.1.4 | MIT | DS3231 clock |
| BH1750 (claws) | 1.3.0 | MIT | Light sensor |
| DHTNEW (Rob Tillaart) | 0.5.5 | MIT | DHT22 temperature and humidity sensor |
| Adafruit SHT31 Library | 2.2.2 | BSD (3-clause) | SHT31 temperature and humidity sensor |
| IRremoteESP8266 (crankyoldgit) | 2.9.0 | LGPL-2.1 (used unmodified as a dependency, downloaded at build time, not copied into this repo) | IR receive and send, including air conditioner protocols |

## Folder layout

```text
firmware/
  platformio.ini                     build settings and environments
  lib/
    aura_radar/                      radar parser, commands, and UART link
    aura_temperature/                temperature and humidity sensor library
  src/
    hwtest/
      block2_board_check/main.cpp    test program for block 2
      block3_i2c/                    test program for block 3
      block4_temperature/main.cpp    test program for block 4
      block5_radar/main.cpp          test program for block 5
      block6_ir/                     test program for block 6
```

Each new test program goes in its own folder under `src/hwtest/`. The application code (`src/app/` or similar) comes later.
