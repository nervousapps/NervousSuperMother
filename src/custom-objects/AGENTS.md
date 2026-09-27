# AGENTS - src/custom-objects/

**Scope:** Custom Teensy Audio Library objects for the NervousSuperMother synth:
EXTMEM clip play/record primitives (clip storage lives in external PSRAM) and
custom effects (freeverb, plate reverb, modulated delay). These derive from /
compose the Audio Library for sample playback out of EXTMEM and for the reverb
and delay used by Effects mode.

## Files
- `play_clip.h` (300 lines) — `AudioPlayClip` plays EXTMEM-resident clips with
  speed control and crossfade.
- `record_clip.h` — records audio into EXTMEM (max ~7.5 MB).
- `record_sample.h` — record-to-SD pass-through used to load clips into EXTMEM.
- `AudioUtility.h` — shared helpers for the custom audio objects.
- `CustomAudioObjects.h` — aggregates the custom Audio Library instances.
- `effect_freeverbf.{h,cpp}` — freeverb effect (517-line implementation).
- `effect_platervbstereo.{h,cpp}` — stereo plate reverb (514 lines).
- `effect_modulated_delay.{h,cpp}` — modulated delay line.

## Model
- Clips are held in EXTMEM via `extmem_malloc()`; playback reads EXTMEM directly,
  never streaming from SD during play. Budget: 4 clips × 7600 samples × 256 B
  ≈ 7.5 MB (within the 8 MB PSRAM).
- Reverb chain feeds `masterMixL/R` channel 1 (Effects mode, see
  `EffectProcessorAudioConnections.h`).
- `AudioEffectModulatedDelay` (declared in `config.h`) is **never instantiated**;
  these custom effects are the real reverb/delay path.

## Gotchas
- TODOs exist in the freeverb/plate-reverb implementations (move a data table to
  a data file; scale parameter ranges for roomsize/damping).
- `play_clip.h` crossfades between EXTMEM buffers; keep pointer lifetimes within
  an audio update cycle.
