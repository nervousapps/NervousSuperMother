/*
 * Minimal config.h stub for AudioEffectModulatedDelay
 * 
 * This header was missing from the project but is required by
 * effect_modulated_delay.h and effect_modulated_delay.cpp.
 * 
 * The config_t type and configuration variable are declared but never
 * actually used in the codebase - AudioEffectModulatedDelay is never
 * instantiated anywhere.
 */

#ifndef config_h
#define config_h

typedef struct {
} config_t;

// Extern declaration matching effect_modulated_delay.cpp
extern config_t configuration;

#endif