# Audio path & gain-staging review — glitch-avoidance enhancements

Date: 2026-12-10 · Scope: full audio graph + every applied gain, from ADC/DAC to EXTMEM/SD players.

> **Status 2026-12-10 (re-applied ~23:54 after a partial revert of the working
> tree): all items applied** except, per user decision: the `+512`
> master-volume hack in `onVolChange()` is kept, and `surroundSoundEnable()` /
> `enhanceBassEnable()` stay enabled. The 0..2 level *domain* is kept (host tests
> pin it); the unity cap for dry i2s2/usb is enforced at apply time
> (`LEVEL_MAX = 1.0` in EffectsProcessor.h). `pio test -e native` 25/25 green;
> all audio TUs compile (`main.cpp.o`, `Parameters.cpp.o`, `effect_freeverbf.cpp.o`).
> `pio run` still fails only in the unrelated in-flight UI refactor
> (`idle_render.h` deleted; `UiContext.cpp`/`MenuCallbacks.cpp`/`MenuInit.cpp`
> reference its symbols).

## Applied changes
- `src/GainSmoother.h` (new): ramps every mixer/amp gain toward its target from
  `loop()` (`GainSmoother::tick()`); first set snaps immediately. Wired into
  `writeVolume`, `applyPan`, `applySend`, `applyI2s2FxSend`, `applyUsbFxSend`,
  `applyI2s2Volume`, `applyUsbVolume`, `applyReverbLevel`, `applyInputGain`,
  `setupSampleplayer`, `applySettingsToAudio` — kills encoder/CV zipper noise.
- Headroom: per-player gain now `volume/100` (0..1) with make-up
  `SP_POSTMIX_GAIN = 2.0` on `sp_postmix_amp_*` (was unity, comment said 5.0);
  `main_amplifier_*` set explicitly to 1.0; dry i2s2/usb clamped to unity.
- FX send is now tapped **pre-volume**: new `spSendClipMix` (playclip1-4) →
  `effectInputMix` ch1 and `spSendSdL/R` (playsdwavs L/R) → ch3, replacing the
  post-mix `main_amplifier` tap that overloaded the reverb.
- `applyInputGain` is live again: dedicated `i2s2_fx_preamp_L/R` between i2s2
  and `effectInputMix` ch0 (0..5), dry path untouched.
- Codec (`main.cpp`): `adcHighPassFilterEnable()` (DC block — protects reverb
  combs) and `dacVolumeRamp()` (hardware-ramped master volume) added in setup;
  surround/bass kept per decision; master-volume `settings.save()` debounced
  800 ms in `loop()`.
- `effect_freeverbf`: `roomsize()`/`damping()` now only set targets
  (IRQ-guarded); `update()` lerps live comb coefficients per block — no more
  zipper in the wet tail.
- `play_clip.h`: per-sample attack (~1 block) on `play()` and release
  (~2 blocks) on `stop()`/one-shot end (`releasing` flag holds the frozen
  position); loop crossfade default 0.1 instead of 0.
- `wav_clip_loader.h`: stereo→mono downmix, linear-interpolated resampling
  (was nearest-neighbour), one-pole DC block (~7 Hz) on loaded samples.


## 1. Audio path map (as wired today)

```
i2s2 (codec line-in, ADC) ──┬─> masterMixL/R ch1  (dry, gain 0..2.0  = applyI2s2Volume)
                            └─> effectInputMixL/R ch0 (send 0..1 = applyI2s2FxSend) ─┐
usbIn ──────────────────────┬─> masterMixL/R ch2  (dry, gain 0..2.0 = applyUsbVolume)  │
                            └─> effectInputMixL/R ch2 (send 0..1 = applyUsbFxSend) ──┤
                                                                                     ▼
players 0-3 playclip1-4 (EXTMEM) -> amplifiers[0-3] (gain 0..10 !) ─┐   effectInputMix -> fxReverb (freeverb float)
players 4-7 playsdwavs (SD)      -> amplifiers[4-7] (gain 0..10 !) ─┤        -> fxReverb_amp (0..2.0)
                              samplemixL/R (pan gains <=0.5) -> sp_postmix_amp (1.0)   -> effectMix ch0 (1.0) -> masterMix ch3 (1.0)
                              samplemixExtraL/R ──────────────> main_amplifier ch1 ──┘
main_amplifier ch0 -> masterMix ch0 (1.0) ──┐
                                             ▼
              masterMixL/R (4ch) -> input_amplifier_L/R (1.0) -> i2s1 (DAC) + peak_L/R
codec: lineInLevel(4)≈1.58Vpp, lineOutLevel(13)≈3.16Vpp, dacVolume(0..1, default 0.8), HP out muted,
       surroundSoundEnable() + enhanceBassEnable() CALLED (comment claims disabled), ADC HPF off
FX send also taps main_amplifier (post-mix!) -> effectInputMix ch1 (send 0..1 = applySend)
```

## 2. Gain inventory (worst case)

| Stage | Code | Range | dB vs full scale |
|---|---|---|---|
| Per-player amp `amplifiers[i]` | `writeVolume` / `setupSampleplayer`: `v/10.0f` | 0..10 (default 5) | up to **+20 dB** |
| Pan into samplemix | `applyPan`: `0.5*(1-p)` / `0.5*p` | ≤0.5 per side | −6 dB |
| samplemixL/R + samplemixExtra (4ch each, unity) | sum | up to 4×10×0.5 = **20×** | **+26 dB → saturates** |
| `sp_postmix_amp` | never set (unity; stale comment says 5.0) | 1.0 | 0 dB |
| `main_amplifier` | implicit default | 1.0 | 0 dB |
| FX send tap | from `main_amplifier` (post-mix) | inherits up to 20× | reverb input overload |
| freeverb | float, feedback ≤0.98, `sat16i` at output | clips internally | wet distortion |
| `fxReverb_amplifier` | `applyReverbLevel` | 0..2.0 | +6 dB |
| masterMix ch0/ch1/ch2/ch3 | 1.0 / 0..2.0 / 0..2.0 / 1.0 | sum up to **~7×** | **+17 dB → saturates** |
| `input_amplifier` | forced 1.0 | 1.0 | 0 dB |
| Codec DAC | `dacVolume(0..1)` | 0..1 (default 0.8) | ≤0 dB, stepped 0.5 dB |

## 3. Findings & enhancements (ranked)

### A. Clipping / headroom
1. **Per-player gain 0..10 summed 4-wide → hard clip in the sample mixers.**
   `amplifiers[i].gain(v / 10.0f)` (Parameters.cpp:62, SamplePlayer.h:267). Worst case 20× (+26 dB) into `AudioMixer4`, which saturates → distortion.
   *Fix:* map volume to 0..1 (`v/100.0f`) and use the idle `sp_postmix_amp` as make-up gain (e.g. 2.0–4.0, capped). Note: `playerVolume` is persisted 0–100, so this changes the meaning of saved values (v5 migration already rescaled once — keep in mind for EEPROM compat).
2. **Master mix can sum ~7× full scale** (ch0 sample bus + ch1/ch2 dry at up to 2.0 +6 dB each + ch3 wet up to 2.0) → clipping before the DAC.
   *Fix:* cap `LEVEL_MAX` at 1.0 for i2s2/usb dry, and/or set masterMix ch0/ch3 to 0.5, and/or put a safety amp/limiter between masterMix and `input_amplifier`.
3. **FX send taps the post-mix bus** (`spToEffectInput_*` from `main_amplifier`), so the reverb input scales with player volume (up to 10× per player) → freeverb combs overload, `sat16i` clips the wet tail → distorted reverb.
   *Fix:* tap the send pre-volume (separate send mixer off the playclip/playsdwav outputs) or scale the send by the inverse player gain.
4. **Codec input DSP is actually ON despite the comment.** main.cpp:175 says "Disabled:" but line 176–177 call `surroundSoundEnable()` and `enhanceBassEnable()` — extra codec gain/EQ on hot eurorack input → ADC clipping. *Fix:* delete those two calls. Also enable `sgtl5000_1.adcHighPassFilterEnable()`: the ADC HPF is off and freeverb comb DC gain ≈ 1/(1−feedback) reaches ~6× at max roomsize (× wet amp 2.0) → DC offset at the output.

### B. Zipper noise / clicks from instantaneous gain changes
5. **Master volume steps click.** `dacVolume()` writes the DAC register immediately (0.5 dB steps). The library provides `dacVolumeRamp()` (control_sgtl5000.h:80) — call it **once in setup()** so every later `dacVolume()` is hardware-ramped. Additionally `onVolChange()` does `if (value>0) value += 512`, so crossing raw 0 jumps volume 0.0 → ~0.50 (loud click) and the bottom half of the pot is dead — remove the +512. And `settings.save()` fires on every pot tick → EEPROM wear; debounce (e.g. save 500 ms after the last change).
6. **All mixer/amp `gain()` calls apply at the next 128-sample block with no smoothing** → zipper noise from encoders and especially audio-rate CV (`cvDispatch` → `paramApply` → `gain()`).
   *Fix:* smooth before applying — one-pole filter on the normalized value, or ramp the gain toward its target over ~5–10 ms. Priority: volume, pan (`applyPan` writes two mixer gains), the three FX sends, reverb level.
7. **Reverb parameters click.** `roomsize()`/`damping()` set comb coefficients instantly, and `roomsize()` doesn't even guard with `__disable_irq()` (damping does). *Fix:* lerp `combfeeback`/`combdamp1/2` toward target per block inside `update()`; guard `roomsize()` like `damping()`. Related standing TODO (effect_freeverbf.cpp:347): scale output by roomsize/damping — at feedback 0.98 the wet tail is hot and clips at `sat16i`, especially with wet amp 2.0.

### C. Playback glitches (play_clip.h / wav_clip_loader.h)
8. **Play/stop/end cut instantly → clicks.** `play()` starts mid-sample (no attack), `stop()` and the non-loop end (update() lines 146–154) drop to silence in one block — audible click proportional to level (up to 10× with the current gain).
   *Fix:* short attack/release envelope (~2–5 ms) in `update()` on play/stop/end transitions.
9. **Loop wrap clicks:** `crossFade` defaults to 0.0, and the crossfade code only runs when `crossFade != 0` → hard discontinuity at every loop point. *Fix:* default `crossFade` ≥ 0.05 and always crossfade in the loop region.
10. **WavClipLoader:** (a) stereo files are not downmixed — L/R frames are emitted as consecutive mono samples → garbled playback; average the channels. (b) nearest-neighbor resampling with no anti-alias filter → aliasing on >44.1 kHz files; at minimum linear-interpolate. (c) no DC removal — DC in samples feeds the reverb DC buildup (#4) and clicks at loop points.

### D. Dead ends / housekeeping
11. **`applyInputGain()` is a dead parameter**: it only stores `fxInputGain` (deliberately, to avoid clobbering masterMix ch1), so the "Input gain" page has no audible effect. *Fix:* wire it to a dedicated `AudioAmplifier` between i2s2 and `effectInputMix` ch0, or remove the param.
12. `recordclips[]` are never connected to any audio input — they only serve as EXTMEM buffers for `WavClipLoader` (each still burns an audio block in `update()`). Harmless but misleading; stale comment at SamplePlayerAudioConnections.h:79 ("gain 5.0" vs unity code); `main_amplifier` relies on the implicit 1.0 default.
13. `AudioMemory(1800)` is ample. The peak meter taps post-mixer (sees saturation as 100 %) — good for spotting the clipping from #1–#3; consider a clip-hold indicator.

## 4. Quick wins (smallest diffs, biggest glitch reduction)
- main.cpp: remove `surroundSoundEnable()`/`enhanceBassEnable()`; add `adcHighPassFilterEnable()` + `dacVolumeRamp()` once; remove the `+512` in `onVolChange()`; debounce `settings.save()`.
- Parameters.cpp/SamplePlayer.h: per-player gain `v/100.0f`, make-up gain on `sp_postmix_amp`; cap `LEVEL_MAX` at 1.0.
- play_clip.h: default crossfade ≥ 0.05 + 2–5 ms attack/release on play/stop/end.
- Parameters.cpp/ControlMap.h: one-pole smoothing before every `gain()` call (kills CV/encoder zipper).
- effect_freeverbf: lerp `combfeeback`/damping toward target; guard `roomsize()`.
- wav_clip_loader.h: mono downmix + linear interpolation (+ optional DC block).
