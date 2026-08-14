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
