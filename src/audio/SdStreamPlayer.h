#ifndef NSG_AUDIO_SD_STREAM_PLAYER_H
#define NSG_AUDIO_SD_STREAM_PLAYER_H

// ============================================================
// SD STREAM PLAYER — libDaisy WavPlayer wrapper (Phase 2).
//
// Wraps libDaisy's WavPlayer for streaming 16-bit WAV files from SD.
// Players 4-7 stream from SD (the T41's playsdwavs); play/stop/loop only,
// no reverse, no per-sample loop points — matching today's SD players.
//
// Two-context split:
//   - Audio callback: Process() pulls one stereo frame from the WavPlayer
//     FIFO per output frame (Stream() interpolates for varispeed).
//   - Control loop: Prepare() performs the actual FatFS disk I/O to refill
//     the FIFO. Must be called regularly or the stream starves.
//
// ADR-0005: the engine runs 48 kHz; WavPlayer does not resample, so
// SetPlaybackSpeedRatio(streamResampleRatio(fileRate, engineRate)) makes
// 44.1 kHz files play pitch-correct (linear interpolation in WavPlayer).
//
// Workspace: WavPlayer<workspace_bytes> uses ~2*workspace_bytes RAM. 2048
// bytes per player (4 KiB FIFO raw) is plenty for SD streaming.
// ============================================================

#include "daisy.h"
#include "util/FileReader.h"
#include "util/WavParser.h"
#include "StreamResampler.h"

#include <stdint.h>

namespace nsg {
namespace audio {

class SdStreamPlayer {
public:
  // Open `path` on the mounted SD card. Returns true on success.
  bool Open(const char* path) {
    Close();
    // Read the file's sample rate via WavParser so we can set the resample
    // ratio (WavPlayer parses the header but doesn't expose file_info_).
    uint32_t fileRate = 48000;
    {
      FIL tmp;
      if (f_open(&tmp, path, FA_READ) == FR_OK) {
        daisy::FileReader reader(&tmp);
        daisy::WavParser parser;
        if (parser.parse(reader))
          fileRate = parser.info().sampleRate;
        f_close(&tmp);
      }
    }
    auto res = player_.Init(path);
    if (res != daisy::WavPlayer<2048>::Result::Ok)
      return false;
    playing_ = false;
    looping_ = false;
    SetPlaybackSpeedRatio(streamResampleRatio(fileRate, 48000.0f));
    return true;
  }

  void Close() {
    player_.Close();
    playing_ = false;
    looping_ = false;
  }

  void Play(bool looping = false) {
    playing_ = true;
    looping_ = looping;
    player_.SetLooping(looping);
    player_.SetPlaying(true);
    player_.Restart();
  }

  void Stop() {
    playing_ = false;
    player_.SetPlaying(false);
  }

  bool IsPlaying() const { return playing_; }

  // Render one stereo frame (L + R) into outL/outR. Call once per output
  // frame from the audio callback. Returns false when silent this frame.
  bool Process(float& outL, float& outR) {
    if (!playing_)
      return false;
    float frame[2] = {0.f, 0.f};
    auto res = player_.Stream(frame, 2);
    (void)res;
    outL = frame[0];
    outR = frame[1];
    return true;
  }

  // Perform pending disk I/O to refill the streaming FIFO. Call from the
  // control loop (not the audio ISR). Returns Ok when I/O is happy.
  daisy::WavPlayer<2048>::Result Prepare() {
    return player_.Prepare();
  }

private:
  daisy::WavPlayer<2048> player_;
  bool playing_ = false;
  bool looping_ = false;

  void SetPlaybackSpeedRatio(float ratio) {
    player_.SetPlaybackSpeedRatio(ratio);
  }
};

} // namespace audio
} // namespace nsg

#endif // NSG_AUDIO_SD_STREAM_PLAYER_H