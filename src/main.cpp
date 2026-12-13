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
#include "MasterVolume.h"
#include "GainSmoother.h"
#include "menu/MenuInit.h"
#include "ControlMap.h"
#include "PanAnimator.h"
#include "EffectsProcessor.h"
#include "display_utils.h"
#include "UiContext.h"
#include "AppState.h"
#include "BankManager.h"
// clang-format on

// Peak meter values for the display refresh callback
uint8_t g_leftPeak = 0;
uint8_t g_rightPeak = 0;

// Hardware-parameter overlay state (the layout is in display_covenant.h): a
// hardware control moving a parameter latches its 3-char label and value here,
// and the overlay is drawn until HW_PARAM_OVERLAY_MS passes without another
// hardware move, then the cells blank out.
bool hardwareParameterActive = false;
char hardwareParameterLabel[4] = {};
char hardwareParameterValue[4] = {};
unsigned long hardwareParameterChangedAt = 0;

// Display refresh: the always-on peak meter and the hardware-parameter
// overlay. The main menu list IS the home screen (there is no separate
// no-menu screen), so both are drawn on every screen; the menus own the rest
// of the display, including the player number at col 17 row 1.
void renderDisplayOverlay() {
  // Peak meter is ALWAYS displayed at the right end (cols 18 = L, 19 = R),
  // in the home screen and menus alike. It owns CGRAM slots 4-7, so menu bars
  // (slots 2,3) never clobber its glyphs.
  drawDualPeakMeter(g_leftPeak, g_rightPeak);

  // The hardware-parameter overlay — label and value, aligned at cols 14-16
  // (row 0 / row 1), right next to the player number and the meter. Every
  // hardware move re-arms the 2s window; without one the cells blank out and
  // whatever the current screen owns there is redrawn.
  if (hardwareParameterActive) {
    if (millis() - hardwareParameterChangedAt >= HW_PARAM_OVERLAY_MS) {
      hardwareParameterActive = false;
      clearHardwareParamOverlay();
      // An open parameter page owns cols 14-17 row 1 (its value label), so it
      // must redraw itself or its label would keep a hole. Lists re-render on
      // the next cursor move (their row text only reaches cols 14-16 at the
      // tail), and other FUNC screens redraw on interaction.
      uint8_t pageId = ui().activePageId();
      if (pageId != 0)
        UI_menuRefreshHardwareParameter(pageId);
    } else {
      drawHardwareParamOverlay(hardwareParameterLabel, hardwareParameterValue);
    }
  }
}

void notifyHardwareParameter(int menuFunctionId, const char *label, const char *value,
                             long encoderValue, int hardwarePlayer) {
  // Latch the overlay on EVERY screen: the main menu list is the home screen,
  // and lists/pages show the feedback too (the page that displays this very
  // parameter keeps its own bar + value label). Each move re-arms the 2s
  // window, so a run of moves keeps the overlay up.
  hwParamOverlayText(hardwareParameterLabel, label);
  hwParamOverlayText(hardwareParameterValue, value);
  hardwareParameterActive = true;
  hardwareParameterChangedAt = millis();

  // Sync only when the hardware event targets the parameter the open page
  // displays (page id -> ParamId via the table; a control mapped to the same
  // parameter syncs the page even on a different mux channel).
  uint8_t pageId = ui().activePageId();
  if (menuFunctionId < 0 || paramIdForPage(pageId) != menuFunctionId) {
    return;
  }
  // Parameter pages follow the ENC1-selected player (no page is bound to a
  // fixed player), so a control mapped to the same parameter syncs the page
  // whichever player it fires for.
  int pp = playerForPage(pageId);
  if (pp >= 0 && hardwarePlayer >= 0 && hardwarePlayer != pp) {
    return;
  }
  appState().enc0Val = encoderValue;
  // Keep the editing encoder's position in sync with the new value so the
  // next turn does not jump back to a stale position. ENC2 edits parameter
  // page values (ENC1 selects the player on player pages).
  if (ui().contract().enc1 == ENC_ROLE_PAGE_VALUE) {
    NervousSuperMother::getInstance()->updateEncodeursValue(1, encoderValue);
  }
  UI_menuRefreshHardwareParameter(pageId);
}

// Apply the master volume to the codec through the audio taper. Every
// entry point (the volume pot, boot, settings restore) goes through here
// so the pot -> dac mapping lives in exactly one place (MasterVolume.h).
void applyMasterVolume(float potNormalized) {
  sgtl5000_1.dacVolume(masterVolumeDacArgument(potNormalized));
}

// previousVolume stores the NORMALIZED volume (0.0-1.0), not raw ADC
float previousVolume = -1.0f; // -1 = uninitialized

// Settings EEPROM save is debounced: parameters whose control moves
// continuously (the master-volume pot, the auto-pan speed pot) arm this, and
// loop() writes once the run of changes settles. settings.save() on every
// tick wears the EEPROM (100k erase cycles).
elapsedMillis settingsSaveTimer;
bool settingsSavePending = false;

// Arm the debounced settings.save() (Parameters.cpp wiring calls this).
void requestSettingsSave() {
  settingsSavePending = true;
  settingsSaveTimer = 0;
}

void onVolChange(float value) {
  // Restore the original volume hack: crossing raw 0 jumps ~0.0 -> ~0.50,
  // leaving the bottom of the pot dead and producing a click at the seam.
  if (value > 0) {
    value = value + 512;
  }
  // value = raw ADC (0-1023), normalize to 0.0-1.0
  float normalized = constrain(value / 1023.0f, 0.0f, 1.0f);

  // Skip tiny changes (0.5% threshold)
  if (previousVolume >= 0.0f && fabs(normalized - previousVolume) < 0.005f) {
    return;
  }
  previousVolume = normalized;

  // The panel pot is linear, but dacVolume() is linear in dB (50% travel =
  // -48 dB), so MasterVolume.h maps the pot through a 40 dB audio taper.
  // Settings stores the RAW pot position (EEPROM semantics unchanged);
  // dacVolumeRamp() (enabled in setup) makes the codec ramp the dB steps.
  settings.setMasterVolume(normalized);
  applyMasterVolume(normalized);

  // Keep output chain at unity
  input_amplifier_L.gain(1.0f);
  input_amplifier_R.gain(1.0f);
  // Debounced save: the same path the auto-pan speed pot uses
  requestSettingsSave();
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

  // Player volume (per-player gain 0..1; headroom is on sp_postmix_amp)
  for (int i = 0; i < 8; i++) {
    settings.setPlayerVolume(i, settings.getPlayerVolume(i)); // no-op store, ensures sync
    GainSmoother::setAmp(amplifiers[i], settings.getPlayerVolume(i) / 100.0f);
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

  // Master volume - audio-tapered dacVolume() (controls both headphone & line out)
  applyMasterVolume(settings.getMasterVolume());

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
  // Audio-tapered dacVolume(): pot 0 = mute, 1.0 = 0dB (max) — NOT inverted
  // like headphone volume()
  applyMasterVolume(settings.getMasterVolume());
  sgtl5000_1.muteHeadphone();
  sgtl5000_1.unmuteLineout();  // Ensure line output is enabled
  sgtl5000_1.lineOutLevel(13); // Set line out to ~1.2 Vrms (0x1D1D default is OK, but explicit)
  sgtl5000_1.inputSelect(AUDIO_INPUT_LINEIN);
  // Attenuate line input ADC for hot signals (Eurorack ~10Vpp).
  // lineInLevel 0=3.16Vpp ... 15=0.24Vpp. Level 4 = ~1.58Vpp.
  sgtl5000_1.lineInLevel(4, 4);
  // ADC high-pass filter: blocks DC from the input, which would otherwise
  // build up in the reverb comb filters (DC gain ~1/(1-feedback)) and
  // appear as an offset at the output.
  sgtl5000_1.adcHighPassFilterEnable();
  // Ramp DAC volume register changes in hardware (0.5 dB steps) so master
  // volume moves don't click.
  sgtl5000_1.dacVolumeRamp();
  sgtl5000_1.audioPreProcessorEnable();
  sgtl5000_1.audioPostProcessorEnable();
  // Kept enabled by decision: surround/bass processing stays on the codec.
  sgtl5000_1.surroundSoundEnable();
  sgtl5000_1.enhanceBassEnable();

  AudioInterrupts();

  byte controls[7] = {2, 3, 1, 0, 4, 5, 6};
  NervousSuperMother::getInstance()->init(controls);

  NervousSuperMother::getInstance()->setHandleVolChange(onVolChange);

  MIDI.begin((byte)settings.getMidiChannel());
  usbMIDI.begin();

  setupSampleplayer();

  setupEffectsProcessor();

  // Boot animation:
  //   - Reversed "Nervous" (s,u,o,v,r,e,N) snakes right->left on line 2,
  //     entering from the right edge as a block.
  //   - Each letter, when it reaches col 0 of line 2, lifts to line 1 and
  //     marches right to a fixed target column so line 1 ends reading
  //     "Nervous" centered (N at col 6 ... s at col 12).
  //   - Then "SuperSampler" snakes right->left on line 2 until centered.
  {
    LcdWriter &out = lcdOut();
    const char *rev = "suovreN";        // reversed "Nervous", arrival order s..N
    const char *super = "SuperSampler"; // 12 chars -> centered at col 4
    const byte N_LEN = 7;
    const byte S_LEN = 12;
    const byte C1 = 6; // (20 - 7) / 2   -> N at col 6
    const byte C2 = 4; // (20 - 12) / 2  -> S at col 4

    lcd.clear();

    char line2[20];
    for (int c = 0; c < 20; c++)
      line2[c] = ' ';

    // Line-1 marchers, arrival order k=0..6 (s..N). s targets col 12, N targets col 6.
    bool l1Active[N_LEN] = {false};
    int l1Col[N_LEN];
    int l1Target[N_LEN];
    for (int k = 0; k < N_LEN; k++) {
      l1Col[k] = 0;
      l1Target[k] = C1 + (N_LEN - 1 - k);
    }
    int transferred = 0;
    int nNext = 0; // next reversed letter to feed at col 19

    // ---- Phase A + conveyor on line 2; letters lift to line 1 at col 0 ----
    while (true) {
      // shift line 2 left by one, feed new letter at right edge
      for (int c = 0; c < 19; c++)
        line2[c] = line2[c + 1];
      line2[19] = ' ';
      if (nNext < N_LEN) {
        line2[19] = rev[nNext];
        nNext++;
      }

      // lift the letter sitting at col 0 of line 2 onto line 1
      if (line2[0] != ' ' && transferred < N_LEN) {
        int k = transferred; // letters transfer in arrival order s..N
        line2[0] = ' ';
        l1Active[k] = true;
        l1Col[k] = 0;
        transferred++;
      }

      // march active line-1 letters one step right toward their target
      for (int k = 0; k < N_LEN; k++)
        if (l1Active[k] && l1Col[k] < l1Target[k])
          l1Col[k]++;

      // render line 2
      for (int c = 0; c < 20; c++)
        out.writeChar(1, c, line2[c]);

      // render line 1: clear then place each marcher
      for (int c = 0; c < 20; c++)
        out.writeChar(0, c, ' ');
      for (int k = 0; k < N_LEN; k++)
        if (l1Active[k])
          out.writeChar(0, l1Col[k], rev[k]);

      delay(120);

      // done: every letter transferred, parked at target, and line 2 drained
      bool done = (transferred == N_LEN);
      for (int k = 0; k < N_LEN && done; k++)
        if (l1Active[k] && l1Col[k] < l1Target[k])
          done = false;
      bool line2empty = true;
      for (int c = 0; c < 20; c++)
        if (line2[c] != ' ')
          line2empty = false;
      if (done && line2empty)
        break;
    }

    // ---- Phase C: "SuperSampler" snakes right->left on line 2, stops centered ----
    char sLine[20];
    for (int c = 0; c < 20; c++)
      sLine[c] = ' ';

    int sNext = 0;
    int sHead = 20; // off-screen right
    while (sHead > C2) {
      for (int c = 0; c < 19; c++)
        sLine[c] = sLine[c + 1];
      sLine[19] = ' ';
      if (sNext < S_LEN) {
        sLine[19] = super[sNext];
        sNext++;
      }
      sHead = 20;
      for (int c = 0; c < 20; c++)
        if (sLine[c] == 'S') {
          sHead = c;
          break;
        }
      for (int c = 0; c < 20; c++)
        out.writeChar(1, c, sLine[c]);
      delay(120);
    }

    delay(700);

    // ---- End flash: "Nervous" (line 1) + "SuperSampler" (line 2) flash 3x ----
    // OFF cells show random special chars; letter cells go blank.
    randomSeed(micros());
    const char *nervous = "Nervous";
    const char *specials = "!@#$%^&*()_+-=[]{}|;:,.<>?/~`";
    const byte SPEC_LEN = 29;

    bool l1Letter[20] = {false};
    bool l2Letter[20] = {false};
    for (int c = 0; c < 7; c++)
      l1Letter[C1 + c] = true;
    for (int c = 0; c < S_LEN; c++)
      l2Letter[C2 + c] = true;

    for (int f = 0; f < 3; f++) {
      // ON: show the text
      for (int c = 0; c < 20; c++) {
        out.writeChar(0, c, l1Letter[c] ? nervous[c - C1] : ' ');
        out.writeChar(1, c, l2Letter[c] ? super[c - C2] : ' ');
      }
      delay(80);

      // OFF: letter cells blank, everything else random special char
      for (int c = 0; c < 20; c++) {
        out.writeChar(0, c, l1Letter[c] ? ' ' : specials[random(SPEC_LEN)]);
        out.writeChar(1, c, l2Letter[c] ? ' ' : specials[random(SPEC_LEN)]);
      }
      delay(80);
    }

    // leave it shown
    for (int c = 0; c < 20; c++) {
      out.writeChar(0, c, l1Letter[c] ? nervous[c - C1] : ' ');
      out.writeChar(1, c, l2Letter[c] ? super[c - C2] : ' ');
    }

    delay(900); // hold the boot screen so the full animation runs ~4s
  }

  initLCDMenu();
  NervousSuperMother::getInstance()->setCustomDisplayRefresh(renderDisplayOverlay);

  // Show the menu directly after the boot animation: no button press is
  // required to bring it up. Menu id 3 ("Players") is the canonical first
  // screen — the home screen — and it is also where the ENC2_SW long press
  // returns from anywhere, so there is a single, obvious entry point.
  ui().openMenu(PLAYERS_MENU_ID);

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

  // Peak meter is always live (home screen and menus)
  if (fps > 24) {
    if (peak_L.available()) {
      g_leftPeak = peak_L.read() * 100.0;
    }
    if (peak_R.available()) {
      g_rightPeak = peak_R.read() * 100.0;
    }
    fps = 0;
  }

  // Drive the auto-pan animation (no-op while the speed parameter is 0)
  updatePanAnimation();

  // Ramp all smoothed gains toward their targets (anti-zipper)
  GainSmoother::tick();

  // Debounced settings EEPROM save (master volume, auto-pan speed)
  if (settingsSavePending && settingsSaveTimer > 800) {
    settings.save();
    settingsSavePending = false;
  }

  updateLoadingAnimation();
  // Drive the "sample loaded" OK flash (state read by the renderers)
  okFlashTick(appState().okFlash, millis());
  clipLoadSpinnerUpdate();
}