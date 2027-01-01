// Patch store implementation (target-only — see PatchStore.h). The T41
// reference is src/menu/MenuCallbacks.cpp (readPatchPlayerData + the save
// body of UI_func_patch_save); the line format is unchanged. The pure
// parse/format core is PatchStoreCore.h (host-tested in test_patch_store —
// the Phase 5 T41 cross-compatibility suite).

// The bank table lives in SDRAM (main.cpp owns the instance) — the macro
// must be set before BankManager.h.
#define NSG_BANKS_SDRAM_STORAGE 1

#include "PatchStore.h"
#include "PatchStoreCore.h"

#include "audio/AudioPlayClip.h" // clip point getters (complete type)

#include "BankManager.h"
#include "Parameters.h"
#include "Settings.h"

#include "ff.h"

#include <stdio.h>
#include <string.h>

namespace nsg {
namespace ui {

using nsg::audio::AudioPlayClip;

void buildPatchPath(uint8_t slot, char *buf, size_t size) {
  snprintf(buf, size, "%s/PATCH%02u.patch", PATCH_DIRECTORY,
           (unsigned)(slot + 1));
}

static bool fileExists(const char *path) {
  FILINFO fno;
  return f_stat(path, &fno) == FR_OK;
}

bool patchSlotExists(uint8_t slot) {
  char path[32];
  buildPatchPath(slot, path, sizeof(path));
  return fileExists(path);
}

// ---- parsing ----
//
// The line parser lives in PatchStoreCore.h (pure, host-tested): the
// T41 cross-compatibility semantics (CRLF trimming, String::trim,
// String::toInt, the legacy path-only format, per-line defaults) are
// pinned by test/test_patch_store.

bool readPatchPlayerData(const char *path, PatchPlayerData playerData[8]) {
  FIL f;
  if (f_open(&f, path, FA_READ) != FR_OK)
    return false;

  char line[256];
  for (uint8_t player = 0; player < 8; player++) {
    if (f_gets(line, sizeof(line), &f) == NULL)
      break; // Truncated patch: the remaining players keep their defaults.
    parsePatchLine(line, playerData[player]);
  }

  f_close(&f);
  return true;
}

// ---- saving ----

bool patchSave(uint8_t slot, char *status, size_t statusSize) {
  // Validation (the T41 UI_func_patch_save): SD present, at least one
  // player has a sample, and every assigned sample path still exists.
  bool hasSamples = false;
  bool saveReady = banks().hasSD;
  for (uint8_t player = 0; player < NB_PLAYERS; player++) {
    if (banks().editableBank[player][0] != '\0') {
      hasSamples = true;
      if (!fileExists(banks().editableBank[player]))
        saveReady = false;
    }
  }
  saveReady = saveReady && hasSamples;
  if (!saveReady) {
    snprintf(status, statusSize, "%s",
             banks().hasSD ? "No valid samples" : "SD unavailable");
    return false;
  }

  FILINFO fno;
  if (f_stat(PATCH_DIRECTORY, &fno) != FR_OK)
    f_mkdir(PATCH_DIRECTORY);

  char path[32];
  buildPatchPath(slot, path, sizeof(path));
  f_unlink(path); // overwrite (the T41 removed the file first)

  FIL f;
  if (f_open(&f, path, FA_CREATE_ALWAYS | FA_WRITE) != FR_OK) {
    snprintf(status, statusSize, "Save failed");
    return false;
  }

  for (uint8_t player = 0; player < 8; player++) {
    char line[256];

    int volume = (int)settings.getPlayerVolume(player);
    int pan = (int)(settings.getPlayerPan(player) * 1023.0f);

    // Speed: per-player for clip players (0-3), global for SD players
    // (4-7) — the T41 split.
    float speed;
    int speedInt;
    if (player < 4) {
      AudioPlayClip *clip = clipForPlayer(player);
      speed = clip ? clip->getSpeed() : 1.0f;
      speedInt = (int)(speed * 100.0f);
    } else {
      speed = settings.getSpeedMin2();
      speedInt = (int)(speed * 100.0f);
    }

    // Loop/sample points come from the clip (only valid for players 0-3).
    int loopStart = 0, loopEnd = 100, loopXFade = 0, loopEnabled = 0;
    int sampleStart = 0, sampleEnd = 100;
    if (player < 4) {
      AudioPlayClip *clip = clipForPlayer(player);
      if (clip) {
        loopStart = (int)(clip->getLoopStartNormalized() * 100.0f);
        loopEnd = (int)(clip->getLoopEndNormalized() * 100.0f);
        loopXFade = (int)(clip->getLoopCrossFade() * 100.0f);
        loopEnabled = clip->isLooping() ? 1 : 0;
        sampleStart = (int)(clip->getStartPointNormalized() * 100.0f);
        sampleEnd = (int)(clip->getEndPointNormalized() * 100.0f);
      }
    }

    int cvEnabled = settings.getPlayerCvEnabled(player) ? 1 : 0;
    // FX Send is global, but saved per-player for T41 compatibility.
    int fxSend = (int)(settings.getPlayerToFxSend() * 255.0f);

    // The T41 save format (byte-identical, pinned by test_patch_store);
    // the line terminator stays "\n" (the T41 println wrote "\r\n" — the
    // parser trims both).
    PatchLineValues values = {banks().editableBank[player], volume, pan,
                              speedInt, loopStart, loopEnd, loopXFade,
                              loopEnabled, cvEnabled, fxSend, sampleStart,
                              sampleEnd};
    formatPatchLine(line, sizeof(line), values);
    f_puts(line, &f);
    f_puts("\n", &f);
  }

  f_sync(&f);
  f_close(&f);
  snprintf(status, statusSize, "Patch saved");
  return true;
}

} // namespace ui
} // namespace nsg