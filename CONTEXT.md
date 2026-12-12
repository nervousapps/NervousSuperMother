# NervousSuperMother

A Eurorack modular synthesizer motherboard built around the Teensy 4.1, with an
optional SuperDaddyBoard addon. Provides analog switches, muxed sliders/pots,
digital push-buttons, rotary encoders, trigger/gate inputs, CV inputs, a master
volume pot, an SGTL5000 codec, a PT8211 stereo DAC, and a 20x2 character LCD.

The firmware drives one unified UI: an LCDMenuLib2 menu over a base screen and
parameter pages, with every hardware control routed through the persisted
control map. Sample-player audio and the effects chain are both always active —
there is no mode toggle.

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
player output (channel 0) with effects output (channel 1).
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
ids are frozen because the control map persists them in EEPROM.
_Avoid_: menu function id (implementation detail), target (control-map storage)

**Screen**:
The current display surface: the base screen (list, or bank/sample
navigation) or a menu page. Each Screen has one control contract — what each
encoder does and which slider map applies — owned and applied by the UI
context (`src/UiContext.h`).
_Avoid_: mode (there are no modes), UI state (too generic)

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
  The base screen is a list (ENC1 navigates, ENC1_SW enters); inside menus ENC2
  navigates/edits and ENC1_SW goes back to base. The base "Control Map" entry
  holds an Overview (scrollable list of all 24 controls -> assigned parameter)
  and the hardware-select items (S1-S10, P1-P5, SW1-3, T1-2, CV1-4): selecting
  a control opens a list of the parameters valid for it, Enter selects the
  parameter (then a player list for player-scoped targets) and commits to
  EEPROM + live apply; Quit goes back one step without saving. Sliders/pots
  take continuous/boolean params, switches/triggers none/play/stop/booleans,
  CVs everything. The Overview entries inside Players/Effects/Inputs submenus
  only view the effective map (page map for sliders while a page is open).
- **Peak meter is always at the right end.** Columns 18 (L) and 19 (R) of the
  20x2 LCD always show the dual peak meter, in idle and menus, drawn every
  display refresh from `renderDisplayOverlay()`. It owns CGRAM slots 4-7;
  scrollbars use slots 0-1, value/pan bars use slots 2-3 (slot 2 is shared
  with the idle inverted player number, redefined on every idle redraw).
  All other content stays within columns 0-17: the idle player number and the
  clip-load spinner share col 17 row 1 (the spinner steals it during a load
  and restores it after), and when a clip load completes an OK tick flashes
  twice in place of the player number; col 17 row 0 is free. There is no
  parameter overlay and no play indicator. These rules are code in
  `src/display_covenant.h` and host-tested in `test/test_display_covenant`.
- **Lists: scrollbar on the left, selection = uppercase.** Every list (base
  screen, LCDML menus, control-map pages) draws a scrollbar at column 0
  (shared `drawLeftScrollbar()`, CGRAM slots 0-1) and shows the selected row
  in uppercase; text uses columns 1-17.
- **Players = pick the player first, then the parameters.** The Players
  submenu opens P1-P8; each player submenu holds the 10 parameter pages for
  that player. On those pages SLIDE1 edits the page's parameter for that
  player (all other sliders disabled) and ENC2 edits the same value; entering
  a page also makes its player the selected player.
