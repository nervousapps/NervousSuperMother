# PROJECT KNOWLEDGE BASE

> Firmware knowledge base for agents. This file is the repository's single
> agent instruction file: it holds the domain language, system rules, structure,
> entry points, conventions, and gotchas for NervousSuperMother.

## BRANCH STATUS — NervousSuperGirl (Daisy Seed3 migration, in progress)

This branch (`NervousSuperGirl`, based on `NervousSuperSamplerRemastered`
@ `7b25724`) migrates the firmware from Teensy 4.1 to the **Daisy Seed3**
hardware of the NervousSuperGirl Eurorack module. Plan:
`~/.opencode/plan/nervoussupergirl-daisy-plan.md`; hardware facts verified
from the schematic review (`~/Downloads/NervousSuperGirl/daisy_version/`).

- **Build**: the firmware builds with the **Daisy toolchain** — root
  `Makefile` + `lib/libDaisy` (v9.0.0) + `lib/DaisySP` (V1.0.0) submodules,
  `APP_TYPE = BOOT_SRAM`. First checkout:
  `git submodule update --init --recursive` (libDaisy carries CMSIS/HAL/USB
  as nested submodules). PlatformIO is **host-tests-only** now
  (`pio test -e native`); the Teensy build lives on
  `NervousSuperSamplerRemastered`.
- **Toolchain**: a system `arm-none-eabi-gcc` is used when on PATH; the
  Makefile falls back to the PlatformIO-bundled one
  (`~/.platformio/packages/toolchain-gccarmnoneeabi-teensy/bin`).
- **Hardware layer**: `lib/NervousSuperMother/` (Teensy) is being replaced by
  `lib/NervousSuperGirl/` (Seed3); the old tree stays as the porting
  reference until each module is ported. The old `src/` Teensy sources stay
  in place likewise (the Daisy Makefile lists its sources explicitly).
- **Settled decisions**: ADR-0004 (persistence = one 64 KiB QSPI sector at
  offset 0x100000, two 4 KiB slots, magic+version+seq+CRC32, via
  `src/PersistentStore.h` / `src/PersistentStoreQspi.h`), ADR-0005 (engine
  runs **48 kHz** — libDaisy v9 exposes no 44.1 kHz; SD stream players get
  the plan's resampler fallback). The plan's "DaisySP Freeverb" is also
  dead: DaisySP V1.0.0 has no Freeverb — Phase 2 ports the project's own
  `effect_freeverbf` DSP core instead (keeps audio parity).
- **Bring-up**: `src/bringup/main.cpp` is the Phase 0 acceptance program
  (Seed3 detect, 48 kHz loopback, SDMMC mount + /SAMPLES listing, OLED hello
  on I2C1 PB8/PB9, DIN MIDI on D14, QSPI store round-trip). It has not been
  run on hardware yet — the module is the next gate.
- **Phase 1 (pure-module ports) — done, 86/86 native tests green**:
  `SharedTypes.h`/`AppState.h` off Arduino (fixed buffers, stdint, no Teensy
  clip loader); `Settings.h/.cpp` v7 (`cvMode[4]` + `cvThresholdMv[4]`,
  pure `settingsMigrate()` chain, QSPI backend); `GainSmoother.h` pure float
  ramps keyed by id; `PanAnimator.h` pure state (injectable time/RNG; the
  `updatePanAnimation()` wrapper moves to the Phase 2 engine);
  `BankManager.h` on libDaisy FatFS; `ControlMap.h/.cpp` 14-entry Seed3
  inventory v4 (pure model + QSPI persistence; dispatchers land with the
  Phase 3 hardware layer). New suites: test_settings, test_gain_smoother,
  test_pan_animator, test_control_map.
  **Intentional behavior change**: the Teensy original mapped the random
  auto-pan re-pick interval inverted (higher speed = slower re-picks); the
  port maps speed 0 → 4 s, speed 1 → 150 ms as documented.
- **Phase 2 (audio engine) — done**: `src/audio/` (`AudioEngine`,
  `SdramClipPlayer`-equivalent `AudioPlayClip` + `ClipPlayerCore`,
  `SdStreamPlayer`, `ClipLoader`, `FreeverbStereo`, peak meter, DC blocker);
  `main.cpp` is the real engine main (QSPI settings + control map, MIDI DIN,
  SD mount, control loop). Host tests 86/86 green.
- **Phase 3 (hardware I/O) — done, 105/105 native tests green**:
  `lib/NervousSuperGirl/` (singleton facade in the NervousSuperMother shape:
  `init()` + 1 kHz `update()` scanner + `setHandle*` registration +
  `updateEncodeursMaxValue/Value` contract). Readers: `MuxReader` (CD4052B
  A/B select driven from the loop with a 1 ms settle — libDaisy's built-in
  mux cycling has no settle time and crosstalks on the 10 nF wiper RCs),
  `CVReader` (role per settings: continuous hysteresis or trigger edges via
  the pure `CvTriggerCore`), `VolumeReader` (EMA), `EncoderReader` (GPIO
  quadrature + the T41 4-detent logic in the pure `EncoderCore`; switches
  carry the ButtonReader press/long-press/double-press timing). Pure cores:
  `src/EncoderCore.h`, `src/CvTriggerCore.h` (new suites test_encoder_core,
  test_cv_trigger). Dispatchers: `src/ControlMapDispatch.h` (T41 semantics
  on the 14-entry inventory; overlay hook `notifyHardwareParameter` defined
  in main.cpp — the OLED render is Phase 4). The bank table lives in SDRAM
  (`.sdram_bss`, ~97 KB — DTCMRAM cannot hold it; explicit init via
  `banksInitSdram()` because startup does not zero `.sdram_bss`).
- **Phase 4 (UI on the OLED) — done, 133/133 native tests green**:
  `src/ui/` replaces LCDMenuLib2. Pure + host-tested: `OledCanvas.h`
  (128×64 framebuffer in the SSD1306 GDRAM layout — the target blit is a
  memcpy; libDaisy `FontDef` text), `OledCovenant.h` (the pixel rewrite of
  the layout covenant: meter zone x118..127, player box x100..117 y0..9
  where spinner/OK/X-flash/number take turns, scrollbar x0..3 with a
  bracketed selection cell, 2 s hardware overlay, value/pan bars, boot
  reveal), `MenuTree.{h,cpp}` (the T41 menu structure with fresh ids —
  structural ≥ 150, parameter pages keep the frozen ParamIds; LCDML ids are
  dead), `MenuEngine.{h,cpp}` (pure navigation state machine: screen stack,
  cursor + scroll window, the ONE encoder-contract derivation, player lock
  via `ui()`, action delegation). Target-only: `OledTarget.{h,cpp}` (libDaisy
  `I2CHandle` I2C1 PB8/PB9 @ 0x3C, SSD1306 init, frame-diff → dirty-page
  **DMA** flush so the 1 kHz loop never blocks), `MenuScreens.{h,cpp}`
  (engine hooks + every screen: lists, parameter pages, Patch Load/Save,
  Samples browser, Control Map overview + editor, CV Mode, MIDI Channel,
  Save Settings), `ClipLoadController.{h,cpp}` (SD→SDRAM loads + the patch
  chain; four SDRAM buffers at the Teensy parity cap, ~7.8 MB),
  `PatchStore.{h,cpp}` (`/PATCHES/PATCHnn.patch` on FatFS, T41 line format
  unchanged → T41 cards stay interchangeable). **Encoder-switch routing**:
  the menu owns the presses; a mapped target fires only when the menu does
  not consume (ENC1_SW on a non-player screen → e.g. auto-pan mode; player
  screens → player lock) — the Phase 3 `setHandleSwitchChange` wiring is
  gone. `main.cpp` wires the 33 ms display hook + 1 kHz tick/pump;
  `notifyHardwareParameter` arms the covenant overlay; `AppState.okFlash`
  moved to `nsg::ui::OkFlashState`. New suites test_oled_canvas,
  test_menu_engine; test_display_covenant rewritten for pixels. Memory:
  DTCMRAM 71 %, SDRAM 12 % (8 MB), RAM_D2_DMA 63 %. **Hardware verify is
  Phase 5** (I2C address/pull-ups, DMA batching, init sequence, layout).
- **Phase 5 (integration + calibration) — software side done, 150/150 native
  tests green**: the two host-testable Phase 5 items landed; the rest needs
  the physical module. Patch cross-compatibility: the pure parse/format core
  was extracted to `src/ui/PatchStoreCore.h` (`parsePatchLine`,
  `patchFieldInt`, `patchTrimLine`, `resetPatchPlayerDefaults`,
  `formatPatchLine`) and `PatchStore.cpp` now calls it; the new suite
  `test_patch_store` pins the exact T41 byte stream (snprintf save format,
  `Print::println` CRLF terminators, legacy path-only lines, `String::trim`
  + `String::toInt` semantics, truncated/missing fields falling back to the
  T41 defaults, 99-char path truncation, format→parse round-trip).
  Behavioral fix: the T41 legacy branch resets the non-path fields
  explicitly — the port relied on the caller's fresh array; `parsePatchLine`
  now resets per line. Settings/control-map migration round-trip:
  `test_persistent_store` extended with the REAL `AppSettings`/`ControlMap`
  payloads through the slot framing (v1→v7 migrate→save→load path,
  single-bit corruption rejection, static asserts pinning both structs to
  the 4 KiB slot). Remaining (hardware): CV calibration, mux linearity/
  settling, encoder detents, master-taper feel, SDMMC tuning, OLED
  pin-order/pull-up verify, CPU/latency budget.
- **USB console port fix (2027-01-01)**: the module's USB-C is PB14/PB15 =
  USB_OTG_HS (libDaisy `FS_EXTERNAL`), but `DaisySeed`'s logger is hardcoded
  to LOGGER_INTERNAL (OTG_FS PA11/PA12 — **not routed on the module**), so
  boot logs went to dead pins. `src/main.cpp` + `src/bringup/main.cpp` now log
  through `Logger<LOGGER_EXTERNAL>` (OTG_HS IRQ handlers already exist in
  libDaisy `sys/system.cpp`). Also verified: libDaisy's ST USB stack is
  single-class (`usbd_mode` = CDC *xor* USB-MIDI — the MIDI config descriptor
  carries no CDC interface), so v1 USB = CDC console only + DIN MIDI; USB MIDI
  + UAC ride the Phase 6 TinyUSB composite (gated on module bring-up). The
  plan file was corrected accordingly (44.1 kHz → ADR-0005's 48 kHz, duplicate
  Phase 3 section removed, Phase 6 scope + risks updated). 150/150 host tests
  green; both binaries build.
- The rest of this file describes the Teensy firmware as the migration
  baseline; sections are updated as phases land.

## OVERVIEW

NervousSuperMother is Teensy 4.1 Eurorack firmware built with Arduino and
PlatformIO, with an optional SuperDaddyBoard addon. The hardware provides
analog switches, muxed sliders/pots, digital push-buttons, rotary encoders,
trigger/gate inputs, CV inputs, a master volume pot, an SGTL5000 codec, a
PT8211 stereo DAC, and a 20x2 character LCD.

The `NervousSuperMother` singleton owns hardware I/O scheduling (mux scan,
per-type input readers) and the LCD driver. The UI is one unified LCDMenuLib2
menu with parameter pages; there is no mode toggle. It boots straight into the
Players list, which IS the home screen (peak meter, player number,
hardware-parameter overlay; no navigable content beyond the list) — the ENC2_SW
long press returns to it from anywhere. Every hardware control is routed
through the persisted control map (`src/ControlMap.h`), and sample-player audio
and the effects chain are both always active.

## DOMAIN LANGUAGE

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
_Avoid_: external RAM, PSRAM (the variable attribute is
`__attribute__((section))`)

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

## STRUCTURE

```
{root}/
├── Makefile                    # Daisy Seed3 firmware build (BOOT_SRAM; libDaisy+DaisySP)
├── platformio.ini              # host tests only ([env:native]; Teensy env lives on the old branch)
├── src/                        # firmware: entry, sample player, effects, audio wiring
│   ├── bringup/main.cpp        # Phase 0 acceptance program (Seed3/codec/SD/OLED/MIDI/QSPI checks)
│   ├── PersistentStore.h       # pure: QSPI store framing (magic+version+seq+CRC32 slots; ADR-0004)
│   ├── PersistentStoreQspi.h   # target-only: PersistentStore over daisy::QSPIHandle
│   ├── main.cpp                # setup()/loop(), control-map dispatcher registration
│   ├── MasterVolume.h          # pure: master-volume audio taper (pot position -> dacVolume)
│   ├── ControlMap.h            # persisted control map + dispatchers (reads ui().activePageId())
│   ├── Parameters.h            # pure parameter model: ParamId, ParamDef, page-map descriptors
│   ├── ParametersFormat.cpp    # pure: kParams table, formatters, conversions, page-map generator
│   ├── Parameters.cpp          # target wiring: per-param read/write, paramApply, clipForPlayer
│   ├── GainSmoother.h          # anti-zipper gain ramps (one shared table; overflow prints)
│   ├── UiContext.h             # pure: Screen identity + control-contract derivation (ui())
│   ├── UiContext.cpp           # wiring: LCDML callbacks, encoder contract, button wiring
│   ├── AppState.h              # appState() singleton (raw data: playerIndex, enc0Val, patch loading)
│   ├── SharedTypes.h           # Directories, LoadingAnimation, PatchPlayerData, shared fn decls
│   ├── Settings.h/.cpp         # AppSettings EEPROM block (addr 0) + typed accessors
│   ├── BankManager.h           # banks() singleton: SD bank listing + editableBank paths
│   ├── SamplePlayer.h          # clip loading, patch apply, MIDI, setupSampleplayer()
│   ├── PanAnimator.h           # global auto-pan (speed/mode) over all 8 players
│   ├── clip_spinner.h          # clip-load spinner animation (drawing only)
│   ├── display_covenant.h      # pure: layout covenant, GlyphSlot registry, glyph helpers
│   ├── display_utils.h         # LcdWriter target adapter (lcdOut()) + no-arg wrappers
│   ├── EffectsProcessor.h      # apply* audio functions + initFxAudioObjects()
│   ├── AudioConnections.h      # shared Audio objects (sgtl5000, i2s1/2, masterMix, USB, peak)
│   ├── SamplePlayerAudioConnections.h
│   ├── EffectProcessorAudioConnections.h
│   ├── main_utils.h            # MIDI_CHANNEL, chipSelect, DEBUG cpu monitor
│   ├── menu/                   # LCDMenuLib2 layer
│   │   ├── MenuDefinition.h    # LCDML tree: Players = the 10 parameter pages (ids 4-13); Effects carries the FX pages + Auto Pan submenu (146) with Speed/Mode (147-148); P1-P8 (57-64) + legacy page ids 65-144 hidden; ids run 0..148
│   │   ├── MenuEditorEncoder.h # encoder-driven value editor used by the parameter pages
│   │   ├── MenuInit.h/.cpp     # LCDML object + display callbacks + handler registration
│   │   └── MenuCallbacks.h/.cpp# shared parameter page, patch + control-map editors
│   └── custom-objects/         # play_clip.h, record_clip.h, wav_clip_loader.h,
│                               # effect_freeverbf.*, AudioUtility.h, CustomAudioObjects.h
├── lib/libDaisy/               # submodule, pinned v9.0.0 (Seed3 auto-detect; nested CMSIS/HAL/USB submodules)
├── lib/DaisySP/                # submodule, pinned V1.0.0 (DSP; no Freeverb — see BRANCH STATUS)
├── lib/NervousSuperGirl/       # (Phase 3) new Seed3 hardware layer, same facade shape as below
├── lib/NervousSuperMother/     # Teensy hardware library — porting reference until replaced
│   ├── NervousSuperMother.h    # singleton facade (~289 lines): input clock + reader/display forwarding
│   ├── library.json            # library manifest; deps: ResponsiveAnalogRead, Bounce, Encoder, LiquidCrystal
│   ├── display/Display.h       # only declares the global LiquidCrystal lcd
│   ├── display/LcdWriter.h     # pure output seam (writeChar/printAt/createChar) behind the covenant + host tests
│   ├── display/DisplayDriver.h # real driver: line diffing, scrolling, CGRAM batching
│   └── hardware/               # pin map + per-input-type readers (all wired in)
├── docs/adr/                   # architecture decision records (see README.md; 0004/0005 = Seed3 decisions)
├── test/                       # host Unity tests (env:native) + support/ wiring stubs
├── .codegraph/                 # generated codegraph index (not source)
├── .omo/                       # session scaffolding (not source)
├── .reports/                   # generated reports (not source)
├── .scratch/                   # scratch notes (not source)
├── .clang-format               # C++11 formatting rules
├── LICENSE / LICENSE.md
└── README.md
```

## WHERE TO LOOK

| Task | Location | Notes |
|------|----------|-------|
| Audio object wiring | src/AudioConnections.h | sgtl5000 codec, I2S, USB audio, `masterMixL/R`, `samplemixL/R`, input amps |
| Entry point | src/main.cpp | `setup()`, `loop()`, `applySettingsToAudio()`, `notifyHardwareParameter()` |
| Master volume taper | src/MasterVolume.h | audio-taper pot position -> `dacVolume()`, applied via `applyMasterVolume()` (main.cpp) |
| Hardware control routing | src/ControlMap.h | `muxDispatch`/`switchDispatch`/`triggerDispatch*`/`cvDispatch`, `applyMenuParameter` |
| Parameter pages | src/menu/MenuCallbacks.cpp | `UI_func_parameter_page`, `UI_menuRefreshHardwareParameter`, `UI_playersList*` (ENC1 player select, "x" marks) |
| Menu tree + input wiring | src/menu/MenuDefinition.h, src/menu/MenuInit.cpp | LCDML ids double as control-map target ids |
| Sample player / clips | src/SamplePlayer.h, src/custom-objects/ | `load_sd_sample`, `loadPlayerPatchSamples`, `WavClipLoader`, `AudioPlayClip` |
| Effects audio | src/EffectsProcessor.h | `applyReverb*`/`applySend`/`applyI2s2*`/`applyUsb*` + init |
| Hardware I/O singleton | lib/NervousSuperMother/NervousSuperMother.h | `init()`, `update()`, `setHandle*()` |
| Input readers | lib/NervousSuperMother/hardware/ | `MuxReader`, `EncoderReader`, `ButtonReader`, `CVReader`, etc. — all wired in |
| Domain language/rules | AGENTS.md (this file) | terminology + project rules (authoritative) |

## CODE MAP

Teensy baseline entries (this branch); the ported pure modules
(`Parameters*`, `MasterVolume`, `UiContext`, `Settings`, `ControlMap`,
`PanAnimator`, `GainSmoother`, `SharedTypes`, `AppState`, `BankManager`)
keep their locations — see BRANCH STATUS for the Daisy-side status of each.

| Symbol | Type | Location | Role |
|--------|------|----------|------|
| setup | fn | src/main.cpp | Arduino entry: codec, SD, settings, control map, audio, LCDML, dispatchers |
| loop | fn | src/main.cpp | MIDI read + `device->update()` + `LCDML.loop()` + peak/loading updates |
| applyMenuParameter | fn | src/ControlMap.h | core parameter application (audio + settings + notify) |
| muxDispatch / cvDispatch | fn | src/ControlMap.h | control-map dispatchers registered in `setup()` |
| load_sd_sample | fn | src/SamplePlayer.h | starts a non-blocking `WavClipLoader` load into EXTMEM |
| loadPlayerPatchSamples | fn | src/SamplePlayer.h | applies a patch's per-player parameters + queues clip loads |
| updateLoadingAnimation | fn | src/SamplePlayer.h | drives the loader, applies patch params on completion |
| updatePanAnimation | fn | src/PanAnimator.h | advances the global auto-pan once per loop() (no-op at speed 0). Ported: the pure `PanAnimator` class (injectable time/RNG) replaces it; the target wrapper lands with the Phase 2 engine |
| initLCDMenu / lcdml_menu_control | fn | src/menu/MenuInit.cpp | LCDML setup + encoder/button callbacks |
| UI_func_* | fn | src/menu/MenuCallbacks.cpp | per-page FUNC_setup/loop/close callbacks |
| renderDisplayOverlay | fn | src/main.cpp | display refresh callback: peak meter + hardware-parameter overlay (every screen) |
| update / readCurrentInput | fn | lib/NervousSuperMother/NervousSuperMother.h | input-clock scanner + per-type dispatch |

## RULES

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
  for it, Enter selects the parameter (then a player list for player-scoped targets) and commits to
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

## CONVENTIONS

- **Build**: PlatformIO (`platformio.ini`), env `teensy41`, framework `arduino`,
  flag `-D TEENSY_OPT_FASTEST`, lib deps `bblanchon/ArduinoJson@^6.21.2` and
  `jomelo/LCDMenuLib2@^2.2.8`, `build_flags = -DUSB_MIDI_AUDIO_SERIAL`.
- **Formatting**: `.clang-format` (LLVM-based, C++11). 2-space indent, no tabs,
  100-column limit, same-line braces, right pointer alignment, case-sensitive
  include sorting. Run `clang-format -i src/ lib/` before merging.
- **Includes**: angle brackets for external/Arduino libs (`<Arduino.h>`,
  `<NervousSuperMother.h>`); quotes for project headers (`"HardwareControls.h"`).
- **Library layout**: `lib/NervousSuperMother/` is a private PlatformIO library;
  `library.json` is its manifest and PlatformIO uses `lib_ldf_mode: deep+`.
- **Naming**: classes PascalCase (`ButtonReader`); functions camelCase with
  French-influenced mixedCase (`updateEncodeursMaxValue`); variables camelCase
  with French suffixes; callback typedefs PascalCase+`Callback`.

## ANTI-PATTERNS (THIS PROJECT)

- **Parameter pages share one callback**: `UI_func_parameter_page`
  (MenuCallbacks.cpp) resolves `paramIdForPage()`/`playerForPage()` from the
  LCDML id (Parameters.h). The Players submenu lists the 10 parameter pages
  directly (page ids are the ParamIds 4-13); no page is bound to a player —
  ENC1 selects the player (0-7, same control as the Samples menu) and every
  page edits that selection, ENC2 editing the value. On those pages SLIDE1
  edits the page's parameter for the selected player (others disabled).
  Adding a player parameter = one table row + one `LCDML_add` line. Do not add
  per-page `UI_func_*` copies or id-range predicates. LCDML display order is
  the registration (ascending id) order, and every id 0..N must stay
  registered — hidden `lcdmlHidden()` entries keep the numbering stable.
- **Screen identity lives in the UI context** (`src/UiContext.h`):
  `inMenu`/`activePageId` and the encoder contract. There is no base-screen
  list: the LCDML tree is the UI, and the home screen is the main menu list
  (there is no separate no-menu screen). Do not reintroduce
  `LCDML.FUNC_getID()` polls outside `UiContext.cpp`, and do not program
  encoder ranges outside `applyEncoderContract()`.
- **Global mutable state**: `appState()` (raw data), `controlMap()`, `banks()`,
  `settings` singletons plus the redraw caches in `display_covenant.h`.
- **Unity-sum mixers**: every summing mixer's input gains sum to 1.0 —
  `MASTER_MIX_PLAYER/I2S2/USB/FX_GAIN` base gains in `src/EffectsProcessor.h`
  (bus volume params scale their base gain) and 0.25 per player on the FX-send
  mixers (`spSendClipMix`, `spSendSdL/R`). The player bus is loudest (0.50)
  because per-player amps are 0..1; `SP_POSTMIX_GAIN` (SamplePlayer.h) shares
  the make-up with that base gain. Exactly ONE connection per destination
  input — a second fails silently and that source is silent (bug history:
  the extra player mix once fed `main_amplifier` ch1, which only has one
  input).
- **Display covenant** (`src/display_covenant.h`): all glyph drawing
  (meter, scrollbar, bars, player number) goes through `LcdWriter` and the
  `GlyphSlot` registry — cols 18-19 and CGRAM 4-7 are the meter, col 0 and
  slots 0-1 the scrollbar (its selected-line cell is bracketed, see
  `drawLeftScrollbar`), slots 2-3 the bars (slot 2 shared with the inverted
  player number). Host-tested in `test/test_display_covenant`. Menus still
  write text directly to `lcd`; `DisplayDriver`'s buffered path is unused
  today (no separate home screen).
- **No bounds checks**: handlers trust `inputIndex`; out-of-range prints a
  Serial warning only.
- **No play indicator**: the home screen does not mark playing clips (user
  decision). Hardware parameter moves ARE echoed on every screen — 3-char
  label and value sharing cols 14-16 (row 0 / row 1, aligned;
  `renderDisplayOverlay` + `display_covenant.h`, padding/trimming to 3 chars),
  leaving the player number (col 17 row 1) and peak meter (cols 18-19)
  untouched. The overlay blanks out 2s after the last hardware move
  (`HW_PARAM_OVERLAY_MS`); on a parameter page the page then redraws its own
  bar + value label.
- **Host tests exist for the pure modules**: `pio test -e native` runs Unity
  tests for the parameter table, formatters, conversions and page maps
  (`test/test_parameters/`), the UI-context contract (`test/test_ui_context`),
  the display covenant (`test/test_display_covenant`), the master-volume taper
  (`test/test_master_volume`) and the menu editor encoder
  (`test/test_menu_editor_encoder`). Target-only wiring (audio/settings/LCD)
  is not host-testable; `test/support/param_wiring_stubs.h` satisfies the
  table's fn pointers on the host.
- **EEPROM layout is load-bearing**: `AppSettings` (addr 0) and `ControlMap`
  (addr 512) are persisted verbatim. Do not reorder/resize fields; the
  `reservedPanLegacy` bytes in `AppSettings` exist to keep the layout stable.
  New fields are APPENDED with a `load()` migration bumping the version
  (settings is at v6 — the auto-pan `panSpeed`/`panMode` pair; the control
  map is at v3 — POT1 -> auto-pan speed, SW1 -> auto-pan mode).

## UNIQUE STYLES

- **One unified handler set**: there is no mode toggle; mux/switch/trigger/CV
  dispatchers are registered once in `setup()` and read the active control map
  at call time. A menu page with a slider map overrides SLIDE1-10 while open;
  the open page id is stored in the UI context at menu transitions. ENC1 owns
  the player number everywhere it is selectable (the Samples menu, the Players
  pages, the Players list): turn picks, press locks/inverts. The firmware
  boots straight into the Players menu (`openMenu(3)` in `setup()`).
- **Auto-pan is one global animation**: `PanAnimator.h::updatePanAnimation()`
  runs once per `loop()` (main.cpp) and writes pan mixer gains through
  `setPlayerPanGains()` only — the stored per-player `Pan` setting stays the
  animation's center and is restored when Speed returns to 0 (off). Spatial
  mode sweeps a shared sine with a per-player phase offset (i * PI/4);
  random mode re-picks per player on an interval mapped from the speed
  (4 s .. 150 ms). Two pages, Effects > Auto Pan (ids 146-148, the page ids
  ARE PARAM_PAN_SPEED/PARAM_PAN_MODE), each carrying the other on its next
  slider; POT1 (speed) and SW1 (mode) are factory-mapped (control map v3).
- **Type-tag dispatch**: inputs reach `NervousSuperMother::init()` as a
  `controls[]` array of tags (0=switch … 6=volume); the scanner iterates and
  dispatches by tag to the per-type readers.
- **EXTMEM clips**: `WavClipLoader` reads WAV from SD, resamples in software,
  and writes EXTMEM directly. Players 0-3 play EXTMEM clips; players 4-7 stream
  WAV from SD (`playsdwavs`).

## COMMANDS

```bash
# Daisy Seed3 firmware (this branch)
git submodule update --init --recursive  # first checkout only (nested submodules!)
make                     # build (libDaisy/DaisySP compiled on first run) — always OK
make program-dfu         # flash app via Daisy bootloader — ASK THE USER first
make program-boot        # flash the Daisy bootloader itself — ASK THE USER first
make clean / clean-all   # remove build artifacts (app / app+libs)

# Host tests + formatting (both branches)
pio test -e native       # host unit tests for the pure modules
clang-format -i src/ lib/  # format

# Teensy firmware: NOT on this branch — use NervousSuperSamplerRemastered
# (pio run / pio run -t upload there; never upload automatically).
```

## NOTES

- **Seed3 bring-up facts** (verified from libDaisy v9.0.0 source + schematic
  review): `DaisySeed::Init()` auto-detects the Seed3 (`BoardVersion::
  DAISY_SEED_3`, TAC5242 codec); audio defaults to 48 kHz / 48-sample blocks
  and libDaisy exposes **no 44.1 kHz** (ADR-0005); SDMMC uses libDaisy's
  fixed pins (matches the module); the SSD130x I²C driver defaults to I2C1
  PB8/PB9 @ 0x3C — exactly the module's OLED wiring; `MidiUartHandler`
  defaults to D14/USART1 RX — the module's DIN IN. The QSPI driver refuses
  writes while executing from QSPI, hence `BOOT_SRAM` (ADR-0004).
- **Bring-up program** `src/bringup/main.cpp` is destructive to the QSPI
  settings sector (round-trip test) — bring-up only, replace with the real
  engine main in Phase 2.
- The per-type readers in `lib/NervousSuperMother/hardware/` are the actual
  input implementation (wired into `NervousSuperMother::readCurrentInput()`);
  there is no second inline dispatch to keep in sync. They own their arrays
  and free them in their destructors.
- `EncoderReader` quantizes to 4 detents: `setMaxValue`/`setValue` multiply by
  4 and callbacks receive `abs(raw)/4`. Any UI code that programs encoder
  ranges must respect this encoding.
- `display/Display.h` only declares the global `LiquidCrystal lcd`.
  `DisplayDriver.h` is the real driver (batching, scrolling, line diffing);
  its buffered path is unused today. `display/LcdWriter.h` is
  the output seam used by the covenant helpers and their host tests.
- The custom freeverb implementation contains TODOs for moving a data table to
  a separate file and scaling room-size/damping parameter ranges.
- EXTMEM clips: 4 clips × 7600 samples × 256 B ≈ 7.5 MB (within 8 MB PSRAM);
  banks are directories under `/SAMPLES/` on the SD card.
- `.codegraph/`, `.omo/`, `.reports/`, `.scratch/`, `.vscode/` are working
  artifacts (index/session/edit config) — not firmware source.
