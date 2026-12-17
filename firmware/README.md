# firmware/

Code that runs on the microcontroller of the AURA device (plan: ESP32, possibly with an STM32 added as a sensor co-processor).

> 🚧 There is no code yet. The detailed structure will follow after the software specs are final.

## Rules

- Put secrets (WiFi password, MQTT credentials) in `secrets.h`, which is **not committed**. Only commit `secrets.example.h` with fake values. See [SECURITY.md](../SECURITY.md).
- Build output files (`.pio/`, `build/`, `*.bin`) are already ignored. Do not commit them.
- Maintainer: Mufid.
