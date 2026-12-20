// The values of the AURA_BUZZER_TYPE build flag, set in platformio.ini.
// Which buzzer the device gets is open decision 9 in ARCHITECTURE.md (Raden).

#pragma once

#define AURA_BUZZER_PASSIVE_PIEZO 1  // needs a PWM tone, idle LOW
#define AURA_BUZZER_ACTIVE_LOW 2     // module that sounds while its input is LOW

// A misspelled value counts as 0 and stops the build.
#ifndef AURA_BUZZER_TYPE
#error "AURA_BUZZER_TYPE is not set: add it to build_flags in platformio.ini"
#elif AURA_BUZZER_TYPE != AURA_BUZZER_PASSIVE_PIEZO && AURA_BUZZER_TYPE != AURA_BUZZER_ACTIVE_LOW
#error "AURA_BUZZER_TYPE must be AURA_BUZZER_PASSIVE_PIEZO or AURA_BUZZER_ACTIVE_LOW"
#endif
