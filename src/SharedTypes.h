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

/**
 * Idle screen navigation state machine (3 states).
 * Encoder 1 + Button 1 navigate: PLAYER_SELECT -> BANK_SELECT -> SAMPLE_SELECT
 */
enum IdleNavState : uint8_t { NAV_PLAYER_SELECT = 0, NAV_BANK_SELECT = 1, NAV_SAMPLE_SELECT = 2 };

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