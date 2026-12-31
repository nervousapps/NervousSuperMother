# NervousSuperMother - SamplePlayer

Current version: 0.4.0 beta

> **Branch `NervousSuperGirl` — Daisy Seed3 migration in progress.** This
> branch is porting the firmware to the **NervousSuperGirl** Eurorack module
> built around the [Daisy Seed3](https://tech.daisy.audio) (STM32H750 @480MHz,
> 64MB SDRAM, 8MB QSPI flash, onboard stereo codec, USB-C, 128x64 I²C OLED).
> The plan lives at `~/.opencode/plan/nervoussupergirl-daisy-plan.md`; settled
> decisions are in `docs/adr/` (0004: QSPI persistence, 0005: 48 kHz engine).
> The firmware builds with the Daisy toolchain (`make`, libDaisy v9.0.0 +
> DaisySP V1.0.0 submodules); PlatformIO is host-tests-only
> (`pio test -e native`). The Teensy build is untouched on branch
> `NervousSuperSamplerRemastered`. Everything below describes the Teensy
> firmware as the migration baseline and is updated as phases land.

A Eurorack sample-player firmware for the Teensy 4.1, with an optional
SuperDaddyBoard addon. Provides analog switches, muxed sliders/pots, digital
push-buttons, rotary encoders, trigger/gate inputs, CV inputs, a master volume
pot, an SGTL5000 codec, a PT8211 stereo DAC, and a 20x2 character LCD.

Inspired by https://github.com/ghostintranslation work on his motherboards.

## NervousSuperGirl hardware (Daisy Seed3)

Verified from the schematic review (`report.md`) and netlist facts
(`work/facts.md`, 40/40 Seed3 pins checked against the datasheet):

- **MCU**: Daisy Seed3, STM32H750 @480MHz, 64MB SDRAM, 8MB QSPI flash
- **Audio**: onboard stereo codec (TAC5242); AUDIOIN/AUDIOOUT jacks wired
  direct to codec pins; engine runs 48 kHz (ADR-0005)
- **Controls**: 4 pots + 4 sliders (CD4052B mux: A=D27/PG9, B=A11/PA2,
  YCOM→ADC5/PC1, XCOM→ADC4/PA6), 4 CV inputs (ADC0-3, ±5V conditioned to
  0-3.3V with 2.2V offset — CV jacks double as trigger inputs, role
  configurable per jack), VOL pot (ADC6/PC4), 2 encoders with switches
  (ENC1: D7/D8/D9, ENC2: D10/D0/D26)
- **MIDI**: DIN IN → USART1_RX D14/PB7 (5V-tolerant, HC14 Schmitt — polarity
  identical to the original) + hardware MIDI THRU + USB-C
- **Display**: 128x64 I²C OLED (Tayda A-7007, SSD1306 family, I²C1
  PB8=SCL/PB9=SDA)
- **Storage**: microSD (SDMMC1, libDaisy fixed pins) + QSPI flash (settings,
  ADR-0004); same `/SAMPLES/<bank>/` WAV layout — T41 SD cards and JSON
  patches stay interchangeable

## Platform

- Teensy 4.1 (Arduino + PlatformIO, env `teensy41`)
- Optional SuperDaddyBoard addon PCB
- 2 trigger/gate inputs, 4 CV inputs, 10 sliders, 5 pots, 3 switches,
  2 encoders with pushbuttons, SGTL5000 codec, PT8211 stereo DAC,
  20x2 character LCD
- External PSRAM for clip storage (4 clips × ~7600 samples ≈ 7.5 MB of 8 MB)

## Firmware architecture

The `NervousSuperMother` singleton owns hardware I/O scheduling (mux scan,
per-type input readers) and the LCD driver. The UI is one unified LCDMenuLib2
menu with parameter pages — there is no mode toggle. It boots straight into the
Players list, which IS the home screen (peak meter, player number,
hardware-parameter overlay; no navigable content beyond the list). ENC2_SW long
press returns to it from anywhere.

Every hardware control is routed through the persisted control map
(`src/ControlMap.h`). Sample-player audio and the effects chain are both always
active — no mode separation.

### Players (8)
- Players 0-3: clips loaded into EXTMEM via `WavClipLoader` (SD WAV → resample → EXTMEM)
- Players 4-7: stream WAV files from SD (`AudioPlaySdWav`)
- Per-player parameters: Volume, Pan, Speed, Loop Start/End/Crossfade/Enable,
  Sample Start/End, CV Enable (clip-only parameters exist only for players 0-3)

### Effects
Stereo chain (reverb, sends, input gains) fed from line input, USB input, and
sample-player send. Parameters: Reverb Time/Level/Damping, FX Send,
I2S2 Volume/FX Send, USB Volume/FX Send, Input Gain.

### Auto-pan
One global animation over all 8 players (Effects > Auto Pan): Speed page
(sweep rate, 0 = off) and Mode page (SPA spatial / RND random). POT1 and SW1
are factory-mapped to Speed and Mode (control map v3). The stored per-player Pan
stays the animation's center and is restored when Speed returns to 0.

## Menu (LCDMenuLib2)

One tree, ids 0-148, contiguous (hidden legacy entries keep numbering stable):

- 0 Patch / 1 Load / 2 Save
- 3 Players → 10 parameter pages (ids 4-13 = PARAM_VOLUME..PARAM_CV_ENABLE);
  ENC1 selects the player (0-7), ENC2 edits the value; SLIDE1 overrides the
  page's parameter for the selected player
- 145 Samples → folder/sample list; ENC1 picks/locks the player number
- 14 Effects → Reverb (16 Time, 17 Level, 18 Damping), 19 Send, 22 I2S2 FX Send,
  24 USB FX Send, 31 Overview; Auto Pan submenu (146) with 147 Speed / 148 Mode
- 25 Inputs → 20 Input Gain, 21 I2S2 Volume, 23 USB Volume, 32 Overview
- 28 Control Map → 29 Overview + 33-56 hardware-select items (Slide 1-10,
  Pot 1-5, Switch 1-3, Trig 1-2, CV 4)
- 26 MIDI Channel, 27 Save Settings

## Control map

Every hardware control (15 mux + 3 switches + 2 triggers + 4 CV = 24 entries) is
assigned a target parameter + optional player, persisted to EEPROM (addr 512,
magic `0x4E4D`, version 3). Dispatchers read the active map at call time;
while a parameter page is open, SLIDE1-10 follow the page map.

## EEPROM layout (load-bearing)

- AppSettings (addr 0, version 6): player volumes/pans, CV enabled, reverb,
  FX sends, master volume, MIDI channel, auto-pan speed/mode, etc.
  `reservedPanLegacy` bytes keep the layout stable; new fields are appended
  with a `load()` migration bumping the version.
- ControlMap (addr 512, version 3): 24 control → (target, player) entries.

Do not reorder/resize persisted fields.

## Build & test

On this branch (`NervousSuperGirl`) the firmware builds with the Daisy
toolchain; PlatformIO runs only the host-side unit tests:

```bash
git submodule update --init --recursive   # first checkout only
make                                      # build (libDaisy/DaisySP on first run)
make program-dfu                          # flash via the Daisy bootloader
pio test -e native                        # host Unity tests (parameters, UI
                                          # context, display covenant, master
                                          # volume, persistent store, ...)
clang-format -i src/ lib/                 # format (LLVM-based, 100 col)
```

The Teensy build (branch `NervousSuperSamplerRemastered`) uses
`pio run` / `pio run -t upload` with deps `bblanchon/ArduinoJson@^6.21.2`,
`jomelo/LCDMenuLib2@^2.2.8`, `build_flags = -DUSB_MIDI_AUDIO_SERIAL
-DTEENSY_OPT_FASTEST`.

## Hardware notes (SuperDaddyBoard)

- One slider not connected
- Missing -5V resistors for CVs; workaround with TL431
- Display R/W pin must be tied to ground
- Encoder on Teensy D1/X1 must move to D32 (serial port conflict)

## Project resources

- Schematics & PCB: https://oshwlab.com/xtreemechille/supersynth-copy
- SuperDaddyBoard PCB: https://oshwlab.com/xtreemechille/supersynth-copy_copy
- Panel: https://cad.onshape.com/documents/76309e780cb99c0f2066b519/w/a28c1d39745cdb4e42b1148c/e/933dfecdfdc7ae9463372842

## TODO

- Clean code
- Separate switches and potentiometers from sliders
- Input audio recording
- Waveform UI
- Filter and envelope
- Route input to USB OR to output

Done: effects chain (reverb, sends, input/I2S2/USB gains), per-player
parameter pages, auto-pan animation (Effects > Auto Pan).
