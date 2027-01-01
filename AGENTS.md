# PROJECT KNOWLEDGE BASE

> Firmware knowledge base for agents. This file is the repository's single
> agent instruction file: it holds the domain language, system rules, structure,
> entry points, conventions, and gotchas for the NervousSuperGirl firmware
> (Daisy Seed3 Eurorack module). The repo keeps its original name
> (`NervousSuperMother`, the Teensy 4.1 platform it was ported from); the
> Teensy firmware itself lives on the `NervousSuperSamplerRemastered` branch
> and is NOT built or tested here.

## BRANCH STATUS — NervousSuperGirl (Daisy Seed3; software phases complete)

This branch (`NervousSuperGirl`, based on `NervousSuperSamplerRemastered` @
`7b25724`) carries the firmware for the **NervousSuperGirl** Eurorack module
built around the **Daisy Seed3** (STM32H750 @480MHz, 64MB SDRAM, 8MB QSPI
flash, TAC5242 codec, 128×64 I²C OLED, USB-C). Plan:
`~/.opencode/plan/nervoussupergirl-daisy-plan.md`; hardware facts verified
from the schematic review (`~/Downloads/NervousSuperGirl/daisy_version/`).

- **Build**: the firmware builds with the **Daisy toolchain** — root
  `Makefile` + `lib/libDaisy` (v9.0.0) + `lib/DaisySP` (V1.0.0) submodules,
  `APP_TYPE = BOOT_SRAM`. First checkout:
  `git submodule update --init --recursive` (libDaisy carries CMSIS/HAL/USB
  as nested submodules). PlatformIO is **host-tests-only**
  (`pio test -e native`).
- **Toolchain**: a system `arm-none-eabi-gcc` is used when on PATH; the
  Makefile falls back to the PlatformIO-bundled one
  (`~/.platformio/packages/toolchain-gccarmnoneeabi-teensy/bin`).
- **Hardware layer**: `lib/NervousSuperGirl/` (Seed3) is the only hardware
  library. The Teensy-era tree (`lib/NervousSuperMother/`, the T41 `src/`
  files, LCDML menu layer, custom audio objects) was **removed** after the
  phases completed — it lives on `NervousSuperSamplerRemastered` and in this
  branch's git history.
- **Settled decisions**: ADR-0004 (persistence = one 64 KiB QSPI sector at
  offset 0x100000, two 4 KiB slots, magic+version+seq+CRC32, via
  `src/PersistentStore.h` / `src/PersistentStoreQspi.h`), ADR-0005 (engine
  runs **48 kHz** — libDaisy v9 exposes no 44.1 kHz; SD stream players get
  the resampler fallback). DaisySP V1.0.0 has no Freeverb — the project's
  own freeverb DSP core was ported to `src/audio/FreeverbStereo.h` (audio
  parity kept). ADR-0001/0002/0003 (parameter table, UI context, display
  covenant) predate the port and their decisions still shape this code.
- **USB (v1)**: the module's USB-C is PB14/PB15 = USB_OTG_HS (libDaisy
  `FS_EXTERNAL`); the console logs through `Logger<LOGGER_EXTERNAL>` (the
  `Console` alias in `src/main.cpp` + `src/bringup/main.cpp` —
  `DaisySeed`'s own logger targets OTG_FS PA11/PA12, which the module does
  not route). libDaisy's ST USB stack is **single-class** (`usbd_mode` =
  CDC *xor* USB-MIDI), so v1 USB = CDC console only + DIN MIDI; USB MIDI +
  UAC ride the Phase 6 TinyUSB composite, gated on module bring-up.
- **Phase status**: Phases 0–5 (software side) complete — 150/150 native
  tests green, app + bring-up binaries build (DTCMRAM ~71 %, SDRAM ~12 %).
  Phase 5 hardware items are pending the physical module (CV calibration,
  mux settling, encoder detents, master-taper feel, SDMMC tuning, OLED
  pin-order/pull-up verify, CPU/latency budget). Phase 6 (TinyUSB composite)
  is gated on bring-up.
- **Bring-up**: `src/bringup/main.cpp` is the Phase 0 acceptance program
  (Seed3 detect, 48 kHz loopback, SDMMC mount + /SAMPLES listing, OLED hello
  on I2C1 PB8/PB9, DIN MIDI on D14, QSPI store round-trip — DESTRUCTIVE to
  the settings sector). It has not been run on hardware yet.
- **Phase history** (details in the plan file + git log): Phase 1 pure-module
  ports (Settings v7 + CV-mode fields, GainSmoother, PanAnimator, BankManager
  on FatFS, ControlMap v4 = 14-entry Seed3 inventory); Phase 2 audio engine
  (`src/audio/`); Phase 3 hardware I/O (`lib/NervousSuperGirl/` +
  `ControlMapDispatch.h`, bank table in SDRAM); Phase 4 OLED UI (`src/ui/`);
  Phase 5 integration (patch byte-stream round-trip, persistence
  round-trip on the real structs).

## OVERVIEW

NervousSuperGirl is Daisy Seed3 Eurorack firmware built with libDaisy +
DaisySP (Makefile) and a custom UI layer. The hardware provides 4 pots +
4 sliders (one CD4052B mux), 4 CV inputs (configurable per jack as
continuous CV or trigger), a master volume pot, 2 rotary encoders with
push-switches, the onboard stereo codec, DIN MIDI IN (+ hardware THRU),
USB-C, a microSD card, and a 128×64 I²C OLED.

The `NervousSuperGirl` singleton owns hardware I/O scheduling (mux scan with
settle time, per-type input readers) at ~1 kHz. The UI is a custom menu
engine over the OLED (no LCDMenuLib2 on this branch): the module boots
straight into the Players screen, which carries the peak meter, player
number, and hardware-parameter overlay. Every hardware control except the
master volume is routed through the persisted control map, and sample-player
audio and the effects chain are both always active.

## DOMAIN LANGUAGE

**NervousSuperGirl**:
The Eurorack module itself (Daisy Seed3 based). In code, the singleton
instance of the `NervousSuperGirl` class (`lib/NervousSuperGirl/`) manages
all hardware I/O. The repo name `NervousSuperMother` and the term
"NervousSuperMother" refer to the original Teensy 4.1 platform this was
ported from — historical only on this branch.
_Avoid_: motherboard (ambiguous with the physical PCB), device

**SamplePlayer mode**:
The sample-player domain: encoders, sliders, pots, CVs, switches, and
triggers control sample playback, loop points, speed, and volume for up to
8 sample players. (Historical name; there is no longer a separate UI mode.)
_Avoid_: sample-player mode, SP mode

**Effects mode**:
The effects domain: the stereo effects chain (reverb, sends, input gains)
fed from the line input, USB input, and sample-player send. (Historical
name; there is no longer a separate UI mode.)
_Avoid_: FX mode, effects mode

**Clip**:
A recorded audio sample held in SDRAM. Loaded from a WAV file on the SD
card by `ClipLoader` (WAV→SDRAM with software resample + DC block).
_Avoid_: sample (conflicts with SD card files)

**Bank**:
A directory on the SD card containing WAV files. Each bank maps to up to 8
player slots; `editableBank[i]` holds the full path for player slot `i`.
The bank table lives in SDRAM (`.sdram_bss`, ~97 KB).
_Avoid_: folder, directory (general filesystem terms)

**Mixer**:
An audio routing node that combines multiple sources into one output. On
the T41 these were AudioMixer4 objects; on the Seed3 the buses are plain
float gains in the `AudioEngine` callback (`src/audio/GainIds.h` owns the
constants). Rule: a bus's input gains sum to 1.0 (unity-sum — the player
bus is loudest at 0.50 because per-player amps are 0..1; line 0.20, FX
0.15, USB reserved-but-inert until Phase 6); exceeding unity is the user's
choice.
_Avoid_: bus, channel strip

**SDRAM**:
The Seed3's 64 MB external SDRAM — the clip buffers (4 × ~22 s int16,
~7.8 MB total), the reverb delay lines, and the bank table. (The T41
equivalent was EXTMEM/PSRAM; "EXTMEM" is a legacy term on this branch.)
_Avoid_: external RAM, PSRAM

**Input slot**:
One entry in the `controls` array passed to `NervousSuperGirl::init()`.
Each slot is tagged with an input type (pot, slider, CV, volume, encoder)
and a sub-index within that type's storage arrays.
_Avoid_: input, control (too generic)

**Parameter**:
A user-controllable value with exactly one owner, one range and one
formatting, reachable from menu pages, hardware controls via the control
map, and patches. Defined as one row of the parameter table
(`src/Parameters.h`); ids are frozen because the control map and patches
persist them (the frozen block 0-144 is never renumbered; new parameters
take fresh ids past 148 — the auto-pan pair is 147-148).
_Avoid_: menu function id (implementation detail), target (control-map
storage)

**Screen**:
The current display surface: a menu page (submenu, list or open parameter
page) or the home screen. Each Screen has one control contract — what each
encoder does and which slider map applies — owned by the menu engine
(`src/ui/MenuEngine`) with the frozen derivation in `src/UiContext.h`.
_Avoid_: mode (there are no modes), UI state (too generic)

**Home screen**:
The screen shown with no menu page open (the menu tree itself; the firmware
boots into the Players list). It carries no navigable content beyond the
list: just the always-on peak meter, the selected player number, and the
hardware-parameter overlay.
_Avoid_: idle screen, base screen

**Auto-pan**:
The one global pan animation (`src/PanAnimator.h`): a Speed page (sweep
rate in Hz, 0 = off) and a Mode page (SPA spatial / RND random) under the
Effects menu, applied across all 8 players at once — not a per-player
parameter. Spatial sweeps a shared sine with a per-player phase offset;
random re-picks each player on an interval mapped from the speed. It writes
the pan mixer gains only: each player's stored Pan stays the animation's
center and is restored when the animation stops. POT1 and SW1-equivalent
(encoder switch) are factory-mapped to Speed and Mode (control map v4).
_Avoid_: LFO (there is no user-facing LFO control), auto-panner

## STRUCTURE

```
{root}/
├── Makefile                    # Daisy Seed3 firmware build (BOOT_SRAM; libDaisy+DaisySP)
├── platformio.ini              # host tests only ([env:native])
├── src/                        # firmware
│   ├── main.cpp                # entry: engine + persistence + panel + MIDI + OLED menu wiring
│   ├── bringup/main.cpp        # Phase 0 acceptance program (not in the default build)
│   ├── audio/                  # Phase 2 engine
│   │   ├── AudioEngine.{h,cpp}     # callback: players → pan/gain → buses → FX → master → peak
│   │   ├── AudioPlayClip.h + ClipPlayerCore.h   # SDRAM clip players (seqlock + SPSC ring)
│   │   ├── SdStreamPlayer.h + StreamResampler.h # WavPlayer streams + 44.1→48 ratio
│   │   ├── ClipLoader.h + ClipLoaderCore.h      # WAV→SDRAM non-blocking loader
│   │   ├── FreeverbStereo.h      # ported freeverb DSP core (delay lines in SDRAM)
│   │   ├── GainIds.h             # unity-sum bus gain constants + reverb ranges
│   │   ├── PeakMeter.h, DcBlocker.h
│   ├── ui/                     # Phase 4 UI layer
│   │   ├── OledCanvas.h          # 128×64 framebuffer in the SSD1306 GDRAM layout
│   │   ├── OledCovenant.h        # pixel layout covenant (meter/player box/scrollbar/overlay)
│   │   ├── OledFontData.cpp      # font data (host + target)
│   │   ├── OledTarget.{h,cpp}    # I2C1 @0x3C, SSD1306 init, frame-diff → DMA flush
│   │   ├── MenuTree.{h,cpp}      # menu structure (fresh ids ≥150; pages keep ParamIds)
│   │   ├── MenuEngine.{h,cpp}    # pure navigation state machine (screen stack, cursor)
│   │   ├── MenuScreens.{h,cpp}   # every screen's rendering/behavior + engine hooks
│   │   ├── ClipLoadController.{h,cpp}  # SD→SDRAM loads + the patch chain
│   │   ├── PatchStore.{h,cpp} + PatchStoreCore.h  # /PATCHES/ IO (T41 byte stream)
│   ├── PersistentStore.h       # pure: QSPI store framing (magic+version+seq+CRC32)
│   ├── PersistentStoreQspi.h   # target-only: PersistentStore over daisy::QSPIHandle
│   ├── Parameters.h            # pure parameter model: ParamId, ParamDef, page maps
│   ├── ParametersFormat.cpp    # pure: kParams table, formatters, conversions
│   ├── Parameters.cpp          # target wiring: per-param read/write, paramApply
│   ├── Settings.h/.cpp         # AppSettings v7 (cvMode/cvThresholdMv) + migration
│   ├── ControlMap.h/.cpp       # persisted control map v4 (14 entries, QSPI)
│   ├── ControlMapDispatch.h    # mux/CV/encoder-switch dispatchers over the engine
│   ├── BankManager.h           # SD bank listing on libDaisy FatFS (table in SDRAM)
│   ├── SharedTypes.h           # shared POD types (NB_PLAYERS, dirs, patch data)
│   ├── AppState.h              # appState() singleton (raw data: indices, loaders)
│   ├── UiContext.h             # pure: screen identity + encoder contract (ui())
│   ├── MasterVolume.h          # pure: master-volume audio taper
│   ├── GainSmoother.h          # anti-zipper float ramps (shared table)
│   ├── PanAnimator.h           # pure: global auto-pan state (injectable time/RNG)
│   ├── EncoderCore.h           # pure: 4-detent encoder quantization + switch timing
│   ├── CvTriggerCore.h         # pure: CV/trigger threshold + hysteresis + debounce
├── lib/NervousSuperGirl/       # Seed3 hardware layer (facade + readers + PinMap)
│   ├── NervousSuperGirl.{h,cpp}  # singleton: init() + 1 kHz update() + setHandle* seams
│   ├── PinMap.h                # verified Seed3 pin map (facts.md)
│   ├── MuxReader.h             # CD4052B A/B select + 1 ms settle (pots/sliders)
│   ├── CVReader.h              # continuous CV or trigger role per settings
│   ├── VolumeReader.h          # master volume EMA
│   ├── EncoderReader.h         # GPIO quadrature + EncoderCore + switch timing
│   └── InputTypes.h            # input tags + handler typedefs
├── lib/libDaisy/               # submodule, pinned v9.0.0 (nested CMSIS/HAL/USB)
├── lib/DaisySP/                # submodule, pinned V1.0.0 (no Freeverb — see above)
├── docs/adr/                   # architecture decision records (0001-0005)
├── test/                       # host Unity tests (env:native) + support/ wiring stubs
└── .clang-format               # C++11 formatting rules
```

## WHERE TO LOOK

| Task | Location | Notes |
|------|----------|-------|
| Audio engine / callback | src/audio/AudioEngine.{h,cpp} | players → buses → FX → master → peak |
| Bus gain constants | src/audio/GainIds.h | unity-sum gains, reverb ranges |
| Clip players | src/audio/AudioPlayClip.h | seqlock + SPSC command ring |
| SD stream players | src/audio/SdStreamPlayer.h | WavPlayer + resample ratio |
| Clip loading | src/audio/ClipLoader.h, src/ui/ClipLoadController.cpp | loader + patch chain |
| Reverb | src/audio/FreeverbStereo.h | ported DSP core, SDRAM delay lines |
| Entry point | src/main.cpp | `main()`, `Console`, `notifyHardwareParameter` |
| Hardware I/O singleton | lib/NervousSuperGirl/NervousSuperGirl.{h,cpp} | `init()`, `update()`, `setHandle*()` |
| Input readers | lib/NervousSuperGirl/ | `MuxReader`, `CVReader`, `VolumeReader`, `EncoderReader` |
| Hardware control routing | src/ControlMap.h, src/ControlMapDispatch.h | dispatchers + map persistence |
| Parameter table | src/Parameters.h, src/ParametersFormat.cpp | wiring in src/Parameters.cpp |
| Menu structure | src/ui/MenuTree.{h,cpp} | ids: structural ≥150, pages = ParamIds |
| Menu navigation | src/ui/MenuEngine.{h,cpp} | pure state machine |
| Screen rendering | src/ui/MenuScreens.{h,cpp} | lists, pages, editors, browser |
| Display covenant | src/ui/OledCovenant.h | meter/player box/scrollbar/overlay rules |
| OLED driver | src/ui/OledTarget.{h,cpp} | I2C1 DMA flush |
| Patches | src/ui/PatchStore.{h,cpp}, PatchStoreCore.h | /PATCHES/, T41 byte stream |
| Settings / persistence | src/Settings.{h,cpp}, src/PersistentStore*.h | QSPI slots, migration |
| Master volume | src/MasterVolume.h | taper; applied via `applyMasterVolume` (main.cpp) |
| Domain language/rules | AGENTS.md (this file) | terminology + project rules (authoritative) |

## CODE MAP

| Symbol | Type | Location | Role |
|--------|------|----------|------|
| main | fn | src/main.cpp | entry: hw.Init, QSPI stores, engine, panel, MIDI, SD, control loop |
| Console | alias | src/main.cpp | `Logger<LOGGER_EXTERNAL>` — the module's USB-C port (OTG_HS) |
| AudioCallback | fn | src/audio/AudioEngine.cpp | DMA audio callback (players → FX → master → peak) |
| notifyHardwareParameter | fn | src/main.cpp | hardware-param overlay latch + open-page sync |
| applyMasterVolume | fn | src/main.cpp | VOL pot → engine gain + debounced settings save |
| muxDispatch / cvDispatch / cvGateDispatch | fn | src/ControlMapDispatch.h | control-map dispatchers registered in `main()` |
| menuScreensTick / menuScreensRender | fn | src/ui/MenuScreens.cpp | 1 kHz menu tick / ~33 ms render |
| OledTarget::render / pump | fn | src/ui/OledTarget.cpp | frame diff → dirty-page DMA flush |
| ClipLoadController::tick | fn | src/ui/ClipLoadController.cpp | non-blocking clip loads + patch chain |
| NervousSuperGirl::update | fn | lib/NervousSuperGirl/NervousSuperGirl.cpp | ~1 kHz input scanner (mux/CV/vol/encoders) |
| settings.load / save | fn | src/Settings.cpp | AppSettings v7 over QSPI (ADR-0004) |

## RULES

- **One unified handler set.** All hardware controls (8 mux channels, 4 CVs,
  encoder switches) are routed through the persisted control-map dispatchers
  registered in `main()`. The menu owns encoder rotary + switch presses; a
  mapped encoder-switch target fires only when the menu does not consume the
  press (`uiEncoderPress`). There is no mode toggle. Sample-player audio and
  the effects chain are active simultaneously.
- **Clips live in SDRAM.** Players 0-3 play SDRAM clips (`AudioPlayClip`);
  players 4-7 stream WAV files from SD (`SdStreamPlayer` on libDaisy
  `WavPlayer`, play/stop only — matches the T41). `ClipLoader` resamples at
  load time; the stream path resamples 44.1→48 kHz at playback (ADR-0005).
  Same `/SAMPLES/<bank>/` layout → **T41 SD cards and patches stay
  interchangeable**.
- **Control map.** Every hardware control (4 pots + 4 sliders + 4 CVs + 2
  encoder switches = 14 entries) is assigned a target parameter + optional
  player in a map persisted to its own QSPI sector — `src/ControlMap.h`
  (version 4; the T41 EEPROM map does not carry over — different hardware).
  VOL stays dedicated to master volume. Dispatchers read the active map at
  call time; while a menu page with a slider map is open, sliders follow the
  page map. Sliders/pots take continuous/boolean params, encoder switches
  take action/boolean targets, CVs take everything (or trigger edges per the
  CV's configured role). The Control Map menu holds an Overview + the
  per-control editor (select control → list of valid params → commit).
- **CV roles.** Each CV jack is persisted as `CV` (continuous modulation)
  or `Trigger` (threshold edges with hysteresis + debounce, `CvTriggerCore`)
  — settings v7 fields `cvMode[4]`/`cvThresholdMv[4]`; edited in the Inputs
  menu's CV Mode page. Threshold math: idle reads ~2.2 V at the jack,
  +5 V gate ~0.55 V, +12 V clips ~0 V.
- **Display covenant (128×64 pixels).** `src/ui/OledCovenant.h` owns the
  layout: meter zone x118..127 (L/R bars, bottom-up), player box x100..117
  y0..9 where spinner > OK tick > X flash > number take turns, scrollbar
  x0..3 with a bracketed selection cell (caps at the glyph top/bottom of the
  selected line), hardware-param overlay footer-right (2 s window, re-armed
  on every hardware move), value/pan bars, boot reveal animation.
  `OledCanvas` is the SSD1306-GDRAM-layout framebuffer (blit = memcpy);
  `OledTarget` flushes dirty pages by DMA so the 1 kHz loop never blocks.
  Host-tested in `test/test_display_covenant` + `test/test_oled_canvas`.
- **Lists: scrollbar on the left, selection = uppercase.** Every list draws
  the covenant scrollbar at x0..3 and shows the selected row in uppercase.
- **Players = one parameter list, ENC1 picks the player.** The Players
  screen lists the parameter pages directly (page ids are the ParamIds
  4-13). ENC1 selects the player number — turn picks 0-7, press
  locks/unlocks; ENC2 edits the open page value / navigates the list. The
  clip-only parameters (Speed, Loop*, Sample*) exist only for the SDRAM
  players 0-3: the list marks them "x" for the SD players 4-7 and Enter on
  a marked row flashes "X" instead of opening the page.
- **Auto-pan is global, not per-player.** The Auto Pan pages (Effects menu,
  page ids 147 Speed / 148 Mode — global params, so ENC1 has no player to
  pick there) drive `PanAnimator`, which writes the pan mixer gains for all
  8 players at once; the per-player Pan page (id 5) edits the stored pan,
  which is the animation's center and is restored when Speed returns to 0
  (off). POT1 is factory-mapped to Speed (control map v4). The pot moves
  continuously, so the speed save is debounced like master volume
  (`requestSettingsSave` in main.cpp).
- **No play indicator**: the UI does not mark playing clips (user decision).
  Hardware parameter moves ARE echoed on every screen via the covenant
  overlay (3-char label + value), which blanks 2 s after the last move.

## CONVENTIONS

- **Build**: Daisy toolchain Makefile (`make`; first run builds libDaisy/
  DaisySP). `make program-dfu` flashes via the Daisy bootloader — **ASK THE
  USER first**. PlatformIO is host-tests-only (`pio test -e native`).
- **Formatting**: `.clang-format` (LLVM-based, C++11). 2-space indent, no
  tabs, 100-column limit. Run `clang-format -i src/ lib/` before merging
  (note: clang-format is not installed on every dev machine).
- **Includes**: angle brackets for libDaisy/libDaisySP (`<daisy_seed.h>`);
  quotes for project headers (`"AudioEngine.h"`).
- **Naming**: classes PascalCase (`EncoderReader`); functions camelCase with
  French-influenced mixedCase (`updateEncodeursMaxValue`); variables
  camelCase; callback typedefs PascalCase+`Callback`.
- **Parameter ids are frozen** (control map + patches persist them); new
  parameters take fresh ids past 148. Menu structure ids start at 150.
- **Persistence layout is load-bearing**: `AppSettings` (v7) and
  `ControlMap` (v4) are pinned to 4 KiB QSPI slots by static asserts; do not
  reorder/resize fields. New fields are APPENDED with a version bump +
  `settingsMigrate()` chain step.

## ANTI-PATTERNS (THIS PROJECT)

- **One parameter-page renderer**: `src/ui/MenuScreens.cpp` renders every
  parameter page from the table (page id → ParamId → row). Do not add
  per-page render/apply copies or id-range predicates. Adding a player
  parameter = one table row + one MenuTree entry.
- **Screen identity is split**: `MenuEngine` owns navigation state (screen
  stack, cursor, scroll window); `src/UiContext.h` owns the frozen encoder-
  contract derivation + player lock. Do not program encoder ranges outside
  the contract derivation, and do not poll menu state outside the engine.
- **Global mutable state**: `appState()`, `ui()`, `banks()`, `settings`,
  `controlMap` singletons plus the covenant redraw caches.
- **Unity-sum buses**: the summing bus gains in `GainIds.h`/`AudioEngine`
  sum to 1.0 (0.50 player / 0.20 line / 0.15 FX; USB inert until Phase 6);
  bus volume params scale their base gain. Exactly ONE source per bus input.
- **Display**: all glyph drawing goes through `OledCanvas` +
  `OledCovenant` helpers — never poke the framebuffer or the OLED target
  directly from screen code.
- **Thread safety**: the audio callback is DMA/ISR context — clip-pointer
  swaps go through the seqlock + SPSC ring (`AudioPlayClip`), gains are
  plain aligned float stores. Do not add `__disable_irq`-style blocking.
- **No bounds checks**: handlers trust input indices; out-of-range prints a
  warning only.
- **Host tests exist for the pure modules**: `pio test -e native` runs Unity
  tests for the parameter table, formatters, conversions, page maps, UI
  context, persistent-store framing, settings migration, control map, CV
  trigger, encoder core, gain smoother, pan animator, master volume, menu
  engine, OLED canvas, display covenant, patch store. Target-only wiring
  (audio/OLED/SD/QSPI) is not host-testable;
  `test/support/param_wiring_stubs.h` satisfies the table's fn pointers on
  the host.

## UNIQUE STYLES

- **One unified handler set**: there is no mode toggle; mux/CV/switch
  dispatchers are registered once in `main()` and read the active control
  map at call time. A menu page with a slider map overrides the sliders
  while open. ENC1 owns the player number everywhere it is selectable.
- **Auto-pan is one global animation**: `PanAnimator` advances once per
  control tick and writes pan gains for all 8 players; spatial mode sweeps
  a shared sine with a per-player phase offset, random mode re-picks per
  player on a speed-mapped interval.
- **Type-tag dispatch**: inputs reach `NervousSuperGirl::init()` as tagged
  slots; the ~1 kHz scanner iterates and dispatches by tag to the per-type
  readers, which fire the registered handlers.
- **SDRAM clips + SD streaming**: players 0-3 play resampled SDRAM clips;
  players 4-7 stream WAV from SD. Clip swaps are seqlock-protected; loader
  progress is a non-blocking state machine (spinner, OK-flash, patch chain).
- **Patches are T41-byte-identical**: `PatchStoreCore` reproduces the T41
  line format exactly (pinned by `test_patch_store`), so SD cards from the
  Teensy hardware load unchanged.

## COMMANDS

```bash
# Daisy Seed3 firmware (this branch)
git submodule update --init --recursive  # first checkout only (nested submodules!)
make                     # build (libDaisy/DaisySP compiled on first run) — always OK
make program-dfu         # flash app via Daisy bootloader — ASK THE USER first
make program-boot        # flash the Daisy bootloader itself — ASK THE USER first
make clean / clean-all   # remove build artifacts (app / app+libs)

# Host tests + formatting
pio test -e native       # host unit tests for the pure modules
clang-format -i src/ lib/  # format

# Teensy firmware: NOT on this branch — use NervousSuperSamplerRemastered.
```

## NOTES

- **Seed3 bring-up facts** (verified from libDaisy v9.0.0 source + schematic
  review): `DaisySeed::Init()` auto-detects the Seed3 (`BoardVersion::
  DAISY_SEED_3`, TAC5242 codec); audio defaults to 48 kHz / 48-sample blocks
  and libDaisy exposes **no 44.1 kHz** (ADR-0005); SDMMC uses libDaisy's
  fixed pins (matches the module); the SSD130x I²C driver defaults to I2C1
  PB8/PB9 @ 0x3C — exactly the module's OLED wiring; `MidiUartHandler`
  defaults to D14/USART1 RX — the module's DIN IN; the module's **USB-C is
  PB14/PB15 = OTG_HS** (libDaisy `FS_EXTERNAL`) — OTG_FS (PA11/PA12) is not
  routed, so the console must use `Logger<LOGGER_EXTERNAL>` (the `Console`
  alias). The QSPI driver refuses writes while executing from QSPI, hence
  `BOOT_SRAM` (ADR-0004).
- **Bring-up program** `src/bringup/main.cpp` is destructive to the QSPI
  settings sector (round-trip test) — bring-up only. Build it with
  `make CPP_SOURCES="src/bringup/main.cpp"` (it is not in the default
  source list).
- The per-type readers in `lib/NervousSuperGirl/` are the actual input
  implementation; the facade's `update()` is the only scanner.
- `EncoderReader` quantizes to 4 detents: `updateEncodeursMaxValue`/
  `updateEncodeursValue` contract as on the T41 (callbacks receive
  `abs(raw)/4`). Any UI code that programs encoder ranges must respect this
  encoding (pure logic in `EncoderCore.h`).
- The MuxReader drives the CD4052B selects manually with a 1 ms settle —
  libDaisy's built-in mux cycling has no settle time and crosstalks on the
  10 nF wiper RCs. Do not switch to it.
- SDRAM clips: 4 buffers at the Teensy parity cap (`kClipMaxSamples`,
  ~22 s each, ~7.8 MB total); the bank table (~97 KB) also lives in SDRAM
  with explicit `banksInitSdram()` (startup does not zero `.sdram_bss`).
- The freeverb DSP core (`src/audio/FreeverbStereo.h`) is the project's own
  port (T41 `effect_freeverbf`), not DaisySP — DaisySP V1.0.0 ships no
  Freeverb. Delay lines live in SDRAM.
- `.codegraph/`, `.omo/`, `.reports/`, `.scratch/`, `.vscode/` are working
  artifacts (index/session/edit config) — not firmware source, not tracked.