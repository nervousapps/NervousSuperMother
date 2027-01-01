// Patch store implementation (target-only — see PatchStore.h). The T41
// reference is src/menu/MenuCallbacks.cpp (readPatchPlayerData + the save
// body of UI_func_patch_save); the line format is unchanged.

// The bank table lives in SDRAM (main.cpp owns the instance) — the macro
// must be set before BankManager.h.
#define NSG_BANKS_SDRAM_STORAGE 1

#include "PatchStore.h"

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

// Trim + parse a patch field as an integer (the Arduino String::toInt
// semantics the T41 parser had: leading whitespace skipped, optional sign,
// digits; 0 when no digits).
static int fieldInt(const char *s, size_t len) {
  while (len > 0 && (*s == ' ' || *s == '\t')) {
    s++;
    len--;
  }
  int sign = 1;
  if (len > 0 && (*s == '-' || *s == '+')) {
    if (*s == '-')
      sign = -1;
    s++;
    len--;
  }
  int value = 0;
  bool any = false;
  while (len > 0 && *s >= '0' && *s <= '9') {
    value = value * 10 + (*s - '0');
    s++;
    len--;
    any = true;
  }
  return any ? sign * value : 0;
}

// Strip trailing whitespace (\r\n from the line reader) in place; returns
// the trimmed length.
static size_t trimLine(char *s) {
  size_t len = strlen(s);
  while (len > 0 && (s[len - 1] == ' ' || s[len - 1] == '\t' ||
                     s[len - 1] == '\r' || s[len - 1] == '\n'))
    len--;
  s[len] = '\0';
  return len;
}

// One pipe-delimited line -> PatchPlayerData (the T41 field order).
static void parsePatchLine(char *line, PatchPlayerData &out) {
  trimLine(line);
  if (!strchr(line, '|')) {
    // Legacy format: the whole line is the sample path; the other fields
    // keep their PatchPlayerData defaults.
    snprintf(out.samplePath, sizeof(out.samplePath), "%s", line);
    return;
  }

  char pathBuf[100] = {};
  const char *p = line;
  int field = 0;
  while (field <= 11) {
    char *pipe = strchr(p, '|');
    size_t len = pipe ? (size_t)(pipe - p) : strlen(p);
    // Trim the field (trailing whitespace first, then leading).
    while (len > 0 && (p[len - 1] == ' ' || p[len - 1] == '\t' ||
                       p[len - 1] == '\r'))
      len--;
    while (len > 0 && (*p == ' ' || *p == '\t')) {
      p++;
      len--;
    }
    switch (field) {
    case 0:
      snprintf(pathBuf, sizeof(pathBuf), "%.*s", (int)len, p);
      break;
    case 1:
      out.volume = fieldInt(p, len);
      break;
    case 2:
      out.pan = fieldInt(p, len);
      break;
    case 3:
      out.speed = fieldInt(p, len);
      break;
    case 4:
      out.loopStart = fieldInt(p, len);
      break;
    case 5:
      out.loopEnd = fieldInt(p, len);
      break;
    case 6:
      out.loopXFade = fieldInt(p, len);
      break;
    case 7:
      out.loopEnabled = (fieldInt(p, len) != 0);
      break;
    case 8:
      out.cvEnabled = (fieldInt(p, len) != 0);
      break;
    case 9:
      out.fxSend = fieldInt(p, len);
      break;
    case 10:
      out.sampleStart = fieldInt(p, len);
      break;
    case 11:
      out.sampleEnd = fieldInt(p, len);
      break;
    default:
      break;
    }
    field++;
    if (!pipe)
      break;
    p = pipe + 1;
  }
  snprintf(out.samplePath, sizeof(out.samplePath), "%s", pathBuf);
}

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

    snprintf(line, sizeof(line),
             "%s|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d",
             banks().editableBank[player], volume, pan, speedInt, loopStart,
             loopEnd, loopXFade, loopEnabled, cvEnabled, fxSend, sampleStart,
             sampleEnd);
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