#ifndef Sample_Player_h
#define Sample_Player_h

#include "AppState.h"
#include "Arduino.h"
#include "AudioConnections.h"
#include "BankManager.h"
#include "SamplePlayerScreens.h"
#include "Settings.h"
#include "SharedTypes.h"
#include "custom-objects/wav_clip_loader.h"
#include "display_utils.h"
#include "idle_render.h"
#include "main_utils.h"
#include <ArduinoJson.h>
#include <NervousSuperMother.h>

extern void applySend(float);

// Replacement for screenManager->getShiftModifiers()
// SW2 (switch 0) = bit 0, SW3 (switch 1) = bit 4
static uint8_t g_shiftModifiers = 0;
inline uint8_t getShiftModifiers() {
  return g_shiftModifiers;
}
inline void setShiftModifiers(uint8_t sw2, uint8_t sw3) {
  g_shiftModifiers = sw2 | (sw3 << 4);
}
inline uint8_t getSw2() {
  return g_shiftModifiers & 0x0F;
}
inline uint8_t getSw3() {
  return (g_shiftModifiers >> 4) & 0x0F;
}

#ifndef DEVICE
#define DEVICE
inline NervousSuperMother *device = NervousSuperMother::getInstance();
#endif

// i2s2 input gain (0-100), default 5; persists across volume mode entries
// (i2s2VolumeValue removed - use settings.getFxInputGain() for FX input gain)

void applyPan(byte playerIndex, float pan) {
  if (playerIndex >= NB_PLAYERS)
    return;

  settings.setPlayerPan(playerIndex, constrain(pan, 0.0f, 1.0f));
  byte mixerChannel = playerIndex;
  if (playerIndex == 3) {
    mixerChannel = 0;
  } else if (playerIndex == 4) {
    mixerChannel = 3;
  } else if (playerIndex >= 5) {
    mixerChannel = playerIndex - 4;
  }
  bool usesExtraMix = playerIndex == 3 || playerIndex >= 5;
  AudioMixer4 &leftMixer = usesExtraMix ? samplemixExtraL : samplemixL;
  AudioMixer4 &rightMixer = usesExtraMix ? samplemixExtraR : samplemixR;
  float panValue = settings.getPlayerPan(playerIndex);
  leftMixer.gain(mixerChannel, 0.5f * (1.0f - panValue));
  rightMixer.gain(mixerChannel, 0.5f * panValue);
}

// Per-player amplifier gain (default 5), restored on player select, persisted per player
// (playerVolume, playerLoop removed - use settings.getPlayerVolume()/settings.getPlayerPan())

AudioPlayClip *getPatchPlayerClip(byte playerIndex);

void load_sd_sample(long clipIndex) {
  appState().loadingClipIndex = clipIndex;
  appState().loadingRetryCount = 0;
  AudioPlayClip *clip = getPatchPlayerClip(clipIndex);
  if (clip)
    clip->stop();
  bool started = appState().sampleClipLoader.begin(banks().editableBank[clipIndex],
                                                   recordclips[clipIndex].getClip(),
                                                   AUDIO_RECORD_CLIP_MAX_LENGTH);
  if (!started) {
    NervousSuperMother::getInstance()->updateLine(1, "! File not found  !");
    NervousSuperMother::getInstance()->refreshDisplay(true);
    return;
  }
  // Initialize non-blocking loading animation
  appState().loadingAnimation.lastUpdate = 0;
  appState().loadingAnimation.charIndex = 0;
  appState().loadingAnimation.active = true;
  // Start EXTMEM clip-load spinner at col 19 row 2
  clipLoadSpinnerStart();
}

AudioPlayClip *getPatchPlayerClip(byte playerIndex) {
  switch (playerIndex) {
  case 0:
    return &playclip1;
  case 1:
    return &playclip2;
  case 2:
    return &playclip3;
  case 3:
    return &playclip4;
  default:
    return nullptr;
  }
}

void loadNextPatchSample() {
  while (appState().nextPatchSampleIndex < 4) {
    byte playerIndex = appState().nextPatchSampleIndex++;
    if (appState().patchSamplePaths[playerIndex][0] == '\0')
      continue;

    AudioPlayClip *clip = getPatchPlayerClip(playerIndex);
    clip->stop();
    load_sd_sample(playerIndex);
    return;
  }

  appState().patchSampleLoadActive = false;
  appState().loadingClipIndex = -1; // Reset so new loads can start
  memset(appState().patchSamplePaths, 0, sizeof(appState().patchSamplePaths));
}

void loadPlayerPatchSamples(const char *const samplePaths[8], const void *playerData) {
  // Cast to our patch data structure (defined in MenuCallbacks.cpp)
  // We need to match the layout: samplePath[100], volume, pan, speed, loopStart, loopEnd,
  // loopXFade, loopEnabled, cvEnabled, fxSend, sampleStart, sampleEnd
  struct PatchPlayerData {
    char samplePath[100];
    int volume;
    int pan;
    int speed;
    int loopStart;
    int loopEnd;
    int loopXFade;
    bool loopEnabled;
    bool cvEnabled;
    int fxSend;
    int sampleStart;
    int sampleEnd;
  };

  const PatchPlayerData *patchData = static_cast<const PatchPlayerData *>(playerData);

  memset(appState().patchSamplePaths, 0, sizeof(appState().patchSamplePaths));
  for (byte playerIndex = 0; playerIndex < NB_PLAYERS; playerIndex++) {
    if (samplePaths[playerIndex][0] == '\0')
      continue;

    snprintf(appState().patchSamplePaths[playerIndex],
             sizeof(appState().patchSamplePaths[playerIndex]), "%s", samplePaths[playerIndex]);
    snprintf(banks().editableBank[playerIndex], sizeof(banks().editableBank[playerIndex]), "%s",
             samplePaths[playerIndex]);

    // Apply all player parameters from patch
    if (patchData) {
      const PatchPlayerData &data = patchData[playerIndex];

      // Volume
      settings.setPlayerVolume(playerIndex, (float)data.volume);
      amplifiers[playerIndex].gain(data.volume / 10.0f);

      // Pan
      float pan = data.pan / 1023.0f;
      applyPan(playerIndex, pan);
      settings.setPlayerPan(playerIndex, pan);

      // Speed - apply to the correct clip for this player
      float speed = data.speed / 100.0f;
      if (playerIndex < 4) {
        settings.setSpeedMin1(speed);
        AudioPlayClip *clip = getPatchPlayerClip(playerIndex);
        if (clip)
          clip->setSpeed(speed);
      } else {
        settings.setSpeedMin2(speed);
        // Players 4-7 use playsdwavs (SD streaming), no clip speed control
      }

      // FX Send - global setting, apply once (use first player's value or last)
      // Only apply on player 0 to avoid redundant calls
      if (playerIndex == 0) {
        float fxSend = data.fxSend / 255.0f;
        applySend(fxSend);
        settings.setPlayerToFxSend(fxSend);
      }

      // CV Enabled - apply immediately to settings
      settings.setPlayerCvEnabled(playerIndex, data.cvEnabled);

      // Apply immediately to existing clip if already loaded
      AudioPlayClip *existingClip = getPatchPlayerClip(playerIndex);
      if (existingClip && existingClip->getClipLength() > 0) {
        existingClip->setStartPoint(data.sampleStart / 100.0f);
        existingClip->setEndPoint(data.sampleEnd / 100.0f);
        existingClip->setLoopStartPoint(data.loopStart / 100.0f);
        existingClip->setLoopEndPoint(data.loopEnd / 100.0f);
        existingClip->setLoopCrossFade(data.loopXFade / 100.0f);
        existingClip->loop(data.loopEnabled);
      }

      // Store for async loading path (when sample is not yet loaded)
      appState().patchSampleLoadActive = true;
      appState().patchSampleStart[playerIndex] = data.sampleStart / 100.0f;
      appState().patchSampleEnd[playerIndex] = data.sampleEnd / 100.0f;
      appState().patchLoopStart[playerIndex] = data.loopStart / 100.0f;
      appState().patchLoopEnd[playerIndex] = data.loopEnd / 100.0f;
      appState().patchLoopXFade[playerIndex] = data.loopXFade / 100.0f;
      appState().patchLoopEnabled[playerIndex] = data.loopEnabled;
      appState().patchCvEnabled[playerIndex] = data.cvEnabled;
    }
  }

  appState().patchSampleLoadActive = true;
  appState().nextPatchSampleIndex = 0;
  loadNextPatchSample();
}

// Hardware control -> parameter routing now lives in the persisted control
// map (ControlMap.h): sliders/pots via muxDispatch, triggers, CVs and
// switches via their dispatchers, all registered in main.cpp.
/** File browser state machine */
static byte fileBrowserLevel = 0; // 0 = directory, 1 = file

void spFileBrowserUp() {
  if (fileBrowserLevel == 1) {
    fileBrowserLevel = 0;
  }
}

void spFileBrowserConfirm() {
  if (fileBrowserLevel == 0) {
    // Enter directory
    if (banks().directoriesList[appState().numDirectory].numberFile > 0) {
      fileBrowserLevel = 1;
      appState().numFile = 0;
    }
  } else {
    // Select file
    snprintf(banks().editableBank[appState().playerIndex],
             sizeof(banks().editableBank[appState().playerIndex]), "%s%s/%s",
             banks().sampleplayerBaseDir,
             banks().directoriesList[appState().numDirectory].directory.c_str(),
             banks().directoriesList[appState().numDirectory].files[appState().numFile].c_str());
    if (!banks().hasSD || !SD.exists(banks().editableBank[appState().playerIndex])) {
      NervousSuperMother::getInstance()->updateLine(1, "! No sample file !");
      return;
    }
    if (appState().playerIndex < 4) {
      load_sd_sample(appState().playerIndex);
    }
    settings.getData().player_index = appState().playerIndex;
    settings.save();
  }
}

/** Non-blocking loading animation update */
void updateLoadingAnimation() {
  if (!appState().loadingAnimation.active || appState().loadingClipIndex < 0)
    return;

  appState().sampleClipLoader.update();
  if (appState().sampleClipLoader.isFinished()) {
    if (appState().sampleClipLoader.wasSuccessful()) {
      appState().sampleLoadSuccess = true;
      appState().sampleLoadSuccessTimer = 0;
      // Set the clip on the AudioPlayClip object
      AudioPlayClip *clip = getPatchPlayerClip(appState().loadingClipIndex);
      if (clip) {
        clip->setClip(recordclips[appState().loadingClipIndex].getClip(),
                      appState().sampleClipLoader.lengthBlocks());
        // Apply ALL player parameters from patch if loaded
        if (appState().patchSampleLoadActive) {
          clip->setStartPoint(appState().patchSampleStart[appState().loadingClipIndex]);
          clip->setEndPoint(appState().patchSampleEnd[appState().loadingClipIndex]);
          // Apply loop points
          clip->setLoopStartPoint(appState().patchLoopStart[appState().loadingClipIndex]);
          clip->setLoopEndPoint(appState().patchLoopEnd[appState().loadingClipIndex]);
          clip->setLoopCrossFade(appState().patchLoopXFade[appState().loadingClipIndex]);
          clip->loop(appState().patchLoopEnabled[appState().loadingClipIndex]);
        }
      }
    }
    appState().loadingAnimation.active = false;
    clipLoadSpinnerStop();
    // Reset loadingClipIndex so new loads can start (both patch and single-sample loads)
    appState().loadingClipIndex = -1;
    // Continue loading next patch sample if any
    if (appState().patchSampleLoadActive) {
      loadNextPatchSample();
    }
  }
}

/**
 * Initialize sample player banks from SD card.
 */
void initSpBanks() {
  if (banks().hasSD) {
    File root = SD.open(banks().sampleplayerBaseDir);
    if (root) {
      banks().listDirectories(root);
    }
  }
}

/** MIDI note-off handler */
void OnNoteOff(byte channel, byte note, byte velocity) {
#ifdef DEBUG
  String line = "MIDI " + String(channel) + " : " + String(note);
  NervousSuperMother::getInstance()->updateLine(2, line);
  Serial.println(line);
#endif
}

/** MIDI note-on handler for sample playback */
void OnNoteOn(byte channel, byte note, byte velocity) {
  // Map MIDI notes 0-7 to sample players 0-7
  if (note < 8) {
    byte playerIndex = note;
    if (banks().editableBank[playerIndex][0] != '\0') {
      if (playerIndex < 4) {
        AudioPlayClip *clip = getPatchPlayerClip(playerIndex);
        clip->play();
      } else {
        if (playerIndex == 4 && banks().editableBank[4][0] != '\0')
          playsdwavs[0].play(banks().editableBank[4]);
      }
    }
  }
}

/** CV handler */
void onCV(byte inputIndex, unsigned int value, int diffToPrevious) {
  Serial.print("CV : ");
  Serial.println(inputIndex);
  switch (inputIndex) {
  case 0:
    playclip1.setSpeed(constrain(settings.getSpeedMin1() +
                                   (1.0f - value / 1024.0f) * (5.0f - settings.getSpeedMin1()),
                                 settings.getSpeedMin1(), 5.0f));
    break;

  case 1:
    playclip2.setSpeed(constrain(settings.getSpeedMin2() +
                                   (1.0f - value / 1024.0f) * (5.0f - settings.getSpeedMin2()),
                                 settings.getSpeedMin2(), 5.0f));
    break;

  case 2:
    playclip3.setSpeed(constrain((1.0f - value / 1024.0f) * 5.0f, 0.0f, 5.0f));
    break;

  case 3:
    playclip4.setSpeed(constrain((1.0f - value / 1024.0f) * 5.0f, 0.0f, 5.0f));
    break;
  }
  settings.save();
}

/** Setup sample player handlers (MIDI; hardware controls via control map) */
void initSpHandlers() {
  // Trigger/CV/switch/mux handlers are registered as control-map dispatchers
  // in main.cpp (setup), routed through the persisted ControlMap.

  // Initialize encoder 1 for idle nav state machine (player select: 0-7)
  NervousSuperMother::getInstance()->updateEncodeursMaxValue(1, 7);
  NervousSuperMother::getInstance()->updateEncodeursValue(1, appState().playerIndex);

  MIDI.setHandleNoteOff(OnNoteOff);
  MIDI.setHandleNoteOn(OnNoteOn);
  usbMIDI.setHandleNoteOff(OnNoteOff);
  usbMIDI.setHandleNoteOn(OnNoteOn);

  // Initialize MIDI with saved channel
  MIDI.begin((byte)settings.getMidiChannel());
  usbMIDI.begin();
}

/** Setup sample player audio objects */
void setupSampleplayer() {
  // Initialize player volumes and pan
  for (int i = 0; i < 8; i++) {
    amplifiers[i].gain(settings.getPlayerVolume(i) / 10.0f);
    applyPan(i, settings.getPlayerPan(i));
  }
  playclip1.setSpeed(settings.getSpeedMin1());
  playclip2.setSpeed(settings.getSpeedMin2());

  // Initialize banks
  initSpBanks();

  // Initialize handlers (triggers, CV, MIDI, etc.)
  initSpHandlers();

  // Restore navigation state from settings
  appState().playerIndex = settings.getData().player_index;
  appState().numDirectory = (int)settings.getNumDirectory();
  appState().numFile = (int)settings.getNumFile();
}

#endif