#ifndef NSG_UI_CLIP_LOAD_CONTROLLER_H
#define NSG_UI_CLIP_LOAD_CONTROLLER_H

// ============================================================
// CLIP LOAD CONTROLLER — target-only orchestration of SD -> SDRAM clip
// loads + the patch chain (Phase 4).
//
// The T41 equivalent lived in src/SamplePlayer.h (load_sd_sample /
// loadNextPatchSample / loadPlayerPatchSamples / updateLoadingAnimation on
// top of WavClipLoader + recordclips[]). This is the Daisy port:
//
//   - The loader is src/audio/ClipLoader.h (FatFS + WavParser + non-blocking
//     ClipLoaderCore), the clip buffers are four SDRAM int16 arrays at the
//     Teensy parity capacity (kClipMaxSamples, ~22 s each).
//   - Completion attaches the clip through AudioEngine::onClipLoaded
//     (setClip under the seqlock), flashes the OK tick and applies the
//     pending patch parameters, then resumes the patch chain.
//   - The spinner is the covenant SpinnerState (player-box spot).
//
// The control loop calls update() at ~1 kHz; nothing here runs in the audio
// ISR (FatFS + the loader are control-loop side, like the T41).
// ============================================================

#include "AppState.h"     // appState() (loadingClipIndex, okFlash, patch chain)
#include "OledCovenant.h" // SpinnerState, okFlash*
#include "SharedTypes.h"

#include "audio/ClipLoader.h"

#include <stdint.h>

namespace nsg {
namespace ui {

class ClipLoadController {
public:
  static ClipLoadController &instance();

  // The SDRAM clip buffer for players 0-3 (nullptr for the SD stream
  // players 4-7 — they never load into SDRAM).
  int16_t *clipBuffer(uint8_t player);

  // Start loading `path` into player (0-3). False when it cannot start
  // (not a clip player, a load already running, or the file is missing /
  // not a loadable WAV — the caller shows the error). On success the
  // spinner runs until update() completes it.
  bool begin(uint8_t player, const char *path, uint32_t nowMs);

  // One control-loop pass: tick the spinner, advance the loader; on
  // completion attach the clip, flash OK, apply pending patch params and
  // resume the patch chain.
  void update(uint32_t nowMs);

  bool isLoading() const { return appState().loadingClipIndex >= 0; }
  int loadingPlayer() const { return appState().loadingClipIndex; }

  SpinnerState &spinner() { return spinner_; }

  // Patch chain entry (the T41 loadPlayerPatchSamples): stop + clear every
  // player, apply the patch's per-player parameters through the parameter
  // table, assign the SD players' paths (assigning IS the load for them),
  // and queue sequential clip loads for players 0-3. `patchData` may be
  // null (paths only — the legacy patch format).
  void loadPlayerPatchSamples(const char *const samplePaths[8],
                              const PatchPlayerData *patchData,
                              uint32_t nowMs);

private:
  ClipLoadController() {}

  nsg::audio::ClipLoader loader_;
  SpinnerState spinner_;

  void loadNextPatchSample(uint32_t nowMs);
  void applyPendingPatchParams(uint8_t player);
};

} // namespace ui
} // namespace nsg

#endif // NSG_UI_CLIP_LOAD_CONTROLLER_H