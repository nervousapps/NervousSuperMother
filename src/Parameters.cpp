// ============================================================
// Parameter wiring (target only): reads from the live owner when one exists
// (AudioEngine for players/FX, settings otherwise), writes through the
// engine's write* methods. Pure table/format/conversions live in
// ParametersFormat.cpp.
// ============================================================

#include "AudioEngine.h"
#include "GainSmoother.h"
#include "Parameters.h"
#include "Settings.h"
#include "SharedTypes.h"

using namespace nsg::audio;

// Debounced settings.save() driver (main.cpp): the pan-speed pot writes
// continuously, so its EEPROM save is debounced like master volume.
extern void requestSettingsSave();

// THE player -> clip resolver. Players 4-7 stream from SD and have no clip
// parameters; there is deliberately no fallback to another player's clip.
nsg::audio::AudioPlayClip *clipForPlayer(uint8_t player) {
  return AudioEngine::instance().clipForPlayer(player);
}

// ---- player parameters ----

float readVolume(uint8_t player) {
  return AudioEngine::instance().readVolume(player);
}
void writeVolume(uint8_t player, float normalized) {
  AudioEngine::instance().writeVolume(player, normalized);
}

float readPan(uint8_t player) {
  return AudioEngine::instance().readPan(player);
}
void writePan(uint8_t player, float normalized) {
  AudioEngine::instance().writePan(player, normalized);
}

float readSpeed(uint8_t player) {
  return AudioEngine::instance().readSpeed(player);
}
void writeSpeed(uint8_t player, float normalized) {
  AudioEngine::instance().writeSpeed(player, normalized);
}

float readLoopStart(uint8_t player) {
  return AudioEngine::instance().readLoopStart(player);
}
void writeLoopStart(uint8_t player, float normalized) {
  AudioEngine::instance().writeLoopStart(player, normalized);
}

float readLoopEnd(uint8_t player) {
  return AudioEngine::instance().readLoopEnd(player);
}
void writeLoopEnd(uint8_t player, float normalized) {
  AudioEngine::instance().writeLoopEnd(player, normalized);
}

float readLoopXFade(uint8_t player) {
  return AudioEngine::instance().readLoopXFade(player);
}
void writeLoopXFade(uint8_t player, float normalized) {
  AudioEngine::instance().writeLoopXFade(player, normalized);
}

float readLoopEnable(uint8_t player) {
  return AudioEngine::instance().readLoopEnable(player);
}
void writeLoopEnable(uint8_t player, float normalized) {
  AudioEngine::instance().writeLoopEnable(player, normalized);
}

float readSampleStart(uint8_t player) {
  return AudioEngine::instance().readSampleStart(player);
}
void writeSampleStart(uint8_t player, float normalized) {
  AudioEngine::instance().writeSampleStart(player, normalized);
}

float readSampleEnd(uint8_t player) {
  return AudioEngine::instance().readSampleEnd(player);
}
void writeSampleEnd(uint8_t player, float normalized) {
  AudioEngine::instance().writeSampleEnd(player, normalized);
}

float readCvEnable(uint8_t player) {
  return AudioEngine::instance().readCvEnable(player);
}
void writeCvEnable(uint8_t player, float normalized) {
  AudioEngine::instance().writeCvEnable(player, normalized);
}

// ---- effects / input parameters ----

float readReverbTime(uint8_t player) {
  (void)player;
  return AudioEngine::instance().readReverbTime(player);
}
void writeReverbTime(uint8_t player, float normalized) {
  (void)player;
  AudioEngine::instance().writeReverbTime(player, normalized);
}

float readReverbLevel(uint8_t player) {
  (void)player;
  return AudioEngine::instance().readReverbLevel(player);
}
void writeReverbLevel(uint8_t player, float normalized) {
  (void)player;
  AudioEngine::instance().writeReverbLevel(player, normalized);
}

float readReverbDamping(uint8_t player) {
  (void)player;
  return AudioEngine::instance().readReverbDamping(player);
}
void writeReverbDamping(uint8_t player, float normalized) {
  (void)player;
  AudioEngine::instance().writeReverbDamping(player, normalized);
}

float readFxSend(uint8_t player) {
  (void)player;
  return AudioEngine::instance().readFxSend(player);
}
void writeFxSend(uint8_t player, float normalized) {
  (void)player;
  AudioEngine::instance().writeFxSend(player, normalized);
}

float readInputGain(uint8_t player) {
  (void)player;
  return AudioEngine::instance().readInputGain(player);
}
void writeInputGain(uint8_t player, float normalized) {
  (void)player;
  AudioEngine::instance().writeInputGain(player, normalized);
}

float readI2s2Volume(uint8_t player) {
  (void)player;
  return AudioEngine::instance().readI2s2Volume(player);
}
void writeI2s2Volume(uint8_t player, float normalized) {
  (void)player;
  AudioEngine::instance().writeI2s2Volume(player, normalized);
}

float readI2s2FxSend(uint8_t player) {
  (void)player;
  return AudioEngine::instance().readI2s2FxSend(player);
}
void writeI2s2FxSend(uint8_t player, float normalized) {
  (void)player;
  AudioEngine::instance().writeI2s2FxSend(player, normalized);
}

float readUsbVolume(uint8_t player) {
  (void)player;
  return AudioEngine::instance().readUsbVolume(player);
}
void writeUsbVolume(uint8_t player, float normalized) {
  (void)player;
  AudioEngine::instance().writeUsbVolume(player, normalized);
}

float readUsbFxSend(uint8_t player) {
  (void)player;
  return AudioEngine::instance().readUsbFxSend(player);
}
void writeUsbFxSend(uint8_t player, float normalized) {
  (void)player;
  AudioEngine::instance().writeUsbFxSend(player, normalized);
}

// ---- auto-pan (global: one animation over all players) ----

float readPanSpeed(uint8_t player) {
  (void)player;
  return AudioEngine::instance().readPanSpeed(player);
}
void writePanSpeed(uint8_t player, float normalized) {
  (void)player;
  AudioEngine::instance().writePanSpeed(player, normalized);
  // The pot moves continuously: persist through the debounced save (same
  // reasoning as master volume) instead of an EEPROM write per tick.
  requestSettingsSave();
}
float readPanMode(uint8_t player) {
  (void)player;
  return AudioEngine::instance().readPanMode(player);
}
void writePanMode(uint8_t player, float normalized) {
  (void)player;
  AudioEngine::instance().writePanMode(player, normalized);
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
  // (src/ui/OledCovenant.h).
  notifyHardwareParameter(id, def->label3, displayValue,
                          paramEncoderFromNormalized(id, normalized),
                          (def->flags & PARAM_PLAYER_PAGE) ? (int)player : -1);

  // Persistence moments are unchanged: only the parameters that saved
  // immediately in the old switch carry PARAM_PERSIST. One call site now.
  if (def->flags & PARAM_PERSIST)
    settings.save();
}
