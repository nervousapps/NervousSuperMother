#include <Arduino.h>
#include <Wire.h>
#include <MIDI.h>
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
#include "Settings.h"

// SW3 mode handler (declared at file scope so it can be used as a callback)
void sw3ModeHandler(byte inputIndex, bool value) {
  // value == true -> Effects mode, false -> SamplePlayer mode
  // Swap registered handlers accordingly
  fxMode = value ? Mode::EFFECTS : Mode::SAMPLE_PLAYER;
  // device->resetHandlers();
  if (value) {
    initEffectsHandlers();
    // Restore i2s2 gain for Effects mode (controlled by POT3 in Effects mode)
    masterMixL.gain(1, fxInputGain);
    masterMixR.gain(1, fxInputGain);
    // Sync reverb send (controlled by POT4)
    setPlayerToFxSend(playerToFxSend);
    // Preserve sample player audio — resetHandlers zeroes mux values,
    // which can trigger spurious pan callbacks that mute sample players
    masterMixL.gain(0, 1.0f);
    masterMixR.gain(0, 1.0f);
    samplemixL.gain(0, 0.5f * (1.0f - player1Pan));
    samplemixR.gain(0, 0.5f * player1Pan);
    samplemixL.gain(1, 0.5f * (1.0f - player2Pan));
    samplemixR.gain(1, 0.5f * player2Pan);
  } else {
    initSpHandlers();
    setPlayerToFxSend(0.0f);
    // Restore i2s2 gain for Effects mode (controlled by POT3 in Effects mode)
    masterMixL.gain(1, fxInputGain);
    masterMixR.gain(1, fxInputGain);
    masterMixL.gain(0, 1.0f);
    masterMixR.gain(0, 1.0f);
    samplemixL.gain(0, 0.5f * (1.0f - player1Pan));
    samplemixR.gain(0, 0.5f * player1Pan);
    samplemixL.gain(1, 0.5f * (1.0f - player2Pan));
    samplemixR.gain(1, 0.5f * player2Pan);
  }
  device->refreshDisplay(true);
  settings.getData().fxMode = static_cast<uint8_t>(fxMode);
  settings.save();
}

elapsedMillis volumeTimeout;
float previousVolume = 0;
void onVolChange(float value)
{
  if (abs(value - previousVolume) < 2.0f) {
    return; // Ignore small changes
  }
  previousVolume = value;
  volumeTimeout = 0;
  String line = "       VOLUME       ";
  Serial.println(line);
  device->updateLine(1, line);
  draw_progressbar(value/7);
  sgtl5000_1.volume(value/798.0 + 0.1);
  input_amplifier_L.gain(value/500);
  input_amplifier_R.gain(value/500);
  settings.save();
}

void setup()
{
  Serial.begin(9600);

  while (!Serial && millis() < 2500)
    ; // wait for serial monitor

  // Starting sequence
  Serial.println("Ready!");

  init_sd_card();

  // Load persisted settings from EEPROM
  settings.load();

  // Configure the ADCs
  analogReadResolution(10);
  analogReadAveraging(16);

  // Init audio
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

  // Init device NervousSuperMother
  byte controls[7] = {0, 1, 2, 3, 4, 5, 6};
  device->init(controls);

  // Set device volume pot handler
  device->setHandleVolChange(onVolChange);

  // Init MIDI
  MIDI.begin(MIDI_CHANNEL);
  usbMIDI.begin();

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
  fxDevice->setHandleMuxControlChange(POT3, fxInputGainHandler);
}

void loop()
{
  MIDI.read();
  usbMIDI.read();
  device->update();
  if (volumeTimeout > 1000)
  {
    volumeTimeout = 0;
    device->refreshDisplay(true);
  }
}
