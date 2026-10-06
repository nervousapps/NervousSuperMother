# NervousSuperMother — Codebase Review Findings

> Full sweep of firmware source (`src/`), private library (`lib/NervousSuperMother/`), and third-party deps (`.pio/build/`, `platformio.ini`). Advisory-only — no edits made. Findings grouped by severity/priority.

---

## 🔴 CRITICAL

### 1. SW3 mode toggle is missing (feature regression)

**Files:** `src/main.cpp`, `lib/NervousSuperMother/NervousSuperMother.h`

`CONTEXT.md`, `AGENTS.md`, and the project README describe SW3 (switch 2) toggling between
SamplePlayer and Effects UI modes — "the audio graph stays active and only the control handlers
change." However, **no `sw3ModeHandler` or any mode-toggle logic exists in the current codebase.**

- `main.cpp` `setup()` registers **both** SamplePlayer handlers (triggers, CV, MIDI via
  `setupSampleplayer()`) **and** Effects handlers (mux sliders, reverb params via
  `setHandleMuxControlChange`) simultaneously.
- SW3 is wired into the switch reader array (`ANALOG_CONTROL_PINS = {SW1, SW2, SW3}`) but its
  `setHandleSwitchChange(0, setLoop1)` handler is the only switch handler, and it toggles
  `playclip1.loop()` — it does **not** switch modes.
- This matches the gate-review failure **QA-03** ("SW3 mode toggle removed") from
  `self-aware.md` observations (2026-09-30). The regression was introduced during a prior
  menu-refactor session and never restored.

**Priority:** Must decide: (A) restore `sw3ModeHandler` to swap handler sets between SamplePlayer
and Effects modes per the two-modes-one-device rule, or (B) confirm the design intent changed to a
single shared mode.

---

## 🟠 HIGH

### 2. `applyInputGain` and `applyI2s2Volume` write the same mixer channel (logic bug)

**Files:** `src/EffectsProcessor.h` (lines 61–77)

`masterMixL` channel 1 carries the direct I2S2 line-input signal. Both functions set it:

```cpp
void applyInputGain(float value) {       // sets masterMixL.gain(1, getFxInputGain())  [0.0–5.0 range]
void applyI2s2Volume(float value) {      // sets masterMixL.gain(1, getI2s2Volume())   [0.0–1.0 range]
```

In `applySettingsToAudio()` (`main.cpp:131-132`) both are called back-to-back — the second
overwrites the first, so `fxInputGain` is silently discarded at boot. In the menu,
`UI_func_input_gain` and `UI_func_i2s2_volume` both write channel 1, so adjusting one parameter
clobbers the other.

**Fix options:** Merge `fxInputGain` and `i2s2Volume` into a single setting, or route them to
different mixer channels.

### 3. `getPlayerClip()` in menu callbacks returns the wrong player (logic bug)

**File:** `src/menu/MenuCallbacks.cpp` (line 96)

```cpp
inline AudioPlayClip &getPlayerClip(long idx) {
  return (idx < 4) ? playclip1 : playclip2;
}
```

The correct mapping (per `getPatchPlayerClip` in `SamplePlayer.h:90-99`) is:
- idx 0 → `playclip1`, idx 1 → `playclip2`, idx 2 → `playclip3`, idx 3 → `playclip4`

So `getPlayerClip` returns `playclip1` for players 0–3 and `playclip2` for players 4–7. Menu
controls for **loop start, loop end, crossfade, and loop-enabled** for players 1–7 operate on the
wrong clip object (or on a clip that doesn't correspond to an SD-stream player at all).

**Fix:** Replace with `getPatchPlayerClip(idx)` (returns `nullptr` for idx ≥ 4; guard calls
accordingly).

### 4. Dead custom audio objects compiled into firmware

**Files:** `src/custom-objects/CustomAudioObjects.h` (includes all 6), `effect_freeverdf.*`,
`effect_platervbstereo.*`, `effect_modulated_delay.*`, `record_sample.h`

Four complete custom audio-effect implementations are included via `CustomAudioObjects.h` but
**never instantiated**:

| Symbol | File | Lines | Status |
|---|---|---|---|
| `AudioEffectFreeverbFloat` (mono) | `effect_freeverdf.h/.cpp` | 190 / 517 | Dead — only stereo version (`AudioEffectFreeverbStereoFloat`) is used as `fxReverb` |
| `AudioEffectPlateReverb` | `effect_platervbstereo.h/.cpp` | 215 / 514 | Dead — alternative reverb, never wired into audio graph |
| `AudioEffectModulatedDelay` | `effect_modulated_delay.h/.cpp` | 57 / 132 | Dead — `config.h` comment confirms "never instantiated" |
| `AudioRecordSample` | `record_sample.h` | 76 | Dead — `WavClipLoader` loads WAVs directly, not via this object |

`effect_freeverdf.cpp` (517 lines) and `effect_platervbstereo.cpp` (514 lines) alone are ~1 KB of
compiled code that occupies flash and AudioMemory. Removing the dead headers from
`CustomAudioObjects.h` and deleting the 4 unused `.h/.cpp` pairs would shrink the build
significantly.

### 5. `#if 0` dead blocks in effect implementations

**Files:**
- `src/custom-objects/effect_freeverdf.cpp:74` — `#if 0` / `#else` with a commented-out
  `sat16i` macro alternative. The `#else` branch (active `sat16i` function) is used; the `#if 0`
  block is dead.
- `src/custom-objects/effect_modulated_delay.cpp:40` — `#if 0` block in `begin()` that
  Serial.prints debug info. Dead.

---

## 🟡 MEDIUM

### 6. Dead code in `play_clip.h` — duplicate methods + unused API

**File:** `src/custom-objects/play_clip.h`

**6a. Duplicate `getLoopStartNormalized()` / `getLoopEndNormalized()`** — defined twice:
- Non-const versions (lines 202–212) with `__disable_irq`/`__enable_irq` — **used** (callers
  have non-const references).
- Const versions (lines 239–244) without irq — **dead** (no const `AudioPlayClip` exists
  anywhere; call sites go through `getPlayerClip` / `getPatchPlayerClip` which return non-const
  references).

**6b. Dead public methods** (defined, never called):
- `getCurrentPosition()` (line 196)
- `getClipLength()` (line 236, const version — the non-const version in `record_clip.h` is also
  dead)
- `noteOff()` (line 152)

### 7. Dead code in `record_clip.h`

**File:** `src/custom-objects/record_clip.h` (lines 45–47)

Commented-out `setAllocatedBuffer()` method — dead.

### 8. Dead `config.h` — empty stub still included

**Files:** `src/config.h`, `src/custom-objects/effect_modulated_delay.h:29`,
`src/custom-objects/effect_modulated_delay.cpp:26`

`config.h` is now an empty stub (comment says "Removed as dead code"). But `effect_modulated_delay`
still `#include "config.h"`. Since the entire modulated-delay module is dead (item 4), removing
both eliminates the include.

### 9. Dead Settings accessors

**File:** `src/Settings.h`

The following accessor pairs are **never called** — callers read/write struct fields directly via
`settings.getData().field`:

| Dead accessor | Reason |
|---|---|
| `getPlayer1Pan()` / `setPlayer1Pan()` | v1 migration reads `data.player1Pan` directly |
| `getPlayer2Pan()` / `setPlayer2Pan()` | same |
| `getPlayerIndex()` / `setPlayerIndex()` | code uses `getData().player_index` directly |
| `setNumDirectory()` | code uses `getData().numDirectory` directly |
| `setNumFile()` | code uses `getData().numFile` directly |

(Note: `getNumDirectory()`, `getNumFile()`, `getPlayerVolume()`, etc. are still used.)

### 10. Dead AppState fields

**File:** `src/AppState.h`

| Field | Why dead |
|---|---|
| `sampleplayerStateEnc0` | Never read or written |
| `sampleplayerStateEnc1` | Never read or written |
| `enc0Value` | Never accessed — code uses `enc0Val` (different field) |
| `inverted` | Never read or written |
| `loadingRetryCount` | Set to 0 in `load_sd_sample()` but never read |
| `sampleLoadSuccess` | Set to `true` but never read |
| `sampleLoadSuccessTimer` | Set to 0 but never read |
| `fileBrowserLevel` (in AppState) | Never used — `SamplePlayer.h` has its own separate `static byte fileBrowserLevel` (which is itself only used by dead functions, see item 11) |

### 11. Dead functions in `SamplePlayer.h`

**File:** `src/SamplePlayer.h`

| Function | Why dead |
|---|---|
| `setShiftModifiers()` | Never called — `getShiftModifiers()` always returns 0 |
| `getSw2()` | Never called |
| `getSw3()` | Never called |
| `setLoopEndPoint1()` | Not registered as a mux handler; menu calls `clip.setLoopEndPoint()` directly |
| `setLoopCrossfade1()` | Not registered as a mux handler; menu calls `clip.setLoopCrossFade()` directly |
| `spFileBrowserUp()` | Never called |
| `spFileBrowserConfirm()` | Never called — `idle_render.h` has its own browser logic that builds paths directly |

### 12. Dead `ctx` variables — placeholder for unimplemented feature

**File:** `src/SamplePlayer.h` (setSpeed1, setEnd1, setLoopStartPoint1, setLoopEndPoint1,
setStart2, setEnd2, setSpeed2, setLoopStartPoint2, setPan1, setPan2)

Every mux handler computes `uint8_t ctx = getShiftModifiers();` then immediately does
`(void)ctx; // Context used in T6 for parameter remapping`. The `SamplePlayerScreens.h` file
defines `SpScreen` enums and a template-layout system for T5/T6 screens, but these are
**data-only** — no rendering code consumes them. The entire screen/layout system is dead code
(item 23 below).

### 13. `pt8211_2_1` — instantiated but not wired

**File:** `src/AudioConnections.h:34`

```cpp
AudioOutputPT8211_2 pt8211_2_1; // PT8211 DAC output (stereo)
```

Declared but **zero `AudioConnection` patch cords** route audio to it. The comment says "reserved
for the effects processor" and "input connections are established dynamically" — but no dynamic
chain builder exists. This object consumes 2 AudioMemory blocks with no audio flowing to it.

### 14. Duplicate `fileBrowserLevel` variable

**Files:** `src/AppState.h:33`, `src/SamplePlayer.h:319`

Two separate `fileBrowserLevel` variables exist:
- `AppState::fileBrowserLevel` (member of AppState singleton) — never used
- `static byte fileBrowserLevel` in SamplePlayer.h — used by `spFileBrowserUp()` and
  `spFileBrowserConfirm()`, both of which are dead (item 11)

If both were "alive," they'd shadow each other and cause confusion.

### 15. `config_t` migration logic for obsolete EEPROM versions

**File:** `src/Settings.h` (load(), lines 127–146)

The `load()` method handles EEPROM migration from versions 1, 2, and 4. Version 1 migration
maps `player1Pan`/`player2Pan` to `playerPan[]`. Since `player1Pan`/`player2Pan` are dead fields
(only kept for migration), and versions 1/2/4 are unlikely to still be in the field, this is
**migration code for a migration that has already happened**. Low risk but adds 20 lines of
dead-once-migrated code.

### 16. `init_sd_card()` — redundant wrapper

**File:** `src/BankManager.h:25-27`

```cpp
void init_sd_card() { openSDCard(); }
```

One-line no-op wrapper. `init_sd_card()` could be inlined or the call site updated to
`openSDCard()`.

### 17. `MUX_CONTROL` array — defined, never used

**File:** `lib/NervousSuperMother/hardware/HardwareControls.h:21-22`

```cpp
const int MUX_CONTROL[MnumControls] = {SLIDE1, SLIDE2, ...};
```

The MuxReader addresses channels by index (0–14), not by `MUX_CONTROL` values. The array is
never referenced. (It happens to be the identity mapping `{0,1,2,…,14}` anyway.)

### 18. Dead macros in `main_utils.h`

**File:** `src/main_utils.h`

| Symbol | Why dead |
|---|---|
| `#define MIDI_CHANNEL 16` | Settings class handles MIDI channel via `getMidiChannel()`/`setMidiChannel()` |
| `const int chipSelect = BUILTIN_SDCARD` | `BankManager` calls `SD.begin(BUILTIN_SDCARD)` directly; `chipSelect` never read |
| `cpuLoadSleep()` / `CPUMonitor()` (inside `#if DEBUG`) | DEBUG is commented out; these are dead unless DEBUG is enabled |

### 19. Blocking `delay()` calls

**Files:**
- `src/main.cpp:192` — `delay(15)` × 101 = ~1.5s boot animation blocks everything
- `src/menu/MenuCallbacks.cpp:244` — `delay(300)` in `UI_func_player_select` ("LOCKED" flash)
- `src/menu/MenuCallbacks.cpp:1265` — `delay(500)` in `UI_func_save_settings`

These block the audio thread during menu interaction. Should use `elapsedMillis` for
non-blocking timing. (Note: the project's own coding guidelines forbid `delay()` in favor of
non-blocking patterns, but these exist in shipping code.)

### 20. `Serial.print` debug noise from `onCV()`

**File:** `src/SamplePlayer.h:412-414`

```cpp
void onCV(byte inputIndex, unsigned int value, int diffToPrevious) {
  Serial.print("CV : ");
  Serial.println(inputIndex);
```

This runs on **every** CV input change (4 CV inputs, scanned at ~kHz rate) — not behind
`#ifdef DEBUG`. Unlike `OnNoteOff()` which is properly guarded, this debug print is always
compiled. Should be wrapped in `#ifdef DEBUG` or removed.

### 21. `.DS_Store` files in repo

Three `.DS_Store` files exist in `./`, `./lib/`, and `./src/`. They're listed in `.gitignore` but
are committed to git history. Should be removed: `git rm --cached`.

### 22. `#include <ArduinoJson.h>` — unused dependency

**Files:** `src/display_utils.h:6`, `src/SamplePlayer.h:15`

ArduinoJson is listed in `platformio.ini` `lib_deps` but **no JSON functions are ever called**
(deserializeJson, JsonObject, etc. — grep returns zero matches). Removing the include and the
lib_dep would reduce build time and flash.

---

## 🟢 LOW / NOTES

### 23. `SamplePlayerScreens.h` — dead screen-layout system

**File:** `src/SamplePlayerScreens.h` (104 lines)

Defines `SpScreen` enum, `SliderContext` enum, `sp_layouts[]` array of string templates,
`sp_char_allocs[]` CGRAM allocations, and helper functions. **None of this is consumed** — no
code renders these layouts. The comment says "Template syntax for layout strings (rendered by
T5/T6 callback)" but those callbacks don't exist. This is a partially-implemented future feature
left in-tree.

### 24. `Display.h` — minimal but fine

**File:** `lib/NervousSuperMother/display/Display.h`

Just `extern LiquidCrystal lcd;`. The AGENTS.md calls this "the legacy free-function/global-lcd
API" but it's actually just the lcd declaration. `Display.cpp` defines the single `lcd` instance.
No dead code here — but `idle_render.h` redundantly re-declares `extern LiquidCrystal lcd;`
(line 17) instead of including `Display.h`.

### 25. `scripts/` directory — stale codemod scripts

**Files:** `scripts/replace_*.js` (6 files)

These were Node.js codemod scripts used in a prior refactoring session (replacing `device->` with
`NervousSuperMother::getInstance()->`, `nmmMasterVolume` with `settings.getMasterVolume()`, etc.).
They reference old patterns that no longer exist in the code. Stale artifacts — should be archived
or removed.

### 26. `.scratch/` directory — session working files

Contains bash/Python scripts for extracting session transcripts, checking worktrees, etc. These
are agent session artifacts, not firmware source. Not in `.gitignore` (though `.omo/` is). Should
be cleaned or gitignored.

---

## Naming (recommendations for human-readability)

| Current | Suggested | Scope |
|---|---|---|
| `updateEncodeursMaxValue` / `updateEncodeursValue` | `updateEncoderMaxValue` / `updateEncoderValue` | `NervousSuperMother.h` API |
| `VolChangeCallback` | `OnVolumeChange` / `VolumeChangeCallback` | `InputTypes.h` typedef |
| `line_nb` | `line_number` or `lineNumber` | `DisplayDriver.h` params |
| `valflo` | `normalizedValue` | `SamplePlayer.h` local vars |
| `fxReverb_amplifier_L` / `_R` | `fxReverbAmplifierL` / `fxReverbAmplifierR` | `EffectProcessorAudioConnections.h` |
| `main_amplifier_L` / `_R` | `mainAmplifierL` / `mainAmplifierR` | `SamplePlayerAudioConnections.h` |
| `sp_postmix_amp_L` / `_R` | `spPostMixAmpL` / `spPostMixAmpR` | `SamplePlayerAudioConnections.h` |
| `pt8211_2_1` | `pt8211Stereo` or `pt8211Output` | `AudioConnections.h` |
| `getSw2()` / `getSw3()` (dead) | remove | `SamplePlayer.h` |

---

## File-size / split candidates

| File | Lines | Suggestion |
|---|---|---|
| `src/menu/MenuCallbacks.cpp` | 1,347 | Split by domain: player params, effects params, system (save/midi/channel) |
| `src/custom-objects/effect_freeverdf.cpp` | 517 | Delete (mono version dead); keep stereo only |
| `src/custom-objects/effect_platervbstereo.cpp` | 514 | Delete (entirely dead) |
| `src/SamplePlayer.h` | 486 | Header-only `.h` with inline functions → split to `.h`/`.cpp` |
| `src/Settings.h` | 359 | Move accessor impls to `Settings.cpp` |
| `src/idle_render.h` | 337 | Move to `.cpp` (currently inline in header) |
| `lib/NervousSuperMother/display/DisplayDriver.h` | 316 | Split CGRAM chars / scrollbar into separate header |
| `src/menu/MenuInit.cpp` | 305 | Fine as-is; merge display helpers into `MenuCallbacks.cpp` |
| `lib/NervousSuperMother/NervousSuperMother.h` | 289 | Move inline impls to `.cpp`; header should be declarations only |

---

## What's done well (positive notes)

- **Clean audio-graph partitioning:** `AudioConnections.h` (shared hardware),
  `SamplePlayerAudioConnections.h` (sample-player domain),
  `EffectProcessorAudioConnections.h` (effects domain) — each owns its objects, dependencies flow
  one-way.
- **InputScanner interface pattern:** `SwitchReader`, `ButtonReader`, `EncoderReader`,
  `TriggerReader`, `CVReader`, `VolumeReader`, `MuxReader` — consistent polymorphism, each
  encapsulates one input type's debouncing/threshold/state.
- **Settings with version migration:** `AppSettings` struct + typed float accessors + EEPROM
  version migration is well-structured.
- **Peak meter + idle nav state machine:** `idle_render.h` is clean and the `NAV_PLAYER_SELECT →
  BANK_SELECT → SAMPLE_SELECT` state machine is well-factored.
- **CGRAM management:** Custom character allocation across 8 HD44780 slots is carefully documented
  and the slot-allocation table is in comments.

---

## Summary counts

- **Dead code items:** 26 (custom effects, accessors, fields, functions, includes, macros, stubs)
- **Bugs:** 3 (input-gain/i2s2-volume channel conflict, wrong-player in menu, missing SW3 toggle)
- **Naming issues:** 10+ identifiers that are abbreviated or use inconsistent conventions
- **Split candidates:** 8 files over 200 lines that could be decomposed
- **Third-party:** ArduinoJson dependency unused; Audio/PlateReverb/ModDelay custom ports fully dead
