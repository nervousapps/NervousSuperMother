// Host-test stubs for the target-only parameter wiring (Parameters.cpp).
// The pure table (ParametersFormat.cpp) references these by pointer; the host
// tests exercise the table, formatters, conversions and page maps — never the
// audio/settings side effects.
#include "Parameters.h"

#define READ_STUB(name)                                                                            \
  float name(uint8_t) {                                                                            \
    return 0.0f;                                                                                   \
  }
#define WRITE_STUB(name)                                                                           \
  void name(uint8_t, float) {}

READ_STUB(readVolume)
READ_STUB(readPan)
READ_STUB(readSpeed)
READ_STUB(readLoopStart)
READ_STUB(readLoopEnd)
READ_STUB(readLoopXFade)
READ_STUB(readLoopEnable)
READ_STUB(readSampleStart)
READ_STUB(readSampleEnd)
READ_STUB(readCvEnable)
READ_STUB(readReverbTime)
READ_STUB(readReverbLevel)
READ_STUB(readReverbDamping)
READ_STUB(readFxSend)
READ_STUB(readInputGain)
READ_STUB(readI2s2Volume)
READ_STUB(readI2s2FxSend)
READ_STUB(readUsbVolume)
READ_STUB(readUsbFxSend)

WRITE_STUB(writeVolume)
WRITE_STUB(writePan)
WRITE_STUB(writeSpeed)
WRITE_STUB(writeLoopStart)
WRITE_STUB(writeLoopEnd)
WRITE_STUB(writeLoopXFade)
WRITE_STUB(writeLoopEnable)
WRITE_STUB(writeSampleStart)
WRITE_STUB(writeSampleEnd)
WRITE_STUB(writeCvEnable)
WRITE_STUB(writeReverbTime)
WRITE_STUB(writeReverbLevel)
WRITE_STUB(writeReverbDamping)
WRITE_STUB(writeFxSend)
WRITE_STUB(writeInputGain)
WRITE_STUB(writeI2s2Volume)
WRITE_STUB(writeI2s2FxSend)
WRITE_STUB(writeUsbVolume)
WRITE_STUB(writeUsbFxSend)
