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

void notifyHardwareParameter(int menuFunctionId, const char *label, const char *value,
                             long encoderValue, int hardwarePlayer = -1);
void loadPlayerPatchSamples(const char *const samplePaths[8], const void *playerData = nullptr);

#endif