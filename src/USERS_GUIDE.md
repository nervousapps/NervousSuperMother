# NervousSuperMother User Guide

Firmware v0.4.0 beta for the NervousSuperMother Eurorack module (Teensy 4.1).

## Overview

NervousSuperMother is an 8-voice sample player with reverb effects, built for
the Eurorack format. The module plays samples from an SD card using external
PSRAM (8 MB), with real-time control over speed, start/end points, looping,
panorama, and reverb send. A built-in DX7-style menu system provides access
to all parameters and SD card sample management.

## Hardware Controls

### Physical Layout

| Control | Quantity | Function |
|---------|----------|----------|
| Sliders | 10 | Sample parameters (SLIDE1–4: Player 1, SLIDE5–8: Player 2, SLIDE9–10: Reverb) |
| Potentiometers | 5 + 1 volume | Pan, input gain, reverb send/level, master volume |
| Switches | 3 | Loop toggle (SW1), shift modifier (SW2), mode toggle (SW3) |
| Encoders | 2 | Menu navigation (both have push-button) |
| Trigger/Gate Inputs | 2 | Sample trigger (TRIG1, TRIG2) |
| CV Inputs | 4 | Speed modulation (CV1–CV4 mapped to players 1–4) |

### Control Mapping

| Physical | Internal ID | Default Function |
|----------|-------------|------------------|
| Slider 1 | SLIDE1 | Player 1 Start Point |
| Slider 2 | SLIDE2 | Player 1 End Point |
| Slider 3 | SLIDE3 | Player 1 Speed |
| Slider 4 | SLIDE4 | Player 1 Loop Start Point |
| Slider 5 | SLIDE5 | Player 2 Start Point |
| Slider 6 | SLIDE6 | Player 2 End Point |
| Slider 7 | SLIDE7 | Player 2 Speed |
| Slider 8 | SLIDE8 | Player 2 Loop Start Point |
| Slider 9 | SLIDE9 | Reverb Damping |
| Slider 10 | SLIDE10 | Reverb Time |
| Pot 1 | POT1 | Player 1 Panorama |
| Pot 2 | POT2 | Player 2 Panorama |
| Pot 3 | POT3 | Input Gain (0–5) |
| Pot 4 | POT4 | Player-to-Reverb Send |
| Pot 5 | POT5 | Reverb Level |
| Volume knob | — | Master Output Volume |
| Encoder 0 | — | Menu navigation (up/down, enter) |
| Encoder 1 | — | Menu navigation (left/right, select) |
| Encoder 0 push | — | Open/close menu, go back |
| Encoder 1 push | — | Enter/select menu item |
| SW1 | — | Player 1 Loop Toggle |
| SW2 | — | Slider context shift (LOOP / CV-MOD) |
| SW3 | — | Mode toggle (currently inactive — both modes always active) |
| TRIG1, TRIG2 | — | Trigger samples on players 1 and 2 |
| CV1–CV4 | — | Modulate speed of players 1–4 |

### Shift Modifiers (SW2)

When **SW2 is held** while moving a slider, the slider's behavior changes:

| Slider | Normal Mode | SW2 Held (Loop Mode) |
|--------|------------|---------------------|
| SLIDE1 | Start Point | Loop crossfade (Player 1) |
| SLIDE2 | End Point | — |
| SLIDE3 | Speed | — |
| SLIDE4 | Loop Start | — |

> **Note:** SW3 mode toggle is not currently active. Both SamplePlayer and
> Effects controls are active simultaneously — all 10 sliders and 5 pots are
> live regardless of mode. Access mode-specific parameters through the **menu**
> (see below).

## Audio Signal Flow

```
SD Card / EXTMEM → Sample Players → Sample Mix → Master Mix ──┐
Line Input (I2S2) ——————————————→ Input Amplifier ——————————————→ Master Mix → Codec Output
USB Audio Input —————————————————————————————→ Master Mix —————→
```

The master mix combines four buses:
1. **Sample player output** (gain-controlled by master volume)
2. **Direct line input** (always routed, gain set by input gain pot)
3. **USB audio input** (from computer, gain = 0 by default)
4. **Effects/reverb output** (gain controlled by reverb level)

Samples are loaded from the SD card into external PSRAM at startup or when
selected via the `Voice → Select` menu. Playback then runs from PSRAM (not
streamed from SD).

## SD Card Setup

### Requirements
- Format the SD card as **FAT32** or **exFAT** (FAT16 also works)
- Create a folder named `SAMPLES` at the root of the card
- Inside `SAMPLES`, create one subfolder per sample bank
- Each subfolder must contain `.wav` files (16-bit, any sample rate)

### Directory Structure
```
SD CARD/
└── SAMPLES/
    ├── BASS/
    │   ├── kick.wav
    │   ├── snare.wav
    │   └── bassloop.wav
    ├── LEAD/
    │   ├── arp1.wav
    │   └── pad.wav
    └── FX/
        ├── noise.wav
        └── sweep.wav
```

The module scans the SD card at boot and populates the sample browser
automatically.

## SamplePlayer Mode

In the default mode, the module plays samples from SD card banks loaded into
EXTMEM PSRAM. Only Players 1–4 have EXTMEM allocation; Players 5–8 can load
samples but without EXTMEM buffers (use for reference/triggered events only).

### Loading a Sample

1. Press **Encoder 0** to open the menu
2. Navigate to **Voice → Select** (use Encoder 0 to scroll, Encoder 1 to enter)
3. Select a **directory** (bank folder) with Encoder 0
4. Press **Encoder 1** to select a file
5. Press **Encoder 1** again to load the sample into the current player

The selected player is shown on the LCD. Players 1–4 support full EXTMEM
playback; Players 5–8 support basic playback only.

### Playing Samples

- **TRIG1** plays/reclears Player 1
- **TRIG2** plays/reclears Player 2
- **SW1** toggles looping for Player 1
- **CV1–CV4** modulate the speed of Players 1–4

### Controlling Parameters

| Slider | Parameter | Range |
|--------|-----------|-------|
| SLIDE1 | Player 1 Start | 0–127 (0–100%) |
| SLIDE2 | Player 1 End | 0–127 (0–100%) |
| SLIDE3 | Player 1 Speed | 0–32 (0.0–8.0x) |
| SLIDE4 | Player 1 Loop Start | 0–127 (0–100%) |
| SLIDE5 | Player 2 Start | 0–127 (0–100%) |
| SLIDE6 | Player 2 End | 0–127 (0–100%) |
| SLIDE7 | Player 2 Speed | 0–32 (0.0–8.0x) |
| SLIDE8 | Player 2 Loop Start | 0–127 (0–100%) |

| Pot | Parameter | Range |
|-----|-----------|-------|
| POT1 | Player 1 Panorama | 0–127 (L–R) |
| POT2 | Player 2 Panorama | 0–127 (L–R) |
| Volume knob | Master Volume | 0–7 (codec volume) |

> **Tip:** Turn the master volume knob to instantly jump to the hidden Volume
> menu item, which shows a bar graph of the current level. Turn the encoder
> to adjust the volume while in the menu, or let the pot override the value
> at any time.

## Effects Mode

The module includes a reverb effect applied to the sample player output. The
reverb parameters are controlled by dedicated sliders and pots that are always
active (no mode toggle needed).

### Reverb Controls

| Control | Parameter | Range | Default |
|---------|-----------|-------|---------|
| SLIDE9 (Slider 9) | Reverb Damping | 0–127 (0.0–1.0) | 0.5 |
| SLIDE10 (Slider 10) | Reverb Time | 0–127 (0.1–5.0s) | 2.5s |
| POT3 | Input Gain | 0–127 (0.0–5.0) | 1.0 |
| POT4 | Player-to-Reverb Send | 0–127 (0.0–1.0) | 0.0 |
| POT5 | Reverb Level | 0–127 (0.0–1.0) | 0.5 |

### Resetting Reverb Parameters

**Double-press Encoder 0** to reset all reverb parameters to defaults:
- Time: 2.5s
- Level: 0.5
- Damping: 0.5
- Send: 0.0

## Menu System

The module uses a **LCDMenuLib2** menu system accessed via the two encoders.
The menu displays on the 20×2 character LCD.

### Opening the Menu

- **Press Encoder 0** to enter/exit the menu
- When closed, the LCD shows the sample player status screen
- When open, the LCD shows the menu tree with a cursor indicator (`>`)

### Navigation

| Action | Result |
|--------|--------|
| Turn Encoder 0 | Move cursor up/down the menu |
| Turn Encoder 1 | Adjust value of selected parameter (when editing) |
| Press Encoder 1 | Enter sub-menu or confirm parameter |
| Press Encoder 0 | Go back / exit menu |

### Menu Tree

```
Voice
  ├─ Select          → SD card sample browser (directory/file selection)
  ├─ Audio
  │   ├─ Voice Level  → Master volume (bar graph)
  │   ├─ Panorama      → Player panorama
  │   └─ Filter
  │       ├─ Cutoff    → Filter cutoff frequency
  │       └─ Resonance → Filter resonance
  ├─ Controller
  │   ├─ Pitchbend
  │   │   ├─ PB Range
  │   │   └─ PB Step
  │   ├─ Mod Wheel
  │   │   ├─ MW Range
  │   │   ├─ MW Assign
  │   │   └─ MW Mode
  │   ├─ Aftertouch
  │   │   ├─ AT Range
  │   │   ├─ AT Assign
  │   │   └─ AT Mode
  │   ├─ Foot Ctrl
  │   │   ├─ FC Range
  │   │   ├─ FC Assign
  │   │   └─ FC Mode
  │   └─ Breath Ctrl
  │       ├─ BC Range
  │       ├─ BC Assign
  │       └─ BC Mode
  ├─ MIDI
  │   ├─ MIDI Channel
  │   ├─ Lowest Note
  │   ├─ Highest Note
  │   └─ Send Voice
  ├─ Setup
  │   ├─ Portamento
  │   │   ├─ Port. Mode
  │   │   ├─ Port. Gliss
  │   │   └─ Port. Time
  │   ├─ Polyphony
  │   ├─ Transpose
  │   ├─ Fine Tune
  │   ├─ Mono/Poly
  │   ├─ Feedback
  │   └─ LFO
  │       ├─ LFO Speed
  │       ├─ LFO Delay
  │       ├─ LFO Pitch Mod
  │       ├─ LFO Amp Mod
  │       ├─ LFO Sync
  │       ├─ LFO Wave
  │       └─ LFO PMS
  ├─ Internal
  │   ├─ Note Refresh
  │   ├─ Velocity Lvl
  │   └─ Engine
  ├─ Operator
  └─ Save Voice
Load/Save
  ├─ Performance
  │   ├─ Load Perf.
  │   └─ Save Perf.
  ├─ Voice Config
  │   ├─ Load Voice Cfg
  │   └─ Save Voice Cfg
  └─ MIDI
      ├─ MIDI Recv Bank
      ├─ MIDI Snd Bank
      └─ MIDI Snd Voice
System
  ├─ Stereo/Mono
  ├─ MIDI Soft THRU
  ├─ Favorites
  └─ EEPROM Reset
Info
Volume (hidden — auto-jumps when master volume knob is turned)

### Hardware-Mapped Menu Items

Several menu items are linked to physical controls — turning the pot or
slider updates the menu value in real time, and adjusting the value in the
menu updates the hardware parameter:

| Menu Item | Maps To | Hardware Control |
|-----------|---------|-----------------|
| Voice → Audio → Voice Level | nmmMasterVolume | Master volume knob |
| Voice → Audio → Panorama | player1Pan/player2Pan | POT1 / POT2 |
| Voice → Setup → Feedback | fxInputGain | POT3 |
| Voice → Select | numDirectory/numFile | Encoder 0 / Encoder 1 |

### Menu + Hardware Integration

When the menu is **active** (open), hardware controls still work:

- **Pot/slider changes** in the menu immediately overwrite the displayed value
  (e.g., turning the master volume pot while in the Volume menu updates the
  bar graph in real time)
- **Encoder 0** navigates the menu instead of controlling sample parameters
- **Encoder 1** adjusts the selected menu parameter value

When the menu is **inactive** (closed):
- Encoders do nothing (reserved for menu use)
- All sliders and pots control their assigned hardware parameters
- The LCD shows the sample player status screen

### Auto-Jump to Volume

When you turn the master volume knob and the menu is closed, the module
automatically opens the hidden **Volume** menu item and displays a bar graph.
After 3 seconds of inactivity, the menu auto-closes and returns to the
sample player status screen.

## Settings Persistence

All settings are stored in the Teensy's emulated EEPROM and persist across
power cycles:

| Setting | Stored As | Default |
|---------|-----------|---------|
| Player volumes (8 players) | int8_t[8] | 5 |
| Player 1 panorama | uint16_t (0–1023) | 512 (center) |
| Player 2 panorama | uint16_t (0–1023) | 512 (center) |
| Speed floor (Player 1) | uint16_t | 0 |
| Speed floor (Player 2) | uint16_t | 0 |
| Selected directory/file | int16_t | 0 |
| Current player index | int8_t | 0 |
| Reverb time | uint16_t (0–5000) | 2500 (2.5s) |
| Reverb level | uint8_t (0–255) | 127 (0.5) |
| Reverb damping | uint8_t (0–255) | 127 (0.5) |
| Player-to-reverb send | uint8_t (0–255) | 0 |
| Input gain | uint8_t (0–255) | 51 (1.0) |
| i2s2 volume | int8_t | 5 |
| Mode flag | uint8_t | 0 (SamplePlayer) |

## Troubleshooting

| Problem | Solution |
|---------|----------|
| No sound from samples | Check that the SD card is inserted and formatted correctly. Verify `/SAMPLES/` folder exists with subfolders. |
| No reverb effect | Make sure POT4 (send) is turned up. The reverb level must also be non-zero (POT5). |
| LCD shows blank or garbled | Check display contrast trimmer. Ensure R/W pin is grounded (SuperDaddyBoard fix). |
| PSRAM error on boot | Verify 8 MB PSRAM chip is installed and passes `teensy41_psram_memtest`. |
| MIDI not triggering | Check MIDI channel matches sending device. Verify MIDI IN connection. |
| Encoder not responding | Encoders are used for menu navigation. Press Encoder 0 to open the menu first. |

## Technical Notes

### EXTMEM PSRAM
- 4 clips × 7600 samples × 256 bytes ≈ 7.5 MB (within 8 MB PSRAM)
- Samples are copied from SD to PSRAM at load time
- Playback streams from PSRAM, not SD (ensures glitch-free performance)

### Build Info
- Platform: PlatformIO, env `teensy41`, Arduino framework
- Dependencies: ArduinoJson, LCDMenuLib2
- Build flag: `-Wl,--allow-multiple-definition` (required for the header-only
  NervousSuperMother library)
