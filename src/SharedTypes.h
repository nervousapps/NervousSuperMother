#ifndef SHARED_TYPES_H
#define SHARED_TYPES_H

#include <Arduino.h>

struct Directories {
  String directory;
  String files[150];
  int numberFile;
};

void notifyHardwareParameter(int menuFunctionId, const char *label, const char *value,
                             long encoderValue, int hardwarePlayer = -1);
void loadPlayerPatchSamples(const char *const samplePaths[8]);

#endif