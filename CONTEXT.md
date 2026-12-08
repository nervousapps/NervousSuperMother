# NervousSuperMother

A Eurorack modular synthesizer motherboard built around the Teensy 4.1, with an
optional SuperDaddyBoard addon. Provides analog switches, muxed sliders/pots,
digital push-buttons, rotary encoders, trigger/gate inputs, CV inputs, a master
volume pot, an SGTL5000 codec, a PT8211 stereo DAC, and a 20x2 character LCD.

The firmware supports two UI modes that are toggled by SW3 (switch 2): SamplePlayer
mode and Effects mode. Sample-player audio remains active in both modes — only
the control handler set is swapped.

## Language

**NervousSuperMother**:
The hardware platform: the Teensy 4.1 motherboard with its array of analog and
digital inputs, codec, DAC, and LCD. In code, the singleton instance of the
`NervousSuperMother` class manages all hardware I/O.
_Avoid_: motherboard (ambiguous with the physical PCB), device

**SamplePlayer mode**:
The UI mode where encoders, sliders, pots, CVs, switches, and triggers control
sample playback, loop points, speed, and volume for up to 8 sample players.
_Avoid_: sample-player mode, SP mode

**Effects mode**:
The UI mode where the same hardware controls configure a stereo effects chain
(bitcrusher, biquad, delay, chorus, etc.) fed from the line input.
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

## Rules

- **Two modes, one device.** SamplePlayer and Effects modes share the same
  `NervousSuperMother` singleton and the same audio hardware; only the handler
  set differs.
- **Clips live in EXTMEM.** A Clip is loaded by playing a WAV file as both input
  and recorded output, capturing the audio into EXTMEM for low-latency playback.
- **Control map.** Every hardware control (15 mux channels, 3 switches, 2 triggers,
  4 CVs = 24 entries) is assigned a target parameter + optional player in a map
  persisted to its own EEPROM block (addr 512, magic `0x4E4D`) — `src/ControlMap.h`.
  Dispatchers read the active map at call time; while a menu page with a slider map
  is open, SLIDE1-10 follow the page map, everything else follows the user map.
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
  20x2 LCD always show the dual peak meter, in idle and menu modes, drawn every
  display refresh from `renderHardwareParameterOverlay()`. It owns CGRAM slots
  4-7; scrollbars use slots 0-1, menu bars and the idle inverted player number
  use slots 2-3. All other content stays within columns 0-17 (idle player
  number and clip spinner at col 17, play "!" indicator at col 17 row 0).
- **Lists: scrollbar on the left, selection = uppercase.** Every list (base
  screen, LCDML menus, control-map pages) draws a scrollbar at column 0
  (shared `drawLeftScrollbar()`, CGRAM slots 0-1) and shows the selected row
  in uppercase; text uses columns 1-17.
