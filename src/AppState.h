#ifndef APP_STATE_H
#define APP_STATE_H

// Raw application state (Daisy Seed3 port: no Arduino.h, no Teensy clip
// loader — the SDRAM clip loader belongs to the audio engine, Phase 2;
// AppState only carries the load state the UI polls).

#include "SharedTypes.h"
#include "OledCovenant.h" // nsg::ui::OkFlashState (the Phase 4 covenant rewrite)

class AppState {
public:
  // Current page editing value (encoder position model). Screen identity
  // (menu / active page) lives in UiContext.h.
  int32_t enc0Val = 0;

  // Player selection state
  volatile int32_t playerIndex = 0;

  // SD directory/file selection
  int numDirectory = 0;
  int numFile = 0;

  // Samples menu state: 0 = folder list, 1 = sample list; cursor within it.
  uint8_t sampleMenuLevel = 0;
  uint8_t sampleMenuCursor = 0;

  // Non-blocking sample loading state. The loader itself lives in the audio
  // engine (SDRAM ClipLoader); the UI watches loadingClipIndex + animation.
  int32_t loadingClipIndex = -1;
  LoadingAnimation loadingAnimation = {0, 0, false};

  // Patch sample loading
  char patchSamplePaths[NB_PLAYERS][100] = {};
  bool patchSampleLoadActive = false;
  uint8_t nextPatchSampleIndex = 0;
  // Pending sample start/end points from patch (normalized 0..1)
  float patchSampleStart[NB_PLAYERS] = {0.0f};
  float patchSampleEnd[NB_PLAYERS] = {1.0f};
  // Pending loop points and settings from patch
  float patchLoopStart[NB_PLAYERS] = {0.0f};
  float patchLoopEnd[NB_PLAYERS] = {1.0f};
  float patchLoopXFade[NB_PLAYERS] = {0.0f};
  bool patchLoopEnabled[NB_PLAYERS] = {false};

  // "Sample loaded" confirmation: flashes the OK tick twice at the
  // player-number spot. Started by the loader, ticked from the control
  // loop, read by the renderers (see ui/OledCovenant.h).
  nsg::ui::OkFlashState okFlash;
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