#ifndef NSG_AUDIO_ENGINE_H
#define NSG_AUDIO_ENGINE_H

// ============================================================
// AUDIO ENGINE — Daisy Seed3 audio core (Phase 2).
//
// Owns every audio object and runs the libDaisy audio callback. Pure
// float domain (48 kHz / 48-sample blocks, ADR-0005): clip players,
// stream players, reverb, master mix, master volume, peak meter all live
// here. All smoothed gains flow through GainSmoother (set from the
// control loop, read in the callback).
//
// Graph (per block, stereo float):
//
//   clipPlayers[0-3] (mono) -> pan -> volume -> player bus sum
//   streamPlayers[0-3] (stereo) -> volume -> player bus sum
//   player bus * 0.50 (MASTER_MIX_PLAYER_GAIN)
//   + i2s2 line in (DC-blocked) * 0.20 * i2s2Volume
//   + USB (inert until Phase 6) * 0.15 * usbVolume
//   + reverb out * 0.15 (MASTER_MIX_FX_GAIN)
//   = master mix
//   -> master volume (taper) -> peak meter -> output
//
// FX send (pre-volume, into the reverb):
//   clipPlayers -> 4-ch mix @0.25 each -> effectInputMix ch1 * playerToFxSend
//   streamPlayers -> 4-ch mix @0.25 each -> effectInputMix ch3 * playerToFxSend
//   i2s2 -> fx preamp (fxInputGain 0..5) -> effectInputMix ch0 * i2s2FxSend
//   USB -> effectInputMix ch2 * usbFxSend (inert)
//   effectInputMix -> reverb -> reverb level -> effectMix -> masterMix ch3
//
// Clip-player pointer swaps use the seqlock + command ring in AudioPlayClip
// (the plan's "seqlock/double-buffer instead of __disable_irq").
// ============================================================

#include "AudioPlayClip.h"
#include "ClipLoader.h"
#include "DcBlocker.h"
#include "FreeverbStereo.h"
#include "GainIds.h"
#include "PeakMeter.h"
#include "SdStreamPlayer.h"

#include "daisy.h"
#include "daisy_seed.h"

#include <stdint.h>

namespace nsg {
namespace audio {

class AudioEngine {
public:
  static AudioEngine& instance();

  // Initialize all audio objects. Call after hw.Init() + settings.load(),
  // before hw.StartAudio(). `engineRate` is the actual sample rate Hz.
  void Init(daisy::DaisySeed& hw, float engineRate = 48000.0f);

  // ---- libDaisy audio callback (static trampoline) ----
  static void AudioCallback(daisy::AudioHandle::InputBuffer in,
                            daisy::AudioHandle::OutputBuffer out,
                            size_t size);

  // ---- control loop (call once per main-loop iteration) ----
  void ControlTick();

  // ---- parameter apply (write side; called by Parameters.cpp) ----
  void writeVolume(uint8_t player, float normalized);
  void writePan(uint8_t player, float normalized);
  void writeSpeed(uint8_t player, float normalized);
  void writeLoopStart(uint8_t player, float normalized);
  void writeLoopEnd(uint8_t player, float normalized);
  void writeLoopXFade(uint8_t player, float normalized);
  void writeLoopEnable(uint8_t player, float normalized);
  void writeSampleStart(uint8_t player, float normalized);
  void writeSampleEnd(uint8_t player, float normalized);
  void writeCvEnable(uint8_t player, float normalized);
  void writeReverbTime(uint8_t player, float normalized);
  void writeReverbLevel(uint8_t player, float normalized);
  void writeReverbDamping(uint8_t player, float normalized);
  void writeFxSend(uint8_t player, float normalized);
  void writeInputGain(uint8_t player, float normalized);
  void writeI2s2Volume(uint8_t player, float normalized);
  void writeI2s2FxSend(uint8_t player, float normalized);
  void writeUsbVolume(uint8_t player, float normalized);
  void writeUsbFxSend(uint8_t player, float normalized);
  void writePanSpeed(uint8_t player, float normalized);
  void writePanMode(uint8_t player, float normalized);
  void writeMasterVolume(float potNormalized);

  // ---- parameter read ----
  float readVolume(uint8_t player);
  float readPan(uint8_t player);
  float readSpeed(uint8_t player);
  float readLoopStart(uint8_t player);
  float readLoopEnd(uint8_t player);
  float readLoopXFade(uint8_t player);
  float readLoopEnable(uint8_t player);
  float readSampleStart(uint8_t player);
  float readSampleEnd(uint8_t player);
  float readCvEnable(uint8_t player);
  float readReverbTime(uint8_t player);
  float readReverbLevel(uint8_t player);
  float readReverbDamping(uint8_t player);
  float readFxSend(uint8_t player);
  float readInputGain(uint8_t player);
  float readI2s2Volume(uint8_t player);
  float readI2s2FxSend(uint8_t player);
  float readUsbVolume(uint8_t player);
  float readUsbFxSend(uint8_t player);
  float readPanSpeed(uint8_t player);
  float readPanMode(uint8_t player);
  float readMasterVolume();

  // ---- clip players (0-3) ----
  AudioPlayClip* clipForPlayer(uint8_t player);
  void playClip(uint8_t player);
  void stopClip(uint8_t player);
  void noteOffClip(uint8_t player);

  // ---- stream players (4-7) ----
  SdStreamPlayer& streamPlayer(uint8_t player); // player-4 index
  void playStream(uint8_t player, const char* path, bool looping);
  void stopStream(uint8_t player);

  // ---- whole-inventory actions (control-map dispatch + MIDI) ----
  // playPlayer/stopPlayer take the global player index 0-7; 0-3 are clip
  // players, 4-7 stream players (stop only needs the index; play on a
  // stream player needs a path — playStreamFile below).
  void playPlayer(uint8_t player);
  void stopPlayer(uint8_t player);
  // Open + play `path` on stream player `player` (4-7). Returns false when
  // the open failed (missing file / bad WAV).
  bool playStreamFile(uint8_t player, const char* path);

  // ---- peak meter ----
  float peakLeft() const;
  float peakRight() const;

  // ---- master volume (pot) ----
  float masterVolume() const { return masterVolumeGain_; }

  // ---- MIDI ----
  void midiNoteOn(uint8_t channel, uint8_t note, uint8_t velocity);
  void midiNoteOff(uint8_t channel, uint8_t note, uint8_t velocity);

  // ---- clip loading completion (called by loader client) ----
  void onClipLoaded(uint8_t playerIndex, int16_t* clip,
                    uint32_t lengthSamples);

  // ---- settings restore ----
  void applySettingsToAudio();

  // engine sample rate (for parameter conversions etc.)
  float engineRate() const { return engineRate_; }

private:
  AudioEngine() {}
  AudioEngine(const AudioEngine&) = delete;
  AudioEngine& operator=(const AudioEngine&) = delete;

  // Per-block render: every source is processed exactly once per block and
  // its frame feeds both the player bus and the reverb send.
  void RenderBlock(const float* inL, const float* inR, float* outL, float* outR,
                   uint32_t n);

  float engineRate_ = 48000.0f;

  // Clip players 0-3 (SDRAM).
  AudioPlayClip clipPlayers_[4];

  // Stream players 4-7 (SD).
  SdStreamPlayer streamPlayers_[4];

  // Reverb + level.
  FreeverbStereo reverb_;
  float reverbLevel_ = LEVEL_DEFAULT;

  // FX input preamp (i2s2) gain 0..5.
  float inputGain_ = 1.0f;

  // DC blockers on the line input.
  DcBlocker dcBlockerL_;
  DcBlocker dcBlockerR_;

  // Peak meter on the master output.
  PeakMeter peakMeter_;

  // Master volume gain (0..1, linear, from the taper).
  float masterVolumeGain_ = 1.0f;

  // Reverb-send buffer filled by RenderBlock (per source, once per block) so
  // the callback can run the reverb without re-processing sources.
  float reverbSendL_[128];
  float reverbSendR_[128];

  // --- smoothed-gain targets (read in the callback via GainSmoother::get) ---
  // Keys: GAIN_PAN_L0..7, GAIN_PAN_R0..7, GAIN_PLAYER_VOL0..7,
  // GAIN_REVERB_LEVEL, GAIN_SEND_PLAYER, GAIN_SEND_I2S2, GAIN_SEND_USB,
  // GAIN_INPUT_GAIN, GAIN_LEVEL_I2S2, GAIN_LEVEL_USB, GAIN_MASTER_VOLUME
};

} // namespace audio
} // namespace nsg

#endif // NSG_AUDIO_ENGINE_H