#include "NervousSuperMother.h"

NervousSuperMother *NervousSuperMother::instance = nullptr;

FLASHMEM NervousSuperMother::NervousSuperMother() {
  this->inputs = new byte[this->ioNumber];
  for (byte i = 0; i < this->ioNumber; i++) {
    this->inputs[i] = 0;
  }
  this->switchIndex = 0;
  this->buttonIndex = 0;
  this->encoderIndex = 0;
  this->triggerIndex = 0;
  this->cvIndex = 0;
  this->displayDriver = new DisplayDriver(lcd);
}
