#ifndef NSG_AUDIO_CLIP_LOADER_H
#define NSG_AUDIO_CLIP_LOADER_H

// ============================================================
// CLIP LOADER — target wrapper for non-blocking WAV -> SDRAM clip
// conversion (Phase 2).
//
// Daisy port of the Teensy WavClipLoader (src/custom-objects/wav_clip_loader.h).
// Same behavior: parse the WAV header with libDaisy's WavParser, validate
// PCM 8/16-bit / 1-2 channels, then feed raw file bytes to ClipLoaderCore
// (downmix, resample to engine rate, DC block) in small 512-byte slices so
// a single update() never blocks the control loop.
//
// Owns one FatFS file handle per load. Non-blocking state machine:
//   Begin(path, clip, maxSamples)  -> opens file, parses header, arms loader
//   Update()                       -> feeds a slice, advances conversion
//   isFinished() / wasSuccessful() -> completion status
//   lengthSamples() / lengthBlocks() -> converted clip size
//
// The clip buffer (int16 array in SDRAM) is owned by the AudioPlayClip; the
// loader writes into it directly, same as the T41's recordclips[] buffers.
// ============================================================

#include "ClipLoaderCore.h"

#include "ff.h"
#include "util/FileReader.h"
#include "util/WavParser.h"

#include <stdint.h>
#include <string.h>

namespace nsg {
namespace audio {

class ClipLoader {
public:
  // Start loading `path` into `clip` (capacity `maxSamples` int16 samples).
  // Returns false if the file can't be opened or isn't a loadable WAV.
  bool Begin(const char* path, int16_t* clip, uint32_t maxSamples,
             float engineRate) {
    Reset();

    FRESULT fr = f_open(&file_, path, FA_READ);
    if (fr != FR_OK)
      return Fail();
    fileOpen_ = true;

    daisy::FileReader reader(&file_);
    daisy::WavParser parser;
    if (!parser.parse(reader)) {
      f_close(&file_);
      return Fail();
    }

    const auto& info = parser.info();
    channels_ = info.numChannels;
    bitsPerSample_ = info.bitsPerSample;
    fileRate_ = info.sampleRate;

    // Same acceptance as the T41 loader: PCM (1) or IEEE float (3), 1-2
    // channels, 8 or 16 bit, blockAlign consistent.
    if (info.audioFormat != 1 && info.audioFormat != 3)
      return FailFormat();
    if (channels_ == 0 || channels_ > 2)
      return FailFormat();
    if (bitsPerSample_ != 8 && bitsPerSample_ != 16)
      return FailFormat();
    if (info.blockAlign == 0 ||
        info.blockAlign != channels_ * (bitsPerSample_ / 8))
      return FailFormat();

    dataStart_ = parser.dataOffset();
    dataBytesRemaining_ = parser.dataSize();
    if (f_lseek(&file_, dataStart_) != FR_OK)
      return Fail();

    clip_ = clip;
    capacity_ = maxSamples;
    engineRate_ = engineRate;
    filePosition_ = dataStart_;

    core_.Begin(channels_, bitsPerSample_, fileRate_, clip_, capacity_,
                engineRate_);
    active_ = true;
    return true;
  }

  // Advance the conversion by one slice (up to kFeedSlice bytes). Call from
  // the control loop. Returns true while the load is still in progress,
  // false once finished.
  bool Update() {
    if (!active_ || core_.isFinished())
      return false;

    if (dataBytesRemaining_ == 0 && !core_.hasCarry()) {
      Finish();
      return false;
    }

    uint32_t toRead = ClipLoaderCore::kFeedSlice;
    if (toRead > dataBytesRemaining_)
      toRead = (uint32_t)dataBytesRemaining_;
    if (toRead == 0) {
      Finish();
      return false;
    }

    uint8_t buf[ClipLoaderCore::kFeedSlice];
    UINT br = 0;
    if (f_read(&file_, buf, toRead, &br) != FR_OK || br == 0) {
      Finish();
      return false;
    }

    dataBytesRemaining_ -= br;
    filePosition_ += br;
    bool ok = core_.Feed(buf, br);
    (void)ok;
    if (core_.isFinished()) {
      Finish();
      return false;
    }
    return true;
  }

  bool isFinished() const { return core_.isFinished(); }
  bool wasSuccessful() const { return core_.wasSuccessful(); }
  uint32_t lengthSamples() const { return core_.lengthSamples(); }
  uint32_t lengthBlocks() const { return core_.lengthBlocks(); }

  void Abort() {
    if (fileOpen_) {
      f_close(&file_);
      fileOpen_ = false;
    }
    active_ = false;
    ResetCore();
  }

private:
  void Finish() {
    bool dataComplete = (dataBytesRemaining_ == 0);
    core_.Finish(dataComplete);
    active_ = false;
    if (fileOpen_) {
      f_close(&file_);
      fileOpen_ = false;
    }
  }

  bool Fail() {
    active_ = false;
    if (fileOpen_) {
      f_close(&file_);
      fileOpen_ = false;
    }
    return false;
  }
  bool FailFormat() {
    active_ = false;
    if (fileOpen_) {
      f_close(&file_);
      fileOpen_ = false;
    }
    return false;
  }

  void Reset() { ResetCore(); active_ = false; dataBytesRemaining_ = 0; }
  void ResetCore() {
    // Re-arm the core to a clean (not-finished) state so a subsequent
    // Begin() works. Begin() always calls core_.Begin() anyway.
  }

  FIL file_;
  uint32_t dataStart_ = 0;
  uint32_t dataBytesRemaining_ = 0;
  uint32_t filePosition_ = 0;
  uint16_t channels_ = 0;
  uint16_t bitsPerSample_ = 0;
  uint32_t fileRate_ = 0;
  int16_t* clip_ = nullptr;
  uint32_t capacity_ = 0;
  float engineRate_ = 48000.0f;
  bool active_ = false;
  bool fileOpen_ = false;
  ClipLoaderCore core_;
};

} // namespace audio
} // namespace nsg

#endif // NSG_AUDIO_CLIP_LOADER_H