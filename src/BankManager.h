#ifndef BANK_MANAGER_H
#define BANK_MANAGER_H

// ============================================================
// BANK MANAGER — /SAMPLES/ bank listing
//
// Daisy port (Phase 1): libDaisy FatFS instead of Arduino SD. Mounting is
// owned by the engine (SdmmcHandler + FatFSInterface — see
// src/bringup/main.cpp for the pattern); BankManager scans the mounted
// /SAMPLES/ tree into the bank table. Same layout as the Teensy build:
// one subdirectory per bank, WAV files inside (T41 SD cards stay
// interchangeable).
//
// Memory note: the 20-bank table is ~96 KB. On the Seed3 (BOOT_SRAM) the
// banks() singleton should live in SDRAM — Phase 3 wiring places the
// instance there; until then it sits in .bss.
// ============================================================

#include "SharedTypes.h"

#include <ctype.h>
#include <stdio.h> // snprintf (self-contained: the scan builds paths)
#include <string.h>

#include "fatfs.h"

class BankManager {
public:
  static const int MAX_BANKS = 20;
  static const int MAX_FILES = 150;

  Directories directoriesList[MAX_BANKS];
  int totalDirectories = 0;
  char editableBank[NB_PLAYERS][100] = {};
  bool hasSD = false;
  const char *sampleplayerBaseDir = "/SAMPLES/";

  /**
   * Scan the mounted filesystem's /SAMPLES/ tree. Each subdirectory is a
   * bank; its WAV files are listed (case-insensitive .wav extension).
   * Call from the control loop after the filesystem is mounted — not from
   * the audio ISR (FatFS is single-threaded here; _USE_LFN uses a static
   * buffer).
   */
  void scan(FATFS &fs) {
    (void)fs; // the FATFS volume is mounted at "/" by the engine
    totalDirectories = 0;

    DIR dir;
    FILINFO fno;
    if (f_opendir(&dir, sampleplayerBaseDir) != FR_OK) {
      hasSD = false;
      return;
    }
    hasSD = true;

    for (;;) {
      FRESULT r = f_readdir(&dir, &fno);
      if (r != FR_OK || fno.fname[0] == 0) {
        break;
      }
      if (!(fno.fattrib & AM_DIR)) {
        continue;
      }
      if (strcmp(fno.fname, ".") == 0 || strcmp(fno.fname, "..") == 0) {
        continue;
      }
      if (totalDirectories >= MAX_BANKS) {
        break;
      }

      Directories &bank = directoriesList[totalDirectories];
      strncpy(bank.directory, fno.fname, sizeof(bank.directory) - 1);
      bank.directory[sizeof(bank.directory) - 1] = '\0';
      bank.numberFile = 0;

      // Count the WAV files inside the bank (no nested directories).
      char fullPath[160];
      snprintf(fullPath, sizeof(fullPath), "%s%s", sampleplayerBaseDir,
               bank.directory);
      DIR subDir;
      if (f_opendir(&subDir, fullPath) == FR_OK) {
        for (;;) {
          FRESULT r2 = f_readdir(&subDir, &fno);
          if (r2 != FR_OK || fno.fname[0] == 0) {
            break;
          }
          if (fno.fattrib & AM_DIR) {
            continue;
          }
          if (!endsWithWav(fno.fname)) {
            continue;
          }
          if (bank.numberFile < MAX_FILES) {
            strncpy(bank.files[bank.numberFile], fno.fname,
                    sizeof(bank.files[0]) - 1);
            bank.files[bank.numberFile][sizeof(bank.files[0]) - 1] = '\0';
            bank.numberFile++;
          }
        }
        f_closedir(&subDir);
      }

      totalDirectories++;
    }
    f_closedir(&dir);
  }

  // Teensy-build compatibility alias (mounting happens engine-side now).
  void init_sd_card(FATFS &fs) { scan(fs); }

private:
  // Case-insensitive ".wav" extension check. (The Teensy original matched
  // only the exact ".wav"/".WAV" suffixes.)
  static bool endsWithWav(const char *name) {
    size_t len = strlen(name);
    if (len < 4) {
      return false;
    }
    const char *ext = name + len - 4;
    if (ext[0] != '.') {
      return false;
    }
    return tolower((unsigned char)ext[1]) == 'w'
           && tolower((unsigned char)ext[2]) == 'a'
           && tolower((unsigned char)ext[3]) == 'v';
  }
};

// The bank table is ~97 KB (20 banks x 150 file names). On the Seed3 the
// target wiring (main.cpp) places the instance in SDRAM — the T41 EXTMEM
// equivalent — because DTCMRAM cannot hold it (link overflow). Host builds
// keep the plain static-local.
#ifdef NSG_BANKS_SDRAM_STORAGE
BankManager &banks(); // defined by the target wiring
#else
inline BankManager &banks() {
  static BankManager instance;
  return instance;
}
#endif

#endif // BANK_MANAGER_H