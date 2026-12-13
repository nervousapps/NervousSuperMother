#ifndef Sample_Player_h
#define Sample_Player_h

#include "AppState.h"
#include "Arduino.h"
#include "AudioConnections.h"
#include "BankManager.h"
#include "GainSmoother.h"
#include "Parameters.h"
#include "Settings.h"
#include "SharedTypes.h"
#include "clip_spinner.h"
#include "custom-objects/wav_clip_loader.h"
#include "display_utils.h"
#include "main_utils.h"
#include <ArduinoJson.h>
#include <NervousSuperMother.h>

#ifndef DEVICE
#define DEVICE
inline NervousSuperMother *device = NervousSuperMother::getInstance();
#endif

// i2s2 input gain (0-100), default 5; persists across volume mode entries
// (i2s2VolumeValue removed - use settings.getFxInputGain() for FX input gain)

// Write a player's pan position to the summing mixers ONLY (no settings
// side effect). applyPan owns the stored pan; the auto-pan animation
// (PanAnimator.h) drives the same gains around the stored value.
void setPlayerPanGains(byte playerIndex, float pan) {
  if (playerIndex >= NB_PLAYERS)
    return;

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
  float panValue = constrain(pan, 0.0f, 1.0f);
  GainSmoother::setMix(leftMixer, mixerChannel, 0.5f * (1.0f - panValue));
  GainSmoother::setMix(rightMixer, mixerChannel, 0.5f * panValue);
}

void applyPan(byte playerIndex, float pan) {
  if (playerIndex >= NB_PLAYERS)
    return;

  settings.setPlayerPan(playerIndex, constrain(pan, 0.0f, 1.0f));
  setPlayerPanGains(playerIndex, settings.getPlayerPan(playerIndex));
}

// Per-player amplifier gain is 0..1 (playerVolume 0-100 / 100); the mix
// headroom lives on sp_postmix_amp so 4 summed players can't hard-clip.
// (playerVolume, playerLoop removed - use settings.getPlayerVolume()/settings.getPlayerPan())

// Defined below; declared here so a failed load can resume the patch chain.
void loadNextPatchSample();

void load_sd_sample(long clipIndex) {
  appState().loadingClipIndex = clipIndex;
  AudioPlayClip *clip = clipForPlayer(clipIndex);
  if (clip)
    clip->stop();
  bool started = appState().sampleClipLoader.begin(banks().editableBank[clipIndex],
                                                   recordclips[clipIndex].getClip(),
                                                   AUDIO_RECORD_CLIP_MAX_LENGTH);
  if (!started) {
    NervousSuperMother::getInstance()->updateLine(1, "! File not found  !");
    NervousSuperMother::getInstance()->refreshDisplay(true);
    // A failed load must not stay latched: loadingClipIndex gates every later
    // load (UI_func_patch_load skips while it is >= 0) and updateLoadingAnimation()
    // early-returns on !loadingAnimation.active, so leaving it set wedges the
    // loader until reboot. A patch load resumes with the next player.
    appState().loadingClipIndex = -1;
    if (appState().patchSampleLoadActive)
      loadNextPatchSample();
    return;
  }
  // Initialize non-blocking loading animation
  appState().loadingAnimation.lastUpdate = 0;
  appState().loadingAnimation.charIndex = 0;
  appState().loadingAnimation.active = true;
  // Start EXTMEM clip-load spinner at col 19 row 2
  clipLoadSpinnerStart();
}

void loadNextPatchSample() {
  while (appState().nextPatchSampleIndex < 4) {
    byte playerIndex = appState().nextPatchSampleIndex++;
    if (appState().patchSamplePaths[playerIndex][0] == '\0')
      continue;

    AudioPlayClip *clip = clipForPlayer(playerIndex);
    clip->stop();
    load_sd_sample(playerIndex);
    return;
  }

  appState().patchSampleLoadActive = false;
  appState().loadingClipIndex = -1; // Reset so new loads can start
  // Players 5-8 (playsdwavs) never enter the EXTMEM chain above: assigning
  // their path is the whole load. Confirm once the chain is done so every
  // player the patch touched gets the OK tick.
  bool sdPlayersLoaded = false;
  for (byte playerIndex = 4; playerIndex < NB_PLAYERS; playerIndex++)
    if (appState().patchSamplePaths[playerIndex][0] != '\0')
      sdPlayersLoaded = true;
  memset(appState().patchSamplePaths, 0, sizeof(appState().patchSamplePaths));
  if (sdPlayersLoaded)
    okFlashStart(appState().okFlash, millis());
}

// One definition, typed through the shared PatchPlayerData (SharedTypes.h).
// A patch is a full snapshot of the player bank, so a player with no path in
// the patch means "no sample" — stop it and drop its path.
void loadPlayerPatchSamples(const char *const samplePaths[8], const PatchPlayerData *patchData) {
  memset(appState().patchSamplePaths, 0, sizeof(appState().patchSamplePaths));
  for (byte playerIndex = 0; playerIndex < NB_PLAYERS; playerIndex++) {
    // Stop and clear first: players absent from the patch must not keep a
    // previously loaded clip (or a stale path the SD players 4-7 would replay).
    AudioPlayClip *clip = clipForPlayer(playerIndex);
    if (clip)
      clip->stop();
    banks().editableBank[playerIndex][0] = '\0';

    if (samplePaths[playerIndex][0] == '\0')
      continue;

    snprintf(appState().patchSamplePaths[playerIndex],
             sizeof(appState().patchSamplePaths[playerIndex]), "%s", samplePaths[playerIndex]);
    snprintf(banks().editableBank[playerIndex], sizeof(banks().editableBank[playerIndex]), "%s",
             samplePaths[playerIndex]);

    // Apply all player parameters from patch
    if (patchData) {
      const PatchPlayerData &data = patchData[playerIndex];

      // Every parameter goes through the parameter table (one owner, one
      // range, one formatting) instead of hand-written settings/audio writes.
      paramApply(PARAM_VOLUME, playerIndex, data.volume / 100.0f);
      paramApply(PARAM_PAN, playerIndex, data.pan / 1023.0f);
      paramApply(PARAM_SPEED, playerIndex, data.speed / 100.0f / PARAM_SPEED_MAX);
      paramApply(PARAM_CV_ENABLE, playerIndex, data.cvEnabled ? 1.0f : 0.0f);

      // FX Send is a global setting: apply once (first player)
      if (playerIndex == 0) {
        paramApply(PARAM_FX_SEND, playerIndex, data.fxSend / 255.0f);
      }

      // Clip parameters: apply immediately if a clip is already loaded;
      // otherwise the async loading path applies them after the load.
      if (clip && clip->getClipLength() > 0) {
        paramApply(PARAM_SAMPLE_START, playerIndex, data.sampleStart / 100.0f);
        paramApply(PARAM_SAMPLE_END, playerIndex, data.sampleEnd / 100.0f);
        paramApply(PARAM_LOOP_START, playerIndex, data.loopStart / 100.0f);
        paramApply(PARAM_LOOP_END, playerIndex, data.loopEnd / 100.0f);
        paramApply(PARAM_LOOP_XFADE, playerIndex, data.loopXFade / 100.0f);
        paramApply(PARAM_LOOP_ENABLE, playerIndex, data.loopEnabled ? 1.0f : 0.0f);
      }

      // Store for async loading path (when sample is not yet loaded)
      appState().patchSampleLoadActive = true;
      appState().patchSampleStart[playerIndex] = data.sampleStart / 100.0f;
      appState().patchSampleEnd[playerIndex] = data.sampleEnd / 100.0f;
      appState().patchLoopStart[playerIndex] = data.loopStart / 100.0f;
      appState().patchLoopEnd[playerIndex] = data.loopEnd / 100.0f;
      appState().patchLoopXFade[playerIndex] = data.loopXFade / 100.0f;
      appState().patchLoopEnabled[playerIndex] = data.loopEnabled;
    }
  }

  appState().patchSampleLoadActive = true;
  appState().nextPatchSampleIndex = 0;
  loadNextPatchSample();
}

// Hardware control -> parameter routing now lives in the persisted control
// map (ControlMap.h): sliders/pots via muxDispatch, triggers, CVs and
// switches via their dispatchers, all registered in main.cpp.
/** Non-blocking loading animation update */
void updateLoadingAnimation() {
  if (!appState().loadingAnimation.active || appState().loadingClipIndex < 0)
    return;

  appState().sampleClipLoader.update();
  if (appState().sampleClipLoader.isFinished()) {
    if (appState().sampleClipLoader.wasSuccessful()) {
      // Confirm the load: the OK tick flashes twice at the player-number spot
      // (ticked from loop(), drawn in place of the player number).
      okFlashStart(appState().okFlash, millis());
      // Set the clip on the AudioPlayClip object
      AudioPlayClip *clip = clipForPlayer(appState().loadingClipIndex);
      if (clip) {
        clip->setClip(recordclips[appState().loadingClipIndex].getClip(),
                      appState().sampleClipLoader.lengthBlocks());
        // Apply ALL player parameters from patch if loaded (parameter table)
        if (appState().patchSampleLoadActive) {
          byte p = (byte)appState().loadingClipIndex;
          paramApply(PARAM_SAMPLE_START, p, appState().patchSampleStart[p]);
          paramApply(PARAM_SAMPLE_END, p, appState().patchSampleEnd[p]);
          paramApply(PARAM_LOOP_START, p, appState().patchLoopStart[p]);
          paramApply(PARAM_LOOP_END, p, appState().patchLoopEnd[p]);
          paramApply(PARAM_LOOP_XFADE, p, appState().patchLoopXFade[p]);
          paramApply(PARAM_LOOP_ENABLE, p, appState().patchLoopEnabled[p] ? 1.0f : 0.0f);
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
        AudioPlayClip *clip = clipForPlayer(playerIndex);
        clip->play();
      } else {
        if (playerIndex == 4 && banks().editableBank[4][0] != '\0')
          playsdwavs[0].play(banks().editableBank[4]);
      }
    }
  }
}

/** Setup sample player handlers (MIDI; hardware controls via control map) */
void initSpHandlers() {
  // Trigger/CV/switch/mux handlers are registered as control-map dispatchers
  // in main.cpp (setup), routed through the persisted ControlMap.
  // Player number selection now happens through the Samples menu (UiContext
  // nav machine), not at boot on ENC2. Encoder ranges are programmed by
  // UiContext::applyEncoderContract() at each screen transition.

  MIDI.setHandleNoteOff(OnNoteOff);
  MIDI.setHandleNoteOn(OnNoteOn);
  usbMIDI.setHandleNoteOff(OnNoteOff);
  usbMIDI.setHandleNoteOn(OnNoteOn);

  // Initialize MIDI with saved channel
  MIDI.begin((byte)settings.getMidiChannel());
  usbMIDI.begin();
}

// Make-up gain after the 4-channel sample mixers. With per-player gain
// 0..1 and pan <= 0.5 per side, one player at full volume reaches ~full
// scale. The make-up is split with the masterMix player base gain (0.5, so
// the four masterMix inputs sum to 1.0): this amp carries 7.5 of it. The
// DEFAULT player (vol 50, center pan) stays at ~0.47 FS, full-volume
// center-pan at 0.94 FS (just under unity); a hard-panned player at vol
// 100 still reaches 1.875 FS and clips, as before.
#define SP_POSTMIX_GAIN 7.5f

/** Setup sample player audio objects */
void setupSampleplayer() {
  // Initialize player volumes and pan
  for (int i = 0; i < 8; i++) {
    GainSmoother::setAmp(amplifiers[i], settings.getPlayerVolume(i) / 100.0f);
    applyPan(i, settings.getPlayerPan(i));
  }
  // Post-mix make-up gain (sp_postmix_amp was left at unity by mistake before)
  sp_postmix_amp_L.gain(SP_POSTMIX_GAIN);
  sp_postmix_amp_R.gain(SP_POSTMIX_GAIN);
  // Explicit unity on the player bus amps (was relying on the constructor default)
  main_amplifier_L.gain(1.0f);
  main_amplifier_R.gain(1.0f);
  // Player-bus sum: primary (ch0) and extra (ch1) mixers at unity each
  spSumL.gain(0, 1.0f);
  spSumL.gain(1, 1.0f);
  spSumR.gain(0, 1.0f);
  spSumR.gain(1, 1.0f);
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