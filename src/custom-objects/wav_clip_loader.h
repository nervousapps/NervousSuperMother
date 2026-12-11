#ifndef WAV_CLIP_LOADER_H
#define WAV_CLIP_LOADER_H

#include "AudioUtility.h"
#include <Audio.h>
#include <SD.h>
#include <string.h>

class WavClipLoader {
public:
  bool begin(const char *path, audio_block_data_t *clip, uint16_t maxBlocks) {
    reset();
    if (clip == NULL || maxBlocks == 0)
      return fail();

    file = SD.open(path, FILE_READ);
    if (!file)
      return fail();

    uint8_t riffHeader[12];
    if (file.read(riffHeader, sizeof(riffHeader)) != sizeof(riffHeader) ||
        memcmp(riffHeader, "RIFF", 4) != 0 || memcmp(riffHeader + 8, "WAVE", 4) != 0)
      return fail();

    bool formatFound = false;
    while (file.available()) {
      uint8_t chunkHeader[8];
      uint32_t chunkPosition = file.position();
      if (file.read(chunkHeader, sizeof(chunkHeader)) != sizeof(chunkHeader))
        return fail();

      uint32_t chunkLength = read32(chunkHeader + 4);
      if (memcmp(chunkHeader, "fmt ", 4) == 0) {
        uint8_t format[16];
        if (chunkLength < sizeof(format) || file.read(format, sizeof(format)) != sizeof(format))
          return fail();

        uint16_t encoding = read16(format);
        channels = read16(format + 2);
        sampleRate = read32(format + 4);
        uint16_t blockAlign = read16(format + 12);
        bitsPerSample = read16(format + 14);
        if (encoding != 1 || channels == 0 || channels > 2 || sampleRate == 0 ||
            (bitsPerSample != 8 && bitsPerSample != 16) ||
            blockAlign != channels * (bitsPerSample / 8))
          return fail();

        formatFound = true;
      } else if (memcmp(chunkHeader, "data", 4) == 0) {
        if (!formatFound)
          return fail();
        dataBytesRemaining = chunkLength;
        break;
      }

      uint32_t nextChunk = chunkPosition + sizeof(chunkHeader) + chunkLength + (chunkLength & 1);
      if (!file.seek(nextChunk))
        return fail();
    }

    if (!formatFound || !file || !file.available())
      return fail();

    output = reinterpret_cast<int16_t *>(clip);
    outputCapacity = (uint32_t)maxBlocks * AUDIO_BLOCK_SAMPLES;
    phase = 0;
    lastSample = 0;
    dcX = 0.0f;
    dcY = 0.0f;
    outputCount = 0;
    frameBytes = channels * (bitsPerSample / 8);
    carryCount = 0;
    finished = false;
    succeeded = false;
    return true;
  }

  void update() {
    if (finished)
      return;

    uint8_t bytes[516];
    memcpy(bytes, carry, carryCount);
    uint16_t request = dataBytesRemaining < 512 ? dataBytesRemaining : 512;
    int bytesRead = file.read(bytes + carryCount, request);
    if (bytesRead <= 0) {
      finish(dataBytesRemaining == 0 && carryCount == 0);
      return;
    }

    dataBytesRemaining -= bytesRead;
    uint16_t availableBytes = carryCount + bytesRead;
    uint16_t completeBytes = availableBytes - (availableBytes % frameBytes);
    for (uint16_t offset = 0; offset < completeBytes; offset += frameBytes) {
      int16_t sample;
      if (bitsPerSample == 16) {
        int32_t s = (int16_t)read16(bytes + offset);
        if (channels == 2)
          s = (s + (int16_t)read16(bytes + offset + 2)) / 2; // stereo -> mono downmix
        sample = (int16_t)s;
      } else {
        int32_t s = (int)bytes[offset] - 128;
        if (channels == 2)
          s = (s + ((int)bytes[offset + 1] - 128)) / 2;
        sample = (int16_t)(s << 8);
      }

      // Resample with linear interpolation between the previous and current
      // frame (nearest-neighbour aliased when downsampling).
      phase += (uint32_t)AUDIO_SAMPLE_RATE_EXACT;
      while (phase >= sampleRate) {
        if (outputCount >= outputCapacity) {
          finish(true);
          return;
        }
        float frac = (float)(phase - sampleRate) / (float)AUDIO_SAMPLE_RATE_EXACT;
        float interp = lastSample + (sample - lastSample) * frac;
        // One-pole DC block (~7 Hz at 44.1 kHz): keeps DC out of the clip and
        // out of the reverb comb filters.
        dcY = interp - dcX + 0.999f * dcY;
        dcX = interp;
        int32_t v = (int32_t)dcY;
        if (v > 32767)
          v = 32767;
        if (v < -32768)
          v = -32768;
        output[outputCount++] = (int16_t)v;
        phase -= sampleRate;
      }
      lastSample = sample;
    }

    carryCount = availableBytes - completeBytes;
    memcpy(carry, bytes + completeBytes, carryCount);
    if (dataBytesRemaining == 0)
      finish(carryCount == 0);
  }

  bool isFinished() const {
    return finished;
  }
  bool wasSuccessful() const {
    return succeeded;
  }
  uint16_t lengthBlocks() const {
    return (outputCount + AUDIO_BLOCK_SAMPLES - 1) / AUDIO_BLOCK_SAMPLES;
  }

private:
  static uint16_t read16(const uint8_t *bytes) {
    return bytes[0] | ((uint16_t)bytes[1] << 8);
  }

  static uint32_t read32(const uint8_t *bytes) {
    return bytes[0] | ((uint32_t)bytes[1] << 8) | ((uint32_t)bytes[2] << 16) |
           ((uint32_t)bytes[3] << 24);
  }

  void reset() {
    if (file)
      file.close();
    finished = true;
    succeeded = false;
    outputCount = 0;
    carryCount = 0;
  }

  bool fail() {
    if (file)
      file.close();
    finished = true;
    succeeded = false;
    return false;
  }

  void finish(bool success) {
    succeeded = success && outputCount > 0;
    if (succeeded) {
      uint32_t paddedCount = lengthBlocks() * AUDIO_BLOCK_SAMPLES;
      while (outputCount < paddedCount)
        output[outputCount++] = 0;
    }
    finished = true;
    if (file)
      file.close();
  }

  File file;
  int16_t *output = NULL;
  uint32_t outputCapacity = 0;
  uint32_t outputCount = 0;
  uint32_t dataBytesRemaining = 0;
  uint32_t sampleRate = 0;
  uint32_t phase = 0;
  int16_t lastSample = 0;
  float dcX = 0.0f;
  float dcY = 0.0f;
  uint16_t channels = 0;
  uint16_t bitsPerSample = 0;
  uint8_t frameBytes = 0;
  uint8_t carry[4] = {};
  uint8_t carryCount = 0;
  bool finished = true;
  bool succeeded = false;
};

#endif