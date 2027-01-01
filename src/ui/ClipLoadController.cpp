// Clip load controller implementation (target-only — see ClipLoadController.h).
// The T41 reference is src/SamplePlayer.h (load_sd_sample /
// loadNextPatchSample / loadPlayerPatchSamples / updateLoadingAnimation).

// The bank table lives in SDRAM (main.cpp owns the instance) — the macro
// must be set before BankManager.h so this TU links to that instance
// instead of constructing a second one.
#define NSG_BANKS_SDRAM_STORAGE 1

#include "ClipLoadController.h"

#include "AudioEngine.h"
#include "BankManager.h"
#include "Parameters.h"

#include "daisy_seed.h"

#include <string.h>

namespace nsg {
namespace ui {

using nsg::audio::AudioEngine;
using nsg::audio::AudioPlayClip;

// ---- the four SDRAM clip buffers (Teensy parity capacity) ----
//
// Raw NOLOAD storage in the D2/SDRAM domain: startup does not zero
// .sdram_bss, and zeroing ~7.8 MB at boot is unnecessary — buffer contents
// are only ever read after a successful load has written them (the clip
// length from the loader bounds playback), and nothing constructs into the
// storage. The capacity is kClipMaxSamples (7600 blocks x 128 ~ 22 s),
// the T41's AUDIO_RECORD_CLIP_MAX_LENGTH parity (ClipLoaderCore.h).
static int16_t clipBuffers[4][kClipMaxSamples] DSY_SDRAM_BSS
    __attribute__((aligned(4)));

int16_t *ClipLoadController::clipBuffer(uint8_t player) {
  return (player < 4) ? clipBuffers[player] : nullptr;
}

ClipLoadController &ClipLoadController::instance() {
  static ClipLoadController instance;
  return instance;
}

bool ClipLoadController::begin(uint8_t player, const char *path,
                               uint32_t nowMs) {
  if (player >= 4 || appState().loadingClipIndex >= 0)
    return false; // stream players never load; one load at a time

  AudioPlayClip *clip = clipForPlayer(player);
  if (clip)
    clip->stop();

  bool started = loader_.Begin(path, clipBuffer(player), kClipMaxSamples,
                               AudioEngine::instance().engineRate());
  if (!started) {
    // The T41 printed "! File not found !" and reset loadingClipIndex so a
    // failed load never stays latched (it gates every later load). The
    // caller shows the error on screen.
    return false;
  }

  appState().loadingClipIndex = player;
  appState().loadingAnimation.lastUpdateMs = nowMs;
  appState().loadingAnimation.charIndex = 0;
  appState().loadingAnimation.active = true;
  spinnerStart(spinner_, nowMs);
  return true;
}

void ClipLoadController::update(uint32_t nowMs) {
  spinnerTick(spinner_, nowMs);

  if (appState().loadingClipIndex < 0)
    return;

  if (!loader_.isFinished()) {
    loader_.Update();
    if (!loader_.isFinished())
      return; // still converting; next pass
  }

  // ---- finished ----
  uint8_t player = (uint8_t)appState().loadingClipIndex;
  if (loader_.wasSuccessful()) {
    AudioEngine::instance().onClipLoaded(player, clipBuffer(player),
                                         loader_.lengthSamples());
    // Confirm the load: the OK tick flashes twice at the player-number
    // spot (ticked from the control loop, drawn in place of the number).
    okFlashStart(appState().okFlash, nowMs);
    // Apply ALL player parameters from the patch when this load is part of
    // a patch chain (the clip did not exist when the patch was applied).
    if (appState().patchSampleLoadActive)
      applyPendingPatchParams(player);
  }

  appState().loadingAnimation.active = false;
  spinnerStop(spinner_);
  // Reset so new loads can start (both patch and single-sample loads).
  appState().loadingClipIndex = -1;

  if (appState().patchSampleLoadActive)
    loadNextPatchSample(nowMs);
}

void ClipLoadController::loadNextPatchSample(uint32_t nowMs) {
  while (appState().nextPatchSampleIndex < 4) {
    uint8_t playerIndex = appState().nextPatchSampleIndex++;
    if (appState().patchSamplePaths[playerIndex][0] == '\0')
      continue;

    AudioPlayClip *clip = clipForPlayer(playerIndex);
    if (clip)
      clip->stop();

    if (loader_.Begin(appState().patchSamplePaths[playerIndex],
                      clipBuffer(playerIndex), kClipMaxSamples,
                      AudioEngine::instance().engineRate())) {
      appState().loadingClipIndex = playerIndex;
      appState().loadingAnimation.lastUpdateMs = nowMs;
      appState().loadingAnimation.charIndex = 0;
      appState().loadingAnimation.active = true;
      spinnerStart(spinner_, nowMs);
      return;
    }
    // A failed load must not stay latched: continue with the next player
    // (the T41 resumed the chain from load_sd_sample's failure path).
  }

  // Chain done.
  appState().patchSampleLoadActive = false;
  appState().loadingClipIndex = -1;
  // Players 5-8 never entered the SDRAM chain above: assigning their path
  // was the whole load. Confirm once the chain is done so every player the
  // patch touched gets the OK tick.
  bool sdPlayersLoaded = false;
  for (uint8_t playerIndex = 4; playerIndex < NB_PLAYERS; playerIndex++)
    if (appState().patchSamplePaths[playerIndex][0] != '\0')
      sdPlayersLoaded = true;
  memset(appState().patchSamplePaths, 0, sizeof(appState().patchSamplePaths));
  if (sdPlayersLoaded)
    okFlashStart(appState().okFlash, nowMs);
}

void ClipLoadController::applyPendingPatchParams(uint8_t player) {
  paramApply(PARAM_SAMPLE_START, player, appState().patchSampleStart[player]);
  paramApply(PARAM_SAMPLE_END, player, appState().patchSampleEnd[player]);
  paramApply(PARAM_LOOP_START, player, appState().patchLoopStart[player]);
  paramApply(PARAM_LOOP_END, player, appState().patchLoopEnd[player]);
  paramApply(PARAM_LOOP_XFADE, player, appState().patchLoopXFade[player]);
  paramApply(PARAM_LOOP_ENABLE, player,
             appState().patchLoopEnabled[player] ? 1.0f : 0.0f);
}

void ClipLoadController::loadPlayerPatchSamples(
    const char *const samplePaths[8], const PatchPlayerData *patchData,
    uint32_t nowMs) {
  memset(appState().patchSamplePaths, 0, sizeof(appState().patchSamplePaths));
  for (uint8_t playerIndex = 0; playerIndex < NB_PLAYERS; playerIndex++) {
    // Stop and clear first: players absent from the patch must not keep a
    // previously loaded clip (or a stale path the SD players 4-7 would
    // replay).
    AudioPlayClip *clip = clipForPlayer(playerIndex);
    if (clip)
      clip->stop();
    banks().editableBank[playerIndex][0] = '\0';

    if (samplePaths[playerIndex][0] == '\0')
      continue;

    snprintf(appState().patchSamplePaths[playerIndex],
             sizeof(appState().patchSamplePaths[playerIndex]), "%s",
             samplePaths[playerIndex]);
    snprintf(banks().editableBank[playerIndex],
             sizeof(banks().editableBank[playerIndex]), "%s",
             samplePaths[playerIndex]);

    if (patchData) {
      const PatchPlayerData &data = patchData[playerIndex];

      // Every parameter goes through the parameter table (one owner, one
      // range, one formatting) instead of hand-written settings/audio
      // writes.
      paramApply(PARAM_VOLUME, playerIndex, data.volume / 100.0f);
      paramApply(PARAM_PAN, playerIndex, data.pan / 1023.0f);
      paramApply(PARAM_SPEED, playerIndex,
                 data.speed / 100.0f / PARAM_SPEED_MAX);
      paramApply(PARAM_CV_ENABLE, playerIndex, data.cvEnabled ? 1.0f : 0.0f);

      // FX Send is a global setting: apply once (first player).
      if (playerIndex == 0)
        paramApply(PARAM_FX_SEND, playerIndex, data.fxSend / 255.0f);

      // Clip parameters: apply immediately if a clip is already loaded;
      // otherwise the async loading path applies them after the load.
      if (clip && clip->getClipLength() > 0) {
        paramApply(PARAM_SAMPLE_START, playerIndex, data.sampleStart / 100.0f);
        paramApply(PARAM_SAMPLE_END, playerIndex, data.sampleEnd / 100.0f);
        paramApply(PARAM_LOOP_START, playerIndex, data.loopStart / 100.0f);
        paramApply(PARAM_LOOP_END, playerIndex, data.loopEnd / 100.0f);
        paramApply(PARAM_LOOP_XFADE, playerIndex, data.loopXFade / 100.0f);
        paramApply(PARAM_LOOP_ENABLE, playerIndex,
                   data.loopEnabled ? 1.0f : 0.0f);
      }

      // Store for the async loading path (when the sample is not loaded
      // yet).
      appState().patchSampleLoadActive = true;
      appState().patchSampleStart[playerIndex] = data.sampleStart / 100.0f;
      appState().patchSampleEnd[playerIndex] = data.sampleEnd / 100.0f;
      appState().patchLoopStart[playerIndex] = data.loopStart / 100.0f;
      appState().patchLoopEnd[playerIndex] = data.loopEnd / 100.0f;
      appState().patchLoopXFade[playerIndex] = data.loopXFade / 100.0f;
      appState().patchLoopEnabled[playerIndex] = data.loopEnabled;
    }
  }

  appState().patchSampleLoadActive = true;
  appState().nextPatchSampleIndex = 0;
  loadNextPatchSample(nowMs);
}

} // namespace ui
} // namespace nsg