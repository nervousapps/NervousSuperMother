#ifndef SHARED_TYPES_H
#define SHARED_TYPES_H

#include <Arduino.h>

struct Directories {
  String directory;
  String files[150];
  int numberFile;
};

#endif