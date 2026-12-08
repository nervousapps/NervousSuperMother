#include "AppState.h"
#include "BankManager.h"
#include "ControlMap.h"
#include "Settings.h"
#include "SharedTypes.h"
#include "custom-objects/play_clip.h"
#include "custom-objects/record_clip.h"
#include "custom-objects/record_sample.h"
#include "idle_render.h"
#include "menu/MenuInit.h"
#include <Arduino.h>
#include <Audio.h>
#include <EEPROM.h>
#include <LiquidCrystal.h>
#include <MIDI.h>
#include <NervousSuperMother.h>
#include <SD.h>

extern LiquidCrystal lcd;
extern LCDMenuLib2 LCDML;

// SD/navigation state moved to AppState/BankManager
extern AudioAmplifier *amplifiers;
extern AudioMixer4 samplemixL;
extern AudioMixer4 samplemixR;
extern AudioPlayClip playclip1;
extern AudioPlayClip playclip2;
extern AudioPlayClip playclip3;
extern AudioPlayClip playclip4;
extern AudioRecordClip *recordclips;
extern midi::MidiInterface<midi::SerialMIDI<HardwareSerial>> MIDI;
// extern long loadingClipIndex; - moved to AppState
extern void load_sd_sample(long clipIndex);
extern AudioPlaySdWav *playsdwavs;
extern AudioMixer4 masterMixL;
extern AudioMixer4 masterMixR;
extern AudioControlSGTL5000 sgtl5000_1;
extern AudioAmplifier input_amplifier_L;
extern AudioAmplifier input_amplifier_R;
extern void applyPan(byte playerIndex, float pan);
extern void applyReverbTime(float);
extern void applyReverbLevel(float);
extern void applyReverbDamping(float);
extern void applySend(float);
extern void applyInputGain(float);
extern void applyI2s2Volume(float);
extern void applyI2s2FxSend(float);
extern void applyUsbVolume(float);
extern void applyUsbFxSend(float);

#define REVERB_TIME_MIN 0.1f
#define REVERB_TIME_MAX 5.0f
#define LEVEL_MIN 0.0f
#define LEVEL_MAX 2.0f
#define INPUT_GAIN_MAX 5.0f

static void setMenuEncoder0(long maxValue, long value) {
  NervousSuperMother::getInstance()->updateEncodeursMaxValue(0, maxValue);
  NervousSuperMother::getInstance()->updateEncodeursValue(0, value);
  // Inside menus ENC2 (encoder 1) is the editing encoder, so mirror the
  // programmed range/value onto it (ENC1 is base-list nav only)
  if (appState().menuActive) {
    NervousSuperMother::getInstance()->updateEncodeursMaxValue(1, maxValue);
    NervousSuperMother::getInstance()->updateEncodeursValue(1, value);
  }
  appState().enc0Val = value;
}

// Row 1 layout: bar at cols 0-13, value label at cols 14-17.
// Cols 18-19 always show the peak meter; player identity is in the row 0 title.
static void drawMenuValueBar(byte percent, const char *valueLabel, bool playerScoped = false) {
  if (percent > 100)
    percent = 100;

  // Horizontal scrollbar: track + thumb (slots 2,3), thumb moves left/right
  (void)playerScoped;
  NervousSuperMother::getInstance()->drawProgressbar(percent, 14);
  lcd.setCursor(14, 1);
  lcd.print("    ");
  lcd.setCursor(14, 1);
  lcd.print(valueLabel);
}

static void drawMenuPanBar(byte percent, const char *valueLabel) {
  if (percent > 100)
    percent = 100;

  // Horizontal scrollbar with center-origin: track + vertical bar thumb (slots 2,3)
  // percent: 0 = full left, 50 = center, 100 = full right
  NervousSuperMother::getInstance()->drawPanBar(percent, 14);

  lcd.setCursor(14, 1);
  lcd.print("    ");
  lcd.setCursor(14, 1);
  lcd.print(valueLabel);
}

// Helper: get player's clip (players 0-3 use playclip1-4, players 4-7 use playsdwavs - no clip
// params)
inline AudioPlayClip &getPlayerClip(long idx) {
  switch (idx) {
  case 0:
    return playclip1;
  case 1:
    return playclip2;
  case 2:
    return playclip3;
  case 3:
    return playclip4;
  default:
    return playclip1; // fallback for players 4-7 (uses playsdwavs, no clip params)
  }
}

// Clip parameter functions (7-12) only valid for players 0-3 (playclip1-4)
// Players 4-7 use playsdwavs (SD streaming) - no clip params
// FX Send (19) is also per-player
bool UI_menuFunctionHasPlayer(uint8_t functionId) {
  return (functionId >= 4 && functionId <= 13) || functionId == 19;
}

// Functions that need SLIDE1 remapped (all parameter pages with a value)
bool UI_menuFunctionHasSliderRemap(uint8_t functionId) {
  return (functionId >= 4 && functionId <= 13) || (functionId >= 16 && functionId <= 24);
}

bool UI_menuFunctionIsClipParam(uint8_t functionId) {
  return (functionId >= 7 && functionId <= 12);
}

void UI_menuSelectPlayer(uint8_t selectedPlayer) {
  if (selectedPlayer >= 8 || selectedPlayer == appState().playerIndex)
    return;

  uint8_t functionId = LCDML.FUNC_getID();

  // Clip param functions (7-12) only work for players 0-3
  if (UI_menuFunctionIsClipParam(functionId) && selectedPlayer >= 4) {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Player ");
    lcd.print(selectedPlayer + 1);
    lcd.setCursor(0, 1);
    lcd.print("N/A: SD player");
    delay(1500);
    // Restore display for current player
    UI_menuRefreshHardwareParameter(functionId);
    return;
  }

  appState().playerIndex = selectedPlayer;
  long value = 0;
  const char *title = "";

  switch (functionId) {
  case 4:
    value = (long)settings.getPlayerVolume(appState().playerIndex);
    title = "Vol P%ld";
    break;
  case 5:
    value = (long)(settings.getPlayerPan(appState().playerIndex) * 100.0f);
    title = "Pan P%ld";
    break;
  case 6:
    value = (long)(getPlayerClip(appState().playerIndex).getSpeed() * 100.0f);
    title = "Speed P%ld";
    break;
  case 7:
    value = (long)(getPlayerClip(appState().playerIndex).getLoopStartNormalized() * 100.0f);
    title = "Loop Start P%ld";
    break;
  case 8:
    value = (long)(getPlayerClip(appState().playerIndex).getLoopEndNormalized() * 100.0f);
    title = "Loop End P%ld";
    break;
  case 9:
    value = (long)(getPlayerClip(appState().playerIndex).getLoopCrossFade() * 100.0f);
    title = "Loop XFade P%ld";
    break;
  case 10:
    value = getPlayerClip(appState().playerIndex).isLooping() ? 1 : 0;
    title = "Loop Enable P%ld";
    break;
  case 11:
    value = (long)(getPlayerClip(appState().playerIndex).getStartPointNormalized() * 100.0f);
    title = "Sample Start P%ld";
    break;
  case 12:
    value = (long)(getPlayerClip(appState().playerIndex).getEndPointNormalized() * 100.0f);
    title = "Sample End P%ld";
    break;
  case 13:
    value = settings.getPlayerCvEnabled(appState().playerIndex) ? 1 : 0;
    title = "CV Enable P%ld";
    break;
  default:
    return;
  }

  appState().enc0Val = value;
  NervousSuperMother::getInstance()->updateEncodeursValue(0, value);
  setPreviousMenuEncoder0(value);
  char label[19];
  snprintf(label, sizeof(label), title, appState().playerIndex + 1);
  lcd.setCursor(0, 0);
  lcd.print("                  ");
  lcd.setCursor(0, 0);
  lcd.print(label);
}

void UI_menuRefreshHardwareParameter(uint8_t functionId) {
  char valueLabel[6];

  // Clip param functions (7-12) only valid for players 0-3
  if (UI_menuFunctionIsClipParam(functionId) && appState().playerIndex >= 4) {
    lcd.setCursor(0, 0);
    lcd.print("N/A for SD player ");
    return;
  }

  // IDs match the LCDML_add IDs in MenuDefinition.h
  switch (functionId) {
  case 4: { // Volume
    int vol = (int)settings.getPlayerVolume(appState().playerIndex);
    snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)vol);
    drawMenuValueBar((byte)vol, valueLabel, true);
    break;
  }
  case 5: { // Pan
    float pan = settings.getPlayerPan(appState().playerIndex);
    snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(pan * 100.0f));
    drawMenuPanBar((byte)(pan * 100.0f), valueLabel);
    break;
  }
  case 6: { // Speed (only players 0-3 reach here)
    float speed = getPlayerClip(appState().playerIndex).getSpeed();
    snprintf(valueLabel, sizeof(valueLabel), "%.2fx", speed);
    drawMenuValueBar((byte)(speed * 20.0f), valueLabel, true);
    break;
  }
  case 7: { // Loop Start
    AudioPlayClip &clip = getPlayerClip(appState().playerIndex);
    float loopStart = clip.getLoopStartNormalized();
    snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(loopStart * 100.0f));
    drawMenuValueBar((byte)(loopStart * 100.0f), valueLabel, true);
    break;
  }
  case 8: { // Loop End
    AudioPlayClip &clip = getPlayerClip(appState().playerIndex);
    float loopEnd = clip.getLoopEndNormalized();
    snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(loopEnd * 100.0f));
    drawMenuValueBar((byte)(loopEnd * 100.0f), valueLabel, true);
    break;
  }
  case 9: { // Loop Crossfade
    AudioPlayClip &clip = getPlayerClip(appState().playerIndex);
    float loopXFade = clip.getLoopCrossFade();
    snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(loopXFade * 100.0f));
    drawMenuValueBar((byte)(loopXFade * 100.0f), valueLabel, true);
    break;
  }
  case 10: { // Loop Enabled
    AudioPlayClip &clip = getPlayerClip(appState().playerIndex);
    snprintf(valueLabel, sizeof(valueLabel), "%s", clip.isLooping() ? "ON" : "OFF");
    drawMenuValueBar(clip.isLooping() ? 100 : 0, valueLabel, true);
    break;
  }
  case 11: { // Sample Start
    AudioPlayClip &clip = getPlayerClip(appState().playerIndex);
    float sampleStart = clip.getStartPointNormalized();
    snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(sampleStart * 100.0f));
    drawMenuValueBar((byte)(sampleStart * 100.0f), valueLabel, true);
    break;
  }
  case 12: { // Sample End
    AudioPlayClip &clip = getPlayerClip(appState().playerIndex);
    float sampleEnd = clip.getEndPointNormalized();
    snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(sampleEnd * 100.0f));
    drawMenuValueBar((byte)(sampleEnd * 100.0f), valueLabel, true);
    break;
  }
  case 13: { // CV Enabled
    snprintf(valueLabel, sizeof(valueLabel), "%s",
             settings.getPlayerCvEnabled(appState().playerIndex) ? "ON" : "OFF");
    drawMenuValueBar(settings.getPlayerCvEnabled(appState().playerIndex) ? 100 : 0, valueLabel,
                     true);
    break;
  }
  case 16: // Reverb Time
    snprintf(valueLabel, sizeof(valueLabel), "%.1fs", settings.getFxReverbTime());
    drawMenuValueBar((byte)((settings.getFxReverbTime() - REVERB_TIME_MIN) * 100.0f /
                            (REVERB_TIME_MAX - REVERB_TIME_MIN)),
                     valueLabel);
    break;
  case 17: // Reverb Level
    snprintf(valueLabel, sizeof(valueLabel), "%u%%",
             (unsigned)(settings.getFxReverbLevel() * 100.0f));
    drawMenuValueBar((byte)(settings.getFxReverbLevel() * 100.0f), valueLabel);
    break;
  case 18: // Reverb Damping
    snprintf(valueLabel, sizeof(valueLabel), "%u%%",
             (unsigned)(settings.getFxReverbDamping() * 100.0f));
    drawMenuValueBar((byte)(settings.getFxReverbDamping() * 100.0f), valueLabel);
    break;
  case 19: // FX Send
    snprintf(valueLabel, sizeof(valueLabel), "%u%%",
             (unsigned)(settings.getPlayerToFxSend() * 100.0f));
    drawMenuValueBar((byte)(settings.getPlayerToFxSend() * 100.0f), valueLabel);
    break;
  case 20: // Input Gain
    snprintf(valueLabel, sizeof(valueLabel), "%.1f", settings.getFxInputGain());
    drawMenuValueBar((byte)(settings.getFxInputGain() * 100.0f / INPUT_GAIN_MAX), valueLabel);
    break;
  case 21: // I2S2 Volume (0.0-2.0, bar shows 50% per 1.0)
    snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(settings.getI2s2Volume() * 100));
    drawMenuValueBar((byte)(settings.getI2s2Volume() * 50), valueLabel);
    break;
  case 22: // I2S2 FX Send
    snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(settings.getI2s2FxSend() * 100));
    drawMenuValueBar((byte)(settings.getI2s2FxSend() * 100), valueLabel);
    break;
  case 23: // USB Volume (0.0-2.0, bar shows 50% per 1.0)
    snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(settings.getUsbVolume() * 100));
    drawMenuValueBar((byte)(settings.getUsbVolume() * 50), valueLabel);
    break;
  case 24: // USB FX Send
    snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(settings.getUsbFxSend() * 100));
    drawMenuValueBar((byte)(settings.getUsbFxSend() * 100), valueLabel);
    break;
  }
}

// ============================================================
// 2. Volume FUNC (Wave 2) - bar at col 19
// ============================================================

void UI_func_player_volume(uint8_t param) {
  static long lastEncVal = -1;
  static byte lastPercent = 255;

  if (LCDML.FUNC_setup()) {
    int vol = (int)settings.getPlayerVolume(appState().playerIndex);
    setMenuEncoder0(100, vol);
    lastEncVal = appState().enc0Val;
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Vol P");
    lcd.print(appState().playerIndex + 1);
    byte pct = (byte)vol;
    char valueLabel[6];
    snprintf(valueLabel, sizeof(valueLabel), "%u%%", pct);
    drawMenuValueBar(pct, valueLabel, true);
    lastPercent = pct;
  }

  if (LCDML.FUNC_loop()) {
    if (appState().enc0Val != lastEncVal) {
      lastEncVal = appState().enc0Val;
      int vol = constrain(appState().enc0Val, 0, 100);
      uint8_t currentPlayer = appState().playerIndex;
      settings.setPlayerVolume(currentPlayer, (float)vol);
      amplifiers[currentPlayer].gain(vol / 10.0f);
      byte pct = (byte)vol;
      if (pct != lastPercent) {
        char valueLabel[6];
        snprintf(valueLabel, sizeof(valueLabel), "%u%%", pct);
        drawMenuValueBar(pct, valueLabel, true);
        lastPercent = pct;
      }
    }

    if (LCDML.BT_checkEnter() || LCDML.BT_checkQuit()) {
      settings.save();
      LCDML.FUNC_goBackToMenu();
    }
  }

  if (LCDML.FUNC_close()) {
    // Persisted on Enter/Quit
  }
}

// ============================================================
// 3. Pan FUNC (Wave 2)
// ============================================================

void UI_func_player_pan(uint8_t param) {
  static long lastEncVal = -1;

  if (LCDML.FUNC_setup()) {
    float pan = settings.getPlayerPan(appState().playerIndex);
    setMenuEncoder0(100, (long)(pan * 100));
    lastEncVal = appState().enc0Val;
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Pan P");
    lcd.print(appState().playerIndex + 1);
    char valueLabel[6];
    snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(pan * 100));
    drawMenuPanBar((byte)(pan * 100.0f), valueLabel);
  }

  if (LCDML.FUNC_loop()) {
    if (appState().enc0Val != lastEncVal) {
      lastEncVal = appState().enc0Val;
      float pan = constrain(appState().enc0Val / 100.0f, 0.0f, 1.0f);
      uint8_t currentPlayer = appState().playerIndex;
      applyPan(currentPlayer, pan);
      settings.setPlayerPan(currentPlayer, pan);
      char valueLabel[6];
      snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(pan * 100));
      drawMenuPanBar((byte)(pan * 100.0f), valueLabel);
    }

    if (LCDML.BT_checkEnter() || LCDML.BT_checkQuit()) {
      settings.save();
      LCDML.FUNC_goBackToMenu();
    }
  }

  if (LCDML.FUNC_close()) {
    // Persisted in loop
  }
}

// ============================================================
// 4. Speed FUNC (Wave 2)
// ============================================================

void UI_func_player_speed(uint8_t param) {
  static long lastEncVal = -1;

  if (LCDML.FUNC_setup()) {
    // Speed only applies to clip players (0-3); SD players (4-7) use playsdwavs
    if (appState().playerIndex >= 4) {
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Speed P");
      lcd.print(appState().playerIndex + 1);
      lcd.setCursor(0, 1);
      lcd.print("N/A for SD player");
      delay(1500);
      LCDML.FUNC_goBackToMenu();
      return;
    }
    float speed = getPlayerClip(appState().playerIndex).getSpeed();
    setMenuEncoder0(500, (long)(speed * 100));
    lastEncVal = appState().enc0Val;
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Speed P");
    lcd.print(appState().playerIndex + 1);
    char valueLabel[6];
    snprintf(valueLabel, sizeof(valueLabel), "%.2fx", speed);
    drawMenuValueBar((byte)(speed * 20), valueLabel, true);
  }

  if (LCDML.FUNC_loop()) {
    if (appState().enc0Val != lastEncVal) {
      lastEncVal = appState().enc0Val;
      float speed = constrain(appState().enc0Val / 100.0f, 0.0f, 5.0f);
      uint8_t currentPlayer = appState().playerIndex;
      AudioPlayClip &clip = getPlayerClip(currentPlayer);
      clip.setSpeed(speed);
      // Persist like the slider handler: players 0-3 -> speedMin1, 4-7 -> speedMin2
      if (currentPlayer < 4) {
        settings.setSpeedMin1(speed);
      } else {
        settings.setSpeedMin2(speed);
      }
      char valueLabel[6];
      snprintf(valueLabel, sizeof(valueLabel), "%.2fx", speed);
      drawMenuValueBar((byte)(speed * 20), valueLabel, true);
    }

    if (LCDML.BT_checkEnter() || LCDML.BT_checkQuit()) {
      settings.save();
      LCDML.FUNC_goBackToMenu();
    }
  }

  if (LCDML.FUNC_close()) {
    // Persisted in loop
  }
}

// ============================================================
// 5. Loop Start FUNC (Wave 3) - RAM only (clip players 0-3 only)
// ============================================================

void UI_func_loop_start(uint8_t param) {
  static long lastEncVal = -1;

  if (LCDML.FUNC_setup()) {
    if (appState().playerIndex >= 4) {
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Loop Start P");
      lcd.print(appState().playerIndex + 1);
      lcd.setCursor(0, 1);
      lcd.print("N/A for SD player");
      delay(1500);
      LCDML.FUNC_goBackToMenu();
      return;
    }
    AudioPlayClip &clip = getPlayerClip(appState().playerIndex);
    setMenuEncoder0(100, (long)(clip.getLoopStartNormalized() * 100));
    lastEncVal = appState().enc0Val;
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Loop Start P");
    lcd.print(appState().playerIndex + 1);
    char valueLabel[6];
    snprintf(valueLabel, sizeof(valueLabel), "%u%%",
             (unsigned)(clip.getLoopStartNormalized() * 100));
    drawMenuValueBar((byte)(clip.getLoopStartNormalized() * 100), valueLabel, true);
  }

  if (LCDML.FUNC_loop()) {
    if (appState().enc0Val != lastEncVal) {
      lastEncVal = appState().enc0Val;
      float pos = constrain(appState().enc0Val / 100.0f, 0.0f, 1.0f);
      uint8_t currentPlayer = appState().playerIndex;
      AudioPlayClip &clip = getPlayerClip(currentPlayer);
      clip.setLoopStartPoint(pos);
      char valueLabel[6];
      snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(pos * 100));
      drawMenuValueBar((byte)(pos * 100), valueLabel, true);
    }

    if (LCDML.BT_checkEnter() || LCDML.BT_checkQuit()) {
      // NOT persisted to EEPROM (Q5: runtime-only)
      LCDML.FUNC_goBackToMenu();
    }
  }

  if (LCDML.FUNC_close()) {
    // No persistence - runtime only
  }
}

// ============================================================
// 6. Loop End FUNC (Wave 3) - RAM only (clip players 0-3 only)
// ============================================================

void UI_func_loop_end(uint8_t param) {
  static long lastEncVal = -1;

  if (LCDML.FUNC_setup()) {
    if (appState().playerIndex >= 4) {
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Loop End P");
      lcd.print(appState().playerIndex + 1);
      lcd.setCursor(0, 1);
      lcd.print("N/A for SD player");
      delay(1500);
      LCDML.FUNC_goBackToMenu();
      return;
    }
    AudioPlayClip &clip = getPlayerClip(appState().playerIndex);
    setMenuEncoder0(100, (long)(clip.getLoopEndNormalized() * 100));
    lastEncVal = appState().enc0Val;
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Loop End P");
    lcd.print(appState().playerIndex + 1);
    char valueLabel[6];
    snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(clip.getLoopEndNormalized() * 100));
    drawMenuValueBar((byte)(clip.getLoopEndNormalized() * 100), valueLabel, true);
  }

  if (LCDML.FUNC_loop()) {
    if (appState().enc0Val != lastEncVal) {
      lastEncVal = appState().enc0Val;
      float pos = constrain(appState().enc0Val / 100.0f, 0.0f, 1.0f);
      uint8_t currentPlayer = appState().playerIndex;
      AudioPlayClip &clip = getPlayerClip(currentPlayer);
      clip.setLoopEndPoint(pos);
      char valueLabel[6];
      snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(pos * 100));
      drawMenuValueBar((byte)(pos * 100), valueLabel, true);
    }

    if (LCDML.BT_checkEnter() || LCDML.BT_checkQuit()) {
      LCDML.FUNC_goBackToMenu();
    }
  }

  if (LCDML.FUNC_close()) {
    // No persistence
  }
}

// ============================================================
// 7. Loop Crossfade FUNC (Wave 3) - RAM only (clip players 0-3 only)
// ============================================================

void UI_func_loop_crossfade(uint8_t param) {
  static long lastEncVal = -1;

  if (LCDML.FUNC_setup()) {
    if (appState().playerIndex >= 4) {
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Loop XFade P");
      lcd.print(appState().playerIndex + 1);
      lcd.setCursor(0, 1);
      lcd.print("N/A for SD player");
      delay(1500);
      LCDML.FUNC_goBackToMenu();
      return;
    }
    AudioPlayClip &clip = getPlayerClip(appState().playerIndex);
    setMenuEncoder0(100, (long)(clip.getLoopCrossFade() * 100));
    lastEncVal = appState().enc0Val;
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Loop XFade P");
    lcd.print(appState().playerIndex + 1);
    char valueLabel[6];
    snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(clip.getLoopCrossFade() * 100));
    drawMenuValueBar((byte)(clip.getLoopCrossFade() * 100), valueLabel, true);
  }

  if (LCDML.FUNC_loop()) {
    if (appState().enc0Val != lastEncVal) {
      lastEncVal = appState().enc0Val;
      float ratio = constrain(appState().enc0Val / 100.0f, 0.0f, 1.0f);
      uint8_t currentPlayer = appState().playerIndex;
      AudioPlayClip &clip = getPlayerClip(currentPlayer);
      clip.setLoopCrossFade(ratio);
      char valueLabel[6];
      snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(ratio * 100));
      drawMenuValueBar((byte)(ratio * 100), valueLabel, true);
    }

    if (LCDML.BT_checkEnter() || LCDML.BT_checkQuit()) {
      LCDML.FUNC_goBackToMenu();
    }
  }

  if (LCDML.FUNC_close()) {
    // No persistence
  }
}

// ============================================================
// 8. Loop Enabled FUNC (Wave 3) - RAM only (clip players 0-3 only)
// ============================================================

void UI_func_loop_enabled(uint8_t param) {
  static bool lastLoopState = false;

  if (LCDML.FUNC_setup()) {
    if (appState().playerIndex >= 4) {
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Loop Enable P");
      lcd.print(appState().playerIndex + 1);
      lcd.setCursor(0, 1);
      lcd.print("N/A for SD player");
      delay(1500);
      LCDML.FUNC_goBackToMenu();
      return;
    }
    AudioPlayClip &clip = getPlayerClip(appState().playerIndex);
    lastLoopState = clip.isLooping();
    setMenuEncoder0(1, lastLoopState ? 1 : 0);
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Loop Enable P");
    lcd.print(appState().playerIndex + 1);
    drawMenuValueBar(lastLoopState ? 100 : 0, lastLoopState ? "ON" : "OFF", true);
  }

  if (LCDML.FUNC_loop()) {
    if (appState().enc0Val != (lastLoopState ? 1 : 0)) {
      lastLoopState = (appState().enc0Val >= 1);
      uint8_t currentPlayer = appState().playerIndex;
      AudioPlayClip &clip = getPlayerClip(currentPlayer);
      clip.loop(lastLoopState);
      drawMenuValueBar(lastLoopState ? 100 : 0, lastLoopState ? "ON" : "OFF", true);
    }

    if (LCDML.BT_checkEnter() || LCDML.BT_checkQuit()) {
      LCDML.FUNC_goBackToMenu();
    }
  }

  if (LCDML.FUNC_close()) {
    // No persistence
  }
}

// ============================================================
// 8b. Sample Start FUNC (Wave 3) - RAM only (clip players 0-3 only)
// ============================================================

void UI_func_sample_start(uint8_t param) {
  static long lastEncVal = -1;

  if (LCDML.FUNC_setup()) {
    if (appState().playerIndex >= 4) {
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Sample Start P");
      lcd.print(appState().playerIndex + 1);
      lcd.setCursor(0, 1);
      lcd.print("N/A for SD player");
      delay(1500);
      LCDML.FUNC_goBackToMenu();
      return;
    }
    AudioPlayClip &clip = getPlayerClip(appState().playerIndex);
    setMenuEncoder0(100, (long)(clip.getStartPointNormalized() * 100));
    lastEncVal = appState().enc0Val;
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Sample Start P");
    lcd.print(appState().playerIndex + 1);
    char valueLabel[6];
    snprintf(valueLabel, sizeof(valueLabel), "%u%%",
             (unsigned)(clip.getStartPointNormalized() * 100));
    drawMenuValueBar((byte)(clip.getStartPointNormalized() * 100), valueLabel, true);
  }

  if (LCDML.FUNC_loop()) {
    if (appState().enc0Val != lastEncVal) {
      lastEncVal = appState().enc0Val;
      float pos = constrain(appState().enc0Val / 100.0f, 0.0f, 1.0f);
      uint8_t currentPlayer = appState().playerIndex;
      AudioPlayClip &clip = getPlayerClip(currentPlayer);
      clip.setStartPoint(pos);
      char valueLabel[6];
      snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(pos * 100));
      drawMenuValueBar((byte)(pos * 100), valueLabel, true);
    }

    if (LCDML.BT_checkEnter() || LCDML.BT_checkQuit()) {
      LCDML.FUNC_goBackToMenu();
    }
  }

  if (LCDML.FUNC_close()) {
    // No persistence - runtime only
  }
}

// ============================================================
// 8c. Sample End FUNC (Wave 3) - RAM only (clip players 0-3 only)
// ============================================================

void UI_func_sample_end(uint8_t param) {
  static long lastEncVal = -1;

  if (LCDML.FUNC_setup()) {
    if (appState().playerIndex >= 4) {
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Sample End P");
      lcd.print(appState().playerIndex + 1);
      lcd.setCursor(0, 1);
      lcd.print("N/A for SD player");
      delay(1500);
      LCDML.FUNC_goBackToMenu();
      return;
    }
    AudioPlayClip &clip = getPlayerClip(appState().playerIndex);
    setMenuEncoder0(100, (long)(clip.getEndPointNormalized() * 100));
    lastEncVal = appState().enc0Val;
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Sample End P");
    lcd.print(appState().playerIndex + 1);
    char valueLabel[6];
    snprintf(valueLabel, sizeof(valueLabel), "%u%%",
             (unsigned)(clip.getEndPointNormalized() * 100));
    drawMenuValueBar((byte)(clip.getEndPointNormalized() * 100), valueLabel, true);
  }

  if (LCDML.FUNC_loop()) {
    if (appState().enc0Val != lastEncVal) {
      lastEncVal = appState().enc0Val;
      float pos = constrain(appState().enc0Val / 100.0f, 0.0f, 1.0f);
      uint8_t currentPlayer = appState().playerIndex;
      AudioPlayClip &clip = getPlayerClip(currentPlayer);
      clip.setEndPoint(pos);
      char valueLabel[6];
      snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(pos * 100));
      drawMenuValueBar((byte)(pos * 100), valueLabel, true);
    }

    if (LCDML.BT_checkEnter() || LCDML.BT_checkQuit()) {
      LCDML.FUNC_goBackToMenu();
    }
  }

  if (LCDML.FUNC_close()) {
    // No persistence - runtime only
  }
}

// ============================================================
// 8d. CV Enabled FUNC (Wave 3) - persisted per player
// ============================================================

void UI_func_cv_enabled(uint8_t param) {
  static bool lastCvState = false;

  if (LCDML.FUNC_setup()) {
    lastCvState = settings.getPlayerCvEnabled(appState().playerIndex);
    setMenuEncoder0(1, lastCvState ? 1 : 0);
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("CV Enable P");
    lcd.print(appState().playerIndex + 1);
    drawMenuValueBar(lastCvState ? 100 : 0, lastCvState ? "ON" : "OFF", true);
  }

  if (LCDML.FUNC_loop()) {
    if (appState().enc0Val != (lastCvState ? 1 : 0)) {
      lastCvState = (appState().enc0Val >= 1);
      uint8_t currentPlayer = appState().playerIndex;
      settings.setPlayerCvEnabled(currentPlayer, lastCvState);
      drawMenuValueBar(lastCvState ? 100 : 0, lastCvState ? "ON" : "OFF", true);
    }

    if (LCDML.BT_checkEnter() || LCDML.BT_checkQuit()) {
      settings.save();
      LCDML.FUNC_goBackToMenu();
    }
  }

  if (LCDML.FUNC_close()) {
    // Persisted on Enter/Quit
  }
}

// ============================================================
// Player patches: one SD sample path per patch
// ============================================================

static const char *PATCH_DIRECTORY = "/PATCHES";
static const byte PATCH_SLOT_COUNT = 10;
static byte selectedPatchSlot = 0;

// Patch player data structure - stores all per-player parameters
struct PatchPlayerData {
  char samplePath[100] = {};
  int volume = 50;          // 0-100
  int pan = 512;            // 0-1023 (0.0-1.0)
  int speed = 100;          // 0-500 (0.0-5.0 * 100)
  int loopStart = 0;        // 0-100 (%)
  int loopEnd = 100;        // 0-100 (%)
  int loopXFade = 0;        // 0-100 (%)
  bool loopEnabled = false; // 0/1
  bool cvEnabled = true;    // 0/1
  int fxSend = 0;           // 0-255 (0.0-1.0)
  int sampleStart = 0;      // 0-100 (%) - sample start point
  int sampleEnd = 100;      // 0-100 (%) - sample end point
};

static void buildPatchPath(byte patchSlot, char *patchPath, size_t patchPathSize) {
  snprintf(patchPath, patchPathSize, "%s/PATCH%02u.patch", PATCH_DIRECTORY, patchSlot + 1);
}

static bool patchSlotExists(byte patchSlot) {
  char patchPath[32];
  buildPatchPath(patchSlot, patchPath, sizeof(patchPath));
  return banks().hasSD && SD.exists(patchPath);
}

static void renderPatchSlotScreen(const char *action) {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(action);
  lcd.print(" PATCH ");
  if (selectedPatchSlot + 1 < 10)
    lcd.print('0');
  lcd.print(selectedPatchSlot + 1);
  lcd.setCursor(0, 1);
  if (strcmp(action, "SAVE") == 0) {
    lcd.print(patchSlotExists(selectedPatchSlot) ? "Enter overwrites" : "Enter saves");
  } else {
    lcd.print(patchSlotExists(selectedPatchSlot) ? "Enter loads patch" : "Empty slot");
  }
}

// New format: reads all player parameters from patch file
// Format per line:
// sample_path|volume|pan|speed|loop_start|loop_end|loop_xfade|loop_enabled|cv_enabled|fx_send|sample_start|sample_end
static bool readPatchPlayerData(const char *patchPath, PatchPlayerData playerData[8]) {
  File patchFile = SD.open(patchPath, FILE_READ);
  if (!patchFile)
    return false;

  // Read first line to detect format
  String firstLine = patchFile.readStringUntil('\n');
  firstLine.trim();

  // Check if new format (contains pipe delimiter)
  bool newFormat = firstLine.indexOf('|') >= 0;

  if (newFormat) {
    // Parse new format - first line is player 0
    int pipeIdx = 0;
    int field = 0;
    char samplePath[100] = {};

    // Parse first line (player 0)
    for (unsigned int i = 0; i <= firstLine.length(); i++) {
      char c = (i < firstLine.length()) ? firstLine.charAt(i) : '|';
      if (c == '|' || i == firstLine.length()) {
        String fieldStr = firstLine.substring(pipeIdx, i);
        fieldStr.trim();
        switch (field) {
        case 0:
          fieldStr.toCharArray(samplePath, sizeof(samplePath));
          break;
        case 1:
          playerData[0].volume = fieldStr.toInt();
          break;
        case 2:
          playerData[0].pan = fieldStr.toInt();
          break;
        case 3:
          playerData[0].speed = fieldStr.toInt();
          break;
        case 4:
          playerData[0].loopStart = fieldStr.toInt();
          break;
        case 5:
          playerData[0].loopEnd = fieldStr.toInt();
          break;
        case 6:
          playerData[0].loopXFade = fieldStr.toInt();
          break;
        case 7:
          playerData[0].loopEnabled = (fieldStr.toInt() != 0);
          break;
        case 8:
          playerData[0].cvEnabled = (fieldStr.toInt() != 0);
          break;
        case 9:
          playerData[0].fxSend = fieldStr.toInt();
          break;
        case 10:
          playerData[0].sampleStart = fieldStr.toInt();
          break;
        case 11:
          playerData[0].sampleEnd = fieldStr.toInt();
          break;
        }
        pipeIdx = i + 1;
        field++;
      }
    }
    snprintf(playerData[0].samplePath, sizeof(playerData[0].samplePath), "%s", samplePath);

    // Parse remaining 7 players
    for (byte player = 1; player < 8; player++) {
      if (!patchFile.available()) {
        patchFile.close();
        return false;
      }
      String line = patchFile.readStringUntil('\n');
      line.trim();

      pipeIdx = 0;
      field = 0;
      char sp[100] = {};
      for (unsigned int i = 0; i <= line.length(); i++) {
        char c = (i < line.length()) ? line.charAt(i) : '|';
        if (c == '|' || i == line.length()) {
          String fieldStr = line.substring(pipeIdx, i);
          fieldStr.trim();
          switch (field) {
          case 0:
            fieldStr.toCharArray(sp, sizeof(sp));
            break;
          case 1:
            playerData[player].volume = fieldStr.toInt();
            break;
          case 2:
            playerData[player].pan = fieldStr.toInt();
            break;
          case 3:
            playerData[player].speed = fieldStr.toInt();
            break;
          case 4:
            playerData[player].loopStart = fieldStr.toInt();
            break;
          case 5:
            playerData[player].loopEnd = fieldStr.toInt();
            break;
          case 6:
            playerData[player].loopXFade = fieldStr.toInt();
            break;
          case 7:
            playerData[player].loopEnabled = (fieldStr.toInt() != 0);
            break;
          case 8:
            playerData[player].cvEnabled = (fieldStr.toInt() != 0);
            break;
          case 9:
            playerData[player].fxSend = fieldStr.toInt();
            break;
          case 10:
            playerData[player].sampleStart = fieldStr.toInt();
            break;
          case 11:
            playerData[player].sampleEnd = fieldStr.toInt();
            break;
          }
          pipeIdx = i + 1;
          field++;
        }
      }
      snprintf(playerData[player].samplePath, sizeof(playerData[player].samplePath), "%s", sp);
    }
  } else {
    // Old format: only sample paths, use defaults for other parameters
    snprintf(playerData[0].samplePath, sizeof(playerData[0].samplePath), "%s", firstLine.c_str());
    playerData[0].volume = 50;
    playerData[0].pan = 512;
    playerData[0].speed = 100;
    playerData[0].loopStart = 0;
    playerData[0].loopEnd = 100;
    playerData[0].loopXFade = 0;
    playerData[0].loopEnabled = false;
    playerData[0].cvEnabled = true;
    playerData[0].fxSend = 0;
    playerData[0].sampleStart = 0;
    playerData[0].sampleEnd = 100;

    for (byte player = 1; player < 8; player++) {
      if (!patchFile.available()) {
        patchFile.close();
        return false;
      }
      String line = patchFile.readStringUntil('\n');
      line.trim();
      snprintf(playerData[player].samplePath, sizeof(playerData[player].samplePath), "%s",
               line.c_str());
      playerData[player].volume = 50;
      playerData[player].pan = 512;
      playerData[player].speed = 100;
      playerData[player].loopStart = 0;
      playerData[player].loopEnd = 100;
      playerData[player].loopXFade = 0;
      playerData[player].loopEnabled = false;
      playerData[player].cvEnabled = true;
      playerData[player].fxSend = 0;
      playerData[player].sampleStart = 0;
      playerData[player].sampleEnd = 100;
    }
  }

  patchFile.close();
  return true;
}

void UI_func_patch_load(uint8_t param) {
  if (LCDML.FUNC_setup()) {
    selectedPatchSlot = 0;
    NervousSuperMother::getInstance()->updateEncodeursMaxValue(0, PATCH_SLOT_COUNT - 1);
    NervousSuperMother::getInstance()->updateEncodeursValue(0, selectedPatchSlot);
    appState().enc0Val = selectedPatchSlot;
    renderPatchSlotScreen("LOAD");
  }

  if (LCDML.FUNC_loop()) {
    if (appState().enc0Val != selectedPatchSlot) {
      selectedPatchSlot = constrain(appState().enc0Val, 0, PATCH_SLOT_COUNT - 1);
      NervousSuperMother::getInstance()->updateEncodeursValue(0, selectedPatchSlot);
      renderPatchSlotScreen("LOAD");
    }

    if (LCDML.BT_checkEnter()) {
      bool patchLoaded = false;
      if (patchSlotExists(selectedPatchSlot) && appState().loadingClipIndex < 0) {
        char patchPath[32];
        buildPatchPath(selectedPatchSlot, patchPath, sizeof(patchPath));
        PatchPlayerData playerData[8];
        if (readPatchPlayerData(patchPath, playerData)) {
          const char *samplePathPointers[8];
          for (byte player = 0; player < 8; player++)
            samplePathPointers[player] = playerData[player].samplePath;
          loadPlayerPatchSamples(samplePathPointers, playerData);
          lcd.clear();
          lcd.setCursor((20 - strlen("PATCH LOADED")) / 2, 0);
          lcd.print("PATCH LOADED");
          delay(800);
          patchLoaded = true;
        } else {
          lcd.clear();
          lcd.print("Patch invalid/missing");
        }
      } else if (!patchSlotExists(selectedPatchSlot)) {
        lcd.setCursor(0, 1);
        lcd.print("Empty slot        ");
      }
      if (patchLoaded)
        renderPatchSlotScreen("LOAD"); // stay on the load patch screen
      else
        LCDML.FUNC_goBackToMenu();
    }

    if (LCDML.BT_checkQuit())
      LCDML.FUNC_goBackToMenu();
  }
}

void UI_func_patch_save(uint8_t param) {
  if (LCDML.FUNC_setup()) {
    selectedPatchSlot = 0;
    NervousSuperMother::getInstance()->updateEncodeursMaxValue(0, PATCH_SLOT_COUNT - 1);
    NervousSuperMother::getInstance()->updateEncodeursValue(0, selectedPatchSlot);
    appState().enc0Val = selectedPatchSlot;
    renderPatchSlotScreen("SAVE");
  }

  if (LCDML.FUNC_loop()) {
    if (appState().enc0Val != selectedPatchSlot) {
      selectedPatchSlot = constrain(appState().enc0Val, 0, PATCH_SLOT_COUNT - 1);
      NervousSuperMother::getInstance()->updateEncodeursValue(0, selectedPatchSlot);
      renderPatchSlotScreen("SAVE");
    }

    if (LCDML.BT_checkEnter()) {
      bool hasSamples = false;
      bool saveReady = banks().hasSD;
      for (byte player = 0; player < 8; player++) {
        if (banks().editableBank[player][0] != '\0') {
          hasSamples = true;
          if (!SD.exists(banks().editableBank[player]))
            saveReady = false;
        }
      }

      saveReady = saveReady && hasSamples;

      if (!saveReady) {
        lcd.setCursor(0, 1);
        lcd.print(banks().hasSD ? "No valid samples  " : "SD unavailable   ");
      } else {
        if (!SD.exists(PATCH_DIRECTORY))
          SD.mkdir(PATCH_DIRECTORY);

        char patchPath[32];
        buildPatchPath(selectedPatchSlot, patchPath, sizeof(patchPath));
        if (SD.exists(patchPath))
          SD.remove(patchPath);

        File patchFile = SD.open(patchPath, FILE_WRITE);
        if (patchFile) {
          // Write all player parameters in new format
          // Format per line:
          // sample_path|volume|pan|speed|loop_start|loop_end|loop_xfade|loop_enabled|cv_enabled|fx_send|sample_start|sample_end
          for (byte player = 0; player < 8; player++) {
            char line[256];
            // Get current settings for this player
            int volume = (int)settings.getPlayerVolume(player);
            int pan = (int)(settings.getPlayerPan(player) * 1023.0f);

            // Speed: per-player for clip players (0-3), global for SD players (4-7)
            float speed;
            int speedInt;
            if (player < 4) {
              speed = getPlayerClip(player).getSpeed(); // Per-player clip speed
              speedInt = (int)(speed * 100.0f);
            } else {
              speed = settings.getSpeedMin2(); // Global for SD players 4-7
              speedInt = (int)(speed * 100.0f);
            }

            // Get loop points from the clip (only valid for players 0-3)
            int loopStart = 0, loopEnd = 100, loopXFade = 0, loopEnabled = 0;
            int sampleStart = 0, sampleEnd = 100;
            if (player < 4) {
              AudioPlayClip &clip = getPlayerClip(player);
              loopStart = (int)(clip.getLoopStartNormalized() * 100.0f);
              loopEnd = (int)(clip.getLoopEndNormalized() * 100.0f);
              loopXFade = (int)(clip.getLoopCrossFade() * 100.0f);
              loopEnabled = clip.isLooping() ? 1 : 0;
              sampleStart = (int)(clip.getStartPointNormalized() * 100.0f);
              sampleEnd = (int)(clip.getEndPointNormalized() * 100.0f);
            }

            int cvEnabled = settings.getPlayerCvEnabled(player) ? 1 : 0;
            // FX Send is global, but we save it per-player for compatibility
            int fxSend = (int)(settings.getPlayerToFxSend() * 255.0f);

            snprintf(line, sizeof(line), "%s|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d",
                     banks().editableBank[player], volume, pan, speedInt, loopStart, loopEnd,
                     loopXFade, loopEnabled, cvEnabled, fxSend, sampleStart, sampleEnd);
            patchFile.println(line);
          }
          patchFile.flush(); // Ensure data is written to SD
          patchFile.close();
          lcd.setCursor(0, 1);
          lcd.print("Patch saved       ");
        } else {
          lcd.setCursor(0, 1);
          lcd.print("Save failed       ");
        }
      }

      LCDML.FUNC_goBackToMenu();
    }

    if (LCDML.BT_checkQuit())
      LCDML.FUNC_goBackToMenu();
  }
}
// ============================================================
// 11. Reverb Time FUNC (Wave 5)
// ============================================================

void UI_func_reverb_time(uint8_t param) {
  static long lastEncVal = -1;

  if (LCDML.FUNC_setup()) {
    setMenuEncoder0(5000, (long)(settings.getFxReverbTime() * 1000)); // 0.1-5.0s in ms
    lastEncVal = appState().enc0Val;
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Reverb Time");
    char valueLabel[6];
    snprintf(valueLabel, sizeof(valueLabel), "%.1fs", settings.getFxReverbTime());
    drawMenuValueBar((byte)((settings.getFxReverbTime() - REVERB_TIME_MIN) * 100.0f /
                            (REVERB_TIME_MAX - REVERB_TIME_MIN)),
                     valueLabel);
  }

  if (LCDML.FUNC_loop()) {
    if (appState().enc0Val != lastEncVal) {
      lastEncVal = appState().enc0Val;
      float reverbTime = constrain(appState().enc0Val / 1000.0f, REVERB_TIME_MIN, REVERB_TIME_MAX);
      applyReverbTime(reverbTime);
      char valueLabel[6];
      snprintf(valueLabel, sizeof(valueLabel), "%.1fs", reverbTime);
      drawMenuValueBar(
        (byte)((reverbTime - REVERB_TIME_MIN) * 100.0f / (REVERB_TIME_MAX - REVERB_TIME_MIN)),
        valueLabel);
    }

    if (LCDML.BT_checkEnter() || LCDML.BT_checkQuit()) {
      settings.save();
      LCDML.FUNC_goBackToMenu();
    }
  }

  if (LCDML.FUNC_close()) {
    // Persisted in loop
  }
}

// ============================================================
// 12. Reverb Level FUNC (Wave 5)
// ============================================================

void UI_func_reverb_level(uint8_t param) {
  static long lastEncVal = -1;

  if (LCDML.FUNC_setup()) {
    setMenuEncoder0(255, (long)(settings.getFxReverbLevel() * 255)); // 0-1.0 mapped to 0-255
    lastEncVal = appState().enc0Val;
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Reverb Level");
    char valueLabel[6];
    snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(settings.getFxReverbLevel() * 100));
    drawMenuValueBar((byte)(settings.getFxReverbLevel() * 100), valueLabel);
  }

  if (LCDML.FUNC_loop()) {
    if (appState().enc0Val != lastEncVal) {
      lastEncVal = appState().enc0Val;
      float reverbLevel = constrain(appState().enc0Val / 255.0f, LEVEL_MIN, LEVEL_MAX);
      applyReverbLevel(reverbLevel);
      char valueLabel[6];
      snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(reverbLevel * 100));
      drawMenuValueBar((byte)(reverbLevel * 100), valueLabel);
    }

    if (LCDML.BT_checkEnter() || LCDML.BT_checkQuit()) {
      settings.save();
      LCDML.FUNC_goBackToMenu();
    }
  }

  if (LCDML.FUNC_close()) {
    // Persisted in loop
  }
}

// ============================================================
// 13. Reverb Damping FUNC (Wave 5)
// ============================================================

void UI_func_reverb_damping(uint8_t param) {
  static long lastEncVal = -1;

  if (LCDML.FUNC_setup()) {
    setMenuEncoder0(255, (long)(settings.getFxReverbDamping() * 255));
    lastEncVal = appState().enc0Val;
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Reverb Damp");
    char valueLabel[6];
    snprintf(valueLabel, sizeof(valueLabel), "%u%%",
             (unsigned)(settings.getFxReverbDamping() * 100));
    drawMenuValueBar((byte)(settings.getFxReverbDamping() * 100), valueLabel);
  }

  if (LCDML.FUNC_loop()) {
    if (appState().enc0Val != lastEncVal) {
      lastEncVal = appState().enc0Val;
      float reverbDamping = constrain(appState().enc0Val / 255.0f, LEVEL_MIN, LEVEL_MAX);
      applyReverbDamping(reverbDamping);
      char valueLabel[6];
      snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(reverbDamping * 100));
      drawMenuValueBar((byte)(reverbDamping * 100), valueLabel);
    }

    if (LCDML.BT_checkEnter() || LCDML.BT_checkQuit()) {
      settings.save();
      LCDML.FUNC_goBackToMenu();
    }
  }

  if (LCDML.FUNC_close()) {
    // Persisted in loop
  }
}

// ============================================================
// 14. FX Send FUNC (Wave 5)
// ============================================================

void UI_func_fx_send(uint8_t param) {
  static long lastEncVal = -1;

  if (LCDML.FUNC_setup()) {
    setMenuEncoder0(255, (long)(settings.getPlayerToFxSend() * 255));
    lastEncVal = appState().enc0Val;
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("FX Send P");
    lcd.print(appState().playerIndex + 1);
    char valueLabel[6];
    snprintf(valueLabel, sizeof(valueLabel), "%u%%",
             (unsigned)(settings.getPlayerToFxSend() * 100));
    drawMenuValueBar((byte)(settings.getPlayerToFxSend() * 100), valueLabel);
  }

  if (LCDML.FUNC_loop()) {
    if (appState().enc0Val != lastEncVal) {
      lastEncVal = appState().enc0Val;
      float send = constrain(appState().enc0Val / 255.0f, LEVEL_MIN, LEVEL_MAX);
      applySend(send);
      char valueLabel[6];
      snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(send * 100));
      drawMenuValueBar((byte)(send * 100), valueLabel);
    }

    if (LCDML.BT_checkEnter() || LCDML.BT_checkQuit()) {
      settings.save();
      LCDML.FUNC_goBackToMenu();
    }
  }

  if (LCDML.FUNC_close()) {
    // Persisted in loop
  }
}

// ============================================================
// 15. Input Gain FUNC (Wave 5)
// ============================================================

void UI_func_input_gain(uint8_t param) {
  static long lastEncVal = -1;

  if (LCDML.FUNC_setup()) {
    setMenuEncoder0(500, (long)(settings.getFxInputGain() * 100)); // 0.0-5.0
    lastEncVal = appState().enc0Val;
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Input Gain");
    char valueLabel[6];
    snprintf(valueLabel, sizeof(valueLabel), "%.1f", settings.getFxInputGain());
    drawMenuValueBar((byte)(settings.getFxInputGain() * 100.0f / INPUT_GAIN_MAX), valueLabel);
  }

  if (LCDML.FUNC_loop()) {
    if (appState().enc0Val != lastEncVal) {
      lastEncVal = appState().enc0Val;
      float inputGain = constrain(appState().enc0Val / 100.0f, 0.0f, INPUT_GAIN_MAX);
      applyInputGain(inputGain);
      char valueLabel[6];
      snprintf(valueLabel, sizeof(valueLabel), "%.1f", inputGain);
      drawMenuValueBar((byte)(inputGain * 100.0f / INPUT_GAIN_MAX), valueLabel);
    }

    if (LCDML.BT_checkEnter() || LCDML.BT_checkQuit()) {
      settings.save();
      LCDML.FUNC_goBackToMenu();
    }
  }

  if (LCDML.FUNC_close()) {
    // Persisted in loop
  }
}

// ============================================================
// 16. I2S2 Volume FUNC (Wave 5)
// ============================================================

void UI_func_i2s2_volume(uint8_t param) {
  static long lastEncVal = -1;

  if (LCDML.FUNC_setup()) {
    setMenuEncoder0(510, (long)(settings.getI2s2Volume() * 255)); // 0.0-2.0 mapped to 0-510
    lastEncVal = appState().enc0Val;
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("I2S2 Volume");
    char valueLabel[6];
    snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(settings.getI2s2Volume() * 100));
    drawMenuValueBar((byte)(settings.getI2s2Volume() * 50), valueLabel); // 50% per 1.0
  }

  if (LCDML.FUNC_loop()) {
    if (appState().enc0Val != lastEncVal) {
      lastEncVal = appState().enc0Val;
      float volume = constrain(appState().enc0Val / 255.0f, LEVEL_MIN, LEVEL_MAX);
      applyI2s2Volume(volume);
      char valueLabel[6];
      snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(volume * 100));
      drawMenuValueBar((byte)(volume * 50), valueLabel); // 50% per 1.0
    }

    if (LCDML.BT_checkEnter() || LCDML.BT_checkQuit()) {
      settings.save();
      LCDML.FUNC_goBackToMenu();
    }
  }

  if (LCDML.FUNC_close()) {
    // Persisted in loop
  }
}

// ============================================================
// 17. I2S2 FX Send FUNC (Wave 5)
// ============================================================

void UI_func_i2s2_fx_send(uint8_t param) {
  static long lastEncVal = -1;

  if (LCDML.FUNC_setup()) {
    setMenuEncoder0(255, (long)(settings.getI2s2FxSend() * 255)); // 0.0-1.0 mapped to 0-255
    lastEncVal = appState().enc0Val;
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("I2S2 FX Send");
    char valueLabel[6];
    snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(settings.getI2s2FxSend() * 100));
    drawMenuValueBar((byte)(settings.getI2s2FxSend() * 100), valueLabel);
  }

  if (LCDML.FUNC_loop()) {
    if (appState().enc0Val != lastEncVal) {
      lastEncVal = appState().enc0Val;
      float send = constrain(appState().enc0Val / 255.0f, LEVEL_MIN, LEVEL_MAX);
      applyI2s2FxSend(send);
      char valueLabel[6];
      snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(send * 100));
      drawMenuValueBar((byte)(send * 100), valueLabel);
    }

    if (LCDML.BT_checkEnter() || LCDML.BT_checkQuit()) {
      settings.save();
      LCDML.FUNC_goBackToMenu();
    }
  }

  if (LCDML.FUNC_close()) {
    // Persisted in loop
  }
}

// ============================================================
// 18. USB Volume FUNC (Wave 5)
// ============================================================

void UI_func_usb_volume(uint8_t param) {
  static long lastEncVal = -1;

  if (LCDML.FUNC_setup()) {
    setMenuEncoder0(510, (long)(settings.getUsbVolume() * 255)); // 0.0-2.0 mapped to 0-510
    lastEncVal = appState().enc0Val;
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("USB Volume");
    char valueLabel[6];
    snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(settings.getUsbVolume() * 100));
    drawMenuValueBar((byte)(settings.getUsbVolume() * 50), valueLabel); // 50% per 1.0
  }

  if (LCDML.FUNC_loop()) {
    if (appState().enc0Val != lastEncVal) {
      lastEncVal = appState().enc0Val;
      float volume = constrain(appState().enc0Val / 255.0f, LEVEL_MIN, LEVEL_MAX);
      applyUsbVolume(volume);
      char valueLabel[6];
      snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(volume * 100));
      drawMenuValueBar((byte)(volume * 50), valueLabel); // 50% per 1.0
    }

    if (LCDML.BT_checkEnter() || LCDML.BT_checkQuit()) {
      settings.save();
      LCDML.FUNC_goBackToMenu();
    }
  }

  if (LCDML.FUNC_close()) {
    // Persisted in loop
  }
}

// ============================================================
// 19. USB FX Send FUNC (Wave 5)
// ============================================================

void UI_func_usb_fx_send(uint8_t param) {
  static long lastEncVal = -1;

  if (LCDML.FUNC_setup()) {
    setMenuEncoder0(255, (long)(settings.getUsbFxSend() * 255)); // 0.0-1.0 mapped to 0-255
    lastEncVal = appState().enc0Val;
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("USB FX Send");
    char valueLabel[6];
    snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(settings.getUsbFxSend() * 100));
    drawMenuValueBar((byte)(settings.getUsbFxSend() * 100), valueLabel);
  }

  if (LCDML.FUNC_loop()) {
    if (appState().enc0Val != lastEncVal) {
      lastEncVal = appState().enc0Val;
      float send = constrain(appState().enc0Val / 255.0f, LEVEL_MIN, LEVEL_MAX);
      applyUsbFxSend(send);
      char valueLabel[6];
      snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(send * 100));
      drawMenuValueBar((byte)(send * 100), valueLabel);
    }

    if (LCDML.BT_checkEnter() || LCDML.BT_checkQuit()) {
      settings.save();
      LCDML.FUNC_goBackToMenu();
    }
  }

  if (LCDML.FUNC_close()) {
    // Persisted in loop
  }
}

// ============================================================
// 20. Save Settings FUNC (Wave 6)
// ============================================================

void UI_func_save_settings(uint8_t param) {
  if (LCDML.FUNC_setup()) {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Save Settings?");
    lcd.setCursor(0, 1);
    lcd.print("ENTER=Yes QUIT=No");
  }

  if (LCDML.FUNC_loop()) {
    if (LCDML.BT_checkEnter()) {
      settings.save();
      lcd.setCursor(0, 1);
      lcd.print("Saved!          ");
      delay(500);
      LCDML.FUNC_goBackToMenu();
    }
    if (LCDML.BT_checkQuit()) {
      LCDML.FUNC_goBackToMenu();
    }
  }

  if (LCDML.FUNC_close()) {
    // Already saved
  }
}

// ============================================================
// MIDI Channel FUNC
// ============================================================

void UI_func_midi_channel(uint8_t param) {
  static long lastEncVal = -1;

  if (LCDML.FUNC_setup()) {
    NervousSuperMother::getInstance()->updateEncodeursMaxValue(0, 16);
    NervousSuperMother::getInstance()->updateEncodeursValue(0, settings.getMidiChannel());
    appState().enc0Val = settings.getMidiChannel();
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("MIDI Channel");
    char valueLabel[6];
    snprintf(valueLabel, sizeof(valueLabel), "%d", (int)settings.getMidiChannel());
    lcd.setCursor(0, 1);
    lcd.print(valueLabel);
    lastEncVal = appState().enc0Val;
  }

  if (LCDML.FUNC_loop()) {
    if (appState().enc0Val != lastEncVal) {
      lastEncVal = appState().enc0Val;
      int channel = constrain(appState().enc0Val, 1, 16);
      settings.setMidiChannel(channel);
      char valueLabel[6];
      snprintf(valueLabel, sizeof(valueLabel), "%d", channel);
      lcd.setCursor(0, 1);
      lcd.print("                ");
      lcd.setCursor(0, 1);
      lcd.print("[");
      lcd.setCursor(2, 1);
      lcd.print(valueLabel);
      lcd.setCursor(6, 1);
      lcd.print("]");
    }

    if (LCDML.BT_checkEnter() || LCDML.BT_checkQuit()) {
      settings.save();
      // Restart MIDI with new channel
      MIDI.begin((byte)settings.getMidiChannel());
      LCDML.FUNC_goBackToMenu();
    }
  }

  if (LCDML.FUNC_close()) {
    // Persisted on Enter/Quit
  }
}

// ============================================================
// Main Screen FUNC - idle screen with nav state machine
// Button/encoder handling is in lcdml_menu_control()
// ============================================================

void UI_func_main_screen(uint8_t param) {
  if (LCDML.FUNC_setup()) {
    // Base screen: ENC1 (encoder 0) navigates the base list, ENC2 (encoder 1)
    // keeps the idle player selection (0-7)
    NervousSuperMother::getInstance()->updateEncodeursMaxValue(0, BASE_LIST_MAX);
    NervousSuperMother::getInstance()->updateEncodeursValue(0, appState().baseListIndex);
    setPreviousMenuEncoder0(appState().baseListIndex);
    NervousSuperMother::getInstance()->updateEncodeursMaxValue(1, 7);
    NervousSuperMother::getInstance()->updateEncodeursValue(1, appState().playerIndex);

    // Initial display
    idle_render();
  }

  if (LCDML.FUNC_loop()) {
    // Navigation is handled in lcdml_menu_control()
    // Just update display if needed
  }

  if (LCDML.FUNC_close()) {
    // Clean up if needed
  }
}

// ============================================================
// Control map UI — Slides view + per-control customization
// Slider routing is context-driven (page map vs user map), see ControlMap.h
// ============================================================

// ============================================================
// Control map UI — shared scroll-list rendering
// Two visible rows, scrollbar at col 0 (left), selected row uppercase,
// labels in cols 1-17 (cols 18-19 always show the peak meter).
// ============================================================

typedef void (*ListLabelFn)(uint8_t index, char *buf);

static void renderListRows(uint8_t cursor, uint8_t count, ListLabelFn getLabel) {
  uint8_t first = (cursor / 2) * 2;
  for (byte row = 0; row < 2; row++) {
    uint8_t idx = first + row;
    lcd.setCursor(1, row);
    lcd.print("                 "); // clear cols 1-17
    if (idx >= count)
      continue;
    char buf[18];
    getLabel(idx, buf);
    if (idx == cursor) {
      for (char *p = buf; *p; p++)
        *p = (char)toupper((unsigned char)*p);
    }
    lcd.setCursor(1, row);
    lcd.print(buf);
  }
  drawLeftScrollbar(cursor, count);
}

// ============================================================
// Overview: scrollable list of all 24 controls -> assigned parameter,
// in CONTROL_ORDER (S1-S10, P1-P5, SW1-3, T1-2, CV1-4). View only.
// Sliders show the effective entry (page map while a mapping page is
// open, user map otherwise).
// ============================================================

static void overviewLabel(uint8_t index, char *buf) {
  uint8_t controlIndex = CONTROL_ORDER[index];
  int s = sliderIndexForChannel(controlIndex);
  ControlMapEntry e = (s >= 0) ? activeSliderEntry(s) : controlMap().controls[controlIndex];
  char label[4];
  controlLabel(controlIndex, label);
  if (targetIsPlayerScoped(e.target) && e.player >= 0) {
    snprintf(buf, 18, "%s>%s p%u", label, paramLabel3(e.target), (unsigned)(e.player + 1));
  } else {
    snprintf(buf, 18, "%s>%s", label, paramLabel3(e.target));
  }
  // Unselected rows lowercase; the list renderer uppercases the selected row
  for (char *p = buf; *p; p++)
    *p = (char)tolower((unsigned char)*p);
}

void UI_func_slides_view(uint8_t param) {
  static uint8_t cursor = 0;

  if (LCDML.FUNC_setup()) {
    cursor = 0;
    setMenuEncoder0(NB_CONTROLS - 1, 0);
    lcd.clear();
    renderListRows(0, NB_CONTROLS, overviewLabel);
  }

  if (LCDML.FUNC_loop()) {
    uint8_t v = (uint8_t)constrain(appState().enc0Val, 0, NB_CONTROLS - 1);
    if (v != cursor) {
      cursor = v;
      renderListRows(cursor, NB_CONTROLS, overviewLabel);
    }
    if (LCDML.BT_checkEnter() || LCDML.BT_checkQuit()) {
      LCDML.FUNC_goBackToMenu();
    }
  }

  if (LCDML.FUNC_close()) {
    // View only - nothing to persist
  }
}

// ============================================================
// Control map customization: hardware select (LCDML submenu ids 33-56,
// labels S1..CV4) -> parameter list -> optional player list -> commit.
// LCDML id 33+i -> CONTROL_ORDER[i]. Enter = select/commit (EEPROM +
// live apply), Quit = back one step without saving.
// ============================================================

#define MAP_EDIT_ID_BASE 33

static uint8_t validTargets[CONTROL_TARGET_COUNT];
static uint8_t validTargetCount = 0;

static void buildValidTargets(uint8_t controlIndex) {
  validTargetCount = 0;
  for (uint8_t i = 0; i < CONTROL_TARGET_COUNT; i++) {
    if (targetValidForControl(controlIndex, CONTROL_TARGET_LIST[i]))
      validTargets[validTargetCount++] = CONTROL_TARGET_LIST[i];
  }
}

static void paramListLabel(uint8_t index, char *buf) {
  snprintf(buf, 18, "%s", paramName(validTargets[index]));
}

static void playerListLabel(uint8_t index, char *buf) {
  snprintf(buf, 18, "player %u", (unsigned)(index + 1));
}

void UI_func_map_edit_control(uint8_t param) {
  static uint8_t editStep = 0; // 0 = parameter list, 1 = player list
  static uint8_t cursor = 0;
  static uint8_t selPlayer = 0;

  uint8_t listPos = LCDML.FUNC_getID() - MAP_EDIT_ID_BASE;
  uint8_t controlIndex = CONTROL_ORDER[listPos];

  if (LCDML.FUNC_setup()) {
    editStep = 0;
    buildValidTargets(controlIndex);
    ControlMapEntry e = controlMap().controls[controlIndex];
    cursor = 0;
    for (uint8_t i = 0; i < validTargetCount; i++) {
      if (validTargets[i] == e.target) {
        cursor = i;
        break;
      }
    }
    selPlayer = (e.player >= 0) ? (uint8_t)e.player : (uint8_t)appState().playerIndex;
    setMenuEncoder0(validTargetCount - 1, cursor);
    lcd.clear();
    renderListRows(cursor, validTargetCount, paramListLabel);
  }

  if (LCDML.FUNC_loop()) {
    if (editStep == 0) {
      uint8_t v = (uint8_t)constrain(appState().enc0Val, 0, validTargetCount - 1);
      if (v != cursor) {
        cursor = v;
        renderListRows(cursor, validTargetCount, paramListLabel);
      }
      if (LCDML.BT_checkEnter()) {
        uint8_t target = validTargets[cursor];
        if (targetIsPlayerScoped(target)) {
          editStep = 1;
          setMenuEncoder0(7, selPlayer);
          renderListRows(selPlayer, 8, playerListLabel);
        } else {
          commitControlMapEntry(controlIndex, target, -1);
          LCDML.FUNC_goBackToMenu();
        }
      } else if (LCDML.BT_checkQuit()) {
        LCDML.FUNC_goBackToMenu();
      }
    } else {
      uint8_t v = (uint8_t)constrain(appState().enc0Val, 0, 7);
      if (v != selPlayer) {
        selPlayer = v;
        renderListRows(selPlayer, 8, playerListLabel);
      }
      if (LCDML.BT_checkEnter()) {
        commitControlMapEntry(controlIndex, validTargets[cursor], (int8_t)selPlayer);
        LCDML.FUNC_goBackToMenu();
      } else if (LCDML.BT_checkQuit()) {
        // Back to the parameter list without saving
        editStep = 0;
        setMenuEncoder0(validTargetCount - 1, cursor);
        renderListRows(cursor, validTargetCount, paramListLabel);
      }
    }
  }

  if (LCDML.FUNC_close()) {
    // Committed on Enter, discarded on Quit
  }
}
