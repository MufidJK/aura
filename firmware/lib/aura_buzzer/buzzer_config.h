// The values of the AURA_BUZZER_TYPE build flag, set in platformio.ini.
// Which buzzer the device gets is decision 9 in ARCHITECTURE.md: the passive module.

#pragma once

// Bare piezo wired straight to GPIO12. Needs a PWM tone. Idle LOW: a piezo draws
// no current at rest, and LOW is the pin level at reset.
#define AURA_BUZZER_PASSIVE_PIEZO 1

// Active module (makes its own tone) with a transistor: sounds while its input is
// LOW. Idle HIGH, so the transistor is off.
#define AURA_BUZZER_ACTIVE_LOW 2

// Passive buzzer on a module with a transistor: sounds while its input is LOW,
// and needs a PWM tone. Idle HIGH, so the transistor is off and no current flows
// through the buzzer coil. The PWM output is inverted in hardware.
#define AURA_BUZZER_PASSIVE_MODULE_LOW 3

// A misspelled value counts as 0 and stops the build.
#ifndef AURA_BUZZER_TYPE
#error "AURA_BUZZER_TYPE is not set: add it to build_flags in platformio.ini"
#elif AURA_BUZZER_TYPE != AURA_BUZZER_PASSIVE_PIEZO && \
    AURA_BUZZER_TYPE != AURA_BUZZER_ACTIVE_LOW &&      \
    AURA_BUZZER_TYPE != AURA_BUZZER_PASSIVE_MODULE_LOW
#error "AURA_BUZZER_TYPE must be AURA_BUZZER_PASSIVE_PIEZO, AURA_BUZZER_ACTIVE_LOW, or AURA_BUZZER_PASSIVE_MODULE_LOW"
#endif
