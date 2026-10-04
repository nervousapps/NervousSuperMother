#include <Arduino.h>
#include <MIDI.h>
#include <Wire.h>
#include <math.h>

#include <NervousSuperMother.h>

#ifndef DEVICE
#define DEVICE
NervousSuperMother *device = NervousSuperMother::getInstance();
#endif

MIDI_CREATE_DEFAULT_INSTANCE();

// clang-format off
#include "SamplePlayer.h"
#include "Settings.h"
#include "menu/MenuInit.h"
#include "EffectsMenu.h"
#include "idle_render.h"
// clang-format on

float previousVolume = 0;

bool menuActive = false;
long nmmEnc0Val = 0;
long nmmEnc1Val = 0;
float nmmMasterVolume = 0.8f;
bool hardwareParameterVisible = false;
char hardwareParameterLabel[4] = {};
char hardwareParameterValue[4] = {};
unsigned long hardwareParameterChangedAt = 0;

void renderHardwareParameterOverlay() {
  if (hardwareParameterVisible && millis() - hardwareParameterChangedAt >= 500) {
    hardwareParameterVisible = false;
    if (!menuActive) {
      lcd.setCursor(15, 0);
      lcd.print("   ");
      lcd.setCursor(15, 1);
      lcd.print("   ");
    }
    return;
  }

  if (menuActive || !hardwareParameterVisible) {
    return;
  }

  lcd.setCursor(15, 0);
  lcd.print(hardwareParameterLabel);
  lcd.setCursor(15, 1);
  lcd.print(hardwareParameterValue);
}

void notifyHardwareParameter(int menuFunctionId, const char *label, const char *value,
                             long encoderValue, int hardwarePlayer) {
  if (menuActive) {
    if (menuFunctionId < 0 || LCDML.FUNC_getID() != menuFunctionId) {
      return;
    }
    if (menuFunctionId == 4 && hardwarePlayer != player_index) {
      return;
    }
    if ((menuFunctionId == 5 || menuFunctionId == 6) &&
        ((hardwarePlayer == 0 && player_index >= 4) || (hardwarePlayer == 4 && player_index < 4))) {
      return;
    }
    nmmEnc0Val = encoderValue;
    device->updateEncodeursValue(0, encoderValue);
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

void onVolChange(float value) {
  if (abs(value - previousVolume) < 2.0f) {
    return;
  }
  previousVolume = value;
  nmmMasterVolume = constrain(value / 1024, 0.0f, 1.0f);
  sgtl5000_1.volume(nmmMasterVolume);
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

  // Navigation state
  numDirectory = (int)settings.getNumDirectory();
  numFile = (int)settings.getNumFile();
}

void setup() {
  Serial.begin(9600);

  while (!Serial && millis() < 2500)
    ;

  Serial.println("Ready!");

  init_sd_card();

  settings.load();

  applySettingsToAudio();

  analogReadResolution(10);
  analogReadAveraging(16);

  AudioMemory(1800);

  AudioNoInterrupts();

  sgtl5000_1.enable();
  sgtl5000_1.volume(0.8);
  sgtl5000_1.muteHeadphone();
  sgtl5000_1.inputSelect(AUDIO_INPUT_LINEIN);
  sgtl5000_1.audioPreProcessorEnable();
  sgtl5000_1.audioPostProcessorEnable();
  sgtl5000_1.surroundSoundEnable();
  sgtl5000_1.enhanceBassEnable();

  AudioInterrupts();

  byte controls[7] = {2, 3, 1, 0, 4, 5, 6};
  device->init(controls);

  device->setHandleVolChange(onVolChange);

  MIDI.begin(MIDI_CHANNEL);
  usbMIDI.begin();

  lcd.setCursor(0, 0);
  lcd.print("! NervouSuperSynth !");
  for (int i = 0; i < 100; i++) {
    device->drawBarGraph(1, 0, 20, i);
    delay(2);
  }

  setupSampleplayer();

  setupEffectsProcessor();

  initLCDMenu();
  device->setCustomDisplayRefresh(renderHardwareParameterOverlay);

  // Jump to main screen (idle screen with nav state machine)
  LCDML.OTHER_jumpToFunc(UI_func_main_screen);
  idle_render();

  device->setHandleMuxControlChange(SLIDE1, setStart1);
  device->setHandleMuxControlChange(SLIDE2, setEnd1);
  device->setHandleMuxControlChange(SLIDE3, setSpeed1);
  device->setHandleMuxControlChange(SLIDE4, setLoopStartPoint1);
  device->setHandleMuxControlChange(SLIDE5, setStart2);
  device->setHandleMuxControlChange(SLIDE6, setEnd2);
  device->setHandleMuxControlChange(SLIDE7, setSpeed2);
  device->setHandleMuxControlChange(SLIDE8, setLoopStartPoint2);
  device->setHandleMuxControlChange(POT1, setPan1);
  device->setHandleMuxControlChange(POT2, setPan2);

  device->setHandleMuxControlChange(SLIDE9, fxReverbDampingHandler);
  device->setHandleMuxControlChange(SLIDE10, fxReverbTimeHandler);
  device->setHandleMuxControlChange(POT4, fxPlayerToReverbSendHandler);
  device->setHandleMuxControlChange(POT5, fxReverbLevelHandler);
  device->setHandleMuxControlChange(POT3, fxInputGainHandler);

  // Encoder and button callbacks are registered by initLCDMenu().
}

elapsedMillis fps;

void loop() {
  MIDI.read();
  usbMIDI.read();
  device->update();
  LCDML.loop();

  if (!hardwareParameterVisible && !menuActive && fps > 24) {
    fps = 0;
    if (peak_L.available()) {
      uint8_t leftPeak = peak_L.read() * 100.0;
      drawFullHeightGauge((byte)leftPeak, 16);
    }
    if (peak_R.available()) {
      uint8_t rightPeak = peak_R.read() * 100.0;
      drawFullHeightGauge((byte)rightPeak, 17);
    }
  }

  updateLoadingAnimation();
  clipLoadSpinnerUpdate();
}