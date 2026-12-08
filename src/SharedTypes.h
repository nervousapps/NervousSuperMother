#ifndef SHARED_TYPES_H
#define SHARED_TYPES_H

#include <Arduino.h>

// Forward declaration for NB_PLAYERS (avoid including AudioConnections.h)
#ifndef NB_PLAYERS
#define NB_PLAYERS 8
#endif

struct Directories {
  String directory;
  String files[150];
  int numberFile;
};

// IdleNavState moved to UiContext.h (the UI context owns the nav machine).

/** Non-blocking loading animation state */
struct LoadingAnimation {
  elapsedMillis lastUpdate;
  int charIndex;
  bool active;
};

// Patch player data: the per-player parameters stored in a patch file.
// Shared by the patch file parser (menu/MenuCallbacks.cpp) and the patch
// applier (SamplePlayer.h) — one definition, no void* layout matching.
struct PatchPlayerData {
  char samplePath[100] = {};
  int volume = 50;          // 0-100
  int pan = 512;            // 0-1023 (0.0-1.0)
  int speed = 100;          // 0-500 (0.0-5.0 * 100)
  int loopStart = 0;        // 0-100 (%)
  int loopEnd = 100;        // 0-100 (%)
  int loopXFade = 0;        // 0-100 (%)
  bool loopEnabled = false; // 0/1
  bool cvEnabled = true;    // 0/1
  int fxSend = 0;           // 0-255 (0.0-1.0)
  int sampleStart = 0;      // 0-100 (%)
  int sampleEnd = 100;      // 0-100 (%)
};

void notifyHardwareParameter(int menuFunctionId, const char *label, const char *value,
                             long encoderValue, int hardwarePlayer = -1);
void loadPlayerPatchSamples(const char *const samplePaths[8],
                            const PatchPlayerData *playerData = nullptr);

#endif