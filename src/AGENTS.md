# AGENTS - src/

**Scope:** Firmware application layer for the NervousSuperMother Teensy 4.1 synth.
This is the entry-point, sample-player, effects, and audio-wiring code that runs
*on top of* the hardware abstraction in `lib/NervousSuperMother/`. The
`custom-objects/` sub-directory is a distinct module with its own `AGENTS.md`.

## Entry Points
- `main.cpp` — `setup()` (codec/SD/settings init, `AudioMemory(1024)`,
  `device->init`, `setupSampleplayer`, `setupEffectsProcessor`, SW3 toggle) and
  `loop()` (MIDI read + `device->update()`).
- `sw3ModeHandler()` (file scope, passed as the switch-2 callback) swaps handlers
  between modes without touching the audio graph.

## Audio Wiring
- `AudioConnections.h` — shared Audio objects: `sgtl5000_1` codec, `i2s1`/`i2s2`
  in/out, PT8211 DAC, USB audio, `masterMixL/R`, `samplemixL/R`, input amps.
- `SamplePlayerAudioConnections.h` — 8-player sample routing.
- `EffectProcessorAudioConnections.h` — reverb chain
  (`fxReverb` → `effectMix` → `masterMix` channel 1).

## Modes
- **SamplePlayer** (default, SW3=0): `SamplePlayer.h` (794 lines) — plays EXTMEM
  clips, SD banks, loop/speed/pan/volume, MIDI note-on/off triggers.
- **Effects** (SW3=1): `EffectsMenu.h` + `EffectsProcessor.h` — reverb
  time/level/damping/send; sample-player sliders/pots stay active.

## Helpers
- `display_utils.h` — `draw_progressbar()` and LCD helpers.
- `main_utils.h` — miscellaneous `main.cpp` helpers.

## Gotchas
- `config.h` is a dead stub: `config_t` is for `AudioEffectModulatedDelay`,
  which is never instantiated. Custom reverb lives in `custom-objects/`.
- `SamplePlayer.h` is a hotspot with heavy global state; prefer local refs to
  `editableBank[NB_PLAYERS][100]` and the EXTMEM `directoriesList`.
