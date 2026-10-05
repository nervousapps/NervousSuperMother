#ifndef BANK_MANAGER_H
#define BANK_MANAGER_H

#include "SharedTypes.h"
#include <Arduino.h>
#include <SD.h>

class BankManager {
public:
  Directories directoriesList[20];
  int totalDirectories = 0;
  char editableBank[NB_PLAYERS][100] = {};
  boolean hasSD = false;
  const char *sampleplayerBaseDir = "/SAMPLES/";

  void openSDCard() {
    if (!SD.begin(BUILTIN_SDCARD)) {
      hasSD = false;
      return;
    }
    hasSD = true;
    listDirectories(SD.open("/SAMPLES/"));
  }

  void init_sd_card() {
    openSDCard();
  }

  void listDirectories(File dir) {
    if (!dir) return;
    totalDirectories = 0;
    
    while (true) {
      File entry = dir.openNextFile();
      if (!entry) break;
      
      if (entry.isDirectory()) {
        directoriesList[totalDirectories].directory = String(entry.name());
        directoriesList[totalDirectories].numberFile = 0;
        
        // Build full path for subdirectory
        char fullPath[100];
        snprintf(fullPath, sizeof(fullPath), "%s/%s", sampleplayerBaseDir, directoriesList[totalDirectories].directory.c_str());
        
        // Open subdirectory to count WAV files (no nested dirs)
        File subDir = SD.open(fullPath);
        if (subDir) {
          int fileCount = 0;
          while (true) {
            File fileEntry = subDir.openNextFile();
            if (!fileEntry) break;
            if (!fileEntry.isDirectory()) {
              String fileName = fileEntry.name();
              if (fileName.endsWith(".WAV") || fileName.endsWith(".wav")) {
                directoriesList[totalDirectories].files[fileCount] = fileName;
                fileCount++;
              }
            }
            fileEntry.close();
          }
          directoriesList[totalDirectories].numberFile = fileCount;
          subDir.close();
        }
        
        totalDirectories++;
        if (totalDirectories >= 20) break;
      }
      entry.close();
    }
    dir.close();
  }
};

inline BankManager &banks() {
  static BankManager instance;
  return instance;
}

#endif // BANK_MANAGER_H