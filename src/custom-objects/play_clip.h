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

class AudioPlayClip : public AudioStream
{
public:
    AudioPlayClip() : AudioStream(0, NULL)
    {
        // any extra initialization
    }
    virtual void update(void)
    {
        if (clip == NULL)
            return;

        if (!isPlaying)
            return;

        audio_block_t *block;
        block = allocate();
        if (block == NULL)
            return;

        int totalSamples = (int)clipLength * AUDIO_BLOCK_SAMPLES;
        int maxIdx = totalSamples - 1;
        if (maxIdx < 0) maxIdx = 0;

        if (speed == 1.0f)
        {
            int blockIdx = (int)blockInteger;
            if (blockIdx >= (int)clipLength) blockIdx = (int)clipLength - 1;
            if (blockIdx < 0) blockIdx = 0;
            if (isLoop && crossFade != 0 && blockInteger >= loopEndPoint - crossFadeLength)
            {
                // apply crosfade looping
                float frac = (loopEndPoint - blockInteger) / (float)crossFadeLength;
                int currentFade = blockInteger - crossFadeLength;
                if (currentFade < 0)
                {
                    currentFade = 0;
                    Serial.println("ERROR: AudioPlayClip::update(), currentFade < 0");
                }
                for (int i = 0; i < AUDIO_BLOCK_SAMPLES; i++)
                {
                    int idx = blockInteger * AUDIO_BLOCK_SAMPLES + i;
                    int idxFade = currentFade * AUDIO_BLOCK_SAMPLES + i;
                    if (idx > maxIdx) idx = maxIdx;
                    if (idxFade > maxIdx) idxFade = maxIdx;
                    block->data[i] = ((1.0f - frac) * ((int16_t *)clip)[idx] + frac * ((int16_t *)clip)[idxFade]);
                }
            }
            else
            {
                // copy data and send to output
                memcpy(block->data, &clip[blockIdx], sizeof(audio_block_data_t));
            }
            // update playing position
            blockInteger++;
        }
        else
        {
            // convert speed to fixed-point (32.32 format)
            uint32_t speedFP = (uint32_t)(speed * 4294967296.0f);
            if (isLoop && crossFade != 0 && blockInteger >= loopEndPoint - crossFadeLength)
            {
                // apply crosfade looping
                float fadeFrac = (loopEndPoint - blockInteger) / (float)crossFadeLength;
                int currentFade = blockInteger - crossFadeLength;
                if (currentFade < 0)
                {
                    currentFade = 0;
                    Serial.println("ERROR: AudioPlayClip::update(), currentFade < 0");
                }
                // interpolate data with crossfade
                for (int i = 0; i < AUDIO_BLOCK_SAMPLES; i++)
                {
                    int64_t pos = (int64_t)blockInteger * AUDIO_BLOCK_SAMPLES + ((int64_t)blockFraction * AUDIO_BLOCK_SAMPLES >> 32) + i;
                    int posPrev = (int)pos;
                    int posNext = posPrev + 1;
                    float frac = (float)(pos - posPrev);
                    int64_t posFade = (int64_t)currentFade * AUDIO_BLOCK_SAMPLES + i;
                    int posPrevFade = (int)posFade;
                    int posNextFade = posPrevFade + 1;
                    if (posPrev > maxIdx) posPrev = maxIdx;
                    if (posPrev < 0) posPrev = 0;
                    if (posNext > maxIdx) posNext = maxIdx;
                    if (posPrevFade > maxIdx) posPrevFade = maxIdx;
                    if (posPrevFade < 0) posPrevFade = 0;
                    if (posNextFade > maxIdx) posNextFade = maxIdx;
                    int16_t currentSample = ((1.0f - frac) * ((int16_t *)clip)[posPrev] + frac * ((int16_t *)clip)[posNext]);
                    int16_t fadeSample = ((1.0f - frac) * ((int16_t *)clip)[posPrevFade] + frac * ((int16_t *)clip)[posNextFade]);
                    block->data[i] = fadeFrac * currentSample + (1.0f - fadeFrac) * fadeSample;
                }
            }
            // interpolate data and send to output
            for (int i = 0; i < AUDIO_BLOCK_SAMPLES; i++)
            {
                int64_t pos = (int64_t)blockInteger * AUDIO_BLOCK_SAMPLES + ((int64_t)blockFraction * AUDIO_BLOCK_SAMPLES >> 32) + i;
                int posPrev = (int)pos;
                int posNext = posPrev + 1;
                float frac = (float)(pos - posPrev);
                if (posPrev > maxIdx) posPrev = maxIdx;
                if (posPrev < 0) posPrev = 0;
                if (posNext > maxIdx) posNext = maxIdx;
                block->data[i] = ((1.0f - frac) * ((int16_t *)clip)[posPrev] + frac * ((int16_t *)clip)[posNext]);
            }
            // update playing position
            blockFraction += speedFP;
            if (blockFraction >= 0x100000000)
            {
                blockInteger++;
                blockFraction -= 0x100000000;
            }
        }
        transmit(block);
        // check loop and end points
        if (isLoop && noteOn)
        {
            if (blockInteger >= loopEndPoint)
            {
                blockInteger = loopStartPoint;
                blockFraction = 0;
            }
        }
        else
        {
            if (blockInteger >= endPoint || blockInteger >= limit)
            {
                blockInteger = startPoint;
                blockFraction = 0;
                isPlaying = false;
            }
        }

        release(block);
    }

    void setClip(audio_block_data_t *clip, uint16_t length)
    {
        __disable_irq();
        this->clip = clip;
        this->clipLength = length;
        blockInteger = 0;
        blockFraction = 0;
        startPoint = 0;
        endPoint = length;
        limit = length;
        __enable_irq();
    }
    void play(void)
    {
        if (clip == NULL)
        {
            Serial.println("ERROR: AudioPlayClip::play(), clip is NULL");
            return;
        }
        __disable_irq();
        isPlaying = true;
        noteOn = true;
        blockInteger = startPoint;
        blockFraction = 0;
        __enable_irq();
    }
    // stop playing immediately
    void stop(void)
    {
        __disable_irq();
        isPlaying = false;
        noteOn = false;
        __enable_irq();
    }
    // stop looping and play to the end of the clip
    void noteOff()
    {
        __disable_irq();
        noteOn = false;
        __enable_irq();
    }
    // Sets the start position. 0 and 1 represents the start and end of a clip
    void setStartPoint(float position)
    {
        uint16_t pos = calClipPosition(position);
        __disable_irq()
            startPoint = pos;
        __enable_irq();
    }
    // Sets the stop position. 0 and 1 represents the start and end of a clip
    void setEndPoint(float position)
    {
        uint16_t pos = calClipPosition(position);
        __disable_irq()
            endPoint = pos;
        __enable_irq();
    }
    // Sets the loop start position. 0 and 1 represents the start and end of a clip
    void setLoopStartPoint(float position)
    {
        uint16_t pos = calClipPosition(position);
        __disable_irq()
            loopStartPoint = pos;
        crossFadeLength = (loopEndPoint - loopStartPoint) * crossFade;
        __enable_irq();
    }
    // Sets the loop stop position. 0 and 1 represents the start and end of a clip
    void setLoopEndPoint(float position)
    {
        uint16_t pos = calClipPosition(position);
        __disable_irq()
            loopEndPoint = pos;
        crossFadeLength = (loopEndPoint - loopStartPoint) * crossFade;
        __enable_irq();
    }
    // Enable or disable looping.
    void loop(bool enable)
    {
        __disable_irq()
            isLoop = enable;
        __enable_irq()
    }
    // Returns whether the clip is playing.
    bool playing()
    {
        bool ret;
        __disable_irq()
            ret = isPlaying;
        __enable_irq() return ret;
    }
    // Returns the current position in the clip. Position is between 0 and 1. 0 and 1 represents the start and end of a clip
    float getCurrentPosition()
    {
        float ret;
        __disable_irq()
            ret = ((float)blockInteger + (float)blockFraction / 4294967296.0f) / (float)clipLength;
        __enable_irq() return ret;
    }
    // Sets the playback speed. 1.0 is normal speed, 0.5 is half speed, 2.0 is double speed...etc.
    void setSpeed(float speed)
    {
        __disable_irq() this->speed = speed;
        __enable_irq();
    }
    // Sets the ratio of crossfade when looping. 0.0 is no crossfade, 1.0 means the entire loop duration is crossfaded.
    void setLoopCrossFade(float ratio)
    {
        __disable_irq()
            crossFade = ratio;
        crossFadeLength = (loopEndPoint - loopStartPoint) * crossFade;
        __enable_irq();
    }

private:
    uint16_t calClipPosition(float position)
    {
        return clipLength * constrain(position, 0.0f, 1.0f);
    }
    audio_block_t *inputQueueArray[1];
    audio_block_data_t *clip;
    float speed = 1.0f;
    int64_t blockInteger = 0;
    uint32_t blockFraction = 0;
    float crossFade = 0.0f;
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
