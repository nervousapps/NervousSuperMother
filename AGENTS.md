# PROJECT KNOWLEDGE BASE

> Firmware knowledge base for agents. The authoritative domain language and
> rules are in `CONTEXT.md` (read it first); this file adds structure, entry
> points, conventions, and gotchas. This is the repository's single agent
> instruction file.

## OVERVIEW

NervousSuperMother is Teensy 4.1 Eurorack firmware built with Arduino and
PlatformIO, with an optional SuperDaddyBoard add-on. The `NervousSuperMother`
singleton owns hardware I/O. SW3 (switch 2) switches between SamplePlayer and
Effects UI modes; the audio graph stays active and only the control handlers
change. Read `CONTEXT.md` first for authoritative domain language and system
rules.

## STRUCTURE
```
{root}/
├── platformio.ini              # build: env:teensy41, ArduinoJson, USB_MIDI_AUDIO_SERIAL
├── src/                        # firmware: entry, sample player, effects, audio wiring
│   ├── main.cpp                # setup()/loop(), SW3 mode toggle, handler re-registration
│   ├── SamplePlayer.h          # SamplePlayer mode (794 lines)
│   ├── EffectsMenu.h           # Effects mode UI
│   ├── EffectsProcessor.h      # Effects audio init
│   ├── AudioConnections.h      # shared Audio objects (sgtl5000, i2s1/2, pt8211, masterMix)
│   ├── SamplePlayerAudioConnections.h
│   ├── EffectProcessorAudioConnections.h
│   ├── config.h                # STUB — config_t for unused AudioEffectModulatedDelay
│   ├── display_utils.h         # LCD helpers (progress bar)
│   ├── main_utils.h
│   └── custom-objects/         # custom Audio Library effects + EXTMEM clip objects
├── lib/NervousSuperMother/     # private PlatformIO library (deep+ LDF)
│   ├── NervousSuperMother.h    # singleton god-class (~556 lines), 7 input-type dispatch
│   ├── library.json            # library manifest; deps: ResponsiveAnalogRead, Bounce, Encoder, LiquidCrystal
│   ├── display/                # LCD driver (covered here)
│   └── hardware/               # pin map and extracted per-input-type readers
├── docs/adr/                   # architecture decision records (ADR-0001: input readers)
├── test/                       # placeholder only — no tests configured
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
| Audio object wiring | src/AudioConnections.h | sgtl5000 codec, I2S, PT8211 DAC, USB audio, `masterMixL/R`, `samplemixL/R`, input amps |
| Entry point / mode toggle | src/main.cpp | `setup()`, `loop()`, `sw3ModeHandler()` |
| Sample player mode | src/SamplePlayer.h | 8 players, EXTMEM clips, SD banks, MIDI triggers |
| Effects mode | src/EffectsMenu.h, src/EffectsProcessor.h | reverb time/level/damping/send |
| Hardware I/O singleton | lib/NervousSuperMother/NervousSuperMother.h | `init()`, `update()`, `setHandle*()` |
| Input readers (not wired in) | lib/NervousSuperMother/hardware/ | `InputScanner` and per-type adapters; inline dispatch remains active |
| EXTMEM clip objects | src/custom-objects/ | `play_clip`, `record_clip`, `record_sample` |
| Domain language/rules | CONTEXT.md | terminology + project rules (authoritative) |

## CODE MAP
| Symbol | Type | Location | Refs | Role |
|--------|------|----------|------|------|
| NervousSuperMother | class | lib/NervousSuperMother/NervousSuperMother.h:19 | 1 | hardware I/O singleton (god-class) |
| setup | fn | src/main.cpp:78 | entry | Arduino entry: codec, SD, settings, AudioMemory, device, samples, effects, SW3 toggle |
| loop | fn | src/main.cpp:145 | entry | MIDI read + `device->update()` |
| sw3ModeHandler | fn | src/main.cpp:21 | 1 | toggles SamplePlayer ↔ Effects; re-registers handlers (audio stays up) |
| init | fn | lib/NervousSuperMother/NervousSuperMother.h:149 | 1 (main.cpp) | copies input-slot tags, sets up controls + LCD |
| sampleplay | fn | src/SamplePlayer.h:103 | 1 | trigger callback: plays clip by slot |
| initSpHandlers | fn | src/SamplePlayer.h:730 | 1 (setupSampleplayer) | registers SamplePlayer-mode handlers |
| setupSampleplayer | fn | src/SamplePlayer.h:787 | 1 (setup) | initSpBanks + initSpAudioObjects + initSpHandlers |
| update | fn | lib/NervousSuperMother/NervousSuperMother.h:179 | 1 (main.cpp) | input-clock scanner |

## CONVENTIONS
- **Build**: PlatformIO (`platformio.ini`), env `teensy41`, framework `arduino`,
  flag `-D TEENSY_OPT_FASTEST`, lib dep `bblanchon/ArduinoJson@^6.21.2`,
  `build_flags = -DUSB_MIDI_AUDIO_SERIAL`.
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
- **God-class dispatch**: `NervousSuperMother.h` (~556 lines) uses a switch on 7
  input-slot type tags in `readCurrentInput()`. Extracted per-type readers exist
  but are **not wired in**.
- **Parallel implementations**: until the readers are wired, input logic lives
  twice (inline methods + the unused readers); keep them consistent by hand.
- **Heap leaks (known)**: `ButtonReader`/`EncoderReader` heap-allocate per slot.
- **Global mutable state**: `SamplePlayer.h` globals (`editableBank`,
  `directoriesList`).
- **Dead stub**: `src/config.h` defines `config_t` for an
  `AudioEffectModulatedDelay` that is never instantiated.
- **No bounds checks**: handlers trust `inputIndex`; out-of-range prints a
  Serial warning only.
- **No unit tests**: `test/README` is a placeholder; `platformio.ini` defines no
  test env.

## UNIQUE STYLES
- **Two modes, one device**: SW3 toggles SamplePlayer vs Effects; the audio
  graph stays up — handlers are re-registered, not the audio (see
  `sw3ModeHandler`).
- **Type-tag dispatch**: inputs reach `init()` as a `controls[]` array of tags
  (0=switch … 6=volume); the scanner iterates and dispatches by tag.
- **EXTMEM clips**: clips are recorded through the codec/DAC then played back
  from external PSRAM (`extmem_malloc`) — never SD-streamed during playback.

## COMMANDS
```bash
pio run                  # build
pio run -t upload        # flash
pio test                 # not configured (no tests)
clang-format -i src/ lib/  # format
```

## NOTES
- The extracted readers implement `InputScanner` methods `read(typeIndex)`,
  `reset()`, and `getValue(typeIndex)`. The next integration step is to create
  one adapter per type in `init()`, route `setHandle*()` through the adapters,
  and replace the inline `readCurrentInput()` switch before deleting duplicate
  reader logic.
- `ButtonReader` and `EncoderReader` allocate per-slot objects without freeing
  them. `CVReader` applies a `value < 940` deadzone, and the encoder reader
  resets its value after `getValue()`.
- `display/Display.h` is the legacy free-function/global-`lcd` API;
  `display/DisplayDriver.h` supports batching, double-width, and scrolling text.
  Prefer `DisplayDriver` for new code.
- Custom freeverb and plate-reverb implementations contain TODOs for moving a
  data table to a separate file and scaling room-size/damping parameter ranges.
- EXTMEM clips: 4 clips × 7600 samples × 256 B ≈ 7.5 MB (within 8 MB PSRAM);
  banks are directories under `/SAMPLES/` on the SD card.
- `.codegraph/`, `.omo/`, `.reports/`, `.scratch/`, `.vscode/` are working
  artifacts (index/session/edit config) — not firmware source.
