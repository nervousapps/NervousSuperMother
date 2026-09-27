# AGENTS - lib/NervousSuperMother/

**Scope:** Private PlatformIO library (header-only, `lib_ldf_mode: deep+`)
providing the hardware-abstraction singleton for the Teensy 4.1 motherboard.
The `NervousSuperMother` class owns all GPIO: muxed sliders/pots, analog
switches, buttons, encoders, trigger/gate inputs, CV inputs, the master-volume
pot, the SGTL5000 codec, the PT8211 DAC, and the 20×2 LCD. Manifest:
`library.json`; dependencies: ResponsiveAnalogRead, Bounce, Encoder, LiquidCrystal.

`hardware/` is a distinct sub-module (input readers + active ADR-0001 refactor)
with its own `AGENTS.md`. `display/` is covered here.

## Singleton
- `NervousSuperMother::getInstance()` returns the single instance.
- `init(byte *inputs)` copies the input-slot type tags and calls
  `setup_hardware_controls()` + LCD setup.
- `update()` runs the input-clock scanner: cycles the mux, refreshes the display,
  and reads the current input slot; `iterateInputs()` / `readCurrentInput()`
  dispatch **by type tag** (0=switch … 6=volume) in a switch.

## Inputs (7 slots)
Passed to `init()` as type tags `{0,1,2,3,4,5,6}`; per-type readers advance via
wrapping indices (`switchIndex`, `buttonIndex`, `encoderIndex`, `triggerIndex`,
`cvIndex`, `muxReader`). Handlers register via `setHandle*()`.

## Display
- `display/Display.h` — legacy free functions + global `lcd` + custom chars.
- `display/DisplayDriver.h` — 20×2 LCD driver with batching, double-width, and
  scrolling text; prefer this for new code.

## Gotchas
- The god-class still drives input reading inline; the `hardware/*Reader` modules
  exist but are **not wired in** (ADR-0001). Until composition lands there are two
  parallel implementations of each reader's logic.
- Dual display abstractions (free functions vs `DisplayDriver`).
