#ifndef SHARED_TYPES_H
#define SHARED_TYPES_H

// Platform-neutral shared types (ported for the Daisy Seed3 migration:
// no Arduino.h — fixed-size buffers instead of String, plain millis()
// counters instead of elapsedMillis).

#include <stdint.h>

// NB_PLAYERS fallback — the pure modules (PanAnimator, BankManager,
// AppState, ui/) use it without pulling in the audio-engine headers.
#ifndef NB_PLAYERS
#define NB_PLAYERS 8
#endif

// SD bank directory listing. Fixed buffers keep the struct POD and
// platform-neutral; 32 chars covers the FAT long-file names the /SAMPLES/
// banks use (longer names are truncated on listing). On the Seed3 the
// banks() table belongs in SDRAM (see BankManager.h).
struct Directories {
  char directory[24];
  char files[150][32];
  int numberFile;
};

/** Non-blocking loading animation state */
struct LoadingAnimation {
  uint32_t lastUpdateMs; // millis() of the last animation step
  int charIndex;
  bool active;
};

// Patch player data: the per-player parameters stored in a patch file.
// Shared by the patch file parser and the patch applier — one definition,
// no void* layout matching.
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

// Hardware-parameter overlay echo (label + formatted value, 2 s window).
// Defined by the display layer; declared here so dispatchers can call it.
void notifyHardwareParameter(int menuFunctionId, const char *label, const char *value,
                             int32_t encoderValue, int hardwarePlayer = -1);
void loadPlayerPatchSamples(const char *const samplePaths[8],
                            const PatchPlayerData *playerData = nullptr);

#endif // SHARED_TYPES_H