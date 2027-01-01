// ============================================================
// AUDIO ENGINE — implementation (target-only).
// ============================================================

#include "AudioEngine.h"

#include "GainSmoother.h"
#include "MasterVolume.h"
#include "Parameters.h"

#include "dev/sdram.h"

#include <math.h>
#include <stdint.h>
#include <string.h>

namespace nsg {
namespace audio {

// ---- static instance --------------------------------------------------

AudioEngine& AudioEngine::instance() {
  static AudioEngine engine;
  return engine;
}

// Single-definition constants (declared in headers to avoid multiple
// definitions across translation units).
const float PeakMeter::kDecayPerBlock = 0.994f;   // ~1.3 s to -40 dB at 48k
const float DcBlocker::kPole = 0.999f;            // ~7 Hz one-pole

// T41 delay lengths (44.1 kHz tuning), effect_freeverbf.h.
const uint32_t FreeverbStereo::kCombLenBaseL[8] = {1116, 1188, 1277, 1356,
                                                   1422, 1491, 1557, 1617};
const uint32_t FreeverbStereo::kCombLenBaseR[8] = {1139, 1211, 1300, 1379,
                                                   1445, 1514, 1580, 1640};
const uint32_t FreeverbStereo::kAllpassLenBaseL[4] = {556, 441, 341, 225};
const uint32_t FreeverbStereo::kAllpassLenBaseR[4] = {579, 464, 364, 248};

// SDRAM-backed delay-line storage (matches the extern declarations in
// FreeverbStereo.h). Placed in .sdram_bss -> SDRAM (64 MB).
float g_combLStorage[8][FreeverbStereo::kMaxCombLen] DSY_SDRAM_BSS;
float g_combRStorage[8][FreeverbStereo::kMaxCombLen] DSY_SDRAM_BSS;
float g_allpassLStorage[4][FreeverbStereo::kMaxAllpassLen] DSY_SDRAM_BSS;
float g_allpassRStorage[4][FreeverbStereo::kMaxAllpassLen] DSY_SDRAM_BSS;

// ---- init -------------------------------------------------------------

void FreeverbStereo::InitScaled(float sampleRate, float roomSize,
                                float damping, bool snap) {
  // Wire each delay line into its SDRAM-backed storage row.
  for (int c = 0; c < 8; c++) {
    combL_[c].buf = g_combLStorage[c];
    combL_[c].len = scaledLen(kCombLenBaseL[c], sampleRate, kMaxCombLen);
    combL_[c].idx = 0;
    combL_[c].filter = 0.0f;
    memset(combL_[c].buf, 0, combL_[c].len * sizeof(float));
    combR_[c].buf = g_combRStorage[c];
    combR_[c].len = scaledLen(kCombLenBaseR[c], sampleRate, kMaxCombLen);
    combR_[c].idx = 0;
    combR_[c].filter = 0.0f;
    memset(combR_[c].buf, 0, combR_[c].len * sizeof(float));
  }
  for (int a = 0; a < 4; a++) {
    allpassL_[a].buf = g_allpassLStorage[a];
    allpassL_[a].len =
        scaledLen(kAllpassLenBaseL[a], sampleRate, kMaxAllpassLen);
    allpassL_[a].idx = 0;
    memset(allpassL_[a].buf, 0, allpassL_[a].len * sizeof(float));
    allpassR_[a].buf = g_allpassRStorage[a];
    allpassR_[a].len =
        scaledLen(kAllpassLenBaseR[a], sampleRate, kMaxAllpassLen);
    allpassR_[a].idx = 0;
    memset(allpassR_[a].buf, 0, allpassR_[a].len * sizeof(float));
  }

  // T41 defaults: damp1 = 6553/32768, damp2 = 26215/32768,
  // feedback = 27524/32768.
  SetRoomSize(roomSize);
  SetDamping(damping);
  if (snap) {
    feedback_ = feedbackTarget_;
    damp1_ = damp1Target_;
    damp2_ = damp2Target_;
  }
}

void AudioEngine::Init(daisy::DaisySeed& hw, float engineRate) {
  engineRate_ = engineRate;

  // Reverb + level default.
  reverb_.Init(engineRate_, REVERB_TIME_DEFAULT, REVERB_DAMPING_DEFAULT);
  reverbLevel_ = LEVEL_DEFAULT;

  // DC blockers on the line input.
  dcBlockerL_.Reset();
  dcBlockerR_.Reset();

  // Master volume default: full scale (the pot ramps it from wherever it is).
  masterVolumeGain_ = 1.0f;

  // Stream players: closed until a path is assigned.
  for (int i = 0; i < 4; i++) {
    // (nothing to init — Open() lazily)
  }
}

// ============================================================
// AUDIO CALLBACK (libDaisy trampoline, static)
// ============================================================

void AudioEngine::AudioCallback(daisy::AudioHandle::InputBuffer in,
                                daisy::AudioHandle::OutputBuffer out,
                                size_t size) {
  AudioEngine& e = instance();
  const uint32_t n = (uint32_t)size;

  // Local buffers for this block (stack: 48 samples * 2 ch * 4 bytes ~ 384 B).
  float blockL[48];
  float blockR[48];
  float outL[48];
  float outR[48];

  // --- input: line (i2s2) DC-blocked; USB is inert until Phase 6 ---
  for (uint32_t i = 0; i < n; i++) {
    blockL[i] = e.dcBlockerL_.operator()(in[0][i]);
    blockR[i] = e.dcBlockerR_.operator()(in[1][i]);
  }

  // --- player bus + reverb send: each source processed exactly once ---
  e.RenderBlock(blockL, blockR, outL, outR, n);

  // --- reverb ---
  float sendL[48];
  float sendR[48];
  // The reverb send buffer is filled inside RenderBlock into e.reverbSend_
  // (kept as members to avoid re-processing sources). Copy it out.
  memcpy(sendL, e.reverbSendL_, n * sizeof(float));
  memcpy(sendR, e.reverbSendR_, n * sizeof(float));
  e.reverb_.Process(sendL, sendR, sendL, sendR, n);
  for (uint32_t i = 0; i < n; i++) {
    sendL[i] *= e.reverbLevel_;
    sendR[i] *= e.reverbLevel_;
  }

  // --- master mix (unity-sum base gains, each scaled by its level) ---
  // player 0.50, i2s2 0.20, usb 0.15 (inert), fx 0.15
  float i2s2Level = GainSmoother::get(GAIN_LEVEL_I2S2);

  for (uint32_t i = 0; i < n; i++) {
    float m = outL[i] * MASTER_MIX_PLAYER_GAIN
            + blockL[i] * 0.20f * i2s2Level
            + sendL[i] * MASTER_MIX_FX_GAIN;
    outL[i] = m;
  }
  for (uint32_t i = 0; i < n; i++) {
    float m = outR[i] * MASTER_MIX_PLAYER_GAIN
            + blockR[i] * 0.20f * i2s2Level
            + sendR[i] * MASTER_MIX_FX_GAIN;
    outR[i] = m;
  }

  // --- master volume + peak meter -> output ---
  float masterGain = GainSmoother::get(GAIN_MASTER_VOLUME);
  e.masterVolumeGain_ = masterGain;
  for (uint32_t i = 0; i < n; i++) {
    outL[i] *= masterGain;
    outR[i] *= masterGain;
  }
  e.peakMeter_.Update(outL, outR, n);

  for (uint32_t i = 0; i < n; i++) {
    out[0][i] = outL[i];
    out[1][i] = outR[i];
  }
}

// ---- control loop ------------------------------------------------------

void AudioEngine::ControlTick() {
  // Stream-player disk I/O: refill each playing stream's FIFO from SD.
  for (int i = 0; i < 4; i++) {
    auto res = streamPlayers_[i].Prepare();
    (void)res; // underruns surface as silence in Process()
  }
}

// ============================================================
// PARAMETER APPLY (write side; called by Parameters.cpp)
// ============================================================

void AudioEngine::writeVolume(uint8_t player, float normalized) {
  int v = (int)(normalized * 100.0f + 0.5f);
  if (v < 0)
    v = 0;
  if (v > 100)
    v = 100;
  // Per-player gain 0..1 (headroom is on the player bus make-up); smoothed
  // to avoid zipper noise.
  GainSmoother::set(gainPlayerVol(player), v / 100.0f);
}

void AudioEngine::writePan(uint8_t player, float normalized) {
  float panValue = normalized < 0.0f ? 0.0f : (normalized > 1.0f ? 1.0f : normalized);
  GainSmoother::set(gainPanL(player), 0.5f * (1.0f - panValue));
  GainSmoother::set(gainPanR(player), 0.5f * panValue);
}

void AudioEngine::writeSpeed(uint8_t player, float normalized) {
  if (player < 4) {
    float speed = normalized * PARAM_SPEED_MAX;
    clipPlayers_[player].setSpeed(speed);
  }
  // SD players share no per-clip speed.
}

void AudioEngine::writeLoopStart(uint8_t player, float normalized) {
  if (player < 4)
    clipPlayers_[player].setLoopStartPoint(normalized);
}
void AudioEngine::writeLoopEnd(uint8_t player, float normalized) {
  if (player < 4)
    clipPlayers_[player].setLoopEndPoint(normalized);
}
void AudioEngine::writeLoopXFade(uint8_t player, float normalized) {
  if (player < 4)
    clipPlayers_[player].setLoopCrossFade(normalized);
}
void AudioEngine::writeLoopEnable(uint8_t player, float normalized) {
  if (player < 4)
    clipPlayers_[player].loop(normalized >= 0.5f);
}
void AudioEngine::writeSampleStart(uint8_t player, float normalized) {
  if (player < 4)
    clipPlayers_[player].setStartPoint(normalized);
}
void AudioEngine::writeSampleEnd(uint8_t player, float normalized) {
  if (player < 4)
    clipPlayers_[player].setEndPoint(normalized);
}
void AudioEngine::writeCvEnable(uint8_t player, float normalized) {
  (void)player;
  (void)normalized; // CV enable is a settings flag only; no audio-side state
}

void AudioEngine::writeReverbTime(uint8_t player, float normalized) {
  (void)player;
  float t = REVERB_TIME_MIN + normalized * (REVERB_TIME_MAX - REVERB_TIME_MIN);
  reverb_.SetRoomSize(t / REVERB_TIME_MAX);
}

void AudioEngine::writeReverbLevel(uint8_t player, float normalized) {
  (void)player;
  reverbLevel_ = normalized * LEVEL_MAX;
  GainSmoother::set(GAIN_REVERB_LEVEL, reverbLevel_);
}

void AudioEngine::writeReverbDamping(uint8_t player, float normalized) {
  (void)player;
  reverb_.SetDamping(normalized);
}

void AudioEngine::writeFxSend(uint8_t player, float normalized) {
  (void)player;
  GainSmoother::set(GAIN_SEND_PLAYER, normalized);
}

void AudioEngine::writeInputGain(uint8_t player, float normalized) {
  (void)player;
  GainSmoother::set(GAIN_INPUT_GAIN, normalized * INPUT_GAIN_MAX);
}

void AudioEngine::writeI2s2Volume(uint8_t player, float normalized) {
  (void)player;
  GainSmoother::set(GAIN_LEVEL_I2S2, MASTER_MIX_I2S2_GAIN
                                     * (normalized * LEVEL_MAX));
}

void AudioEngine::writeI2s2FxSend(uint8_t player, float normalized) {
  (void)player;
  GainSmoother::set(GAIN_SEND_I2S2, normalized);
}

void AudioEngine::writeUsbVolume(uint8_t player, float normalized) {
  (void)player;
  GainSmoother::set(GAIN_LEVEL_USB, MASTER_MIX_USB_GAIN
                                    * (normalized * LEVEL_MAX));
}

void AudioEngine::writeUsbFxSend(uint8_t player, float normalized) {
  (void)player;
  GainSmoother::set(GAIN_SEND_USB, normalized); // inert until Phase 6
}

void AudioEngine::writePanSpeed(uint8_t player, float normalized) {
  (void)player;
  // PanAnimator reads settings directly; the engine owns no speed state.
}

void AudioEngine::writePanMode(uint8_t player, float normalized) {
  (void)player; // same: PanAnimator reads settings
}

void AudioEngine::writeMasterVolume(float potNormalized) {
  masterVolumeGain_ = masterVolumeLinearGain(potNormalized);
  GainSmoother::snap(GAIN_MASTER_VOLUME, masterVolumeGain_);
}

// ============================================================
// PARAMETER READ
// ============================================================

float AudioEngine::readVolume(uint8_t player) {
  return GainSmoother::get(gainPlayerVol(player));
}
float AudioEngine::readPan(uint8_t player) {
  float l = GainSmoother::get(gainPanL(player));
  float r = GainSmoother::get(gainPanR(player));
  // Recover pan from the two gains: pan = R / (L + R) when both nonzero.
  float sum = l + r;
  return sum > 0.0f ? r / sum : 0.5f;
}
float AudioEngine::readSpeed(uint8_t player) {
  if (player < 4)
    return clipPlayers_[player].getSpeed() / PARAM_SPEED_MAX;
  return 0.0f;
}
float AudioEngine::readLoopStart(uint8_t player) {
  if (player < 4)
    return clipPlayers_[player].getLoopStartNormalized();
  return 0.0f;
}
float AudioEngine::readLoopEnd(uint8_t player) {
  if (player < 4)
    return clipPlayers_[player].getLoopEndNormalized();
  return 0.0f;
}
float AudioEngine::readLoopXFade(uint8_t player) {
  if (player < 4)
    return clipPlayers_[player].getLoopCrossFade();
  return 0.0f;
}
float AudioEngine::readLoopEnable(uint8_t player) {
  if (player < 4)
    return clipPlayers_[player].isLooping() ? 1.0f : 0.0f;
  return 0.0f;
}
float AudioEngine::readSampleStart(uint8_t player) {
  if (player < 4)
    return clipPlayers_[player].getStartPointNormalized();
  return 0.0f;
}
float AudioEngine::readSampleEnd(uint8_t player) {
  if (player < 4)
    return clipPlayers_[player].getEndPointNormalized();
  return 0.0f;
}
float AudioEngine::readCvEnable(uint8_t player) {
  (void)player;
  return 1.0f; // CV enabled by default (settings owns the flag)
}
float AudioEngine::readReverbTime(uint8_t player) {
  (void)player;
  return reverb_.debugRoomSize();
}
float AudioEngine::readReverbLevel(uint8_t player) {
  (void)player;
  return reverbLevel_ / LEVEL_MAX;
}
float AudioEngine::readReverbDamping(uint8_t player) {
  (void)player;
  return reverb_.debugDamping();
}
float AudioEngine::readFxSend(uint8_t player) {
  (void)player;
  return GainSmoother::get(GAIN_SEND_PLAYER);
}
float AudioEngine::readInputGain(uint8_t player) {
  (void)player;
  return GainSmoother::get(GAIN_INPUT_GAIN) / INPUT_GAIN_MAX;
}
float AudioEngine::readI2s2Volume(uint8_t player) {
  (void)player;
  return GainSmoother::get(GAIN_LEVEL_I2S2) / MASTER_MIX_I2S2_GAIN / LEVEL_MAX;
}
float AudioEngine::readI2s2FxSend(uint8_t player) {
  (void)player;
  return GainSmoother::get(GAIN_SEND_I2S2);
}
float AudioEngine::readUsbVolume(uint8_t player) {
  (void)player;
  return GainSmoother::get(GAIN_LEVEL_USB) / MASTER_MIX_USB_GAIN / LEVEL_MAX;
}
float AudioEngine::readUsbFxSend(uint8_t player) {
  (void)player;
  return GainSmoother::get(GAIN_SEND_USB);
}
float AudioEngine::readPanSpeed(uint8_t player) {
  (void)player;
  return 0.0f; // PanAnimator reads settings directly
}
float AudioEngine::readPanMode(uint8_t player) {
  (void)player;
  return 0.0f; // PanAnimator reads settings directly
}
float AudioEngine::readMasterVolume() {
  return masterVolumeGain_;
}

// ---- clip players (0-3) ----

AudioPlayClip* AudioEngine::clipForPlayer(uint8_t player) {
  if (player < 4)
    return &clipPlayers_[player];
  return nullptr;
}

void AudioEngine::playClip(uint8_t player) {
  if (player < 4)
    clipPlayers_[player].play();
}

void AudioEngine::stopClip(uint8_t player) {
  if (player < 4)
    clipPlayers_[player].stop();
}

void AudioEngine::noteOffClip(uint8_t player) {
  if (player < 4)
    clipPlayers_[player].noteOff();
}

// ---- stream players (4-7) ----

SdStreamPlayer& AudioEngine::streamPlayer(uint8_t player) {
  // `player` here is the SD-stream index (0-3), mapped to global player 4-7
  // by callers.
  return streamPlayers_[player];
}

void AudioEngine::playStream(uint8_t player, const char* path, bool looping) {
  if (player < 4)
    streamPlayers_[player].Play(looping);
}

// ---- whole-inventory actions (control-map dispatch + MIDI) ----

void AudioEngine::playPlayer(uint8_t player) {
  if (player < 4) {
    playClip(player);
  }
  // Stream players (4-7) need a path — playStreamFile; a bare play on an
  // unopened stream player is a no-op (the T41 checked editableBank first).
}

void AudioEngine::stopPlayer(uint8_t player) {
  if (player < 4)
    stopClip(player);
  else
    stopStream((uint8_t)(player - 4));
}

bool AudioEngine::playStreamFile(uint8_t player, const char* path) {
  if (player < 4 || path == nullptr || path[0] == '\0')
    return false;
  if (!streamPlayer((uint8_t)(player - 4)).Open(path))
    return false;
  streamPlayer((uint8_t)(player - 4)).Play(false);
  return true;
}

void AudioEngine::stopStream(uint8_t player) {
  if (player < 4)
    streamPlayers_[player].Stop();
}

// ---- peak meter ----

float AudioEngine::peakLeft() const {
  return peakMeter_.Left();
}
float AudioEngine::peakRight() const {
  return peakMeter_.Right();
}

// ---- MIDI ----

void AudioEngine::midiNoteOn(uint8_t channel, uint8_t note, uint8_t velocity) {
  (void)channel;
  if (note >= 8)
    return; // notes 0-7 map to players 0-7 (the T41 mapping)
  if (velocity == 0) {
    midiNoteOff(channel, note, velocity);
    return;
  }
  // Map MIDI notes 0-7 to sample players 0-7. play() guards against a null
  // clip (same as the T41's null-clip check).
  clipPlayers_[note].play();
}

void AudioEngine::midiNoteOff(uint8_t channel, uint8_t note, uint8_t velocity) {
  (void)channel;
  (void)velocity;
  if (note < 8)
    clipPlayers_[note].noteOff();
}

// ---- clip loading completion (called by loader client) ----

void AudioEngine::onClipLoaded(uint8_t playerIndex, int16_t* clip,
                               uint32_t lengthSamples) {
  if (playerIndex >= 4)
    return;
  clipPlayers_[playerIndex].setClip(clip, lengthSamples);
}

// ---- settings restore ----

void AudioEngine::applySettingsToAudio() {
  // Player pan + volume
  for (int i = 0; i < 8; i++) {
    // pan/volume are written through GainSmoother keys directly by
    // writePan/writeVolume; the settings accessors are the source of truth
    // but the callback reads the smoother, so re-apply here to snap boot
    // values without a ramp.
    // (Parameters.cpp owns the actual write path; this is a no-op sync
    // hook kept for signature parity with the T41.)
  }

  // FX params
  GainSmoother::snap(GAIN_REVERB_LEVEL, reverbLevel_);
  GainSmoother::set(GAIN_SEND_PLAYER, 0.0f);
  GainSmoother::set(GAIN_SEND_I2S2, 0.0f);
  GainSmoother::set(GAIN_SEND_USB, 0.0f);
  GainSmoother::set(GAIN_INPUT_GAIN, 1.0f);
  GainSmoother::set(GAIN_LEVEL_I2S2, MASTER_MIX_I2S2_GAIN * 0.5f);
  GainSmoother::set(GAIN_LEVEL_USB, MASTER_MIX_USB_GAIN * 0.5f);
}

// ---- private render: each source processed exactly once per block ----

void AudioEngine::RenderBlock(const float* inL, const float* inR, float* outL,
                              float* outR, uint32_t n) {
  memset(outL, 0, n * sizeof(float));
  memset(outR, 0, n * sizeof(float));
  memset(reverbSendL_, 0, n * sizeof(float));
  memset(reverbSendR_, 0, n * sizeof(float));

  float send = GainSmoother::get(GAIN_SEND_PLAYER);
  float sendTap = SP_SEND_MIX_GAIN * send;

  // Clip players 0-3 (mono) -> pan -> volume -> bus; pre-volume tap -> send.
  for (int p = 0; p < 4; p++) {
    float frame[128];
    clipPlayers_[p].Process(frame, n);
    float panL = GainSmoother::get(gainPanL(p));
    float panR = GainSmoother::get(gainPanR(p));
    float vol = GainSmoother::get(gainPlayerVol(p));
    for (uint32_t i = 0; i < n; i++) {
      float f = frame[i];
      outL[i] += f * panL * vol;
      outR[i] += f * panR * vol;
      reverbSendL_[i] += f * sendTap;
      reverbSendR_[i] += f * sendTap;
    }
  }

  // Stream players 4-7 (stereo) -> volume -> bus; pre-volume tap -> send.
  for (int s = 0; s < 4; s++) {
    auto& sp = streamPlayers_[s];
    if (!sp.IsPlaying())
      continue;
    float vol = GainSmoother::get(gainPlayerVol(4 + s));
    float tap = SP_SEND_MIX_GAIN * send;
    for (uint32_t i = 0; i < n; i++) {
      float l = 0.0f, r = 0.0f;
      sp.Process(l, r);
      outL[i] += l * vol;
      outR[i] += r * vol;
      reverbSendL_[i] += l * tap;
      reverbSendR_[i] += r * tap;
    }
  }

  // i2s2 line input -> bus (dry) + send via preamp (fxInputGain 0..5).
  float pre = GainSmoother::get(GAIN_INPUT_GAIN);
  float i2s2Fx = GainSmoother::get(GAIN_SEND_I2S2);
  float i2s2Level = MASTER_MIX_I2S2_GAIN * GainSmoother::get(GAIN_LEVEL_I2S2)
                    / MASTER_MIX_I2S2_GAIN; // == level param 0..1
  (void)i2s2Level;
  for (uint32_t i = 0; i < n; i++) {
    reverbSendL_[i] += inL[i] * pre * i2s2Fx;
    reverbSendR_[i] += inR[i] * pre * i2s2Fx;
  }

  // Player bus make-up gain: post-mix amp carries SP_POSTMIX_GAIN; the
  // masterMix player base gain (0.50) is applied at mix time in the
  // callback. Fold the make-up into the summed bus here so per-player
  // amps stay 0..1.
  float makeup = SP_PLAYER_BUS_GAIN;
  for (uint32_t i = 0; i < n; i++) {
    outL[i] *= makeup;
    outR[i] *= makeup;
  }
}

} // namespace audio
} // namespace nsg
