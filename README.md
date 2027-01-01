# NervousSuperGirl — Daisy Seed3 Eurorack firmware

Firmware for the **NervousSuperGirl** Eurorack sample-player/effects module,
built around the [Daisy Seed3](https://tech.daisy.audio). Ported from the
Teensy 4.1 **NervousSuperMother** firmware (repo namesake) with all features
kept, adapted to the new hardware. The Teensy firmware lives on branch
`NervousSuperSamplerRemastered` and is not built here.

> **Status**: all software phases complete (audio engine, hardware I/O, OLED
> menu, persistence, patches). Pending: hardware bring-up + calibration on
> the physical module, then the Phase 6 TinyUSB composite (USB MIDI + audio).
> Settled decisions are in `docs/adr/`; the migration plan and phase details
> live with the project notes (`~/.opencode/plan/nervoussupergirl-daisy-plan.md`).

Inspired by https://github.com/ghostintranslation work on his motherboards.

## Hardware (Daisy Seed3)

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
  ADR-0004); same `/SAMPLES/<bank>/` WAV layout — T41 SD cards and patches
  stay interchangeable

## Features

### Players (8)
- Players 0-3: clips loaded into SDRAM via `ClipLoader`
  (SD WAV → software resample → SDRAM, non-blocking with spinner/OK-flash)
- Players 4-7: stream WAV files from SD (libDaisy `WavPlayer`, play/stop)
- Per-player parameters: Volume, Pan, Speed, Loop Start/End/Crossfade/Enable,
  Sample Start/End, CV Enable (clip-only parameters exist only for
  players 0-3)
- MIDI note-on/off → players 0-7 (DIN IN; channel selectable)

### Effects
Stereo chain (reverb, sends, input gains) fed from line input, USB input
(reserved, inert until the Phase 6 USB composite) and sample-player send.
Parameters: Reverb Time/Level/Damping, FX Send, I2S2 Volume/FX Send,
USB Volume/FX Send, Input Gain. The reverb is the project's own ported
freeverb DSP core (`src/audio/FreeverbStereo.h` — DaisySP V1.0.0 ships no
Freeverb).

### Auto-pan
One global animation over all 8 players (Effects > Auto Pan): Speed page
(sweep rate, 0 = off) and Mode page (SPA spatial / RND random). POT1 is
factory-mapped to Speed (control map v4). The stored per-player Pan stays
the animation's center and is restored when Speed returns to 0.

### Control map
Every hardware control (4 pots + 4 sliders + 4 CVs + 2 encoder switches =
14 entries) is assigned a target parameter + optional player, persisted to
its own QSPI sector (version 4). VOL stays dedicated to master volume.
Dispatchers read the active map at call time; while a parameter page with a
slider map is open, the sliders follow the page map.

### CV / trigger inputs
Each of the 4 CV jacks is configured per jack as continuous CV or trigger
(threshold detect with hysteresis + debounce); thresholds persist per jack
(settings v7, `cvMode[4]`/`cvThresholdMv[4]`).

### UI
Custom menu engine over the 128×64 OLED (no LCDMenuLib2 on this branch):
screen stack + parameter pages driven by the frozen parameter table, Samples
browser, Patch Load/Save (`/PATCHES/`, T41-byte-identical line format),
Control Map overview + editor, CV Mode, MIDI Channel, Save Settings.
Always-on peak meter, player number, clip-load spinner and 2 s
hardware-parameter overlay per the display covenant (`src/ui/OledCovenant.h`).

## Persistence (QSPI flash, ADR-0004)

One 64 KiB QSPI sector at offset 0x100000 holds two 4 KiB slots
(magic + version + seq + CRC32 framing, `src/PersistentStore.h`):

- **AppSettings** (v7): player volumes/pans, CV modes/thresholds, reverb,
  FX sends, master volume, MIDI channel, auto-pan speed/mode, etc.
- **ControlMap** (v4): 14 control → (target, player) entries.

Do not reorder/resize persisted fields — new fields are appended with a
version bump + migration step (static asserts pin both structs to the slot).

## Build & test

The firmware builds with the Daisy toolchain; PlatformIO runs only the
host-side unit tests of the pure modules:

```bash
git submodule update --init --recursive   # first checkout only
make                                      # build (libDaisy/DaisySP on first run)
make program-dfu                          # flash via the Daisy bootloader
pio test -e native                        # host Unity tests (parameters, UI
                                          # context, display covenant, master
                                          # volume, persistent store, ...)
clang-format -i src/ lib/                 # format (LLVM-based, 100 col)
```

The bring-up acceptance program (`src/bringup/main.cpp` — Seed3 detect,
loopback, SD, OLED, MIDI, QSPI round-trip) is built with
`make CPP_SOURCES="src/bringup/main.cpp"`.

See `AGENTS.md` for the full project knowledge base (structure, rules,
domain language, conventions).

## TODO (product ideas)

- Clean code
- Input audio recording
- Waveform UI
- Filter and envelope
- Route input to USB (Phase 6 TinyUSB composite: USB MIDI + UAC)