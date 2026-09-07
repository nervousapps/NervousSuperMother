# ADR-0001: Split NervousSuperMother into per-input-type reader modules

## Status

Accepted — extracted readers exist and are **not yet wired in**.

## Context

The `NervousSuperMother` god-class (`NervousSuperMother.h`, 906 lines) bundles 7
input types (switches, mux sliders/pots, buttons, encoders, triggers, CVs, volume)
behind a single clock (`update()`/`iterateInputs()`/`readCurrentInput()`) and a
switch-dispatch on a `slot` array of type tags. Each input type has its own
reading logic worth keeping — debounce timing (`Bounce`), smoothing
(`ResponsiveAnalogRead`), CV deadzone (`value < 940`), encoder wraparound, etc.
— but the interface is nearly as wide as the implementation: shallow.

The class owns the per-type state arrays inline (`switches`/`switchesPrevious`,
`muxcontrols`/`muxcontrolsPrevious`, `buttons`/`pushed`/`inputsPressTime`,
`encoders`/`encodersPrevious`/`encodersMaxValue`, `cvs`/`cvsPrevious`), the
callback arrays (`inputs*ChangeCallback`/`Handler`), and the inline read
methods (`readSwitch`, `readMux`, `readButton`, `readEncoder`, `readTrigger`,
`readCV`, and the volume branch inside `readCurrentInput`).

## Decision

Extract each input type into its own adapter module (`SwitchReader`,
`ButtonReader`, `EncoderReader`, `MuxReader`, `TriggerReader`, `CVReader`,
`VolumeReader`) behind a common `InputScanner` seam
(`read(typeIndex)`, `reset()`, `getValue(typeIndex)`). `NervousSuperMother`
retains only the clock and slot-to-type mapping orchestration; the per-type
state and reading logic move into the adapters. Display logic is a separate
concern tracked elsewhere.

The seam is real, not hypothetical: the dispatch already selects hardware
libraries per type (`Bounce` for buttons/triggers, `ResponsiveAnalogRead` for
switches/CVs/mux/volume, `Encoder` for encoders), so each adapter maps
one-to-one onto an existing library family.

## Current state of implementation

The seven reader modules have been authored under `lib/NervousSuperMother/hardware/`
and each implements `InputScanner` (`InputScanner.h`):

| Reader          | File              | Backing library           | Callback API                              |
|-----------------|-------------------|---------------------------|-------------------------------------------|
| `SwitchReader`  | `SwitchReader.h`  | `ResponsiveAnalogRead`    | `setHandler(SwitchChangeCallback)`        |
| `MuxReader`     | `MuxReader.h`     | `ResponsiveAnalogRead`    | `setHandler(MuxControlChangeCallback)`    |
| `ButtonReader`  | `ButtonReader.h`  | `Bounce`                  | short/double/long `set*Handler`          |
| `EncoderReader` | `EncoderReader.h` | `Encoder`                 | `setHandler(EncoderChangeCallback)`       |
| `TriggerReader` | `TriggerReader.h` | `Bounce`                  | `setFallingHandler`/`setRisingHandler`    |
| `CVReader`      | `CVReader.h`      | `ResponsiveAnalogRead`    | `setHandler(CVChangeCallback)`            |
| `VolumeReader`  | `VolumeReader.h`  | `ResponsiveAnalogRead`    | `setHandler(VolChangeCallback)`           |

However, **the readers are not used yet.** `NervousSuperMother` still:

- Does **not** include any of the `*Reader.h` headers (it only pulls in
  `hardware/HardwareControls.h` and `display/Display.h`).
- Still defines and drives the inline `readSwitch`/`readMux`/`readButton`/
  `readEncoder`/`readTrigger`/`readCV` methods plus the inline volume branch
  in `readCurrentInput`.
- Still owns the per-type state arrays and callback arrays in its own
  constructor and `resetHandlers()`.

In other words, the extraction is complete at the leaf level but the
**composition/wiring step (instantiating the readers, replacing the inline
methods with scanner calls, and routing the `setHandle*` callbacks through the
adapters) is still pending.** Until that wiring lands, the readers are dead
code and the god-class keeps its current behaviour.

## Consequences

- **Positive (once wired):** each input type concentrates its own bugs
  (debounce, deadzone, wraparound live in one place) and becomes independently
  testable via the `InputScanner` seam; `NervousSuperMother` shrinks to clock
  + slot dispatch; per-type state moves out of the class body.
- **Positive (already done):** the per-type reading logic is preserved verbatim
  in the adapters — the deletion test passes because every behavioural branch
  was carried over.
- **Risk (current state):** until the readers are wired in, there are two
  parallel implementations of the same reading logic (the adapters vs. the
  inline methods). They must be kept consistent by hand; divergence is possible.
  The adapters should be wired in as the next step so they become the single
  source of truth and the inline methods can be deleted.

## Next step

Compose the readers into `NervousSuperMother`: instantiate one adapter per
type in `init()`, replace the `readCurrentInput()` switch dispatch with scanner
calls, and route `setHandle*` through each adapter's `setHandler*()`.
