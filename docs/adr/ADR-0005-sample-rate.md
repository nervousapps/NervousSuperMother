# ADR-0005: Engine sample rate — 48 kHz (libDaisy v9 exposes no 44.1 kHz)

Status: accepted (2026-12-31)

## Context

The migration plan wanted the audio engine at **44.1 kHz** as its default so
the existing SD WAV library (44.1 kHz files) stays pitch-correct: libDaisy's
`WavPlayer` does not resample, and the plan's Phase 0 was to "verify Seed3
codec PLL at 44.1 kHz", with **48 kHz + a small resampler in the stream path**
as the sanctioned fallback.

Verified libDaisy v9.0.0 facts:

- `SaiHandle::Config::SampleRate` offers only 8/16/32/48/96/192 kHz — there is
  **no 44.1 kHz entry**, and `SaiHandle::Init` maps the enum onto STM32 HAL
  `SAI_AUDIO_FREQUENCY_*` presets, which have no 44.1 kHz variant either.
- `DaisySeed::Init` hard-codes 48 kHz / 48-sample blocks for every board
  (including the Seed3), and the Seed3 codec (TAC5242) has no software sample
  -rate control in libDaisy (`Init(reset_pin)` only — it follows the MCLK the
  SAI master provides).
- The changelog's Seed3 audio work (#710) added 192 kHz support, not 44.1 kHz.

Running 44.1 kHz would therefore require forking libDaisy's SAI configuration
(custom divider math for a non-preset rate) **and** verifying the TAC5242 PLL
on hardware the project does not have in hand yet — exactly the open risk the
plan flagged first, with the fallback already written down.

## Decision

- **The engine runs at 48 kHz / 48-sample blocks** (libDaisy's verified
  Seed3 configuration). The bring-up program exercises this configuration
  (stereo loopback) as its audio acceptance check.
- **SDRAM clip players are unaffected**: the clip loader already resamples
  WAV → engine rate at load time (unchanged from the T41 design), so loaded
  clips stay pitch-correct whatever their source rate.
- **SD stream players (libDaisy `WavPlayer`) get the plan's fallback**: a
  small resampler in the stream path (Phase 2) converts 44.1 kHz file content
  to 48 kHz playback, keeping the existing SD library pitch-correct. Files
  already at 48 kHz pass through.
- Revisit 44.1 kHz only if a proven Seed3 44.1 kHz clock configuration
  appears (libDaisy extension + TAC5242 PLL verification on the real module);
  nothing in the architecture depends on the choice.

## Alternatives rejected

- **Fork libDaisy SAI for 44.1 kHz**: unproven divider math for a non-preset
  rate, no hardware to verify against, and it forks a pinned dependency for a
  benefit the resampler fallback already provides.
- **Resample the whole SD library at load** (route stream players through the
  SDRAM loader): changes the 4-clip-player + 4-stream-player parity the plan
  keeps, and burns SDRAM for no benefit at 64 MB.
- **Accept pitch shift on 44.1 kHz files**: breaks the plan's core parity
  goal ("keep all features … T41 SD cards and JSON patches remain
  interchangeable").

## Consequences

- `AudioHandle` configuration, peak metering and all timing constants in the
  ported audio engine use 48 kHz.
- The Phase 2 stream-path resampler is a new (small, testable) module:
  44.1→48 kHz conversion with a documented filter quality bar (linear
  interpolation is the floor; the T41 players had no resampling at all, so
  this is a strict improvement for 44.1 kHz content).
- Patches/settings interchangeability with the T41 is unaffected (sample rate
  is not persisted anywhere).