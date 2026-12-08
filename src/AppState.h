#ifndef APP_STATE_H
#define APP_STATE_H

#include "SharedTypes.h"
#include "custom-objects/wav_clip_loader.h"

class AppState {
public:
  // Encoder values
  long enc0Val = 0;
  long enc1Val = 0;

  // Menu/UI state
  bool menuActive = false;
  IdleNavState idleNavState = NAV_PLAYER_SELECT;

  // Control map context: menu function id whose page slider map currently
  // overrides SLIDE1-10 (0 = none, sliders follow the user control map)
  uint8_t activePageFunction = 0;

  // Base-screen list selection (idle screen, no menu open)
  uint8_t baseListIndex = 0;

  // Player selection state
  volatile long playerIndex = 0;

  // SD directory/file selection
  int numDirectory = 0;
  int numFile = 0;

  // SamplePlayer mode state
  int sampleplayerStateEnc0 = 0;
  int sampleplayerStateEnc1 = 1;

  // Encoder/navigation state
  long enc0Value = 0;
  bool inverted = false;

  // File browser level (0 = directory, 1 = file)
  byte fileBrowserLevel = 0;

  // Non-blocking sample loading state
  long loadingClipIndex = -1;
  int loadingRetryCount = 0;
  bool sampleLoadSuccess = false;
  LoadingAnimation loadingAnimation = {0, 0, false};
  elapsedMillis sampleLoadSuccessTimer;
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
  bool patchCvEnabled[NB_PLAYERS] = {true};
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