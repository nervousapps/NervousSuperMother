# PROJECT KNOWLEDGE BASE

**Generated:** 2026-09-27 11:01 UTC
**Commit:** aaf6af9
**Branch:** effectprocessor

> Firmware knowledge base for agents. The authoritative domain language and
> rules are in `CONTEXT.md` (read it first); this file adds structure, entry
> points, conventions, and gotchas. Sub-modules have their own `AGENTS.md`.

## OVERVIEW

NervousSuperMother is a Eurorack modular synthesizer motherboard firmware for
the Teensy 4.1 (with optional SuperDaddyBoard add-on), built on the Arduino
framework via PlatformIO. A single `NervousSuperMother` singleton manages all
hardware I/O. The firmware runs two UI modes — **SamplePlayer** and **Effects** —
toggled by SW3 (switch 2): sample-player audio stays audible in both; only the
control-handler set is swapped.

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
│   └── custom-objects/         # custom Audio Library effects + EXTMEM clip objects (own AGENTS.md)
├── lib/NervousSuperMother/     # private PlatformIO library (header-only, deep+ LDF)
│   ├── NervousSuperMother.h    # singleton god-class (~556 lines), 7 input-type dispatch
│   ├── library.json            # library manifest; deps: ResponsiveAnalogRead, Bounce, Encoder, LiquidCrystal
│   ├── display/                # LCD driver (covered here)
│   └── hardware/               # per-input-type readers (active refactor — own AGENTS.md)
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
| Input readers (active refactor) | lib/NervousSuperMother/hardware/ | `InputScanner` seam; **ADR-0001 — not wired in** |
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
- **Library layout**: `lib/NervousSuperMother/` is a private PlatformIO library
  (header-only, `lib_ldf_mode: deep+`); `library.json` is its manifest.
- **Naming**: classes PascalCase (`ButtonReader`); functions camelCase with
  French-influenced mixedCase (`updateEncodeursMaxValue`); variables camelCase
  with French suffixes; callback typedefs PascalCase+`Callback`.

## ANTI-PATTERNS (THIS PROJECT)
- **God-class dispatch**: `NervousSuperMother.h` (~556 lines) uses a switch on 7
  input-slot type tags in `readCurrentInput()`. Being decomposed into per-type
  readers (ADR-0001) but **not wired in** — see `hardware/AGENTS.md`.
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
- ADR-0001 (`docs/adr/0001-split-input-readers.md`) tracks the in-progress
  extraction of the input readers; its "next step" is wiring them into the
  god-class before deleting the inline methods.
- EXTMEM clips: 4 clips × 7600 samples × 256 B ≈ 7.5 MB (within 8 MB PSRAM);
  banks are directories under `/SAMPLES/` on the SD card.
- `.codegraph/`, `.omo/`, `.reports/`, `.scratch/`, `.vscode/` are working
  artifacts (index/session/edit config) — not firmware source.
