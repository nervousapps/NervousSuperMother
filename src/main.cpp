#include <Arduino.h>
#include <Wire.h>
#include <MIDI.h>
// #include <mtof.h>
#include <math.h>

#include <NervousSuperMother.h>

// Motherboard
#ifndef DEVICE
#define DEVICE
NervousSuperMother *device = NervousSuperMother::getInstance();
#endif

MIDI_CREATE_DEFAULT_INSTANCE();

#include "SamplePlayer.h"
#include "EffectsMenu.h"

// SW3 mode handler (declared at file scope so it can be used as a callback)
void sw3ModeHandler(byte inputIndex, bool value) {
  // value == true -> Effects mode, false -> SamplePlayer mode
  // Swap registered handlers accordingly
  fxMode = value ? 1 : 0;
  device->resetHandlers();
  if (fxMode == 1) {
    initEffectsHandlers();
  } else {
    initSpHandlers();
  }
  device->refreshDisplay(true);
}

elapsedMillis volumeTimeout;

void onVolChange(float value)
{
  volumeTimeout = 0;
  String line = "       VOLUME       ";
  Serial.println(line);
  device->updateLine(1, line);
  device->updateLine(2, value/1024.0 + 0.1);
  // AudioNoInterrupts();
  // main_amplifier_L.gain(value / 400.0);
  // main_amplifier_R.gain(value / 400.0);
  sgtl5000_1.volume(value/1024.0 + 0.1);
  // AudioInterrupts();
  // draw_progressbar(map(value, 0, 1024, 0, 100));
}

void setup()
{
  Serial.begin(9600);

  while (!Serial && millis() < 2500)
    ; // wait for serial monitor

  // Starting sequence
  Serial.println("Ready!");

  init_sd_card();

  // Configure the ADCs
  analogReadResolution(10);
  analogReadAveraging(16);
  // analogReference(EXTERNAL);

  // Init audio
  AudioMemory(200);

  AudioNoInterrupts();

  sgtl5000_1.enable();
  sgtl5000_1.volume(0.8);
  // sgtl5000_1.lineOutLevel(29);
  // sgtl5000_1.dacVolume(1.0);
  sgtl5000_1.muteHeadphone();
  sgtl5000_1.inputSelect(AUDIO_INPUT_LINEIN);
  sgtl5000_1.audioPreProcessorEnable();
  sgtl5000_1.audioPostProcessorEnable();
  sgtl5000_1.surroundSoundEnable();
  sgtl5000_1.enhanceBassEnable();

  AudioInterrupts();

  // Init device NervousSuperMother
  byte controls[7] = {0, 1, 2, 3, 4, 5, 6};
  device->init(controls);

  // Set device volume pot handler
  device->setHandleVolChange(onVolChange);

  // Init MIDI
  MIDI.begin(MIDI_CHANNEL);

  // Starting animation
  lcd.setCursor(0, 0);
  lcd.print("! NervouSuperSynth !");
  for (int i = 0; i < 100; i++)
  {
    draw_progressbar(i);
    delay(2);
  }

  setupSampleplayer();

  // Initialize effects audio/core but keep sampleplayer handlers active by default
  setupEffectsProcessor();
  // Register initial handlers for sample player
  initSpHandlers();

  // SW3 (index 2) toggles between SamplePlayer (off) and Effects (on)
  device->setHandleSwitchChange(2, sw3ModeHandler);
}

void loop()
{
  MIDI.read();
  device->update();
  if (volumeTimeout > 1000)
  {
    volumeTimeout = 0;
    device->refreshDisplay(true);
  }
}
