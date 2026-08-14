# Remaining Fixes — Post Code Review

Items from the code review that were noted but not yet implemented. Intended as
a backlog for follow-up work.

## 1. DisplayDriver couples to global `lcd` (ADR partial extraction)

**File:** `lib/NervousSuperMother/display/DisplayDriver.h`

`DisplayDriver::writeLineToLCD` (line 27-32) calls `lcd.setCursor()` / `lcd.print()`
on the free `LiquidCrystal lcd` defined in `Display.h`, rather than owning its own
LCD instance.

**ADR-0001 requirement:** "Display logic extracts to a separate DisplayDriver
module." The current state is partial — `DisplayDriver` owns the buffered
line-diffing logic but delegates raw LCD writes to a global.

**Recommended fix:**
- Add a `LiquidCrystal &lcdRef` member to `DisplayDriver`, set via constructor or
  `begin(LiquidCrystal&)`.
- Remove the transitive include of `Display.h` from `DisplayDriver.h`; include
  only what's needed.
- Move `lcd`-dependent utilities (`draw_progressbar`, `draw_starting_animation`,
  `setup_progressbar`) into `DisplayDriver` or a `LCDRenderer` helper that
  receives the reference.
- `main.cpp` currently calls `lcd.setCursor/print` and `draw_progressbar`
  directly (lines 107-112) — route through `DisplayDriver`.

**Risk:** Medium. Requires refactoring the constructor chain
(`NervousSuperMother` → `DisplayDriver`). The global `lcd` is also used by
`display_utils.h` functions (`customclear`, `inverted_number_set`,
`write_special_char`), so those would need to accept a reference too.

## 2. `delay()` calls blocking the main loop

**Files:**
- `src/EffectsMenu.h:169` — `delay(500)` inside `fxLongPress0Handler`
- `src/SamplePlayer.h:68` — `delay(500)` after sample load
- `src/Display.h:140` — `delay(dly)` in `draw_starting_animation` (called
  with `dly=1` per character)

During these delays, `NervousSuperMother::update()` doesn't run, so input
scanning, display refresh, and the mux scan are all stalled. Audio continues
(interrupt-driven) but user input is unresponsive.

**Recommended fix:**
- For the 500 ms "long press" and "sample loaded" delays: post a timestamp to a
  flag checked in `loop()`, or use `elapsedMillis` to defer without blocking.
- For the starting animation: the delays are acceptable (happens once at boot).

**Risk:** Low for EffectsMenu/Display; Low-Med for SamplePlayer (could miss
trigger events during 500 ms load).

## 3. `strncpy` / `snprintf` truncation warnings

**Files:**
- `lib/NervousSuperMother/display/DisplayDriver.h:52` —
  `strncpy(display_lines[idx], line, LCD_NB_COLUMNS)` copies exactly 20 bytes
  from a potentially 21-byte source string. GCC warns about potential
  truncation.
- `src/SamplePlayerMenu.h:68,121` — `snprintf(buf, sizeof(buf), ">%s",
  navigator.currentDirectoryName())` where `buf[22]` but the directory name
  can be 63 bytes.

The truncation is **intended** (LCD is 20 chars wide) and the null terminator
is handled by the preceding `memset` + explicit `\0`. But the warnings clutter
the build output.

**Recommended fix:**
- `DisplayDriver.h:52`: Replace with `snprintf(display_lines[idx],
  LCD_NB_COLUMNS + 1, "%s", line)` for a guaranteed null-terminated copy.
- `SamplePlayerMenu.h`: Increase `buf` to 64 bytes or use
  `displayDriver.updateLine()` directly (which truncates safely).

**Risk:** Low.

## 4. Unused `typeIndex` parameter in `VolumeReader::read()`

**File:** `lib/NervousSuperMother/hardware/VolumeReader.h:15`

```cpp
void read(byte typeIndex) override {
  volPot.update();
  // typeIndex is never used — there's only one volume pot
  ...
}
```

**Recommended fix:** Add `(void)typeIndex;` or remove the parameter override.
Since `InputScanner::read` declares the parameter, it can't be removed, so a
cast-to-void is the cleanest option.

**Risk:** Trivial.

## 5. `SamplePlayerMenu.h` menu state variables marked `volatile` unnecessarily

**File:** `src/SamplePlayerMenu.h:20-26`

```cpp
volatile boolean directory = true;
volatile boolean sample = false;
```

These are modified only in main-loop context (encoder/button handlers), not in
interrupts. The `volatile` qualifier prevents compiler optimizations and can
mask real concurrency bugs. Same applies to `EffectsMenu.h:17`
(`volatile int fxMode = 0`).

**Recommended fix:** Remove `volatile` from all menu-state variables.

**Risk:** Low — verify no ISR modifies these variables.

## 6. `@throws ErrorType` annotations reference non-existent type

**File:** `src/SamplePlayer.h` (multiple docblocks)

Several `@throws ErrorType` annotations reference a type that doesn't exist in
the codebase. These are vestigial from the original documentation.

**Recommended fix:** Either remove the `@throws` lines or replace with actual
error conditions.

**Risk:** Trivial (documentation only).

## 7. `AudioPlayClip` uses `float` for `currentBlock` accumulation

**File:** `src/custom-objects/play_clip.h:260`

```cpp
float currentBlock = 0.0f;
```

Float accumulation of playback position can lead to precision loss over long
playback times (>30 seconds at 44.1 kHz), causing audible jitter. The
interpolation loop uses `currentBlock * AUDIO_BLOCK_SAMPLES + i * speed`,
accumulating floats indefinitely.

**Recommended fix:** Use a 64-bit integer for the integer part and a float for
the fractional part, or use a `double` for at least 2× higher precision.

**Risk:** Medium — requires careful testing with long clips.
