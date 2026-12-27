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
| 7 Inputs | Buttons, buzzer, DS18B20 | `test-block7` |

To run one environment, use the buttons in the bar at the bottom of the editor or type the commands. To get a terminal where `pio` works, click the **New Terminal** button (terminal icon) in that bar.

| Step | Button | Command |
|---|---|---|
| Pick the environment | Environment name in the bottom bar | (the `-e` option below) |
| Build | **Build** (check mark) | `pio run -e test-block2` |
| Upload | **Upload** (right arrow) | `pio run -e test-block2 -t upload` |
| Open the serial monitor | **Serial Monitor** (plug) | `pio device monitor -e test-block2` |

Always give the monitor the same `-e` as the upload. Without it, the monitor uses `test-block2`, and the text that you type is not shown.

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
pio device monitor -e test-block3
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
pio device monitor -e test-block4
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
pio device monitor -e test-block5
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
pio device monitor -e test-block6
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

## Block 7 pass criteria

Block 7 is two push buttons, a buzzer, and the optional DS18B20 temperature probe for the air outlet of the AC. The test program prints every button event, beeps, and shows the probe next to the DHT22. It only reports: it sends nothing to the AC, changes no WiFi setting, and stores nothing.

| Part | Goes to |
|---|---|
| Button 1 (AC on/off by hand) | **GPIO10** and **GND** |
| Button 2 (WiFi reset or mode, long press) | **GPIO11** and **GND** |
| Buzzer | **GPIO12**, see the table below |
| DS18B20 red wire (VCC) | **3V3** |
| DS18B20 GND wire | **GND** |
| DS18B20 DATA wire | **GPIO7**, with a **4.7 kOhm** pull-up to 3V3 (on the kit board) |

Warnings:

- **No wire from a button to 3V3 or 5V.** The ESP32 pulls the pin up itself: not pressed reads HIGH, pressed reads LOW.
- **4-leg buttons: use diagonal legs.** A wrong pair of legs reads as pressed all the time.
- **Do not mix up 4.7 kOhm** (yellow-violet-red) **and 470 Ohm** (yellow-violet-brown).

### The buzzer type

The default is the blue 3-pin module (decision 9 in [ARCHITECTURE.md](../docs/design/ARCHITECTURE.md)). **Warning: a bare piezo needs the other flag, `AURA_BUZZER_PASSIVE_PIEZO`.** Find out which one you have **before you wire it**, with USB unplugged:

| Your buzzer | How to tell | Wiring | Build flag |
|---|---|---|---|
| Passive piezo | The ohm meter across its two pins shows no reading, or a very high value | GPIO12, through **220 Ohm**, to the piezo; the other leg to GND | `AURA_BUZZER_PASSIVE_PIEZO` (**not the default**: change the flag) |
| Magnetic buzzer | The ohm meter shows about **10 to 50 Ohm** | **Do not connect it to the GPIO.** Ask Raden | none |
| Active module that sounds when its input is LOW | A small module with its own power pins and an input pin | VCC to **3V3** (never 5V), GND to GND, input to GPIO12 | `AURA_BUZZER_ACTIVE_LOW` |
| Blue 3-pin module (pins GND, I/O, VCC) with a transistor; it sounds while I/O is LOW. **This is the module on our board**: tested on 23 Dec 2026, two tones sound different, so it is **passive** | Connect I/O to GND with VCC on 3V3. Only a click or nothing = passive module. (A steady sound = another, active module: use `AURA_BUZZER_ACTIVE_LOW`.) | VCC to **3V3** (never 5V), GND to GND, I/O to GPIO12 | `AURA_BUZZER_PASSIVE_MODULE_LOW` (default) |

To switch, change the one `AURA_BUZZER_TYPE` line in [platformio.ini](platformio.ini), for example to `-DAURA_BUZZER_TYPE=AURA_BUZZER_ACTIVE_LOW`, and upload again. **The build must match the buzzer. A bare-piezo build on a module keeps the module switched on; a module build on a bare piezo stays silent.**

### A. Checks with the power off

**Unplug USB before every change.** Compare with the team wiring guide, block 7.

1. Each button is between its GPIO and GND, on diagonal legs.
2. The buzzer type is checked with the ohm meter, and the build flag matches it.
3. The DS18B20 is on 3V3, not 5V.
4. The pull-up is there: the meter between DATA and the red VCC wire reads **about 4 to 5 kOhm**.

### B. Buttons and buzzer

```text
pio run -e test-block7 -t upload
pio device monitor -e test-block7
```

1. **No beep** at power-up or after the **RST** button, and no `stuck pressed at start` message.
2. Press button 1 ten times: the count goes up by exactly ten, with **one short beep** each time.
3. Press button 2 shortly: it is printed, with no beep.
4. Hold button 2: after 5 seconds, **while you still hold it**, the monitor says `LONG PRESS` and the buzzer beeps **twice**, once only.
5. `beep`, `confirm`, and `error` give one, two, and three beeps.
6. After `quiet on`, button 1 is silent, and a long press on button 2 still beeps. Then type `quiet off`.
7. Passive buzzer only (piezo or passive module): try `tone 2500`, `tone 3000`, and other values, and note which is loudest.

| Command | Does |
|---|---|
| `status` | Press counts, stuck buttons, buzzer type, quiet mode, probe counters. |
| `beep`, `confirm`, `error` | Plays the pattern. |
| `tone <hz>` | Passive buzzer only (piezo or passive module): a tone of 200 to 5000 Hz for 1 second. |
| `quiet on`, `quiet off` | Quiet mode, kept until reset. |
| `scan` | Searches the 1-Wire bus again. |
| `help` | Lists the commands. |

### C. DS18B20 probe

The probe is optional. A value line appears every 5 seconds.

1. At the start, the monitor shows **one** device with family code `0x28` and `external power`. For `PARASITE power`, check that the red VCC wire goes to 3V3.
2. In the room, the probe is **within 2 C** of the DHT22 (leave them side by side for a few minutes).
3. **Hold the probe** in your hand: the value rises.
4. Put **only the metal tip** in a glass of cold water: the value falls.
5. Hold it at the **AC air outlet** while the AC cools: the value is much lower than in the room.
6. With USB unplugged, remove the probe, then plug USB in again: the monitor says `not connected`, and the buttons and the buzzer still work.

The line says `MORE THAN 2 C` when the probe and the DHT22 differ by more than that. This is expected during checks 3 to 5.

**At the AC:**

- Keep the probe **outside the vent grille**.
- **Do not open the AC** and **do not touch any AC wiring**.
- Keep the probe and its cable away from the drain water.
- Keep the cable tidy, so nobody can trip over it or pull it.
- The AC runs on mains power: ask Raden to check the placement (QC) before the probe stays there.

### The block passes when

A, B, and C are all true. The program does not judge this: there is no `BLOCK 7 RESULT` line. Without a probe, skip C, except check 6.

Part D of the wiring guide (all blocks running together for 30 minutes) is done with the application program, not with this test: see [Part D: all blocks together](#part-d-all-blocks-together).

## The application (`aura`)

`aura` is the real AURA firmware (version `0.1.0-dev`, in `src/app/`), growing one pull request at a time. It reads every sensor together, shows the values on the OLED and in the serial log, runs the two buttons and the buzzer, decides the room state (see [Presence](#presence)), and **controls the AC by IR through a safety gate** (see [AC control](#ac-control)).

**What it does not do yet:**

- **Nothing beyond on and off.** No temperature, mode, or fan control (it only replays the two learned codes), no schedules, and no other IR devices.
- **No Bluetooth, no OTA, and no web page of its own** (local access when the internet is down is still an open decision). WiFi, NTP, and MQTT are in (see [WiFi and MQTT](#wifi-and-mqtt)). Only the WiFi login, the device ID, and the learned AC codes are written to flash. Settings (quiet mode, the presence timeout, auto on/off, whether the pages change) are kept in RAM and are lost at reset.
- **No AC command at boot** (SR-04). GPIO5 (the IR transmitter) is set LOW at the very first line of `setup()`, and the build stops with an error if the QC-only LED test flag `AURA_IR_QC_MODE` is ever set for it (SR-07).

### Build and upload

Wire the modules of blocks 2 to 7 as in the wiring guide (the pins are in [ARCHITECTURE.md](../docs/design/ARCHITECTURE.md), section 4), and check that `AURA_BUZZER_TYPE` in [platformio.ini](platformio.ini) matches your buzzer (see the block 7 section). Then:

```text
pio run -e aura -t upload
pio device monitor -e aura
```

Unplug the DC adapter before you plug in USB. Every module is optional for the program to run: a missing OLED, BH1750, RTC, or probe is reported and the rest keeps working.

### Set the clock on first use

The application **never sets the clock from the build time**: a wrong time that looks right is worse than no time. If the RTC has lost power (a new battery, or the first run), the screen shows `--:--` and the serial log says `clock not set: type time YYYY-MM-DD HH:MM:SS (WIB)`. Type, in the serial monitor, in WIB:

```text
time 2026-12-22 14:30:00
```

The monitor answers `Time set:` with the time in WIB and UTC. The clock keeps UTC and the screen shows WIB. The format and the years (2024 to 2099) are checked; a day that does not exist, such as 30 February, is refused.

### Buttons

| Button | Press | Does |
|---|---|---|
| 1 (GPIO10) | Short press (acts when you let go, before 2 seconds) | Wakes the screen and toggles the AC **through the safety gate**: if the AC is known to be on, or its state is unknown, it asks for OFF (always allowed); if it is known to be off, it asks for ON (refused for 3 minutes after an OFF or after boot). Two beeps if the code was sent, three if it was refused, and a 3-second notice on the whole screen. Works with no WiFi. |
| 1 (GPIO10) | Hold 2 seconds | Opens the [settings menu](#settings-menu) (one short beep). It never sends anything to the AC. |
| 2 (GPIO11) | Short press | Next screen page, which then stays for 15 seconds, and wakes the screen. |
| 2 (GPIO11) | Hold 5 seconds | Two beeps, and opens the WiFi setup hotspot (the screen shows the setup page), also from the menu. Holding it again while the hotspot is open closes it. See [WiFi and MQTT](#wifi-and-mqtt). |

A button that is already pressed at power-up is reported (`was pressed at start`) and ignored until it has been let go.

### Screen

The OLED shows one page at a time in large text, and **the next page comes every 5 seconds**. Button 2 (or the `page` command) shows the next page at once; that page stays for 15 seconds, and the rotation goes on from it. To watch one page, set **Pages** to `STAY` in the [settings menu](#settings-menu). Every page has its title and the time (WIB) in small text at the top.

| Page | Shows |
|---|---|
| 1, `ROOM` | Room temperature (very large) and humidity |
| 2, `PRESENCE` | `OCCUPIED`, `LEAVING`, `EMPTY`, or `UNKNOWN`. Below it the minutes left (`14m left`) while leaving, else the distance of the target, if there is one. `OUT pin only` when the radar's UART is lost |
| 3, `RADAR` | Distance of the moving and the still target (`--` when there is none), both energies, and the OUT pin (`E 45/60 OUT HIGH`). `NO DATA` without recent reports |
| 4, `AC` | `ON`, `OFF`, or `?` (not known yet), and `Auto on` or `Auto off`. `LEARN press the remote` while a code is being learned: then this page stays |
| 5, `LIGHT / AIR` | Light (lux), and the probe at the AC outlet (`Out 12.3C`) |
| 6, `NETWORK` | `WiFi ok`, `MQTT ok` (or `--`), and the [network line](#3-the-network-line-on-the-screen) |
| 7, `SYSTEM` | In small text: firmware version, uptime, free heap, reset reason, room sensor name, and the sensors that are in error. For maintenance: it comes by itself **only while a sensor is in error**. Button 2 always reaches it |

While the WiFi setup hotspot is open, the **whole screen** is the setup page instead (see [WiFi and MQTT](#wifi-and-mqtt)). A **notice** (for example `AC off: sent`, or a refusal with the time left) takes the whole screen for 3 seconds; a press of button 2 removes it. A value that is not available shows as `--`. The screen switches **off** when the room is dark (less than 5 lux for 10 seconds; it comes back above 15 lux), and any button press wakes it for 30 seconds. If the light sensor is in error, the screen stays on.

### Settings menu

Hold **button 1 for 2 seconds** to open it. Inside the menu **no button press sends anything to the AC**.

| Where | Button 1 short | Button 1 held 2 s | Button 2 short | Button 2 held 5 s |
|---|---|---|---|---|
| Pages | AC on/off | Opens the menu | Next page | WiFi setup hotspot |
| Menu, list | Next setting | Opens the setting | Closes the menu | Closes the menu, then the hotspot |
| Menu, one setting | Next value, used at once | Nothing | Back to the list | Closes the menu, then the hotspot |

| Setting | Values | The same as |
|---|---|---|
| `Auto off` | `ON`, `OFF` | `auto on`, `auto off` |
| `Empty time` | `5`, `10`, `15`, `30`, `60`, `120 min` | `presence timeout <minutes>` |
| `Quiet` | `ON`, `OFF` | `quiet on`, `quiet off` |
| `Pages` | `5 s`, `STAY` | (only here) |

- The menu closes by itself **20 seconds** after the last press, so that button 1 is the AC button again. For a moment (0.3 seconds) after it closes, a new press does nothing.
- The menu does not open while the setup hotspot is open or an IR code is being learned. A short press of button 1 still switches the AC then.
- One short beep when the menu or a setting opens and when a value changes. Quiet mode mutes it.
- **The settings are kept in RAM only: they are lost at reset.** A retained MQTT `config` is applied again at **every connection**, so it replaces `Auto off`, `Empty time`, and `Quiet` as they were set in the menu.
- The log says `menu: opened`, `menu: closed (...)`, and one line for each change, for example `menu: empty time 30 min`. `status` shows all four settings.

#### Team test list: screen, buttons, and menu

Step 4 sends to a real AC: do it with Raden present, like the Wednesday test.

- [ ] Every page can be read from **2 metres** (the small lines only have to be readable from close up).
- [ ] The page changes every **5 seconds**.
- [ ] A short press of button 2 shows the next page, which stays for **15 seconds**.
- [ ] **A short press of button 1 still turns the AC off**, also with **no WiFi**.
- [ ] Holding button 1 for 2 seconds opens the menu and **sends nothing to the AC** (no `ac:` line in the log).
- [ ] Each of the four settings changes, and `status` shows the new value.
- [ ] The menu closes by itself after **20 seconds**.
- [ ] Holding button 2 for 5 seconds still opens the hotspot, **also from the menu**.
- [ ] The screen still goes off in the dark, and a button press wakes it.
- [ ] No `slow loop` line above 150 ms, except after an IR send.

### Serial log and commands

One status line appears every 10 seconds: uptime, temperature, humidity, lux, radar state, room state (`room ...`), probe, time, screen on or off, free heap and its minimum since boot, and the longest pass of the main loop since the last line. A warning line appears when one pass of the main loop takes more than 150 ms, with the steps that took the time.

Type a command and press **Enter**:

| Command | Does |
|---|---|
| `help` | Lists the commands. |
| `status` | Everything: versions, uptime, reset reason, heap, loop times, the settings, the I2C devices found at boot, and the counters and errors of every sensor. |
| `time YYYY-MM-DD HH:MM:SS` | Sets the clock, in WIB. |
| `quiet on`, `quiet off` | Mutes the short and error beeps (the long-press beep still sounds). Lost at reset. |
| `page` | Next screen page. It stays for 15 seconds, like a short press of button 2. |
| `presence timeout` | Shows the empty-room timeout. |
| `presence timeout <minutes>` | Sets the empty-room timeout, from 1 to 120 whole minutes. Kept in RAM only: **lost at reset**, back to 15 minutes. For tests. |
| `ac on`, `ac off` | Sends the learned ON or OFF code, through the safety gate (source `serial`). |
| `ac learn on`, `ac learn off` | Listens for 15 seconds and learns the next valid code from the AC remote as the ON or OFF code. The code is saved in flash. |
| `ac cancel` | Stops learning. |
| `ac codes` | Shows what is learned: protocol, bits, the power state the code says, whether each code is in flash or only in RAM, and whether the OFF code is a real off. |
| `ac forget` | Forgets both learned codes, in RAM and in flash. |
| `auto on`, `auto off` | Empty-room auto-off on or off (default on). Kept in RAM only: lost at reset. |
| `wifi`, `wifi setup`, `wifi forget yes` | The WiFi state (never the password), the setup hotspot, and erasing the stored login (the AC codes stay). See [WiFi and MQTT](#wifi-and-mqtt). |
| `mqtt` | The MQTT state: on or off, connected, broker, counters, last error. |

The program watches itself: if the main loop ever stops for more than 5 seconds (the core's loop watchdog), the device restarts, and the reset reason then says `task watchdog`.

### Presence

The application turns the radar data into the **room state**: `unknown`, `occupied`, `leaving`, or `empty`. The rules are written at the top of [lib/aura_presence/presence.h](lib/aura_presence/presence.h) and in [ARCHITECTURE.md](../docs/design/ARCHITECTURE.md), section 6. Raden approved them on 24 December 2026 (SR-06).

In short:

- A target counts if the radar's UART data says so **or** the radar's OUT pin is HIGH. Any doubt goes towards `occupied`.
- After boot the state is `unknown`. It becomes `occupied` when a target is seen, or `empty` after the full timeout without one.
- `occupied` becomes `leaving` as soon as no target is seen. `leaving` only means "the empty-room timer is running": it does nothing to the AC.
- `leaving` becomes `empty` when no target was seen for the full timeout **since the last time one was seen**. A target that comes back in time brings `occupied` again, so a very still sleeper that the radar loses for a few minutes is not "empty".
- `empty` becomes `occupied` at once when a target is seen.
- The timeout is **15 minutes** (PRD FR-08, SR-06). It runs in the firmware. The radar's own "no one" duration is not changed by the firmware.
- If the radar UART stops sending, only the OUT pin is used, the screen says `OUT pin only`, and the log adds `OUT`.

What you see:

| Where | Text |
|---|---|
| Screen, PRESENCE page | `OCCUPIED` (with the distance of the target), `LEAVING` with `14m left` (rounded up), `EMPTY`, or `UNKNOWN`. `OUT pin only` when the radar UART is lost. |
| Status line (every 10 s) | `room occupied` after the `target` field |
| Every change, in the log | `presence: occupied -> leaving (source: radar UART) \| 2026-12-22 14:32:05 WIB \| up 1234 s`. The source can be `OUT pin only, radar UART stale`. The WIB time is left out if the clock is not set. |
| `status` | A `presence:` part: the state, the time left until empty, the timeout, the source, the time since the last target, whether a target was ever seen, and the number of changes since boot |

The empty-room automation acts on the state `empty` only, and only through the safety gate: see [AC control](#ac-control).

#### Tuesday presence test

This is acceptance test 4 of the PRD (section 10) with a short timeout. Run `aura` ([Build and upload](#build-and-upload)), put the radar where it will be used, and type `presence timeout 2`, then press **Enter**: the room now counts as empty after **2 minutes** instead of 15.

1. **Walk in.** The state becomes `occupied`. (It starts as `unknown` after a reset.)
2. **Sit still at the desk for 2 minutes.** It stays `occupied`.
3. **Lie still on the bed for 2 minutes.** It stays `occupied`.
4. **Leave the room.** The state becomes `leaving`, and the PRESENCE page counts down from `2m left`. After 2 minutes it becomes `empty`.
5. **Come back.** It becomes `occupied` at once.
6. **At the end,** type `presence timeout 15` or press the reset button, so that the default is back.

**Write down every `leaving` that appears while someone was in the room**: the time (the log line has it) and what the person was doing. This is what Raden needs to judge whether 15 minutes is the right default. Also write down any `occupied` that appears with nobody in the room (fan, AC swing, curtain, or a loose OUT wire).

The radar's own "no one" duration is not changed by the firmware (see block 5): note it with the other results.

### AC control

The application sends IR codes to the AC. **Every command goes through one safety gate**, and the code has exactly one place that sends (`requestAc()` in [src/app/main.cpp](src/app/main.cpp)). The gate rules are written once at the top of [lib/aura_ac/safety_gate.h](lib/aura_ac/safety_gate.h), and the same text is in [ARCHITECTURE.md](../docs/design/ARCHITECTURE.md), section 7. The rules are **decided** (PRD SR-01 to SR-05 and SR-07); Raden approved this implementation on 24 December 2026. **The test with a real AC is still open.**

In short, in this order, the first rule that refuses gives the answer:

1. **No code learned** for this command: refused.
2. **Too fast**: less than 2 seconds since the last transmission, from any source: refused.
3. **Compressor rest** (SR-01): an ON less than **3 minutes** after the last OFF is refused, for every source. The last OFF is an OFF that AURA sent, an OFF heard from the original remote, or **the boot** (after a power cut AURA cannot know when the AC was turned off, so it assumes just now). A refused ON is not remembered: ask again when the wait is over.
4. **Automation never turns the AC on.** It only ever sends OFF.
5. **Automation only** (SR-02 to SR-04): refused within 2 minutes of boot, while the room state is `unknown`, while presence is degraded (radar UART stale, OUT pin only), while the radar is in error, and when the learned OFF code is not a real off (see below).
6. **A manual OFF is always allowed** (SR-05), from button 1 and from serial: only rules 1 and 2 apply.
7. Otherwise the code is sent.

Nothing is sent at boot (SR-04), and GPIO5 is LOW whenever nothing is being sent (SR-07).

#### Learn the codes

The codes are learned from your own AC remote. Learning listens for **15 seconds** on the IR receiver (GPIO6).

| Step | You type | You do |
|---|---|---|
| 1 | `ac learn off` | Point the original remote at AURA and press its **OFF** button. |
| 2 | `ac learn on` | Press its **ON** button. |
| 3 | `ac codes` | Read the result: the protocol name, the number of bits, the power state the code says, and `OFF code is a real off: yes` or `no`. It also warns when the ON and OFF codes are the same (a remote that only toggles). |

A code is refused (and not stored) when it is too short, too long for the buffer, a repeat signal, or when it contradicts what is being learned (for example an ON code while learning OFF). The log says why.

**The codes are kept in flash.** After a successful learn the log says `saved in flash`, and the code survives a reset, a power cut, and a normal upload of new firmware. If it says `NOT saved: it will be lost at reset` (with the error beep), the code works until the next reset: learn it again.

At boot the log has one line for each code:

| Boot line | Meaning |
|---|---|
| `ir: ON code: loaded from flash (COOLIX, power on)` | Ready to use, with the protocol and the power state that the code says. |
| `ir: ON code: nothing stored` | Not learned yet, or forgotten. Learn it. |
| `ir: ON code: stored code refused: <reason>. Learn it again: ac learn on` | Something is stored, but AURA does not use it. It stays in flash until you learn the code again. |

You must learn the codes again after `ac forget`, after the whole flash was erased, for another AC remote, and when a boot line says `refused`. This also happens after a firmware update that uses another version of the IR library.

Loading a code never sends it. After a reset AURA still does not know if the AC is on, and an ON is still refused for 3 minutes.

**A real off.** Automatic off is only allowed when the learned OFF code is one the library can decode as "power off". Many remotes have one power button that toggles: its code, replayed to an AC that is already off, would switch it **on**. For such a remote (or one with a raw code the library cannot read), `ac codes` says `OFF code is a real off: no`, the empty-room auto-off is refused with `off code not a real off`, and only the manual OFF works. This is on purpose.

#### What you see

| Where | Text |
|---|---|
| Screen, AC page | `ON`, `OFF`, or `?` (AURA does not know the AC state yet), with `Auto on` or `Auto off`; `LEARN press the remote` while learning. The AC state is **what AURA last sent or heard**, not a measurement. |
| Log, every command | `ac: off requested by button -> sent` or `ac: on requested by serial -> refused: compressor rest, 2 min 40 s left` |
| Log, the original remote | `ir: heard the original remote: AC power on.` (AURA keeps its idea of the AC state in step with the remote) |
| Log, automation | The same `ac:` line, with the source `automation`: `ac: off requested by automation -> sent (...)` or `-> refused: boot grace`. Automation beeps once when it sends and is silent when refused. |
| `status` | An `AC:` part: the known power state and where it came from (`AC: known power on (from heard)`; the source is `boot`, `sent`, or `heard`), the last OFF, the compressor wait left, the learned codes, `OFF code is a real off: yes` or `no`, learning, auto-off enabled or disabled, the last automation attempt with its verdict, and the number of transmissions since boot |

**Empty-room auto-off.** When the room state becomes `empty`, the automation asks for **one** OFF per empty period, through the gate. If the gate refuses it (for example the boot grace), it does not try again in that period, except after `too fast`. If someone turns the AC **on** with the original remote during an empty period, AURA hears it and does not switch it off again in that period. `auto off` turns the automation off; `auto on` turns it on (the default). Both are lost at reset.

#### A send blocks the program for a moment

The ESP32-S3 makes the 38 kHz carrier in software, so while a code is being sent, nothing else runs. This is an **estimate, not a measurement**: about 0.2 to 0.6 seconds for an AC message, and 0.6 to 1.0 second for the longest raw replay (1024 timings). The watchdog limit is 5 seconds. So **a `slow loop` warning in the log right after a send is expected**; it names the step `IR send/receive`. After a send the receiver is paused for 0.5 seconds so that AURA does not decode its own transmission. A reflection of it may still be heard: if a `heard` line appears right after a send, write it down.

#### Wednesday AC test (with a real AC, Raden present)

This test sends IR to a real AC, and the safety rules are Raden's. **Do not run it without him in the room.** AURA only transmits IR (5 V side); nothing in this test touches the 220 V side.

1. **Learn the codes.** Run `aura` ([Build and upload](#build-and-upload)). Type `ac learn off`, press OFF on the original remote; type `ac learn on`, press ON. Type `ac codes`. Write down the protocol name, and `OFF code is a real off: yes` or `no`.
2. **Compressor rest after boot.** Within 3 minutes of the reset, type `ac on`. It must be **refused** with the time left.
3. **ON after the wait.** After 3 minutes from the reset, type `ac on`. The AC turns on. The screen shows `AC on`.
4. **OFF, then ON at once.** Type `ac off`: the AC turns off. Type `ac on` at once: it must be **refused**, with about 3 minutes left.
5. **Button 1.** After the wait, press button 1: it toggles the AC through the same rules (two beeps when sent, three when refused).
6. **The original remote.** Turn the AC on with the original remote. The log must say `heard the original remote: AC power on`, and `status` must show `AC: known power on (from heard)`. Write down any state that AURA heard wrongly.
7. **Auto-off.** Type `presence timeout 1`. With the AC on, at least 2 minutes after the reset, leave the room. The OFF is sent when the state **becomes** `empty`, which is about 1 minute after the last target (not 1 minute after `empty`): the AC must turn **off** by itself then (only if `OFF code is a real off: yes`; otherwise `status` says why it did not).
8. **One OFF per empty period.** Come back, turn the AC on with the original remote, and leave again: one OFF per empty period, and never a loop of OFF commands.
9. **Degraded presence.** Unplug USB. Remove the wire from the radar TX to GPIO18. Plug USB in, check with `ac codes` that both codes are there, type `presence timeout 1`, and leave: presence is degraded (`OUT pin only` on the PRESENCE page) and the automation must refuse with `presence degraded`. **Put the wire back with USB unplugged.**

At the end, type `presence timeout 15` or press the reset button. **Tell the testers to write down:** the protocol name of the AC, any wrong `heard` state, and the longest loop after a send (the `slow loop` line).

#### Stored codes test

Steps 1, 2, and 4 to 7 only need the board and the remote. **Step 3 sends to a real AC: do it with Raden present**, like the Wednesday test.

1. **Reset.** Learn ON and OFF: each time the log says `saved in flash`. Press the reset button. `ac codes` still shows both codes, `in flash`.
2. **Power cut.** Pull the power for 10 seconds. `ac codes` still shows both.
3. **Use it.** After the reset, without learning, `ac off` turns the real AC off.
4. **No early ON.** Right after a reset, `ac on` is refused, for up to 3 minutes.
5. **Forget.** Type `ac forget` and reset: both boot lines say `nothing stored`.
6. **WiFi reset.** Learn both codes, type `wifi forget yes`, and reset: the codes are still there.
7. **Replace.** Learn a different code over an old one (for example OFF from another remote) and reset: `ac codes` shows the new one. Learn the right code again at the end.

Also write down any `WARNING: slow loop` line that appears right after `saved in flash`: the write to flash blocks the loop for a moment, and its length has not been measured yet.

## WiFi and MQTT

The application connects to your WiFi, corrects the clock from the internet (NTP), and talks to an **EMQX Cloud Serverless** broker over TLS, following [SCHEMA.md](../docs/specs/SCHEMA.md) (v0.3, Proposed). **All of it is optional: the device does everything else (sensors, screen, buttons, presence, auto-off, the AC) with no WiFi, no internet, and no broker.** Nothing in the main loop waits for the network.

> **Tested on the board on 24 December 2026:** WiFi setup, EMQX over TLS, telemetry, and live radar data on the dashboard. **Not tested yet: a command over MQTT with a real AC** (it goes through the same safety gate as the button), and the rest of the test lists below.

### 1. Make `secrets.h` (the broker login)

The MQTT login is in a file that is **not in the repository** (this repository is public). Without it the firmware still builds and runs, with MQTT off.

1. Make a free **EMQX Cloud Serverless** deployment (the Serverless edition, free plan): [make an account](https://accounts.emqx.com/signup), then use the [console](https://cloud-intl.emqx.com/console/). Do not use `cloud.emqx.com`: it opens the China console, which asks for a Chinese phone number. When it asks for the **spend limit**, set it to **0**: then the deployment stops when the free quota (1 million session minutes and 1 GB of traffic per month) is used up, and nothing is ever billed. Wait until the deployment says *Running*.
2. In the deployment, open **Access Control**, then **Authentication**, and **Add** a user name and a password for the device. (The dashboard will need its own credential later. Do not reuse this one.)
3. Open the deployment's **Overview** page and copy the **connection address** (the host name, it ends in `emqxsl.com`) and the **port for MQTT over TLS**, `8883`. A Serverless deployment has TLS only: there is no plain port.
4. Copy the example and fill in the four values (in `firmware/src/app/`):

   ```text
   copy src\app\secrets.example.h src\app\secrets.h
   ```

   `MQTT_HOST`, `MQTT_PORT`, `MQTT_USER`, `MQTT_PASSWORD`. The example holds fake values. Changing the broker never needs a code change, only this file.
5. Build and upload. The boot log says `MQTT: on, broker <your host>`. Without the file it says `MQTT: OFF: src/app/secrets.h was not found`, and `status` says so too.

`secrets.h` is listed in `.gitignore`: `git status` must **not** show it. Never paste its content in a chat, an issue, or a commit. If it ever leaks, change the credential in EMQX Cloud.

The broker's certificate is checked on every connection, and so is its name (the host of `secrets.h` is also sent as SNI, which EMQX Serverless needs). The trusted roots are **DigiCert Global Root G2** and **DigiCert Global Root CA**, both in [lib/aura_net/broker_root_ca.h](lib/aura_net/broker_root_ca.h) (public; the header lists their dates and SHA-256 fingerprints). EMQX's own CA file is the G2 root. There is no way to turn the check off.

#### Local test broker (Mosquitto on a laptop)

For the team session, the device can talk to **Mosquitto** on a laptop on the same WiFi first, and move to EMQX with TLS once everything is stable (decided 21 Dec 2026, Raden, SR-10). Mosquitto is an external tool, not part of this repository.

> **Warning.** Plain mode (`MQTT_TLS 0`) is for a **home LAN test only**. It sends the user name and password **unencrypted**. Never use it with a cloud broker: the firmware refuses it, because plain MQTT is accepted only for a host that is a private IPv4 address (`10.x.x.x`, `172.16.x.x` to `172.31.x.x`, `192.168.x.x`) or a name that ends in `.local`. With any other host, MQTT stays off, and the boot log, the `mqtt` command, and the screen (`net: off (bad config)`) say why. The final device uses EMQX with TLS.

1. Install **Mosquitto 2.x** for Windows from [mosquitto.org](https://mosquitto.org/download/). Open a terminal in its folder (for example `C:\Program Files\mosquitto`) or a folder of your own for the files below.
2. Make `mosquitto.conf` with this content (`1883` is for the device, `9001` is WebSocket for the dashboard):

   ```text
   listener 1883 0.0.0.0
   listener 9001 0.0.0.0
   protocol websockets
   allow_anonymous false
   password_file passwd.txt
   ```

   `protocol websockets` sits under the `listener 9001` line, so it applies to that listener only. `allow_anonymous false` and `password_file` are global.
3. Make the password file with a user (it asks for the password; `-c` creates the file, so use it only the first time):

   ```text
   mosquitto_passwd -c passwd.txt aura-test
   ```

4. Start the broker and leave the window open (`-v` shows every connection and message):

   ```text
   mosquitto -c mosquitto.conf -v
   ```

5. Allow it through **Windows Firewall**, on the **private network only**: when Windows asks the first time, tick *Private networks* only and untick *Public networks*; or add an inbound rule for `mosquitto.exe` (TCP, ports 1883 and 9001) with the profile **Private** only. Your WiFi must be set as a *Private* network.
6. Find the laptop's address with `ipconfig` (the *IPv4 Address* of the WiFi adapter, for example `192.168.x.y`). The ESP32 and the laptop must be on the same WiFi, and some guest WiFi networks do not let devices talk to each other.
7. In `src/app/secrets.h` (never committed):

   ```text
   #define MQTT_HOST "192.168.x.y"
   #define MQTT_PORT 1883
   #define MQTT_USER "aura-test"
   #define MQTT_PASSWORD "change-me"
   #define MQTT_TLS 0
   ```

   Build and upload. The boot log says `MQTT: WARNING: no TLS (LAN test broker only)`, the `mqtt` command says the same, and the screen shows `net: mqtt ok (no TLS)` once connected.
8. Test from the laptop, in a second terminal (replace `<ip>`, `<user>`, and `<password>`; the device ID is in the `mqtt` command's answer):

   ```text
   mosquitto_sub -h <ip> -u <user> -P <password> -t "aura/#" -v
   mosquitto_pub -h <ip> -u <user> -P <password> -t "aura/<id>/cmd" -m "{\"v\":1,\"id\":\"t1\",\"type\":\"ping\"}"
   ```

   The first command prints every message of the device. After the second, `aura/<id>/cmd/result` shows `ok: true` (the `ping` of [SCHEMA.md](../docs/specs/SCHEMA.md)). In Windows `cmd.exe` use the quoting above; in PowerShell use `-m '{"v":1,"id":"t1","type":"ping"}'`.

A **local broker with TLS** is also possible: set `MQTT_CA_PEM` in `secrets.h` to the PEM of the CA that signed the broker's certificate (see `secrets.example.h`). With TLS on, the device checks the broker's name, and sends it as SNI. **With the host given as an IP address both fail**, so a local TLS broker needs a **name** (for example `<laptop>.local`) that matches its certificate. `MQTT_CA_PEM` is not allowed with `MQTT_TLS 0`.
### 2. Set up the WiFi from a phone

The WiFi name and password are typed on a phone, never in code.

- **First boot**, with no WiFi stored: the setup hotspot opens by itself.
- **Later**: hold **button 2 for 5 seconds** (two beeps), or type `wifi setup`. Holding it again while the hotspot is open closes it.

The whole screen then shows the setup page: the hotspot name (`AURA-Setup-` and the last two bytes of the MAC address, for example `AURA-Setup-A1B2`), a **new random password of 10 characters**, and `phone: 192.168.4.1`. The password is shown **only on the OLED**: it is not in the serial log, and it changes every time. (The screen stays on while the hotspot is open, even in a dark room.)

1. On the phone, join the WiFi `AURA-Setup-XXXX` with the password from the screen. The phone may say "no internet": stay connected.
2. Open the phone's browser and type `http://192.168.4.1`. (The page does not open by itself.)
3. Tap **Configure WiFi**, pick your network (**2.4 GHz** only), type its password, check the **Device ID** (the default is `aura-01`; 3 to 24 characters: `a` to `z`, `0` to `9`, `-`, starting with a letter; give each device its own), and tap **Save**.
4. The hotspot closes right away and the device connects. The NETWORK page tells the state (below).

The hotspot also closes by itself **5 minutes** after it opened or after the last phone joined it. The WiFi password is kept by the WiFi stack in the flash, and is never shown again or logged. The **Device ID** is kept in the flash too. If you change it after MQTT has already started, it is used after the next restart.

**Safety of the page:** the hotspot is WPA2 with a random password, and it is open only while you set up. The page has no firmware upload, erase, or restart button (the library has them; the firmware answers 403 on those addresses).

### 3. The network line on the screen

The small line at the bottom of the NETWORK page. Above it, `WiFi ok` and `MQTT ok` are large:

| Line | Means |
|---|---|
| `net: online` | WiFi is up and the broker is connected |
| `net: wifi, no mqtt` | WiFi is up, the broker is not connected (yet) |
| `net: no wifi` | A WiFi is stored, but the device is not connected to it |
| `net: no setup` | No WiFi is stored: do the setup above |
| `net: off (no secrets)` | WiFi is up, but this build has no `secrets.h`: MQTT is off |
| `net: off (bad config)` | WiFi is up, but the broker settings of `secrets.h` were refused (for example plain MQTT to a host that is not on the LAN): MQTT is off. The `mqtt` command says why |
| `net: mqtt ok (no TLS)` | The broker is connected **without TLS** (LAN test broker). `net: no mqtt (no TLS)` is the same, not connected yet |

### 4. Commands

| Command | Does |
|---|---|
| `wifi` | The network name (never the password), the IP address, the signal, the reason of the last disconnect, and whether the hotspot is open. |
| `wifi setup` | Opens the setup hotspot (the password is on the screen). |
| `wifi forget yes` | Erases the stored WiFi login and the device ID. The learned AC codes stay (`ac forget` erases those). Without `yes` it only explains. |
| `mqtt` | On or off (and why, including refused broker settings and a `WARNING: no TLS` line in plain mode), connected or not, the broker host, the device ID, the last error, and the counters: sent, received, dropped, publish failures, connects. |
| `status` | Has the same network lines. |

### 5. What works without the network

Everything except the network itself: the sensors, the screen, the buttons, the room state and the empty-room auto-off, learning and sending IR codes, and the serial commands. The clock is the RTC. While MQTT is down nothing is stored for later: the dashboard simply sees the device as offline, and the device sends its state again when it reconnects. A command sent while the device is offline is **not** acted on afterwards.

### 6. Team test list (first run on the board)

Mark each line, and write down anything that is different.

- [ ] **Build without `secrets.h`** (no file): boot says `MQTT: OFF`; `mqtt` and `status` say so; everything else works.
- [ ] **Setup from a phone**, first boot, no WiFi stored: the hotspot opens by itself; the name matches the last two bytes of the MAC address; the password is on the screen **and not in the serial log** (read the whole log); you can join, open `192.168.4.1`, save, and the screen goes to `net: online` (or `wifi, no mqtt` without a broker).
- [ ] **Hold button 2 for 5 s** opens the hotspot; holding it again closes it; leaving it alone closes it after 5 minutes (the screen counts the minutes).
- [ ] **A wrong WiFi password**: `wifi` says the reason (wrong password, or the router refused), the screen says `net: no wifi`, and the buttons, presence, and screen keep working. `wifi setup` again fixes it.
- [ ] **Router off, then on**: the screen goes to `net: no wifi` and nothing else changes; when the router is back, the device reconnects **by itself**, and MQTT after it (about 10 seconds or more later). Write down how long it took.
- [ ] **Wrong broker login** (a wrong password in `secrets.h`): `mqtt` says `broker refused the login`, the screen says `net: wifi, no mqtt`, and the device works as usual.
- [ ] **`ac_set` on during the 3-minute rest**: turn the AC off (button or `ac off`), then at once send `{"v":1,"id":"t1","type":"ac_set","power":"on"}` on `aura/<id>/cmd` (for example from `mosquitto_pub` or MQTTX). The answer on `cmd/result` must be `ok: false`, `reason: compressor_wait`, and a `retry_after_s` that is about the time left; no IR is sent. After the wait, the same command must work (`ok: true`) and the AC turns on.
- [ ] **`ac_set` off** (`{"v":1,"id":"t2","type":"ac_set","power":"off"}`) works at once, also during the rest, and `{"v":1,"id":"t3","type":"ping"}` answers `ok: true`.
- [ ] **A retained `cmd` is ignored**: publish a command **with the retain flag**, then press reset. The log must say `ignored a retained message on cmd`, and the AC must not change. Then clear it (publish an empty retained message on that topic).
- [ ] **Unplug and plug in** the power: the device reconnects to the WiFi and to MQTT by itself, with no setup, and sends a `boot` event once. (The retained `status` turns `offline` by itself, about 90 seconds after an unplug.)
- [ ] **NTP**: type a wrong `time ...`, then press reset. Within about a minute after the WiFi is up, the log must say `ntp: RTC corrected (drift)`, and the clock must be right. (The time server is asked again about once an hour, not more often.)
- [ ] **`config`**: publish `{"v":1,"empty_off":false,"empty_timeout_s":600,"quiet_mode":true}` (retained) on `aura/<id>/config`. The log says `config applied`, `config/current` shows the new values, and `auto off`, the timeout, and quiet mode follow. After a reset they come back from the retained message.
- [ ] **`wifi forget yes`**, then reset: the hotspot opens by itself.
- [ ] **The loop stays fast**: no `WARNING: slow loop` line that names `network` (while the hotspot page is opened on the phone as well). Write down the longest loop and the minimum free heap in `status` after 30 minutes, and again after one setup.

### 7. Live radar data

The dashboard can ask for live radar data: distances, the energy of each of the 9 zones, and the light, once per second. The device sends it **only for 60 seconds after a request**, then it stops by itself. A new request starts a new 60 seconds. It never touches the AC, the safety gate, the automation, or the room state. The messages are in [SCHEMA.md](../docs/specs/SCHEMA.md), sections 3.5, 3.6, and 4.1.

To try it without the dashboard, use the **Websocket Client / online test** of the EMQX console, or MQTT Explorer:

1. Connect with a user name and password of your deployment (**Access Control**, then **Authentication**). Never put them in a screenshot, a chat, or an issue.
2. Subscribe to `aura/<device_id>/radar/live`, and to `aura/<device_id>/cmd/result` for the answer. The device ID is in the answer of the `mqtt` command.
3. Publish this on `aura/<device_id>/cmd`, with **QoS 1** and **retain off** (a retained command is ignored):

   ```json
   { "v": 1, "id": "t1", "type": "radar_live" }
   ```

What you see:

| Where | Text |
|---|---|
| Log, at start | `radar: energy per zone: on`, or `radar: energy per zone: OFF (<reason>)` |
| Log, at start, only if needed | `radar: no answer yet, trying one more time` |
| Log, start of a session | `mqtt: live radar data: started (60 s, a new radar_live renews it)` |
| Log, end of a session | `mqtt: live radar data: ended`. There is no line for each message or renewal |
| `status`, radar part | `energy per zone: yes` or `no` (`yes` = the last radar report has them) |
| `status`, MQTT part | `live radar data: running, 42 s left`, or `live radar data: off` |

If the radar alone loses power and comes back, it sends basic reports, without the energies, until the next restart of the device. `move_energy` and `still_energy` are then `null`. This is accepted.

Team test list (not done on a board yet):

- [ ] The start log says `radar: energy per zone: on`.
- [ ] **Without a request** there is no message on `radar/live`.
- [ ] After `radar_live`, `cmd/result` says `ok: true`, and **one message per second** arrives for **60 seconds**. Then it stops by itself.
- [ ] A hand in front of the radar moves the energies.
- [ ] Button 1 and the OLED still react normally during a session. **Button 1 sends to a real AC: do this with Raden present.**
- [ ] No `slow loop` line above 150 ms during a session, except after an IR send.
- [ ] Take the internet away from the router during a session, but leave the WiFi on: the device **does not restart**, there is no `slow loop` line that names `network`, and button 2 and the OLED still react. When the internet is back, MQTT connects again and no old live messages arrive.

## Part D: all blocks together

Part D of the wiring guide: every block runs at once for 30 minutes. It uses the `aura` application, and passes when all of this is true:

1. All modules of blocks 2 to 7 are wired, and `aura` is uploaded (with `AURA_BUZZER_TYPE` set for your buzzer).
2. The device runs for **30 minutes** and the uptime keeps counting, with no reboot. After 30 minutes `status` still says `reset reason: power-on`.
3. The boot report found **all three I2C devices**: `OLED 0x3C`, `BH1750 0x23`, and `RTC 0x68` are `found`.
4. **No sensor is in error**: `status` says `sensors in error: none`. (A probe that is not fitted is not an error.)
5. The **minimum free heap does not keep falling**: compare the `min` figure of the status lines after 5 minutes and after 30 minutes. It may drop a little during the first minutes, and then stays flat.
6. **No `WARNING: slow loop` lines**, except while a person is typing or reading in the serial monitor.

Notes:

- At boot the radar query (`radar: asking for its firmware version`) is **expected to be slow**: it waits for the radar's answers. If the radar does not answer at all, this takes about 4 seconds: the sequence is tried twice, 2 seconds each (enable and end configuration). The worst case is about 7 seconds, when the radar starts answering and stops again in between. The second try is there because the radar and the ESP32 power up at the same moment. The loop watchdog starts only after it.
- Redrawing the OLED sends 1024 bytes at 100 kHz and blocks the loop for 100 to 107 ms (measured on the board; the text size makes no difference). The limit for the warning is 150 ms. If `WARNING: slow loop ... display redraw` appears, the redraw is slower than measured: report the value, it is not a fault of the hardware.
- Press button 1 and button 2 now and then, cover the light sensor for 15 seconds (the screen goes off), and uncover it. Everything must keep working.

## Swapping DHT22 for SHT31

The other parts of the firmware do not change (see [lib/aura_temperature](lib/aura_temperature/README.md)).

1. With USB unplugged, fit the SHT31 **next to** the DHT22, on the I2C bus of block 3: SDA = GPIO8, SCL = GPIO9, powered from **3V3**. Keep its ADR pin off 3V3, so that its address is 0x44.
2. Run `test-block4`. It reads both sensors and prints the difference on each line. Let them run for a day and compare (wiring guide, section 8).
3. Change the one `AURA_TEMP_SENSOR` line in [platformio.ini](platformio.ini) to `-DAURA_TEMP_SENSOR=AURA_TEMP_SENSOR_SHT31`, and upload `test-block4` again. The statistics and the result are for the active sensor only, so wait for a new `BLOCK 4 RESULT: PASS`.
4. With USB unplugged, remove the DHT22, and update the pin map in the wiring guide (GPIO4 becomes spare).

## Automatic checks

GitHub runs the workflow `firmware` ([.github/workflows/firmware.yml](../.github/workflows/firmware.yml)) on every push that changes something in `firmware/`, and on every pull request to `main`. It has three parts:

- **unit-tests:** runs the host unit tests (`pio test -e native`).
- **build:** builds every device environment (`aura` and `test-block2` to `test-block7`), one job each. Nothing is uploaded to a board.
- **firmware-ok:** passes only when all jobs above passed. This is the check that a pull request needs before it can be merged.

How to read the result on a pull request: at the bottom of the PR page, the `firmware` check shows a green check mark when all jobs passed, and a red cross when one failed. Click **Details** next to a red job and open the failing step to see the error. Fix it, commit on the same branch, and the check runs again. The check does not replace a test on the real board.

To run the unit tests on your own computer you need a host C++ compiler (MinGW-w64 on Windows, gcc on Linux). Then, in the `firmware/` folder:

```text
pio test -e native
```

What is tested and how to add a test: [test/README.md](test/README.md).

## Firmware releases

A firmware release is a GitHub release that a device can install over the internet (design: [OTA.md](../docs/design/OTA.md)). The workflow `firmware-release` ([.github/workflows/firmware-release.yml](../.github/workflows/firmware-release.yml)) builds it without `secrets.h`, signs it, and adds `aura-firmware-<version>.bin` to the release.

> **Do not publish a firmware release before step 4 of the design is done** ([OTA.md](../docs/design/OTA.md) section 8). A released firmware is built without `secrets.h`, and the firmware cannot read the MQTT login from anywhere else yet, so it **cannot reach the broker**.

### Make the signing key (once, by the maintainer)

The private key is what makes a device accept a file. It must be made **outside** the repository and never come into it, into a chat, or into a screenshot. In Git Bash:

```bash
mkdir /c/aura-ota-key
openssl genpkey -algorithm EC -pkeyopt ec_paramgen_curve:P-256 -out /c/aura-ota-key/ota-private.pem
openssl pkey -in /c/aura-ota-key/ota-private.pem -pubout -out /c/aura-ota-key/ota-public.pem
```

If `mkdir` says that the folder exists, **stop**: the next command would replace a key that may already be in use.

- `ota-private.pem` is the secret. It has no password, so keep it only where this section says.
- `ota-public.pem` is not secret. It goes into the firmware in step 4.

### Store it on GitHub

1. Copy the private key to the clipboard:

   ```bash
   clip < /c/aura-ota-key/ota-private.pem
   ```

2. On GitHub, open Settings > Secrets and variables > Actions > New repository secret. The name is `AURA_OTA_SIGNING_KEY`. Paste the whole text, with its `BEGIN` and `END` lines, and save.
3. Empty the clipboard. If the clipboard history of Windows is on (**Win + V**), delete the entry there too.

   ```bash
   clip < /dev/null
   ```

4. Keep **one backup** of `ota-private.pem` outside GitHub and not on this laptop, for example as a file in your password manager or on a USB stick that you keep in a safe place.

**If the key is lost** (the secret and the backup), no device accepts a new file: the next update needs USB, with a new public key. **If somebody else learns it**, make a new one and update the devices over USB.

### Publish a release

Only after step 4. Any member may approve a release, and Mufid must know about it ([OTA.md](../docs/design/OTA.md) section 9).

1. In a pull request, set `kFirmwareVersion` in [src/app/app_config.h](src/app/app_config.h) to the new version, for example `0.3.0` without `-dev`. It must be higher than the version on the devices, and higher than a version that failed. Merge it.
2. Check the version on `main`:

   ```bash
   git checkout main
   git pull
   grep "kFirmwareVersion\[\]" firmware/src/app/app_config.h
   ```

3. On GitHub, open Releases > Draft a new release. Make the new tag `firmware-v0.3.0` with the target `main`. The tag has exactly this form: three numbers, nothing after them.
4. **Untick "Set as the latest release"**, so that the app download stays on top of the Releases page. Do not tick "Set as a pre-release": the app does not offer pre-releases.
5. Publish. In the Actions tab, watch the run `firmware-release`. After some minutes the release has the file `aura-firmware-0.3.0.bin`, and the app offers the version.

If the run fails, the release has no file and the app ignores it. After a mistake in a setting (for example a missing secret), use **Re-run failed jobs**. After a mistake in the code or the tag, delete the release and its tag, fix it, and publish again.

## Libraries

Used by `test-block3`, `test-block4`, `test-block6`, `test-block7`, and `aura` (every library below except IRremoteESP8266, which only `test-block6` and `aura` use, and WiFiManager and ArduinoJson, which only `aura` uses; ArduinoJson is also used by the host unit tests). Versions are pinned in `platformio.ini` and upgraded only in their own PR.

| Library | Version | License | Used for |
|---|---|---|---|
| Adafruit SSD1306 | 2.5.18 | BSD (3-clause) | OLED display driver |
| Adafruit GFX Library | 2.0.1 | BSD (2-clause) | Text and drawing on the OLED |
| Adafruit BusIO | 1.17.4 | MIT | I2C helper used by the Adafruit libraries |
| RTClib (Adafruit) | 2.1.4 | MIT | DS3231 clock |
| BH1750 (claws) | 1.3.0 | MIT | Light sensor |
| DHTNEW (Rob Tillaart) | 0.5.5 | MIT | DHT22 temperature and humidity sensor |
| Adafruit SHT31 Library | 2.2.2 | BSD (3-clause) | SHT31 temperature and humidity sensor |
| OneWireNg (pstolarz) | 0.14.2 | BSD (2-clause) | 1-Wire bus for the DS18B20 probe |
| IRremoteESP8266 (crankyoldgit) | 2.9.0 | LGPL-2.1 (used unmodified as a dependency, downloaded at build time, not copied into this repo) | IR receive and send, including air conditioner protocols |
| WiFiManager (tzapu) | 2.0.17 | MIT | The WiFi setup hotspot and its web page |
| ArduinoJson (bblanchon) | 7.4.3 | MIT | The JSON of the MQTT messages |

The MQTT client is not a library of this list: it is `esp-mqtt` (`mqtt_client.h`, Apache-2.0), which is part of the Arduino core 3.3.13.

## Folder layout

```text
firmware/
  platformio.ini                     build settings and environments
  lib/
    aura_ac/                         AC safety gate, empty-room automation, and learned-code checks (plain C++, unit-tested)
    aura_buzzer/                     beep patterns and buzzer driver
    aura_clock/                      DS3231 clock (UTC) and the time command (WIB)
    aura_input/                      button debounce and long press
    aura_ir/                         IR code capture, learning, and send (IRremoteESP8266; device only)
    aura_ota/                        rules of the firmware update over the internet: version, when it may start, proof of the password, 5-minute trial (plain C++, unit-tested). Not used by the program yet: ../docs/design/OTA.md
    aura_cooling/                    the last 3 AC sessions for the cooling forecast: recorder and format (plain C++, unit-tested) and the storage (device only). Not used by the program yet
    aura_ir_store/                   the learned codes in flash: the record format (plain C++, unit-tested) and the storage (device only)
    aura_light/                      BH1750 light sensor
    aura_net/                        WiFi, setup hotspot, NTP, and MQTT (device only), and the message code: topics, JSON, parsers (plain C++, unit-tested)
    aura_outlet_probe/               DS18B20 probe at the AC outlet
    aura_presence/                   presence logic: occupied, leaving, empty, and the timeout
    aura_radar/                      radar parser, commands, and UART link
    aura_temperature/                temperature and humidity sensor library
    aura_ui/                         screen on/off rules, page rotation, settings menu, screen layout, and the OLED display
  src/
    app/                             the application (environment `aura`)
    hwtest/
      block2_board_check/main.cpp    test program for block 2
      block3_i2c/                    test program for block 3
      block4_temperature/main.cpp    test program for block 4
      block5_radar/main.cpp          test program for block 5
      block6_ir/                     test program for block 6
      block7_inputs/                 test program for block 7
```

Each new test program goes in its own folder under `src/hwtest/`. The application is in `src/app/`.
