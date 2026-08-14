#ifndef InputScanner_h
#define InputScanner_h

#include "Arduino.h"

class InputScanner {
public:
  virtual ~InputScanner() {}

  virtual void read(byte typeIndex) = 0;

  virtual void reset() = 0;

  virtual int getValue(byte typeIndex) {
    return 0;
  }
};

#endif
