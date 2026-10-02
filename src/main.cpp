#include <Arduino.h>
#include <MIDI.h>
#include <Wire.h>
#include <math.h>

#include <NervousSuperMother.h>

// Motherboard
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

elapsedMillis volumeTimeout;
float previousVolume = 0;

bool menuActive = false;
long nmmEnc0Val = 0;
long nmmEnc1Val = 0;
float nmmMasterVolume = 0.8f;
bool volumePotChanged = false;
unsigned long volumePotChangedAt = 0;

void onVolChange(float value) {
  if (abs(value - previousVolume) < 2.0f) {
    return;
  }
  previousVolume = value;
  volumeTimeout = 0;
  nmmMasterVolume = constrain(value / 798.0 + 0.1, 0.0f, 1.0f);
  volumePotChanged = true;
  volumePotChangedAt = millis();
  if (!menuActive && idleNavState == NAV_PLAYER_SELECT) {
    String line = "       VOLUME       ";
    Serial.println(line);
    device->updateLine(1, line);
    device->drawBarGraph(1, 0, 20, (byte)(value / 7));
  }
  sgtl5000_1.volume(nmmMasterVolume);
  input_amplifier_L.gain(value / 500);
  input_amplifier_R.gain(value / 500);
  settings.save();
}

void setup() {
  Serial.begin(9600);

  while (!Serial && millis() < 2500)
    ;

  Serial.println("Ready!");

  init_sd_card();

  settings.load();

  analogReadResolution(10);
  analogReadAveraging(16);

  AudioMemory(1024);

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

  // Initialize effects audio (reverb, mixers, etc.)
  setupEffectsProcessor();

  initLCDMenu();

  // Jump to main screen (idle screen with nav state machine)
  LCDML.OTHER_jumpToFunc(UI_func_main_screen);

  // --- Slider and pot hardware handlers (Sample Player) ---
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

  // --- Reverb hardware handlers (Effects) ---
  device->setHandleMuxControlChange(SLIDE9, fxReverbDampingHandler);
  device->setHandleMuxControlChange(SLIDE10, fxReverbTimeHandler);
  device->setHandleMuxControlChange(POT4, fxPlayerToReverbSendHandler);
  device->setHandleMuxControlChange(POT5, fxReverbLevelHandler);
  device->setHandleMuxControlChange(POT3, fxInputGainHandler);

  // Encoder and button callbacks are registered by initLCDMenu().
}

void loop() {
  if (volumePotChanged && (millis() - volumePotChangedAt >= 3000)) {
    volumePotChanged = false;
  }

  MIDI.read();
  usbMIDI.read();
  device->update();
  LCDML.loop();

  // Update async sample loading
  updateLoadingAnimation();

  // Update clip load spinner
  clipLoadSpinnerUpdate();
}