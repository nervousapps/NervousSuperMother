# FIX (not implemented) — slider wiring for the parameter pages

## Requirement

1. **On the parameters list (the Players list), the hardware sliders are wired
   to the reverb parameters.**
   The Players list itself (no parameter page open) must map the sliders to
   the reverb parameters — the same set the reverb pages carry today:
   Reverb Time, Reverb Level, Reverb Damping, FX Send.
2. **In a parameter screen, the LAST slider (SLIDE10) is wired to the
   displayed parameter — for ALL parameter screens.**
   Player pages (4-13), the FX pages (16-19), the Inputs pages (20-24) and
   the auto-pan pages (147 Speed / 148 Mode) alike: whatever the page
   displays is what SLIDE10 edits.

Both rules are user requirements; neither is implemented yet.

## Current behaviour (why the pages feel broken today)

- `paramPageSliderMap()` (`src/ParametersFormat.cpp`) returns `false` for the
  Players list (page id 0), so the sliders there fall back to the user control
  map (`ControlMap.h::activeSliderEntry`), whose factory defaults are
  SLIDE1-4 -> P1 params, SLIDE5-8 -> P2 params, SLIDE9 -> reverb damping,
  SLIDE10 -> reverb time. The reverb parameters are not reachable from the
  list as a set.
- The four FX pages (16, 17, 18, 19) each have their own identical
  `PAGE_MAP_SEQUENCE` row in `kPageMaps` (Time / Level / Damping / Send):
  on every one of them SLIDE1-4 are Time / Level / Damping / Send. So on
  the **Send** page, SLIDE1-3 edit *other* parameters and only SLIDE4
  edits the send — moving SLIDE1 there looks like "the send does nothing".
- The parameter pages otherwise only ever fill the FIRST slider
  (`isPlayerParamPage()` early-return fills `out[0]`; `PAGE_MAP_SEQUENCE`
  fills `out[0..3]`). SLIDE10 is unused on every page.

## Where to implement (when picked up)

- `src/ParametersFormat.cpp`
  - `kPageMaps` / `paramPageSliderMap()`: add a page-id-0 (Players list)
    entry mapping the sliders to the reverb parameters, and per-page maps
    that put the page's own parameter on the LAST slider (index 9) for every
    parameter page. The `isPlayerParamPage()` early-return currently fills
    only `out[0]`; extend it to fill `out[9]`.
  - Decide the Players-list slider order (today's reverb order is
    S1=Time, S2=Level, S3=Damping, S4=Send) and whether the per-page rule
    replaces SLIDE1 or runs alongside it for the player pages (SLIDE1 keeps
    its per-player meaning today: it edits the page parameter for the
    ENC1-selected player).
- `src/ControlMap.h`: `pageSliderMapFor()` / `activeSliderEntry()` consume
  the generated map and should need no change.
- `test/test_parameters/test_parameters.cpp`: regenerate the `ORACLE`
  page-map arrays (they are transcribed verbatim from the old hand-written
  arrays) and the `noMapPages` list — page 0 gains a map, the per-page rows
  change, and the auto-pan pages (147/148) get new rows (146 stays in the
  list: it is the Auto Pan submenu, not a parameter page).
- Menu display: the Overview labels read the same map
  (`overviewLabel` -> `activeSliderEntry`), so they follow automatically.
- Docs: update the AGENTS.md "Slider map" rules and CONTEXT.md's control
  rules when the behaviour lands.

## Open questions

- Players list: exact slider -> reverb-parameter order (keep
  S1=Time, S2=Level, S3=Damping, S4=Send, or spread all 10?).
- Parameter pages: SLIDE10 only, or SLIDE10 plus the existing SLIDE1
  per-player behaviour on the player pages?
- Should a page that is CLIP_ONLY / N/A for the selected player still wire
  SLIDE10 (currently those pages are blocked for SD players 4-7)?

## Related (implemented in this change)

The dead FX-send parameters reported alongside this — "player send fx works
but not i2s2 and usb" — were fixed separately:

- `src/GainSmoother.h`: the 32-entry table was full at boot and silently
  dropped the i2s2/USB FX-send (and USB volume / input gain) writes; the
  table is now 64 entries and an overflow prints instead of failing silently.
- `src/EffectsProcessor.h` `initFxAudioObjects()`: the FX-send mixer gains
  now go through the `apply*` functions instead of raw `.gain()` writes, so
  the smoother and the hardware cannot drift apart.
- `src/ParametersFormat.cpp`: `PARAM_FX_SEND` now carries `PARAM_PERSIST`
  so a knob/slider move survives a power cycle like its siblings.