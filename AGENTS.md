# PROJECT KNOWLEDGE BASE

> Firmware knowledge base for agents. The authoritative domain language and
> rules are in `CONTEXT.md` (read it first); this file adds structure, entry
> points, conventions, and gotchas. This is the repository's single agent
> instruction file.

## OVERVIEW

NervousSuperMother is Teensy 4.1 Eurorack firmware built with Arduino and
PlatformIO, with an optional SuperDaddyBoard add-on. The `NervousSuperMother`
singleton owns hardware I/O scheduling (mux scan, per-type input readers) and
the LCD driver. The UI is one unified LCDMenuLib2 menu with parameter pages;
there is no mode toggle. It boots straight into the Players list, which IS the
home screen (peak meter, player number, hardware-parameter overlay; no
navigable content beyond the list) — the ENC2_SW long press returns to it from
anywhere. Every hardware control is routed through
the persisted control map (`src/ControlMap.h`), and sample-player audio and
the effects chain are both always active. Read `CONTEXT.md` first for
authoritative domain language and system rules.

## STRUCTURE
```
{root}/
├── platformio.ini              # build: env:teensy41, ArduinoJson, LCDMenuLib2, USB_MIDI_AUDIO_SERIAL
├── src/                        # firmware: entry, sample player, effects, audio wiring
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
├── lib/NervousSuperMother/     # private PlatformIO library (deep+ LDF)
│   ├── NervousSuperMother.h    # singleton facade (~289 lines): input clock + reader/display forwarding
│   ├── library.json            # library manifest; deps: ResponsiveAnalogRead, Bounce, Encoder, LiquidCrystal
│   ├── display/Display.h       # only declares the global LiquidCrystal lcd
│   ├── display/LcdWriter.h     # pure output seam (writeChar/printAt/createChar) behind the covenant + host tests
│   ├── display/DisplayDriver.h # real driver: line diffing, scrolling, CGRAM batching
│   └── hardware/               # pin map + per-input-type readers (all wired in)
├── docs/adr/                   # architecture decision records (see README.md)
├── test/                       # host Unity tests (env:native) + support/ wiring stubs
├── .codegraph/                 # generated codegraph index (not source)
├── .omo/                       # session scaffolding (not source)
├── .reports/                   # generated reports (not source)
├── .scratch/                   # scratch notes (not source)
├── .clang-format               # C++11 formatting rules
├── CONTEXT.md                  # domain language & rules (keep current)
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
| Domain language/rules | CONTEXT.md | terminology + project rules (authoritative) |

## CODE MAP
| Symbol | Type | Location | Role |
|--------|------|----------|------|
| setup | fn | src/main.cpp | Arduino entry: codec, SD, settings, control map, audio, LCDML, dispatchers |
| loop | fn | src/main.cpp | MIDI read + `device->update()` + `LCDML.loop()` + peak/loading updates |
| applyMenuParameter | fn | src/ControlMap.h | core parameter application (audio + settings + notify) |
| muxDispatch / cvDispatch | fn | src/ControlMap.h | control-map dispatchers registered in `setup()` |
| load_sd_sample | fn | src/SamplePlayer.h | starts a non-blocking `WavClipLoader` load into EXTMEM |
| loadPlayerPatchSamples | fn | src/SamplePlayer.h | applies a patch's per-player parameters + queues clip loads |
| updateLoadingAnimation | fn | src/SamplePlayer.h | drives the loader, applies patch params on completion |
| updatePanAnimation | fn | src/PanAnimator.h | advances the global auto-pan once per loop() (no-op at speed 0) |
| initLCDMenu / lcdml_menu_control | fn | src/menu/MenuInit.cpp | LCDML setup + encoder/button callbacks |
| UI_func_* | fn | src/menu/MenuCallbacks.cpp | per-page FUNC_setup/loop/close callbacks |
| renderDisplayOverlay | fn | src/main.cpp | display refresh callback: peak meter + hardware-parameter overlay (every screen) |
| update / readCurrentInput | fn | lib/NervousSuperMother/NervousSuperMother.h | input-clock scanner + per-type dispatch |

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
- **Screen identity lives in the UI context** (`src/UiContext.h`, ADR-0002):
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
- **Display covenant** (`src/display_covenant.h`, ADR-0003): all glyph drawing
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
pio run                  # build (teensy41 only; default_envs) — always OK to run
pio run -t upload        # flash — ASK THE USER first; never upload automatically, only build unless explicitly told to flash
pio test -e native       # host unit tests for the pure modules
clang-format -i src/ lib/  # format
```

## NOTES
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
