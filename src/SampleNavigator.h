#ifndef SampleNavigator_h
#define SampleNavigator_h

#include "Arduino.h"
#include <SD.h>

#define SAMPLEPLAYER_BASE_DIR "/SAMPLES/"
#define MAX_DIRECTORIES 20
#define MAX_FILES_PER_DIR 150
#define MAX_PATH_LEN 100

struct DirectoryEntry {
  char directory[64];
  char files[MAX_FILES_PER_DIR][16];
  int numberFile;
};

EXTMEM DirectoryEntry navigatorDirectories[MAX_DIRECTORIES];

class SampleNavigator {
private:
  DirectoryEntry *directories;
  char bankPaths[8][MAX_PATH_LEN];
  int totalDirs;
  int currentDir;
  int currentFile;

public:
  SampleNavigator()
      : directories(navigatorDirectories), totalDirs(0), currentDir(0), currentFile(0) {
    memset(directories, 0, sizeof(DirectoryEntry) * MAX_DIRECTORIES);
    memset(bankPaths, 0, sizeof(bankPaths));
  }

   void scan() {
     totalDirs = 0;
     currentDir = 0;
     currentFile = 0;
     File root = SD.open(SAMPLEPLAYER_BASE_DIR);
     if (!root)
       return;
     int rootFileCount = 0;
     scanRecursive(root, &totalDirs, &rootFileCount);
   }

  const char *currentDirectoryName() const {
    if (currentDir < 0 || currentDir >= totalDirs)
      return "";
    return directories[currentDir].directory;
  }

  const char *currentFileName() const {
    if (currentDir < 0 || currentDir >= totalDirs)
      return "";
    if (currentFile < 0 || currentFile >= directories[currentDir].numberFile)
      return "";
    return directories[currentDir].files[currentFile];
  }

  int numDirectories() const {
    return totalDirs;
  }
  int numFiles() const {
    return directories[currentDir].numberFile;
  }
  int getCurrentDir() const {
    return currentDir;
  }
  int getCurrentFile() const {
    return currentFile;
  }

  void selectDirectory(int idx) {
    if (idx < 0)
      idx = 0;
    if (idx >= totalDirs)
      idx = totalDirs - 1;
    currentDir = idx;
    currentFile = 0;
  }

  void selectFile(int idx) {
    int max = directories[currentDir].numberFile;
    if (idx < 0)
      idx = 0;
    if (idx >= max)
      idx = max - 1;
    currentFile = idx;
  }

  const char *getBankPath(int playerIndex) const {
    if (playerIndex < 0 || playerIndex >= 8)
      return "";
    return bankPaths[playerIndex];
  }

  void setBankPath(int playerIndex, const char *path) {
    if (playerIndex < 0 || playerIndex >= 8)
      return;
    strncpy(bankPaths[playerIndex], path, MAX_PATH_LEN - 1);
    bankPaths[playerIndex][MAX_PATH_LEN - 1] = '\0';
  }

  void buildBankPath(int playerIndex) {
    snprintf(bankPaths[playerIndex], MAX_PATH_LEN, "%s%s/%s", SAMPLEPLAYER_BASE_DIR,
             directories[currentDir].directory, directories[currentDir].files[currentFile]);
  }

private:
   void scanRecursive(File dir, int *dirCount, int *fileCount) {
     while (true) {
       File entry = dir.openNextFile();
       if (!entry) {
         if (*dirCount > 0 && *dirCount < MAX_DIRECTORIES) {
           directories[*dirCount].numberFile = *fileCount;
         }
         break;
       }
       if (entry.isDirectory()) {
         if (*dirCount < MAX_DIRECTORIES) {
           strncpy(directories[*dirCount].directory, entry.name(),
                   sizeof(directories[*dirCount].directory) - 1);
           directories[*dirCount].directory[sizeof(directories[*dirCount].directory) - 1] = '\0';
           (*dirCount)++;
           int subFileCount = 0;
           scanRecursive(entry, dirCount, &subFileCount);
         }
       } else {
         if (*fileCount < MAX_FILES_PER_DIR && *dirCount > 0 && *dirCount < MAX_DIRECTORIES) {
           strncpy(directories[*dirCount].files[*fileCount], entry.name(),
                   sizeof(directories[*dirCount].files[*fileCount]) - 1);
           directories[*dirCount]
             .files[*fileCount][sizeof(directories[*dirCount].files[*fileCount]) - 1] = '\0';
           (*fileCount)++;
         }
       }
       entry.close();
     }
   }
};

#endif
