// ============================================================
// main.cpp — NervousSuperGirl firmware main (Daisy Seed3).
//
// Phase 2: wires the audio engine, settings persistence and MIDI
// together. Hardware control (pots/sliders/CVs/encoders) is Phase 3;
// until then the engine runs with default/ settings-restored parameters
// and MIDI notes 0-7 trigger players 0-7.
//
// Build target: src/main.cpp + src/audio/AudioEngine.cpp (see Makefile).
// ============================================================

#include "daisy_seed.h"

#include "AudioEngine.h"
#include "BankManager.h"
#include "GainSmoother.h"
#include "Settings.h"
#include "SharedTypes.h"

#include <stdint.h>
#include <string.h>

using namespace daisy;
using namespace nsg::audio;

// ---- globals -----------------------------------------------------------

DaisySeed hw;
MidiUartHandler midi;
SdmmcHandler sdmmc;
FatFSInterface fsi;

// Debounced settings save (master volume, auto-pan speed write continuously).
uint32_t settingsSaveAt = 0;   // System::GetNow() when save was requested
bool settingsSavePending = false;

void requestSettingsSave() {
  settingsSavePending = true;
  settingsSaveAt = System::GetNow();
}

// ---- MIDI -----------------------------------------------------------------

void HandleMidiEvents() {
  while (midi.HasEvents()) {
    MidiEvent ev = midi.PopEvent();
    if (ev.type == NoteOn) {
      AudioEngine::instance().midiNoteOn(ev.channel, ev.data[0], ev.data[1]);
    } else if (ev.type == NoteOff) {
      AudioEngine::instance().midiNoteOff(ev.channel, ev.data[0], ev.data[1]);
    }
  }
}

// ---- entry ---------------------------------------------------------------

int main(void) {
  hw.Init();
  hw.StartLog(false);
  hw.PrintLine("=== NervousSuperGirl ===");

  // Settings persistence (QSPI, ADR-0004).
  settings.initBackend(hw.qspi);
  settings.load();

  // Audio engine (48 kHz / 48-sample blocks, ADR-0005).
  AudioEngine::instance().Init(hw, 48000.0f);
  AudioEngine::instance().applySettingsToAudio();

  // Start the audio callback.
  hw.StartAudio(AudioEngine::AudioCallback);

  // MIDI DIN IN on USART1 RX (D14/PB7 — polarity identical to the T41).
  MidiUartHandler::Config midi_cfg; // defaults: USART_1, 31250 baud
  midi.Init(midi_cfg);
  midi.StartReceive();

  // SD card mount (bank listing happens engine-side; scanned later).
  SdmmcHandler::Config sd_cfg;
  sd_cfg.speed = SdmmcHandler::Speed::STANDARD;
  sdmmc.Init(sd_cfg);
  FatFSInterface::Config fsi_cfg;
  fsi_cfg.media = FatFSInterface::Config::MEDIA_SD;
  fsi.Init(fsi_cfg);
  FATFS &fs = fsi.GetSDFileSystem();
  if (f_mount(&fs, "/", 0) == FR_OK)
    hw.PrintLine("SD mounted");
  else
    hw.PrintLine("SD mount failed");

  hw.PrintLine("engine running — 48 kHz, 48-sample blocks");

  // ---- control loop ----
  while (1)
  {
    HandleMidiEvents();

    // Disk I/O for stream players + smoothed-gain ramps.
    AudioEngine::instance().ControlTick();
    GainSmoother::tick();

    // Debounced settings save (wears QSPI; only on pending changes).
    if (settingsSavePending
        && (System::GetNow() - settingsSaveAt) > 800) {
      settings.save();
      settingsSavePending = false;
    }

    hw.DelayMs(1);
  }
}

// ---- settings save hook (called by the audio engine's write path) ----

// NOTE: requestSettingsSave is defined above; the engine's
// writeMasterVolume / writePanSpeed path calls it via the parameter
// wiring once Parameters.cpp is re-targeted to AudioEngine (Phase 3).
