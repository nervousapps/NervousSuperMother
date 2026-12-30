# ADR-0001: Parameter module — one table owns every user-controllable value

Status: accepted (2026-12-08)

## Context

Each parameter (volume, pan, speed, loop points, reverb time, …) existed as a
magic id (4-24) replicated across five implementations with five different
scalings: `applyMenuParameter` (ControlMap.h), the 18 near-identical
`UI_func_*` page callbacks, `UI_menuRefreshHardwareParameter`,
`UI_menuSelectPlayer`, and `loadPlayerPatchSamples`. Labels and ranges were
duplicated in seven hand-maintained tables, none derived from another.

This was not only a maintenance hazard, it was live audio bugs:

- I2S2 volume and USB volume: the dispatcher computed `0..4.0` and the apply
  function clamped to 2.0 — **the top half of slider/CV/pot travel was dead**.
- I2S2 FX send and USB FX send: same dead upper half (computed 0..2, clamped
  to 1.0).
- Reverb time had three different bar mappings; a stored time below
  `REVERB_TIME_MIN` cast negative to `byte` and drew a full bar.
- Three incompatible player→clip resolvers existed; one silently returned
  player 0's clip for players 4-7.
- `ControlMap.h` included `LCDMenuLib2.h`, so the parameter model could not be
  compiled off-target; nothing in the firmware was host-testable.

## Decision

One **Parameter** module in three files:

- `src/Parameters.h` — pure types and declarations (`ParamId`, `ParamDef`,
  flags, page-map descriptors). No Arduino/Audio/LCDML/EEPROM includes.
- `src/ParametersFormat.cpp` — pure definitions: the `kParams` table, shared
  formatters, normalized↔encoder conversions, and the page-slider-map
  generator. Compiles on the host; unit-tested (see `test/`).
- `src/Parameters.cpp` — target-only wiring: per-parameter `read`/`write`
  functions, `paramApply`, `paramRead`, and `clipForPlayer`.

Rules:

- **Ids are frozen** (0-24). The control map persists them in EEPROM at addr
  512 and the LCDML menu tree uses the same numbers. Names come from
  `enum ParamId`; no renumbering, no EEPROM version bump.
  (2026-12-14 update: the frozen block grew to 0-144 and new parameters take
  *fresh* ids past it — the auto-pan pair is 146-148 — so persisted blobs
  stay valid without ever renumbering inside the frozen block.)
- Every value is **normalized 0..1** across its real range. The encoder domain
  (e.g. volume 0..100, reverb time 100..5000 ms) converts linearly, and both
  conversions are shared pure functions.
- **`read()` uses the live owner** when one exists (clip for players 0-3,
  amplifier gain, settings otherwise), so pages stay truthful after CV
  modulation.
- **One resolver** `clipForPlayer(player)` returns the clip for players 0-3
  and `nullptr` for SD players 4-7. No silent fallback to another player.
- **Persistence moments are unchanged**: the parameters that saved immediately
  in the old switch carry `PARAM_PERSIST`; `paramApply` is the single call
  site. A policy change (deferred writes) is a separate future decision.
- Page slider maps are **generated from descriptors** and proven
  byte-identical to the previous 11 hand-written arrays by a host test before
  the flip.

## Alternatives rejected

- **One switch in one module**: keeps everything in one file but still
  requires settings/audio stubs to test, and gains no per-parameter locality.
- **Class hierarchy**: over-engineering for 19 compile-time-known parameters.
- **Keep 18 page wrappers**: preserves the copy-paste pattern being removed.
- **Renumber ids + EEPROM version bump**: wipes user control maps for no
  benefit a name does not provide.
- **Change flash-write policy in the same refactor**: durability timing is
  user-visible; deferred to its own ADR (the single call site makes that a
  flag flip).

## Consequences

- Adding a parameter = one table row (+ its read/write) and one menu entry.
  The dispatcher, page, refresh, formatting and patch paths all follow.
- **Intentional behavior changes** (the bug fixes, not regressions):
  - I2S2 volume, USB volume: full 0..2 range across the whole control travel.
  - I2S2 FX send, USB FX send: full 0..1 range across the whole travel.
  - Reverb time: one mapping (0.1-5 s) shared by dispatcher, page and bar.
  - Reverb level: the page encoder now spans the same 0..2 range as the
    slider (encoder max 255 → 510).
  - Speed on SD players 4-7 reads the `speedMin2` floor instead of player
    0's clip.
- The parameter core no longer depends on the menu framework (see ADR-0002
  for the runtime side of that inversion).
- First host-testable module in the firmware.
