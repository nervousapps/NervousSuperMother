#include <Arduino.h>
#include <MIDI.h>
#include <Wire.h>
#include <math.h>

#include <NervousSuperMother.h>

#ifndef DEVICE
#define DEVICE
inline NervousSuperMother *device = NervousSuperMother::getInstance();
#endif

MIDI_CREATE_DEFAULT_INSTANCE();

// clang-format off
#include "SamplePlayer.h"
#include "Settings.h"
#include "menu/MenuInit.h"
#include "EffectsMenu.h"
#include "idle_render.h"
#include "AppState.h"
#include "BankManager.h"
// clang-format on

float previousVolume = 0;

bool hardwareParameterVisible = false;
char hardwareParameterLabel[4] = {};
char hardwareParameterValue[4] = {};
unsigned long hardwareParameterChangedAt = 0;

// Peak meter values for display refresh callback
uint8_t g_leftPeak = 0;
uint8_t g_rightPeak = 0;

void renderHardwareParameterOverlay() {
  // Draw idle screen overlay first (scrollbar at col 0, player number at col 19)
  // Then draw peak meter LAST so its CGRAM glyphs (slots 2,3,4,5) persist
  // Peak meter draws at columns 16,17 which are skipped by writeLineToLCD
  if (!appState().menuActive) {
    renderIdleOverlay();
    drawDualPeakMeter(g_rightPeak, g_leftPeak);
  }

  if (hardwareParameterVisible && millis() - hardwareParameterChangedAt >= 500) {
    hardwareParameterVisible = false;
    if (!appState().menuActive) {
      lcd.setCursor(15, 0);
      lcd.print("   ");
      lcd.setCursor(15, 1);
      lcd.print("   ");
    }
    return;
  }

  if (appState().menuActive || !hardwareParameterVisible) {
    return;
  }

  lcd.setCursor(15, 0);
  lcd.print(hardwareParameterLabel);
  lcd.setCursor(15, 1);
  lcd.print(hardwareParameterValue);
}

void notifyHardwareParameter(int menuFunctionId, const char *label, const char *value,
                             long encoderValue, int hardwarePlayer) {
  if (appState().menuActive) {
    if (menuFunctionId < 0 || LCDML.FUNC_getID() != menuFunctionId) {
      return;
    }
    if (menuFunctionId == 4 && hardwarePlayer != appState().playerIndex) {
      return;
    }
    if ((menuFunctionId == 5 || menuFunctionId == 6) &&
        ((hardwarePlayer == 0 && appState().playerIndex >= 4) || (hardwarePlayer == 4 && appState().playerIndex < 4))) {
      return;
    }
    appState().enc0Val = encoderValue;
    NervousSuperMother::getInstance()->updateEncodeursValue(0, encoderValue);
    UI_menuRefreshHardwareParameter(menuFunctionId);
    return;
  }

  memset(hardwareParameterLabel, ' ', 3);
  memset(hardwareParameterValue, ' ', 3);
  memcpy(hardwareParameterLabel, label, min(strlen(label), (size_t)3));
  memcpy(hardwareParameterValue, value, min(strlen(value), (size_t)3));
  hardwareParameterVisible = true;
  hardwareParameterChangedAt = millis();
}

#define MASTER_VOLUME_MAX 2.0f

void onVolChange(float value) {
  if (abs(value - previousVolume) < 2.0f) {
    return;
  }
  previousVolume = value;
  float volume = constrain(value / 1024, 0.0f, MASTER_VOLUME_MAX);
  settings.setMasterVolume(volume);
  sgtl5000_1.volume(settings.getMasterVolume());
  input_amplifier_L.gain(value / 500);
  input_amplifier_R.gain(value / 500);
  settings.save();
}

/**
 * Apply all persisted settings to audio hardware at startup.
 * Called after settings.load() to restore all parameters from EEPROM.
 */
void applySettingsToAudio() {
  // Player pan
  for (int i = 0; i < 8; i++) {
    applyPan(i, settings.getPlayerPan(i));
  }

  // Player volume
  for (int i = 0; i < 8; i++) {
    settings.setPlayerVolume(i, settings.getPlayerVolume(i)); // no-op store, ensures sync
    amplifiers[i].gain(settings.getPlayerVolume(i) / 10.0f);
  }

  // Speed floor
  playclip1.setSpeed(settings.getSpeedMin1());
  playclip2.setSpeed(settings.getSpeedMin2());

  // FX params
  applyReverbTime(settings.getFxReverbTime());
  applyReverbLevel(settings.getFxReverbLevel());
  applyReverbDamping(settings.getFxReverbDamping());
  applySend(settings.getPlayerToFxSend());
  applyInputGain(settings.getFxInputGain());
  applyI2s2Volume(settings.getI2s2Volume());
  applyI2s2FxSend(settings.getI2s2FxSend());
  applyUsbVolume(settings.getUsbVolume());
  applyUsbFxSend(settings.getUsbFxSend());

  // Master volume
  sgtl5000_1.volume(settings.getMasterVolume());

  // Navigation state
  appState().numDirectory = (int)settings.getNumDirectory();
  appState().numFile = (int)settings.getNumFile();
}

void setup() {
  Serial.begin(9600);

  while (!Serial && millis() < 2500)
    ;

  Serial.println("Ready!");

  banks().init_sd_card();

  settings.load();

  applySettingsToAudio();

  analogReadResolution(10);
  analogReadAveraging(16);

  AudioMemory(1800);

  AudioNoInterrupts();

  sgtl5000_1.enable();
  sgtl5000_1.volume(settings.getMasterVolume());
  sgtl5000_1.muteHeadphone();
  sgtl5000_1.inputSelect(AUDIO_INPUT_LINEIN);
  sgtl5000_1.audioPreProcessorEnable();
  sgtl5000_1.audioPostProcessorEnable();
  sgtl5000_1.surroundSoundEnable();
  sgtl5000_1.enhanceBassEnable();

  AudioInterrupts();

  byte controls[7] = {2, 3, 1, 0, 4, 5, 6};
  NervousSuperMother::getInstance()->init(controls);

  NervousSuperMother::getInstance()->setHandleVolChange(onVolChange);

  MIDI.begin((byte)settings.getMidiChannel());
  usbMIDI.begin();

  lcd.setCursor(0, 0);
  lcd.print("! NervouSuperSynth !");

  setupSampleplayer();

  setupEffectsProcessor();

  // Boot animation: progress bar using setup_progressbar characters for 1.5s
  setup_progressbar(lcd);
  for (int i = 0; i <= 100; i++) {
    NervousSuperMother::getInstance()->drawProgressbar(i);
    delay(5);
  }

  initLCDMenu();
  NervousSuperMother::getInstance()->setCustomDisplayRefresh(renderHardwareParameterOverlay);

  // Jump to main screen (idle screen with nav state machine)
  LCDML.OTHER_jumpToFunc(UI_func_main_screen);
  idle_render();

  NervousSuperMother::getInstance()->setHandleMuxControlChange(SLIDE1, setStart1);
  NervousSuperMother::getInstance()->setHandleMuxControlChange(SLIDE2, setEnd1);
  NervousSuperMother::getInstance()->setHandleMuxControlChange(SLIDE3, setSpeed1);
  NervousSuperMother::getInstance()->setHandleMuxControlChange(SLIDE4, setLoopStartPoint1);
  NervousSuperMother::getInstance()->setHandleMuxControlChange(SLIDE5, setStart2);
  NervousSuperMother::getInstance()->setHandleMuxControlChange(SLIDE6, setEnd2);
  NervousSuperMother::getInstance()->setHandleMuxControlChange(SLIDE7, setSpeed2);
  NervousSuperMother::getInstance()->setHandleMuxControlChange(SLIDE8, setLoopStartPoint2);
  NervousSuperMother::getInstance()->setHandleMuxControlChange(POT1, setPan1);
  NervousSuperMother::getInstance()->setHandleMuxControlChange(POT2, setPan2);

  NervousSuperMother::getInstance()->setHandleMuxControlChange(SLIDE9, fxReverbDampingHandler);
  NervousSuperMother::getInstance()->setHandleMuxControlChange(SLIDE10, fxReverbTimeHandler);
  NervousSuperMother::getInstance()->setHandleMuxControlChange(POT4, fxPlayerToReverbSendHandler);
  NervousSuperMother::getInstance()->setHandleMuxControlChange(POT5, fxReverbLevelHandler);
  NervousSuperMother::getInstance()->setHandleMuxControlChange(POT3, fxI2s2FxSendHandler);

  // Encoder and button callbacks are registered by initLCDMenu().
}

elapsedMillis fps;

void loop() {
  MIDI.read();
  usbMIDI.read();
  NervousSuperMother::getInstance()->update();
  LCDML.loop();

  if (!hardwareParameterVisible && !appState().menuActive && fps > 24) {
    if (peak_L.available()) {
      g_leftPeak = peak_L.read() * 100.0;
    }
    if (peak_R.available()) {
      g_rightPeak = peak_R.read() * 100.0;
    }
    fps = 0;
  }

  updateLoadingAnimation();
  clipLoadSpinnerUpdate();
}