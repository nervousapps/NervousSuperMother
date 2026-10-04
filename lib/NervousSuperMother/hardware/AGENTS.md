# AGENTS - lib/NervousSuperMother/hardware/

**Scope:** Per-input-type reader adapters extracted from the `NervousSuperMother`
god-class, plus the pin map. **Status: built but NOT wired in** (ADR-0001). Until
the composition step lands, the god-class still reads inputs inline and these
modules are dead code — two parallel implementations of every reader's logic
exist and must be kept consistent by hand.

## InputScanner Seam
- `InputScanner.h` — common interface: `read(typeIndex)`, `reset()`,
  `getValue(typeIndex)`. Each reader implements this.
- `InputTypes.h` — callback typedefs (`PressCallback`, `EncoderChangeCallback`,
  `MuxControlChangeCallback`, `CVChangeCallback`, `VolChangeCallback`, etc.).

## Readers (file → backing library → API)
- `SwitchReader.h` / `MuxReader.h` / `CVReader.h` / `VolumeReader.h` —
  `ResponsiveAnalogRead`; deadzone constants on reads.
- `ButtonReader.h` / `TriggerReader.h` — `Bounce`; short/double/long press and
  rising/falling trigger handlers.
- `EncoderReader.h` — `Encoder` library; value is reset after `getValue()`
  (wraparound semantics).

## Pin Map & Setup
- `pins.h` — all Teensy 4.1 pin assignments.
- `HardwareControls.h` — pin constants + `setup_hardware_controls()`.

## Gotchas
- `ButtonReader`/`EncoderReader` heap-allocate per slot and leak (no destructor
  frees).
- `CVReader` applies a `value < 940` deadzone before emitting a change.
- Next step (ADR-0001): instantiate one adapter per type in `init()`, replace
  `readCurrentInput()`'s switch with scanner calls, route `setHandle*` through
  each adapter's `setHandler*()`, then delete the inline methods.
