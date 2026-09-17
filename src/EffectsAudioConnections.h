#ifndef EFFECTS_AUDIO_CONNECTIONS_H
#define EFFECTS_AUDIO_CONNECTIONS_H

#include <Audio.h>
#include "custom-objects/CustomAudioObjects.h"

// ============================================================
// HARD-WIRED REVERB — STEREO EFFECT CHAIN OBJECTS
// Chain: i2s2 -> fxReverb -> masterMix
// ============================================================

// Stereo reverb effect pair
AudioEffectReverb fxReverb[2];

// Hard-wired connections: i2s2 -> fxReverb -> masterMix
// AudioConnection i2s2_to_fxReverb_L(i2s2, 0, fxReverb[0], 0);
// AudioConnection i2s2_to_fxReverb_R(i2s2, 1, fxReverb[1], 0);
// AudioConnection fxReverb_to_masterMix_L(fxReverb[0], 0, masterMixL, 1);
// AudioConnection fxReverb_to_masterMix_R(fxReverb[1], 0, masterMixR, 1);

#endif