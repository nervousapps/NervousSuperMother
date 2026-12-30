# ADR-0003: Display covenant — CGRAM/column ownership in code, not comments

Status: accepted (2026-12-08)

## Context

The layout rules in CONTEXT.md (peak meter always at columns 18-19, CGRAM
slots 4-7; scrollbar at column 0, slots 0-1) were enforced by hand in every
drawing function. CGRAM slot allocation was documented three times with
contradictions (DisplayDriver.h said slots 4-7 were icons; display_utils.h
said 4-7 were the meter; `allocateBarChars` wrote vertical-fill glyphs to
slots 2-3 which `drawProgressbar` then overwrote). Four independent redraw
caches existed (`previous_display_lines`, `idleRedrawFlag`, `lastThumbPixel`,
`lastLeftFilledPixels`), and the `DisplayDriver`'s buffered/diff path was
bypassed by ~100 direct `lcd.*` writes. The 3-char parameter overlay at col 15
overwrote both reserved slots at col 17.

## Decision

The covenant is code, with a testable seam:

- `lib/NervousSuperMother/display/LcdWriter.h` — the display output seam
  (`writeChar`, `printAt`, `createChar`, optional CGRAM batching). Pure: no
  Arduino/LiquidCrystal includes. The target adapter (`DeviceLcdWriter` in
  display_utils.h) forwards to NervousSuperMother/DisplayDriver; host tests
  use a fake that records calls.
- `src/display_covenant.h` (pure): the column constants, the `GlyphSlot`
  registry with owners, and every glyph-drawing helper (meter, scrollbar,
  value/pan bars, idle player number). The inverted-number bitmaps moved here
  as plain hex rows so the header compiles on the host.
- Slot 2 sharing is a **declared policy**: menu bars and the idle inverted
  player number share slot 2, and the player number is redefined on every idle
  redraw while bars redefine the track on every draw.
- `test/test_display_covenant` makes the rules executable: cols 18-19 only
  ever the meter, slots 4-7 only ever the meter, scrollbar only col 0, bars
  only slots 2-3 within their width, player number only col 17, plus the
  redraw-cache behavior.

The `DisplayDriver` keeps its own job (line buffering, diffing, scrolling,
CGRAM batching); its bar-drawing methods and the NervousSuperMother forwards
for them were deleted — bars now have exactly one implementation, in the
covenant, instead of two (driver + menu helper).

## Alternatives rejected

- **Full frame-buffer compositing** (all draws into a 20x2 frame, one flush):
  strongest end-state for flicker immunity, but rewrites every drawing site
  and fights LCDMenuLib2's direct writes. Deferred; the covenant is the
  prerequisite for it.
- **Constants/docs only**: leaves the seam unpoliced — the flicker and
  slot-clobber bug class survives.
- **Rewrite LCDMenuLib2 to an injected display**: third-party dependency, and
  the covenant covers everything we draw without it.

## Consequences

- Adding a glyph means choosing a named slot from `GlyphSlot`; a collision is
  visible in one registry instead of three comments.
- The CONTEXT.md reserved-column rules are tested on the host, not reviewed
  by eye on the device.
- The bar helpers have one implementation (value/pan share the same code),
  and all drawing goes through one seam — a future frame buffer only has to
  replace the adapter.
- The parameter overlay and the "!" indicator are deleted separately (the
  user decision that made col 17 row 0 free), not relocated.
  (2026-12-13 update: the hardware-parameter overlay was later reintroduced
  *inside* the covenant — 3-char label on row 0 and 3-char value on row 1,
  both at cols 14-16, drawn through `LcdWriter`, re-armed by every hardware
  move for 2 s (`HW_PARAM_OVERLAY_MS`) and blanked after — while the "!"
  indicator stays deleted. The current column/CGRAM rules live in
  CONTEXT.md and `src/display_covenant.h`.)
