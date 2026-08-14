#ifndef SAMPLE_PLAYER_MENU_H
#define SAMPLE_PLAYER_MENU_H

#include "Arduino.h"
#include "SamplePlayer.h"
#include "display_utils.h"

// ============================================================
// SAMPLE PLAYER MENU — UI / Display layer
// Navigation handlers, display refresh, and handler registration.
// Audio core stays in SamplePlayer.h.
//
// SamplePlayer audio STAYS ACTIVE while in Effects mode:
//   - Sample player output → masterMix channel 0
//   - Effects output → masterMix channel 1
//   Only the control handlers are swapped via SW3.
// ============================================================

/** Menu variables */
boolean directory = true; // In directory mode
boolean sample = false;   // In sample mode
int sampleplayerStateEnc0 = 0;     // Encoder 0 mode
int sampleplayerStateEnc1 = 1;     // Encoder 1 mode
long player_index = 0;             // Sample player index
long enc0_value = 0;               // Encoder 0 value (not selected)
bool inverted = false;             // Player index selected

/** Encoder 0 handlers */
void encoderHandler0(byte inputIndex, long value) {
  switch (sampleplayerStateEnc0) {
  case 0:
    enc0_value = value;
    inverted = false;
    write_special_char(enc0_value, inverted, lcd);
    break;

  case 1:
    // Do nothing, sample number locked
    break;
  }
}

void doublePressHandler0(byte inputIndex) {
  switch (sampleplayerStateEnc0) {
  case 1:
    device->updateEncodeursValue(0, player_index);
    inverted = false;
    write_special_char(player_index, inverted, lcd);
    sampleplayerStateEnc0 = 0;
    break;
  }
}

/** Encoder 1 handlers */
void encoderHandler1(byte inputIndex, long value) {
  switch (sampleplayerStateEnc1) {
  case 0:
    // Volume
    break;

  case 1:
    Serial.print(value);
    Serial.print(" : ");
    Serial.println(navigator.currentDirectoryName());
    navigator.selectDirectory((int)value);
    {
      char buf[66];
      snprintf(buf, sizeof(buf), ">%s", navigator.currentDirectoryName());
      device->updateLine(2, buf);
    }
    break;
  }
}

void doublePressHandler1(byte inputIndex) {
  switch (sampleplayerStateEnc1) {
  case 2:
    device->updateEncodeursMaxValue(1, navigator.numDirectories() - 1);
    device->updateEncodeursValue(1, navigator.getCurrentDir());
    {
      char buf[66];
      snprintf(buf, sizeof(buf), ">%s", navigator.currentDirectoryName());
      device->updateLine(1, buf);
    }
    device->updateLine(2, " ");
    sampleplayerStateEnc1 = 1;
    break;
  }
}

void simplePressHandler0(byte inputIndex) {
  switch (sampleplayerStateEnc0) {
  case 0:
    player_index = enc0_value;
    inverted = true;
    write_special_char(player_index, inverted, lcd);
    sampleplayerStateEnc0 = 1;
    break;
  }
}

void simplePressHandler1(byte inputIndex) {
  switch (sampleplayerStateEnc1) {
  case 1:
    device->updateEncodeursMaxValue(1, navigator.numFiles() - 1);
    device->updateEncodeursValue(1, navigator.getCurrentFile());
    {
      char buf[66];
      snprintf(buf, sizeof(buf), " %s", navigator.currentDirectoryName());
      device->updateLine(1, buf);
    }
    {
      char buf[66];
      snprintf(buf, sizeof(buf), ">%s", navigator.currentFileName());
      device->updateLine(2, buf);
    }
    sampleplayerStateEnc1 = 2;
    break;

  case 2:
    navigator.buildBankPath(player_index);
    // No need to load sample for playSDwav, only for playClip
    if (player_index < 4) {
      load_sd_sample(player_index);
    }
  }
}

void longPressHandler(byte inputIndex) {}

/** Custom display refresh */
void customDisplayRefresh() {
  write_special_char(enc0_value, inverted, lcd);
}

/**
 * Initializes the Sp handlers for the device.
 * Registers all sample-player UI callbacks (encoders, buttons, mux, CV, switch).
 *
 * @return void
 */
void initSpHandlers() {
  device->setHandleRisingTrigger(0, sampleclear);
  device->setHandleRisingTrigger(1, sampleclear);
  device->setHandleFallingTrigger(0, sampleplay);
  device->setHandleFallingTrigger(1, sampleplay);

  device->setHandlePress(0, simplePressHandler0);
  device->setHandleDoublePress(0, doublePressHandler0);
  device->setHandlePress(1, simplePressHandler1);
  device->setHandleDoublePress(1, doublePressHandler1);

  device->setHandleEncoderChange(0, encoderHandler0);
  device->setHandleEncoderChange(1, encoderHandler1);

  device->updateEncodeursMaxValue(0, 1 - NB_PLAYERS);
  device->updateEncodeursValue(0, 0);
  device->updateEncodeursMaxValue(1, navigator.numDirectories() - 1);
  device->updateEncodeursValue(1, navigator.getCurrentDir());

  device->setHandleMuxControlChange(SLIDE1, setStart1);
  device->setHandleMuxControlChange(SLIDE2, setEnd1);
  device->setHandleMuxControlChange(SLIDE3, setSpeed1);
  device->setHandleMuxControlChange(SLIDE4, setLoopStartPoint1);
  device->setHandleMuxControlChange(SLIDE5, setLoopEndPoint1);
  device->setHandleMuxControlChange(SLIDE6, setLoopCrossfade1);

  device->setHandleMuxControlChange(POT1, setVolSample1);
  device->setHandleMuxControlChange(POT2, setVolSample2);
  device->setHandleMuxControlChange(POT3, setVolSample5);
  device->setHandleMuxControlChange(POT4, setVolSample6);

  device->setHandleCVChange(0, onCV);
  device->setHandleCVChange(1, onCV);
  device->setHandleCVChange(2, onCV);
  device->setHandleCVChange(3, onCV);

  device->setHandleSwitchChange(0, setLoop1);

  device->setCustomDisplayRefresh(customDisplayRefresh);
  device->updateLine(1, navigator.currentDirectoryName());

  // device->setHandleSwitchChange(0, activeHP);
  MIDI.setHandleNoteOff(OnNoteOff);
  MIDI.setHandleNoteOn(OnNoteOn);
}

#endif
