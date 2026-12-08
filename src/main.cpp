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
#include "ControlMap.h"
#include "EffectsProcessor.h"
#include "UiContext.h"
#include "idle_render.h"
#include "AppState.h"
#include "BankManager.h"
// clang-format on

bool hardwareParameterVisible = false;
char hardwareParameterLabel[4] = {};
char hardwareParameterValue[4] = {};
unsigned long hardwareParameterChangedAt = 0;

// Peak meter values for display refresh callback
uint8_t g_leftPeak = 0;
uint8_t g_rightPeak = 0;

void renderHardwareParameterOverlay() {
  // Idle screen overlay: scrollbar at col 0, player number at col 17 row 1
  if (!ui().inMenu()) {
    renderIdleOverlay();
  }

  // Peak meter is ALWAYS displayed at the right end (cols 18 = L, 19 = R),
  // in idle and menu modes alike. It owns CGRAM slots 4-7, so scrollbars
  // (slots 0,1) and menu bars (slots 2,3) never clobber its glyphs.
  drawDualPeakMeter(g_leftPeak, g_rightPeak);

  if (hardwareParameterVisible && millis() - hardwareParameterChangedAt >= 500) {
    hardwareParameterVisible = false;
    if (!ui().inMenu()) {
      lcd.setCursor(15, 0);
      lcd.print("   ");
      lcd.setCursor(15, 1);
      lcd.print("   ");
    }
    return;
  }

  if (ui().inMenu() || !hardwareParameterVisible) {
    return;
  }

  lcd.setCursor(15, 0);
  lcd.print(hardwareParameterLabel);
  lcd.setCursor(15, 1);
  lcd.print(hardwareParameterValue);
}

void notifyHardwareParameter(int menuFunctionId, const char *label, const char *value,
                             long encoderValue, int hardwarePlayer) {
  if (ui().inMenu()) {
    // Sync only when the hardware event targets the parameter the open page
    // displays (the page id is stored in the UI context at menu transitions).
    if (menuFunctionId < 0 || ui().activePageId() != menuFunctionId) {
      return;
    }
    // Per-player pages (Players submenu + FX Send) only sync when the hardware
    // control belongs to the same player group (0-3 vs 4-7) as the menu player
    if (paramHasPlayerPage(menuFunctionId) && hardwarePlayer >= 0 &&
        ((hardwarePlayer == 0 && appState().playerIndex >= 4) ||
         (hardwarePlayer == 4 && appState().playerIndex < 4))) {
      return;
    }
    appState().enc0Val = encoderValue;
    // Keep the editing encoder's position in sync with the new value so the
    // next turn does not jump back to a stale position. Only on value-editing
    // pages (on player pages ENC2 is the player selector, not a value editor).
    if (ui().contract().enc1 == ENC_ROLE_PAGE_VALUE) {
      NervousSuperMother::getInstance()->updateEncodeursValue(1, encoderValue);
    }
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

#define MASTER_VOLUME_MAX 1.0f

// previousVolume stores the NORMALIZED volume (0.0-1.0), not raw ADC
float previousVolume = -1.0f; // -1 = uninitialized

void onVolChange(float value) {
  if (value > 0) {
    value = value + 512;
  }
  // value = raw ADC (0-1023), normalize to 0.0-1.0
  float volume = constrain(value / 1023.0f, 0.0f, 1.0f);

  // Skip tiny changes (0.5% threshold)
  if (previousVolume >= 0.0f && fabs(volume - previousVolume) < 0.005f) {
    return;
  }
  previousVolume = volume;
  settings.setMasterVolume(volume);

  // dacVolume(): 0.0 = mute, 1.0 = 0dB (max) — direct mapping
  sgtl5000_1.dacVolume(volume);

  // Keep output chain at unity
  input_amplifier_L.gain(1.0f);
  input_amplifier_R.gain(1.0f);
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
  // applyInputGain() removed - conflicts with applyI2s2Volume (both write masterMix ch1)
  applyI2s2Volume(settings.getI2s2Volume());
  applyI2s2FxSend(settings.getI2s2FxSend());
  applyUsbVolume(settings.getUsbVolume());
  applyUsbFxSend(settings.getUsbFxSend());

  // Master volume - use dacVolume() for digital gain (controls both headphone & line out)
  // dacVolume(): 0.0 = mute, 1.0 = 0dB (max)
  sgtl5000_1.dacVolume(constrain(settings.getMasterVolume(), 0.0f, 1.0f));

  // Keep output chain at unity; codec digital volume is the sole output control
  input_amplifier_L.gain(1.0f);
  input_amplifier_R.gain(1.0f);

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
  loadControlMap();

  applySettingsToAudio();

  analogReadResolution(10);
  analogReadAveraging(16);

  AudioMemory(1800);

  AudioNoInterrupts();

  sgtl5000_1.enable();
  // dacVolume(): 0.0 = mute, 1.0 = 0dB (max) — NOT inverted like headphone volume()
  sgtl5000_1.dacVolume(constrain(settings.getMasterVolume(), 0.0f, 1.0f));
  sgtl5000_1.muteHeadphone();
  sgtl5000_1.unmuteLineout();  // Ensure line output is enabled
  sgtl5000_1.lineOutLevel(13); // Set line out to ~1.2 Vrms (0x1D1D default is OK, but explicit)
  sgtl5000_1.inputSelect(AUDIO_INPUT_LINEIN);
  // Attenuate line input ADC for hot signals (Eurorack ~10Vpp).
  // lineInLevel 0=3.16Vpp ... 15=0.24Vpp. Level 4 = ~1.58Vpp.
  sgtl5000_1.lineInLevel(4, 4);
  sgtl5000_1.audioPreProcessorEnable();
  sgtl5000_1.audioPostProcessorEnable();
  // Disabled: surroundSoundEnable() and enhanceBassEnable() add gain that can clip external inputs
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
    delay(1);
  }

  initLCDMenu();
  NervousSuperMother::getInstance()->setCustomDisplayRefresh(renderHardwareParameterOverlay);

  // Jump to main screen (idle screen with nav state machine)
  LCDML.OTHER_jumpToFunc(UI_func_main_screen);
  idle_render();

  // Control map dispatchers: every mux channel, switch, trigger and CV is
  // routed through the persisted map (see ControlMap.h). Dispatchers read
  // the active map at call time, so menu pages can override the sliders.
  for (byte ch = 0; ch < NB_MUX_CHANNELS; ch++)
    NervousSuperMother::getInstance()->setHandleMuxControlChange(ch, muxDispatch);
  for (byte i = 0; i < NB_SWITCHES; i++)
    NervousSuperMother::getInstance()->setHandleSwitchChange(i, switchDispatch);
  for (byte i = 0; i < NB_TRIGGERS; i++) {
    NervousSuperMother::getInstance()->setHandleRisingTrigger(i, triggerDispatchRising);
    NervousSuperMother::getInstance()->setHandleFallingTrigger(i, triggerDispatchFalling);
  }
  for (byte i = 0; i < NB_CVS; i++)
    NervousSuperMother::getInstance()->setHandleCVChange(i, cvDispatch);

  // Encoder and button callbacks are registered by initLCDMenu().
}

elapsedMillis fps;

void loop() {
  MIDI.read();
  usbMIDI.read();
  NervousSuperMother::getInstance()->update();
  LCDML.loop();

  // Peak meter is always live (idle and menus)
  if (fps > 24) {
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