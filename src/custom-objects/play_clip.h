/*MIT License

Copyright (c) 2023 jerry20091103

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.*/

#ifndef PLAY_CLIP_H
#define PLAY_CLIP_H
#include "Audio.h"
#include "AudioUtility.h"

// Play an audio clip from EXTMEM, recorded with AudioRecordClip
// Has start/stop and looping functionality
// Plays in reverse when the start point is above the end point

// Clamp a sample index into [0, totalSamples-1]; returns 0 when the clip is empty.
// Prevents out-of-bounds reads past the end of the EXTMEM clip buffer (which
// previously injected PSRAM garbage into the sample output).
static inline int clampSampleIndex(int idx, int totalSamples) {
  if (totalSamples <= 0)
    return 0;
  if (idx < 0)
    return 0;
  if (idx > totalSamples - 1)
    return totalSamples - 1;
  return idx;
}

class AudioPlayClip : public AudioStream {
public:
  AudioPlayClip() : AudioStream(0, NULL) {
    // any extra initialization
  }
  virtual void update(void) {
    if (clip == NULL)
      return;

    // releasing: keep emitting the frozen last position while fading out
    if (!isPlaying && !releasing)
      return;

    // Infer direction from the active region: start above end means reverse.
    // speed stays a positive magnitude; dir carries the sign.
    bool reverse = (isLoop && noteOn) ? (loopStartPoint > loopEndPoint) : (startPoint > endPoint);
    float dir = reverse ? -1.0f : 1.0f;
    int totalSamples = (int)clipLength * AUDIO_BLOCK_SAMPLES;

    audio_block_t *block;
    block = allocate();
    if (block == NULL)
      return;

    if (!isPlaying) {
      // releasing: hold the last position so the fade-out stays continuous
      int blockIdx = clampSampleIndex((int)currentBlock, (int)clipLength);
      memcpy(block->data, &clip[blockIdx], sizeof(audio_block_data_t));
    } else if (speed == 1.0f) {
      if (!reverse && isLoop && crossFade != 0 && currentBlock >= loopEndPoint - crossFadeLength) {
        // apply crosfade looping
        float frac = (loopEndPoint - currentBlock) / (float)crossFadeLength;
        int currentFade = currentBlock - crossFadeLength;
        if (currentFade < 0) {
          currentFade = 0;
          Serial.println("ERROR: AudioPlayClip::update(), currentFade < 0");
        }
        for (int i = 0; i < AUDIO_BLOCK_SAMPLES; i++) {
          int idx = clampSampleIndex((int)currentBlock * AUDIO_BLOCK_SAMPLES + i, totalSamples);
          int idxFade = clampSampleIndex((int)currentFade * AUDIO_BLOCK_SAMPLES + i, totalSamples);
          block->data[i] =
            ((1.0f - frac) * ((int16_t *)clip)[idx] + frac * ((int16_t *)clip)[idxFade]);
        }
      } else if (reverse) {
        // reverse playback: copy the block backwards
        for (int i = 0; i < AUDIO_BLOCK_SAMPLES; i++) {
          int idx = clampSampleIndex(
            (int)currentBlock * AUDIO_BLOCK_SAMPLES + (AUDIO_BLOCK_SAMPLES - 1 - i), totalSamples);
          block->data[i] = ((int16_t *)clip)[idx];
        }
      } else {
        // copy data and send to output
        int blockIdx = clampSampleIndex((int)currentBlock, (int)clipLength);
        memcpy(block->data, &clip[blockIdx], sizeof(audio_block_data_t));
      }
      // update playing position
      currentBlock += dir;
    } else {
      if (!reverse && isLoop && crossFade != 0 && currentBlock >= loopEndPoint - crossFadeLength) {
        // apply crosfade looping
        float fadeFrac = (loopEndPoint - currentBlock) / (float)crossFadeLength;
        int currentFade = currentBlock - crossFadeLength;
        if (currentFade < 0) {
          currentFade = 0;
          Serial.println("ERROR: AudioPlayClip::update(), currentFade < 0");
        }
        // interpolate data with crossfade
        for (int i = 0; i < AUDIO_BLOCK_SAMPLES; i++) {
          float pos = currentBlock * AUDIO_BLOCK_SAMPLES + (float)i * speed;
          int posPrev = clampSampleIndex((int)pos, totalSamples);
          int posNext = clampSampleIndex(posPrev + 1, totalSamples);
          float frac = (posNext == posPrev) ? 0.0f : (pos - (float)posPrev);
          float posFade = currentFade * AUDIO_BLOCK_SAMPLES + (float)i * speed;
          int posPrevFade = clampSampleIndex((int)posFade, totalSamples);
          int posNextFade = clampSampleIndex(posPrevFade + 1, totalSamples);
          int16_t currentSample =
            ((1.0f - frac) * ((int16_t *)clip)[posPrev] + frac * ((int16_t *)clip)[posNext]);
          int16_t fadeSample = ((1.0f - frac) * ((int16_t *)clip)[posPrevFade] +
                                frac * ((int16_t *)clip)[posNextFade]);
          block->data[i] = fadeFrac * currentSample + (1.0f - fadeFrac) * fadeSample;
        }
      }
      // interpolate data and send to output
      for (int i = 0; i < AUDIO_BLOCK_SAMPLES; i++) {
        float pos = currentBlock * AUDIO_BLOCK_SAMPLES + (float)i * speed * dir;
        int posPrev = clampSampleIndex((int)floorf(pos), totalSamples);
        int posNext = clampSampleIndex(posPrev + 1, totalSamples);
        float frac = (posNext == posPrev) ? 0.0f : (pos - (float)posPrev);
        block->data[i] =
          ((1.0f - frac) * ((int16_t *)clip)[posPrev] + frac * ((int16_t *)clip)[posNext]);
      }
      // update playing position
      currentBlock += speed * dir;
    }

    // attack/release envelope, applied per sample to avoid clicks
    if (isPlaying) {
      for (int i = 0; i < AUDIO_BLOCK_SAMPLES; i++) {
        if (envelope < 1.0f)
          block->data[i] = (int16_t)(block->data[i] * envelope);
        envelope += 1.0f / AUDIO_BLOCK_SAMPLES; // ~1 block attack
        if (envelope > 1.0f)
          envelope = 1.0f;
      }
    } else {
      for (int i = 0; i < AUDIO_BLOCK_SAMPLES; i++) {
        if (envelope > 0.0f)
          block->data[i] = (int16_t)(block->data[i] * envelope);
        envelope -= 0.5f / AUDIO_BLOCK_SAMPLES; // ~2 block release
        if (envelope < 0.0f) {
          envelope = 0.0f;
          releasing = false;
        }
      }
    }

    transmit(block);
    // check loop and end points
    if (isPlaying) {
      if (isLoop && noteOn) {
        if (!reverse) {
          if (currentBlock >= loopEndPoint)
            currentBlock = loopStartPoint;
        } else {
          if (currentBlock <= loopEndPoint)
            currentBlock = loopStartPoint;
        }
      } else {
        // end of one-shot playback: fade out instead of cutting to silence
        if (!reverse) {
          if (currentBlock >= endPoint || currentBlock >= limit) {
            isPlaying = false;
            releasing = true;
          }
        } else {
          if (currentBlock <= endPoint) {
            isPlaying = false;
            releasing = true;
          }
        }
      }
    }

    release(block);
  }

  void setClip(audio_block_data_t *clip, uint16_t length) {
    __disable_irq();
    this->clip = clip;
    this->clipLength = length;
    currentBlock = 0;
    startPoint = 0;
    endPoint = length;
    loopStartPoint = 0;
    loopEndPoint = length;
    crossFadeLength = (loopEndPoint - loopStartPoint) * crossFade;
    limit = length;
    __enable_irq();
  }
  void play(void) {
    if (clip == NULL) {
      Serial.println("ERROR: AudioPlayClip::play(), clip is NULL");
      return;
    }
    __disable_irq();
    isPlaying = true;
    noteOn = true;
    currentBlock = startPoint;
    envelope = 0.0f; // attack ramp avoids the start click
    releasing = false;
    __enable_irq();
  }
  // stop playing: fade out over ~2 blocks instead of cutting immediately
  void stop(void) {
    __disable_irq();
    if (isPlaying)
      releasing = true;
    isPlaying = false;
    noteOn = false;
    __enable_irq();
  }
  // stop looping and play to the end of the clip
  void noteOff() {
    __disable_irq();
    noteOn = false;
    __enable_irq();
  }
  // Sets the start position. 0 and 1 represents the start and end of a clip
  void setStartPoint(float position) {
    uint16_t pos = calClipPosition(position);
    __disable_irq() startPoint = pos;
    __enable_irq();
  }
  // Sets the stop position. 0 and 1 represents the start and end of a clip
  void setEndPoint(float position) {
    uint16_t pos = calClipPosition(position);
    __disable_irq() endPoint = pos;
    __enable_irq();
  }
  // Sets the loop start position. 0 and 1 represents the start and end of a clip
  void setLoopStartPoint(float position) {
    uint16_t pos = calClipPosition(position);
    __disable_irq() loopStartPoint = pos;
    crossFadeLength = (loopEndPoint - loopStartPoint) * crossFade;
    __enable_irq();
  }
  // Sets the loop stop position. 0 and 1 represents the start and end of a clip
  void setLoopEndPoint(float position) {
    uint16_t pos = calClipPosition(position);
    __disable_irq() loopEndPoint = pos;
    crossFadeLength = (loopEndPoint - loopStartPoint) * crossFade;
    __enable_irq();
  }
  // Enable or disable looping.
  void loop(bool enable) {
    __disable_irq() isLoop = enable;
    __enable_irq()
  }
  // Returns whether the clip is playing.
  bool playing() {
    bool ret;
    __disable_irq() ret = isPlaying;
    __enable_irq() return ret;
  }
  // Returns the current position in the clip. Position is between 0 and 1. 0 and 1 represents the
  // start and end of a clip
  float getCurrentPosition() {
    float ret;
    __disable_irq() ret = (float)currentBlock / (float)clipLength;
    __enable_irq() return ret;
  }
  // Returns the loop start position normalized (0-1)
  float getLoopStartNormalized() {
    float ret;
    __disable_irq() ret = (clipLength > 0) ? (float)loopStartPoint / (float)clipLength : 0.0f;
    __enable_irq() return ret;
  }
  // Returns the loop end position normalized (0-1)
  float getLoopEndNormalized() {
    float ret;
    __disable_irq() ret = (clipLength > 0) ? (float)loopEndPoint / (float)clipLength : 0.0f;
    __enable_irq() return ret;
  }
  float getLoopCrossFade() const {
    return crossFade;
  }
  float getSpeed() const {
    return speed;
  }
  // Sets the playback speed. 1.0 is normal speed, 0.5 is half speed, 2.0 is double speed...etc.
  void setSpeed(float speed) {
    __disable_irq() this->speed = speed;
    __enable_irq();
  }
  // Sets the ratio of crossfade when looping. 0.0 is no crossfade, 1.0 means the entire loop
  // duration is crossfaded.
  void setLoopCrossFade(float ratio) {
    __disable_irq() crossFade = ratio;
    crossFadeLength = (loopEndPoint - loopStartPoint) * crossFade;
    __enable_irq();
  }

  // Read-only accessors for UI: normalized loop region (0..1) and lengths.
  bool isLooping() const {
    return isLoop;
  }
  uint16_t getClipLength() const {
    return clipLength;
  }
  float getLoopStartNormalized() const {
    return clipLength > 0 ? (float)loopStartPoint / (float)clipLength : 0.0f;
  }
  float getLoopEndNormalized() const {
    return clipLength > 0 ? (float)loopEndPoint / (float)clipLength : 0.0f;
  }
  // Sample start/end point accessors (normalized 0..1)
  float getStartPointNormalized() const {
    return clipLength > 0 ? (float)startPoint / (float)clipLength : 0.0f;
  }
  float getEndPointNormalized() const {
    return clipLength > 0 ? (float)endPoint / (float)clipLength : 1.0f;
  }

private:
  uint16_t calClipPosition(float position) {
    return clipLength * constrain(position, 0.0f, 1.0f);
  }
  audio_block_t *inputQueueArray[1];
  audio_block_data_t *clip;
  float speed = 1.0f;
  float currentBlock = 0.0f;
  // Default loop crossfade: without it the loop wrap is a hard step (click)
  float crossFade = 0.1f;
  float envelope = 1.0f; // attack/release envelope, 0..1
  bool releasing = false;
  uint16_t startPoint = 0;
  uint16_t endPoint = 0;
  uint16_t loopStartPoint = 0;
  uint16_t loopEndPoint = 0;
  uint16_t clipLength = 0;
  uint16_t limit = 0;
  uint16_t crossFadeLength = 0;
  bool isLoop = false;
  bool isPlaying = false;
  bool noteOn = false;
};
#endif // PLAY_CLIP_H