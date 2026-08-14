# ADR-0001: Split NervousSuperMother into per-input-type reader modules

The NervousSuperMother god-class (553 lines, 27 public methods) bundles 7 input
types (switches, buttons, encoders, mux sliders/pots, triggers, CVs, volume) plus
display behind one interface. The deletion test passes — each input type has real
reading logic (debounce timing, encoder wraparound, CV deadzone) worth keeping —
but the interface is nearly as wide as the implementation: shallow.

Decision: extract each input type into its own adapter module (SwitchReader,
ButtonReader, EncoderReader, MuxReader, TriggerReader, CVReader, VolumeReader)
behind a common InputScanner seam. NervousSuperMother retains only the clock and
slot-to-type mapping orchestration. Display logic extracts to a separate
DisplayDriver module. This gives locality (each type concentrates its own bugs)
and leverage (one small interface per type across 7 slots).

Rationale: the slot-to-type dispatch uses different hardware libraries per type
(Bounce for buttons/triggers, ResponsiveAnalogRead for switches/CVs/mux/volume,
Encoder for encoders), so seven concrete adapters already exist — the seam is
real, not hypothetical. Per-type modules also make each reader independently
testable.
