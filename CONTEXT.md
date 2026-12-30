# NervousSuperMother

A Eurorack modular synthesizer motherboard built around the Teensy 4.1, with an
optional SuperDaddyBoard addon. Provides analog switches, muxed sliders/pots,
digital push-buttons, rotary encoders, trigger/gate inputs, CV inputs, a master
volume pot, an SGTL5000 codec, a PT8211 stereo DAC, and a 20x2 character LCD.

The firmware drives one unified UI: an LCDMenuLib2 menu with parameter pages,
with every hardware control routed through the persisted control map.
Sample-player audio and the effects chain are both always active — there is no
mode toggle. The firmware boots straight into the Players list, which IS the
home screen: it carries no navigable content beyond the list itself — only the
peak meter, the player number, and the hardware-parameter overlay. ENC2_SW
long press returns to it from anywhere.

## Language

**NervousSuperMother**:
The hardware platform: the Teensy 4.1 motherboard with its array of analog and
digital inputs, codec, DAC, and LCD. In code, the singleton instance of the
`NervousSuperMother` class manages all hardware I/O.
_Avoid_: motherboard (ambiguous with the physical PCB), device

**SamplePlayer mode**:
The sample-player domain: encoders, sliders, pots, CVs, switches, and triggers
control sample playback, loop points, speed, and volume for up to 8 sample
players. (Historical name; there is no longer a separate UI mode.)
_Avoid_: sample-player mode, SP mode

**Effects mode**:
The effects domain: the stereo effects chain (reverb, sends, input gains) fed
from the line input, USB input, and sample-player send. (Historical name; there
is no longer a separate UI mode.)
_Avoid_: FX mode, effects mode

**Clip**:
A recorded audio sample held in EXTMEM (external PSRAM). Loaded from a WAV file
on the SD card via a record-and-playback pass-through.
_Avoid_: sample (conflicts with SD card files)

**Bank**:
A directory on the SD card containing WAV files. Each bank maps to up to 8
player slots; `editableBank[i]` holds the full path for player slot `i`.
_Avoid_: folder, directory (general filesystem terms)

**Mixer**:
An audio routing node (AudioMixer4) that combines multiple sources into one
output. `samplemixL/R` mixes the sample players; `masterMixL/R` mixes sample-
player output (channel 0) with line input (1), USB input (2), and effects
output (3). Rule: a mixer's input gains sum to 1.0 (unity-sum mixer — four
full-scale inputs mix to full scale, not to 4.0); per-bus volume parameters
scale their base gain, and exceeding unity is the user's choice. Exactly one
connection per destination input: a second connection to the same channel
fails silently and that source produces no output.
_Avoid_: bus, channel strip

**EXTMEM**:
External PSRAM on the Teensy 4.1, used for clip storage, directory listings,
and delay-line buffers.
_Avoid_: external RAM, PSRAM (the variable attribute is `__attribute__((section))`)

**Input slot**:
One entry in the `controls` array passed to `NervousSuperMother::init()`. Each
slot is tagged with an input type (switch, button, encoder, trigger, CV, mux,
volume) and a sub-index within that type's storage arrays.
_Avoid_: input, control (too generic)

**Parameter**:
A user-controllable value with exactly one owner, one range and one
formatting, reachable from menu pages, hardware controls via the control map,
and patches. Defined as one row of the parameter table (`src/Parameters.h`);
ids are frozen because the control map persists them in EEPROM (the frozen
block 0-144 is never renumbered; new parameters take fresh ids past 145 —
the auto-pan pair is 146-148).
_Avoid_: menu function id (implementation detail), target (control-map storage)

**Screen**:
The current display surface: a menu page (submenu, list or open parameter
page) or the home screen. Each Screen has one control contract — what each
encoder does and which slider map applies — owned and applied by the UI
context (`src/UiContext.h`).
_Avoid_: mode (there are no modes), UI state (too generic)

**Home screen**:
The screen shown with no menu open (reached by the ENC2_SW long press). It
carries no navigable content: just the always-on peak meter and the selected
player number at col 17 row 1. ENC1_SW still locks/unlocks the player.
_Avoid_: idle screen, base screen (both described a list that no longer
exists)

**Auto-pan**:
The one global pan animation (`src/PanAnimator.h`): a Speed page (sweep
rate in Hz, 0 = off) and a Mode page (SPA spatial / RND random) under the
Effects menu, applied across all 8 players at once — not a per-player
parameter. Spatial sweeps a shared sine with a per-player phase offset;
random re-picks each player on an interval mapped from the speed. It writes
the pan mixer gains only: each player's stored Pan stays the animation's
center and is restored when the animation stops. POT1 and SW1 are
factory-mapped to Speed and Mode (control map v3).
_Avoid_: LFO (there is no user-facing LFO control), auto-panner

## Rules

- **One unified handler set.** All hardware controls (mux channels, switches,
  triggers, CVs) are routed through the persisted control map dispatchers
  registered in `main.cpp`; encoders and buttons are handled by the LCDML menu
  layer. There is no SW3 mode toggle. Sample-player audio and the effects chain
  are active simultaneously.
- **Clips live in EXTMEM.** A Clip is loaded by `WavClipLoader`
  (`src/custom-objects/wav_clip_loader.h`), which reads the WAV file from the
  SD card, resamples it in software to the audio rate, and writes it directly
  into EXTMEM for low-latency playback. Players 0-3 play EXTMEM clips; players
  4-7 stream WAV files from SD.
- **Control map.** Every hardware control (15 mux channels, 3 switches, 2 triggers,
  4 CVs = 24 entries) is assigned a target parameter + optional player in a map
  persisted to its own EEPROM block (addr 512, magic `0x4E4D`) — `src/ControlMap.h`.
  Dispatchers read the active map at call time; while a menu page with a slider map
  is open, SLIDE1-10 follow the page map, everything else follows the user map.
  Per-player parameter pages are the exception: only SLIDE1 is overridden (the
  page's parameter for that player) and all other sliders are disabled.
  There is no base-screen list: the LCDMenuLib2 tree is the UI (the firmware
  boots into the Players list, which is the home screen), inside menus ENC2
  navigates/edits and ENC1_SW goes back one level, and the ENC2_SW long press
  returns to the main menu list (the home screen) from anywhere. The "Control Map" entry holds an Overview (scrollable list of all 24
  controls -> assigned parameter) and the hardware-select items (S1-S10, P1-P5,
  SW1-3, T1-2, CV1-4): selecting a control opens a list of the parameters valid
  for it, Enter selects the
  parameter (then a player list for player-scoped targets) and commits to
  EEPROM + live apply; Quit goes back one step without saving. Sliders/pots
  take continuous/boolean params, switches/triggers none/play/stop/booleans,
  CVs everything. The Overview entries inside Players/Effects/Inputs submenus
  only view the effective map (page map for sliders while a page is open).
- **Peak meter is always at the right end.** Columns 18 (L) and 19 (R) of the
  20x2 LCD always show the dual peak meter, on every screen, drawn every display
  refresh from `renderDisplayOverlay()`. It owns CGRAM slots 4-7; scrollbars use
  slots 0-1, value/pan bars use slots 2-3 (slot 2 is shared with the inverted
  player number, redefined on every redraw). All other content stays within
  columns 0-17: the player number and the clip-load spinner share col 17 row 1
  (the spinner steals it during a load and restores it after), and when a sample
  is loaded an OK tick flashes twice in place of the player number — for players
  1-4 on EXTMEM load completion, for players 5-8 (which stream from SD) as soon
  as the bank path is assigned. Cols 14-16 belong to the hardware-parameter
  overlay: when a hardware control moves a parameter, every screen echoes the
  change with the parameter's 3-letter label on row 0 and its formatted value on
  row 1 — the same columns on both lines, so they read as one aligned block, and
  the last ones still free (the player number keeps col 17 row 1, the meter cols
  18-19). The overlay is transient: every hardware move re-arms a 2-second window
  (`HW_PARAM_OVERLAY_MS`), and once it lapses without a move the cells blank
  out and an open parameter page redraws its own value label (lists re-render
  on the next cursor move). There is no play indicator. These rules are code in
  `src/display_covenant.h` and host-tested in `test/test_display_covenant`.
- **Lists: scrollbar on the left, selection = uppercase.** Every list (LCDML
  menus, control-map pages) draws a scrollbar at column 0 (shared
  `drawLeftScrollbar()`, CGRAM slots 0-1) and shows the selected row in
  uppercase; text uses columns 1-17. The scrollbar's tube carries a proportional
  thumb, and the cell beside the selected line is **bracketed** (caps at the top
  and bottom of its 5x8 glyph, with the thumb bar showing through when the
  thumb shares that cell), because the thumb alone lands on the wrong row for
  odd counts. Callers pass the selected line's display row (`cursorRow`: 0/1,
  -1 for no bracket).
- **Players = one parameter list, ENC1 picks the player.** The Players
  submenu lists the 10 parameter pages directly (page ids are the ParamIds
  4-13; there is no P1-P8 level, those submenu ids stay hidden for id
  contiguity). ENC1 selects the player number — turn picks 0-7, press
  locks/inverts, exactly the control used in the Samples menu — on the pages
  and on the list itself; the list draws the selected player number at col 17
  row 1 (inverted when locked, the spot the clip spinner and the OK flash own
  first). ENC2 edits the open page value and navigates the list. SLIDE1 edits
  the page's parameter for the selected player (all other sliders disabled).
  The clip-only parameters (Speed, Loop*, Sample*) exist only for the EXTMEM
  players 0-3: the list marks them "x" for the SD players 4-7 and Enter on a
  marked row flashes "X" 3x at the player-number spot instead of opening the
  page.
- **Auto-pan is global, not per-player.** The Auto Pan pages (Effects menu,
  page ids 147 Speed / 148 Mode — global params, so ENC1 has no player to
  pick there) drive `PanAnimator.h`, which runs once per `loop()` and writes
  the pan mixer gains through `setPlayerPanGains()` for all 8 players at
  once; the per-player Pan page (id 5) edits the stored pan, which is the
  animation's center and is restored when Speed returns to 0 (off). The pot
  moves continuously, so the speed save is debounced like master volume
  (`requestSettingsSave` in main.cpp) instead of an EEPROM write per tick.
