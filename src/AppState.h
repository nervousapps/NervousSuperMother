#ifndef APP_STATE_H
#define APP_STATE_H

#include "SharedTypes.h"
#include "custom-objects/wav_clip_loader.h"
#include "display_covenant.h"

class AppState {
public:
  // Current page editing value (encoder position model). Screen identity
  // (menu / active page / nav state / base list index) lives in UiContext.h.
  long enc0Val = 0;

  // Player selection state
  volatile long playerIndex = 0;

  // SD directory/file selection
  int numDirectory = 0;
  int numFile = 0;

  // Samples menu state: 0 = folder list, 1 = sample list; cursor within it.
  uint8_t sampleMenuLevel = 0;
  uint8_t sampleMenuCursor = 0;

  // Non-blocking sample loading state
  long loadingClipIndex = -1;
  LoadingAnimation loadingAnimation = {0, 0, false};
  WavClipLoader sampleClipLoader;

  // Patch sample loading
  char patchSamplePaths[NB_PLAYERS][100] = {};
  bool patchSampleLoadActive = false;
  byte nextPatchSampleIndex = 0;
  // Pending sample start/end points from patch (normalized 0..1)
  float patchSampleStart[NB_PLAYERS] = {0.0f};
  float patchSampleEnd[NB_PLAYERS] = {1.0f};
  // Pending loop points and settings from patch
  float patchLoopStart[NB_PLAYERS] = {0.0f};
  float patchLoopEnd[NB_PLAYERS] = {1.0f};
  float patchLoopXFade[NB_PLAYERS] = {0.0f};
  bool patchLoopEnabled[NB_PLAYERS] = {false};

  // "Sample loaded" confirmation: flashes the OK tick twice at the
  // player-number spot (col 17 row 1). Started by the loader, ticked from
  // loop(), read by the renderers (see display_covenant.h).
  OkFlashState okFlash;
};

/**
 * Singleton accessor for AppState.
 * Returns a reference to the single AppState instance.
 */
inline AppState &appState() {
  static AppState instance;
  return instance;
}

#endif // APP_STATE_H