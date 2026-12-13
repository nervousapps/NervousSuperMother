// ============================================================
// Parameter wiring (target only): reads from the live owner when one exists
// (AudioPlayClip for players 0-3, amplifier gain, settings otherwise),
// writes through the same apply* functions the firmware has always used.
// Pure table/format/conversions live in ParametersFormat.cpp.
// ============================================================

#include <Arduino.h>
#include <Audio.h>

#include "GainSmoother.h"
#include "Parameters.h"
#include "Settings.h"
#include "SharedTypes.h"
#include "custom-objects/play_clip.h"

extern AudioAmplifier *amplifiers;
extern AudioPlayClip playclip1;
extern AudioPlayClip playclip2;
extern AudioPlayClip playclip3;
extern AudioPlayClip playclip4;

extern void applyPan(byte playerIndex, float pan);
extern void applyReverbTime(float);
extern void applyReverbLevel(float);
extern void applyReverbDamping(float);
extern void applySend(float);
extern void applyInputGain(float);
extern void applyI2s2Volume(float);
extern void applyI2s2FxSend(float);
extern void applyUsbVolume(float);
extern void applyUsbFxSend(float);

// Debounced settings.save() driver (main.cpp): the pan-speed pot writes
// continuously, so its EEPROM save is debounced like master volume.
extern void requestSettingsSave();

// THE player -> clip resolver. Players 4-7 stream from SD and have no clip
// parameters; there is deliberately no fallback to another player's clip.
AudioPlayClip *clipForPlayer(uint8_t player) {
  switch (player) {
  case 0:
    return &playclip1;
  case 1:
    return &playclip2;
  case 2:
    return &playclip3;
  case 3:
    return &playclip4;
  default:
    return nullptr;
  }
}

// ---- player parameters ----

float readVolume(uint8_t player) {
  return settings.getPlayerVolume(player) / 100.0f;
}
void writeVolume(uint8_t player, float normalized) {
  int v = (int)(normalized * 100.0f);
  if (v < 0)
    v = 0;
  if (v > 100)
    v = 100;
  settings.setPlayerVolume(player, (float)v);
  // Per-player gain 0..1 (headroom is on sp_postmix_amp); smoothed to avoid zipper noise
  GainSmoother::setAmp(amplifiers[player], v / 100.0f);
}

float readPan(uint8_t player) {
  return settings.getPlayerPan(player);
}
void writePan(uint8_t player, float normalized) {
  applyPan(player, normalized);
  settings.setPlayerPan(player, normalized);
}

float readSpeed(uint8_t player) {
  if (player < 4) {
    AudioPlayClip *clip = clipForPlayer(player);
    if (clip)
      return clip->getSpeed() / PARAM_SPEED_MAX;
    return settings.getSpeedMin1() / PARAM_SPEED_MAX;
  }
  // SD players share the speedMin2 floor (no per-clip speed)
  return settings.getSpeedMin2() / PARAM_SPEED_MAX;
}
void writeSpeed(uint8_t player, float normalized) {
  float speed = normalized * PARAM_SPEED_MAX;
  if (player < 4) {
    settings.setSpeedMin1(speed);
    AudioPlayClip *clip = clipForPlayer(player);
    if (clip)
      clip->setSpeed(speed);
  } else {
    settings.setSpeedMin2(speed);
  }
}

float readLoopStart(uint8_t player) {
  AudioPlayClip *clip = clipForPlayer(player);
  return clip ? clip->getLoopStartNormalized() : 0.0f;
}
void writeLoopStart(uint8_t player, float normalized) {
  AudioPlayClip *clip = clipForPlayer(player);
  if (clip)
    clip->setLoopStartPoint(normalized);
}

float readLoopEnd(uint8_t player) {
  AudioPlayClip *clip = clipForPlayer(player);
  return clip ? clip->getLoopEndNormalized() : 0.0f;
}
void writeLoopEnd(uint8_t player, float normalized) {
  AudioPlayClip *clip = clipForPlayer(player);
  if (clip)
    clip->setLoopEndPoint(normalized);
}

float readLoopXFade(uint8_t player) {
  AudioPlayClip *clip = clipForPlayer(player);
  return clip ? clip->getLoopCrossFade() : 0.0f;
}
void writeLoopXFade(uint8_t player, float normalized) {
  AudioPlayClip *clip = clipForPlayer(player);
  if (clip)
    clip->setLoopCrossFade(normalized);
}

float readLoopEnable(uint8_t player) {
  AudioPlayClip *clip = clipForPlayer(player);
  return (clip && clip->isLooping()) ? 1.0f : 0.0f;
}
void writeLoopEnable(uint8_t player, float normalized) {
  AudioPlayClip *clip = clipForPlayer(player);
  if (clip)
    clip->loop(normalized >= 0.5f);
}

float readSampleStart(uint8_t player) {
  AudioPlayClip *clip = clipForPlayer(player);
  return clip ? clip->getStartPointNormalized() : 0.0f;
}
void writeSampleStart(uint8_t player, float normalized) {
  AudioPlayClip *clip = clipForPlayer(player);
  if (clip)
    clip->setStartPoint(normalized);
}

float readSampleEnd(uint8_t player) {
  AudioPlayClip *clip = clipForPlayer(player);
  return clip ? clip->getEndPointNormalized() : 0.0f;
}
void writeSampleEnd(uint8_t player, float normalized) {
  AudioPlayClip *clip = clipForPlayer(player);
  if (clip)
    clip->setEndPoint(normalized);
}

float readCvEnable(uint8_t player) {
  return settings.getPlayerCvEnabled(player) ? 1.0f : 0.0f;
}
void writeCvEnable(uint8_t player, float normalized) {
  settings.setPlayerCvEnabled(player, normalized >= 0.5f);
}

// ---- effects / input parameters ----

float readReverbTime(uint8_t player) {
  (void)player;
  return (settings.getFxReverbTime() - PARAM_REVERB_TIME_MIN) /
         (PARAM_REVERB_TIME_MAX - PARAM_REVERB_TIME_MIN);
}
void writeReverbTime(uint8_t player, float normalized) {
  (void)player;
  applyReverbTime(PARAM_REVERB_TIME_MIN +
                  normalized * (PARAM_REVERB_TIME_MAX - PARAM_REVERB_TIME_MIN));
}

float readReverbLevel(uint8_t player) {
  (void)player;
  return settings.getFxReverbLevel() / PARAM_LEVEL_MAX;
}
void writeReverbLevel(uint8_t player, float normalized) {
  (void)player;
  applyReverbLevel(normalized * PARAM_LEVEL_MAX);
}

float readReverbDamping(uint8_t player) {
  (void)player;
  return settings.getFxReverbDamping();
}
void writeReverbDamping(uint8_t player, float normalized) {
  (void)player;
  applyReverbDamping(normalized);
}

float readFxSend(uint8_t player) {
  (void)player;
  return settings.getPlayerToFxSend();
}
void writeFxSend(uint8_t player, float normalized) {
  (void)player;
  applySend(normalized);
}

float readInputGain(uint8_t player) {
  (void)player;
  return settings.getFxInputGain() / PARAM_INPUT_GAIN_MAX;
}
void writeInputGain(uint8_t player, float normalized) {
  (void)player;
  applyInputGain(normalized * PARAM_INPUT_GAIN_MAX);
}

float readI2s2Volume(uint8_t player) {
  (void)player;
  return settings.getI2s2Volume() / PARAM_LEVEL_MAX;
}
void writeI2s2Volume(uint8_t player, float normalized) {
  (void)player;
  applyI2s2Volume(normalized * PARAM_LEVEL_MAX);
}

float readI2s2FxSend(uint8_t player) {
  (void)player;
  return settings.getI2s2FxSend();
}
void writeI2s2FxSend(uint8_t player, float normalized) {
  (void)player;
  applyI2s2FxSend(normalized);
}

float readUsbVolume(uint8_t player) {
  (void)player;
  return settings.getUsbVolume() / PARAM_LEVEL_MAX;
}
void writeUsbVolume(uint8_t player, float normalized) {
  (void)player;
  applyUsbVolume(normalized * PARAM_LEVEL_MAX);
}

float readUsbFxSend(uint8_t player) {
  (void)player;
  return settings.getUsbFxSend();
}
void writeUsbFxSend(uint8_t player, float normalized) {
  (void)player;
  applyUsbFxSend(normalized);
}

// ---- auto-pan (global: one animation over all players) ----

float readPanSpeed(uint8_t player) {
  (void)player;
  return settings.getPanSpeed();
}
void writePanSpeed(uint8_t player, float normalized) {
  (void)player;
  settings.setPanSpeed(normalized);
  // The pot moves continuously: persist through the debounced save (same
  // reasoning as master volume) instead of an EEPROM write per tick.
  requestSettingsSave();
}
float readPanMode(uint8_t player) {
  (void)player;
  return settings.getPanMode() ? 1.0f : 0.0f;
}
void writePanMode(uint8_t player, float normalized) {
  (void)player;
  settings.setPanMode(normalized >= 0.5f);
}

// ---- shared entry points ----

float paramRead(ParamId id, uint8_t player) {
  const ParamDef *def = paramDef(id);
  if (!def || !def->read)
    return 0.0f;
  float n = def->read(player);
  return n < 0.0f ? 0.0f : (n > 1.0f ? 1.0f : n);
}

void paramApply(ParamId id, uint8_t player, float normalized) {
  const ParamDef *def = paramDef(id);
  if (!def || !def->write)
    return;
  if (player > 7)
    player = 7;
  if (normalized < 0.0f)
    normalized = 0.0f;
  if (normalized > 1.0f)
    normalized = 1.0f;

  def->write(player, normalized);

  char displayValue[6];
  def->format(normalized, displayValue, sizeof(displayValue));
  // One notify per value change: the open page redraws through the table, and
  // on the home screen the move shows as the 3-char label + value overlay
  // (display_covenant.h).
  notifyHardwareParameter(id, def->label3, displayValue, paramEncoderFromNormalized(id, normalized),
                          (def->flags & PARAM_PLAYER_PAGE) ? (int)player : -1);

  // Persistence moments are unchanged: only the parameters that saved
  // immediately in the old switch carry PARAM_PERSIST. One call site now.
  if (def->flags & PARAM_PERSIST)
    settings.save();
}
