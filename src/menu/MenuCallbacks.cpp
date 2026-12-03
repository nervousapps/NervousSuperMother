#include "Settings.h"
#include "SharedTypes.h"
#include "AppState.h"
#include "BankManager.h"
#include "custom-objects/play_clip.h"
#include "custom-objects/record_clip.h"
#include "custom-objects/record_sample.h"
#include "idle_render.h"
#include "menu/MenuInit.h"
#include <Arduino.h>
#include <Audio.h>
#include <EEPROM.h>
#include <LiquidCrystal.h>
#include <NervousSuperMother.h>
#include <SD.h>
#include <MIDI.h>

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
extern void sampleplay(byte inputIndex);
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
  appState().enc0Val = value;
}

static void drawMenuValueBar(byte percent, const char *valueLabel, bool playerScoped = false) {
  if (percent > 100)
    percent = 100;

  // Horizontal scrollbar: track + thumb (slots 2,3), thumb moves left/right
  byte barWidth = playerScoped ? 14 : 16;
  NervousSuperMother::getInstance()->drawProgressbar(percent, barWidth);
  lcd.setCursor(barWidth, 1);
  lcd.print(playerScoped ? "     " : "    ");
  lcd.setCursor(barWidth, 1);
  lcd.print(valueLabel);
  if (playerScoped) {
    lcd.setCursor(19, 1);
    lcd.print(appState().playerIndex + 1);
  }
}

static void drawMenuPanBar(byte percent, const char *valueLabel) {
  if (percent > 100)
    percent = 100;

  // Horizontal scrollbar with center-origin: track + vertical bar thumb (slots 2,3)
  // percent: 0 = full left, 50 = center, 100 = full right
  NervousSuperMother::getInstance()->drawPanBar(percent, 14);

  lcd.setCursor(14, 1);
  lcd.print("     ");
  lcd.setCursor(14, 1);
  lcd.print(valueLabel);
  lcd.setCursor(19, 1);
  lcd.print(appState().playerIndex + 1);
}

// Helper: get player's clip (players 0-3 use playclip1-4, players 4-7 use playsdwavs - no clip params)
inline AudioPlayClip &getPlayerClip(long idx) {
  switch (idx) {
    case 0: return playclip1;
    case 1: return playclip2;
    case 2: return playclip3;
    case 3: return playclip4;
    default: return playclip1; // fallback for players 4-7 (uses playsdwavs, no clip params)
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
  char label[21];
  snprintf(label, sizeof(label), title, appState().playerIndex + 1);
  lcd.setCursor(0, 0);
  lcd.print("                    ");
  lcd.setCursor(0, 0);
  lcd.print(label);
  lcd.setCursor(19, 1);
  lcd.print(appState().playerIndex + 1);
}

void UI_menuRefreshHardwareParameter(uint8_t functionId) {
  char valueLabel[6];

  // Clip param functions (7-12) only valid for players 0-3
  if (UI_menuFunctionIsClipParam(functionId) && appState().playerIndex >= 4) {
    lcd.setCursor(0, 0);
    lcd.print("N/A for SD player ");
    lcd.setCursor(19, 1);
    lcd.print(appState().playerIndex + 1);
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
    snprintf(valueLabel, sizeof(valueLabel), "%s", settings.getPlayerCvEnabled(appState().playerIndex) ? "ON" : "OFF");
    drawMenuValueBar(settings.getPlayerCvEnabled(appState().playerIndex) ? 100 : 0, valueLabel, true);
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
// 1. Player Select FUNC (Wave 2)
// ============================================================

void UI_func_player_select(uint8_t param) {
  if (LCDML.FUNC_setup()) {
    setMenuEncoder0(7, appState().playerIndex);
    lcd.clear();
    lcd.setCursor(0, 0);
    char buf[21];
    snprintf(buf, 21, "P%ld Bank:%s", appState().playerIndex + 1,
             banks().directoriesList[appState().numDirectory].directory.c_str());
    lcd.print(buf);
    lcd.setCursor(0, 1);
    lcd.print("Enc0:Select Player");
  }

  if (LCDML.FUNC_loop()) {
    if (appState().enc0Val != appState().playerIndex) {
      appState().playerIndex = constrain(appState().enc0Val, 0, 7);
      NervousSuperMother::getInstance()->updateEncodeursValue(0, appState().playerIndex);
      char buf[21];
      snprintf(buf, 21, "P%ld Bank:%s", appState().playerIndex + 1,
               banks().directoriesList[appState().numDirectory].directory.c_str());
      lcd.setCursor(0, 0);
      lcd.print(buf);
    }

    if (LCDML.BT_checkEnter()) {
      // Lock selection - persist appState().playerIndex
      settings.getData().player_index = (int8_t)appState().playerIndex;
      settings.save();
      lcd.setCursor(0, 1);
      lcd.print("LOCKED            ");
      delay(300);
      LCDML.FUNC_goBackToMenu();
    }
    if (LCDML.BT_checkQuit()) {
      LCDML.FUNC_goBackToMenu();
    }
  }

  if (LCDML.FUNC_close()) {
    // Selection already saved on Enter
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
    snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(clip.getStartPointNormalized() * 100));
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
    snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(clip.getEndPointNormalized() * 100));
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
// 9. Banks FUNC (Wave 4) - directory browser with left scrollbar
// Shows 2 banks per screen: current (inverted) + next
// ============================================================

// Forward declaration
inline void UI_func_banks_renderList();

void UI_func_banks(uint8_t param) {
  static byte browserLevel = 0; // 0 = directory, 1 = file

  if (LCDML.FUNC_setup()) {
    browserLevel = 0;
    if (banks().totalDirectories > 0) {
      NervousSuperMother::getInstance()->updateEncodeursMaxValue(0, banks().totalDirectories - 1);
      NervousSuperMother::getInstance()->updateEncodeursValue(0, appState().numDirectory);
    }
    lcd.clear();
    // Initial bank list render
    UI_func_banks_renderList();
  }

  if (LCDML.FUNC_loop()) {
    if (browserLevel == 0) {
      // Directory selection on encoder 0
      if (appState().enc0Val != appState().numDirectory) {
        appState().numDirectory = constrain(appState().enc0Val, 0, banks().totalDirectories - 1);
        NervousSuperMother::getInstance()->updateEncodeursValue(0, appState().numDirectory);
        UI_func_banks_renderList();
      }

      if (LCDML.BT_checkEnter()) {
        // Go to file selection
        browserLevel = 1;
        if (banks().directoriesList[appState().numDirectory].numberFile > 0) {
          NervousSuperMother::getInstance()->updateEncodeursMaxValue(0, banks().directoriesList[appState().numDirectory].numberFile - 1);
          NervousSuperMother::getInstance()->updateEncodeursValue(0, 0);
          appState().enc0Val = 0;
          appState().numFile = 0;
        }
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("FILE SELECT");
        lcd.setCursor(0, 1);
        if (banks().directoriesList[appState().numDirectory].numberFile > 0) {
          lcd.print(banks().directoriesList[appState().numDirectory].files[appState().numFile].c_str());
        } else {
          lcd.print("No files");
        }
      }
    } else {
      // File selection on encoder 0
      if (banks().directoriesList[appState().numDirectory].numberFile > 0 && appState().enc0Val != appState().numFile) {
        appState().numFile = constrain(appState().enc0Val, 0, banks().directoriesList[appState().numDirectory].numberFile - 1);
        NervousSuperMother::getInstance()->updateEncodeursValue(0, appState().numFile);
        lcd.setCursor(0, 1);
        lcd.print(banks().directoriesList[appState().numDirectory].files[appState().numFile].c_str());
        lcd.print("   ");
      }
    }

    // Navigate back
    if (LCDML.BT_checkQuit()) {
      if (browserLevel == 1) {
        browserLevel = 0;
        NervousSuperMother::getInstance()->updateEncodeursMaxValue(0, banks().totalDirectories - 1);
        NervousSuperMother::getInstance()->updateEncodeursValue(0, appState().numDirectory);
        appState().enc0Val = appState().numDirectory;
        lcd.clear();
        UI_func_banks_renderList();
      } else {
        LCDML.FUNC_goBackToMenu();
      }
    }
  }

  if (LCDML.FUNC_close()) {
    // Save directory selection
    settings.getData().numDirectory = appState().numDirectory;
    settings.getData().numFile = appState().numFile;
    settings.save();
  }
}

// Helper: render bank list with left scrollbar
// Line 0: current bank (inverted if selected)
// Line 1: next bank
// Scrollbar at column 0
inline void UI_func_banks_renderList() {
  lcd.clear();

  if (banks().totalDirectories == 0) {
    lcd.setCursor(1, 0);
    lcd.print("No banks found");
    return;
  }

  // Draw bank names starting at column 1 (leave col 0 for scrollbar)
  // Current bank (inverted)
  NervousSuperMother::getInstance()->defineCustomChar(7, inverted_numbers[appState().numDirectory]);
  lcd.setCursor(1, 0);
  lcd.write((char)7); // inverted number
  lcd.print(banks().directoriesList[appState().numDirectory].directory.c_str());

  // Next bank (normal)
  if (appState().numDirectory + 1 < banks().totalDirectories) {
    lcd.setCursor(1, 1);
    lcd.print('0' + (appState().numDirectory + 1 + 1)); // 1-based
    lcd.print(banks().directoriesList[appState().numDirectory + 1].directory.c_str());
  }

  // Draw scrollbar on left (column 0)
  // For 2 rows, show position indicator
  NervousSuperMother::getInstance()->allocateBarChars();
  byte scrollPos = 0;
  if (banks().totalDirectories > 2) {
    // Map current position to 0-4 (5 bar chars)
    scrollPos = (byte)((appState().numDirectory * 4) / (banks().totalDirectories - 1));
  }

  for (byte row = 0; row < 2; row++) {
    lcd.setCursor(0, row);
    if (row == 0) {
      // Top indicator
      lcd.write(scrollPos == 0 ? 4 : (scrollPos == 1 ? 3 : 0));
    } else {
      // Bottom indicator
      lcd.write(scrollPos >= 3 ? 4 : (scrollPos == 2 ? 3 : 0));
    }
  }
}

// ============================================================
// 10. Trig/Sample FUNC (Wave 4)
// ============================================================

void UI_func_trig_sample(uint8_t param) {
  if (LCDML.FUNC_setup()) {
    NervousSuperMother::getInstance()->updateEncodeursMaxValue(0, 7); // 8 triggers/samples
    NervousSuperMother::getInstance()->updateEncodeursValue(0, 0);
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Trig/Sample P");
    lcd.print(appState().playerIndex + 1);
    lcd.setCursor(0, 1);
    lcd.print("Enc0:Trig  Enter:Map");
  }

  if (LCDML.FUNC_loop()) {
    // This is a placeholder - trig/sample mapping would need
    // a proper data structure in Settings. For now just show info.
    lcd.setCursor(0, 1);
    lcd.print("Trig->Sample map");

    if (LCDML.BT_checkEnter() || LCDML.BT_checkQuit()) {
      LCDML.FUNC_goBackToMenu();
    }
  }

  if (LCDML.FUNC_close()) {
    // Persist would need Settings update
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
  int volume = 50;           // 0-100
  int pan = 512;             // 0-1023 (0.0-1.0)
  int speed = 100;           // 0-500 (0.0-5.0 * 100)
  int loopStart = 0;         // 0-100 (%)
  int loopEnd = 100;         // 0-100 (%)
  int loopXFade = 0;         // 0-100 (%)
  bool loopEnabled = false;  // 0/1
  bool cvEnabled = true;     // 0/1
  int fxSend = 0;            // 0-255 (0.0-1.0)
  int sampleStart = 0;       // 0-100 (%) - sample start point
  int sampleEnd = 100;       // 0-100 (%) - sample end point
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
// Format per line: sample_path|volume|pan|speed|loop_start|loop_end|loop_xfade|loop_enabled|cv_enabled|fx_send|sample_start|sample_end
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
          case 0: fieldStr.toCharArray(samplePath, sizeof(samplePath)); break;
          case 1: playerData[0].volume = fieldStr.toInt(); break;
          case 2: playerData[0].pan = fieldStr.toInt(); break;
          case 3: playerData[0].speed = fieldStr.toInt(); break;
          case 4: playerData[0].loopStart = fieldStr.toInt(); break;
          case 5: playerData[0].loopEnd = fieldStr.toInt(); break;
          case 6: playerData[0].loopXFade = fieldStr.toInt(); break;
          case 7: playerData[0].loopEnabled = (fieldStr.toInt() != 0); break;
          case 8: playerData[0].cvEnabled = (fieldStr.toInt() != 0); break;
          case 9: playerData[0].fxSend = fieldStr.toInt(); break;
          case 10: playerData[0].sampleStart = fieldStr.toInt(); break;
          case 11: playerData[0].sampleEnd = fieldStr.toInt(); break;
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
            case 0: fieldStr.toCharArray(sp, sizeof(sp)); break;
            case 1: playerData[player].volume = fieldStr.toInt(); break;
            case 2: playerData[player].pan = fieldStr.toInt(); break;
            case 3: playerData[player].speed = fieldStr.toInt(); break;
            case 4: playerData[player].loopStart = fieldStr.toInt(); break;
            case 5: playerData[player].loopEnd = fieldStr.toInt(); break;
            case 6: playerData[player].loopXFade = fieldStr.toInt(); break;
            case 7: playerData[player].loopEnabled = (fieldStr.toInt() != 0); break;
            case 8: playerData[player].cvEnabled = (fieldStr.toInt() != 0); break;
            case 9: playerData[player].fxSend = fieldStr.toInt(); break;
            case 10: playerData[player].sampleStart = fieldStr.toInt(); break;
            case 11: playerData[player].sampleEnd = fieldStr.toInt(); break;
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
      snprintf(playerData[player].samplePath, sizeof(playerData[player].samplePath), "%s", line.c_str());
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
          // Format per line: sample_path|volume|pan|speed|loop_start|loop_end|loop_xfade|loop_enabled|cv_enabled|fx_send|sample_start|sample_end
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
                     banks().editableBank[player],
                     volume, pan, speedInt,
                     loopStart, loopEnd, loopXFade,
                     loopEnabled, cvEnabled, fxSend,
                     sampleStart, sampleEnd);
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
    // Initialize encoder 1 for player selection (0-7)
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
// Slider Remapping for Menu Parameter Pages
// SLIDE1 (mux channel 0) is dynamically reassigned based on current menu function
// ============================================================

// Forward declarations of SamplePlayer slider handlers
extern void setStart1(byte inputIndex, unsigned int value, int diffToPrevious);
extern void setEnd1(byte inputIndex, unsigned int value, int diffToPrevious);
extern void setSpeed1(byte inputIndex, unsigned int value, int diffToPrevious);
extern void setLoopStartPoint1(byte inputIndex, unsigned int value, int diffToPrevious);
extern void setLoopEndPoint1(byte inputIndex, unsigned int value, int diffToPrevious);
extern void setLoopCrossfade1(byte inputIndex, unsigned int value, int diffToPrevious);
extern void setStart2(byte inputIndex, unsigned int value, int diffToPrevious);
extern void setEnd2(byte inputIndex, unsigned int value, int diffToPrevious);
extern void setSpeed2(byte inputIndex, unsigned int value, int diffToPrevious);
extern void setLoopStartPoint2(byte inputIndex, unsigned int value, int diffToPrevious);
extern void setLoopEndPoint2(byte inputIndex, unsigned int value, int diffToPrevious);
extern void setLoopCrossfade2(byte inputIndex, unsigned int value, int diffToPrevious);
extern void setPan1(byte inputIndex, unsigned int value, int diffToPrevious);
extern void setPan2(byte inputIndex, unsigned int value, int diffToPrevious);
extern void fxReverbDampingHandler(byte inputIndex, unsigned int value, int diffToPrevious);
extern void fxReverbTimeHandler(byte inputIndex, unsigned int value, int diffToPrevious);
extern void fxPlayerToReverbSendHandler(byte inputIndex, unsigned int value, int diffToPrevious);
extern void fxReverbLevelHandler(byte inputIndex, unsigned int value, int diffToPrevious);
extern void fxI2s2FxSendHandler(byte inputIndex, unsigned int value, int diffToPrevious);

// Effects handlers not in EffectsMenu.h - forward declare
extern void applyReverbTime(float);
extern void applyReverbLevel(float);
extern void applyReverbDamping(float);
extern void applySend(float);
extern void applyInputGain(float);
extern void applyI2s2Volume(float);
extern void applyI2s2FxSend(float);
extern void applyUsbVolume(float);
extern void applyUsbFxSend(float);

// Wrapper handlers that target the currently selected player
static void slide1_player_volume(byte inputIndex, unsigned int value, int diffToPrevious) {
  uint8_t player = appState().playerIndex;
  float vol = float(value) / 127.0f * 100.0f;
  int v = constrain((int)vol, 0, 100);
  settings.setPlayerVolume(player, (float)v);
  amplifiers[player].gain(v / 10.0f);
  char displayValue[5];
  snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)v);
  notifyHardwareParameter(4, "VOL", displayValue, v, player);
}

static void slide1_player_pan(byte inputIndex, unsigned int value, int diffToPrevious) {
  uint8_t player = appState().playerIndex;
  float pan = float(value) / 127.0f;
  applyPan(player, pan);
  settings.setPlayerPan(player, pan);
  char displayValue[5];
  snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(pan * 100));
  notifyHardwareParameter(5, "PAN", displayValue, (long)(pan * 100), player);
}

static void slide1_player_speed(byte inputIndex, unsigned int value, int diffToPrevious) {
  uint8_t player = appState().playerIndex;
  float speed = float(value) / 127.0f * 5.0f;
  speed = constrain(speed, 0.0f, 5.0f);
  if (player < 4) {
    settings.setSpeedMin1(speed);
    AudioPlayClip &clip = getPlayerClip(player);
    clip.setSpeed(speed);
  } else {
    settings.setSpeedMin2(speed);
  }
  char displayValue[5];
  snprintf(displayValue, sizeof(displayValue), "%.1f", speed);
  notifyHardwareParameter(6, "SPD", displayValue, (long)(speed * 100), player);
}

static void slide1_loop_start(byte inputIndex, unsigned int value, int diffToPrevious) {
  uint8_t player = appState().playerIndex;
  if (player >= 4) return; // SD players don't have loop points
  float pos = float(value) / 127.0f;
  AudioPlayClip &clip = getPlayerClip(player);
  clip.setLoopStartPoint(pos);
  char displayValue[5];
  snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(pos * 100));
  notifyHardwareParameter(7, "LST", displayValue, (long)(pos * 100), player);
}

static void slide1_loop_end(byte inputIndex, unsigned int value, int diffToPrevious) {
  uint8_t player = appState().playerIndex;
  if (player >= 4) return;
  float pos = float(value) / 127.0f;
  AudioPlayClip &clip = getPlayerClip(player);
  clip.setLoopEndPoint(pos);
  char displayValue[5];
  snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(pos * 100));
  notifyHardwareParameter(8, "LND", displayValue, (long)(pos * 100), player);
}

static void slide1_loop_crossfade(byte inputIndex, unsigned int value, int diffToPrevious) {
  uint8_t player = appState().playerIndex;
  if (player >= 4) return;
  float ratio = float(value) / 127.0f;
  AudioPlayClip &clip = getPlayerClip(player);
  clip.setLoopCrossFade(ratio);
  char displayValue[5];
  snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(ratio * 100));
  notifyHardwareParameter(9, "XFD", displayValue, (long)(ratio * 100), player);
}

static void slide1_loop_enabled(byte inputIndex, unsigned int value, int diffToPrevious) {
  uint8_t player = appState().playerIndex;
  if (player >= 4) return;
  bool enabled = (value >= 64);
  AudioPlayClip &clip = getPlayerClip(player);
  clip.loop(enabled);
  char displayValue[5];
  snprintf(displayValue, sizeof(displayValue), "%s", enabled ? "ON" : "OFF");
  notifyHardwareParameter(10, "LOP", displayValue, enabled ? 1 : 0, player);
}

static void slide1_sample_start(byte inputIndex, unsigned int value, int diffToPrevious) {
  uint8_t player = appState().playerIndex;
  if (player >= 4) return;
  float pos = float(value) / 127.0f;
  AudioPlayClip &clip = getPlayerClip(player);
  clip.setStartPoint(pos);
  char displayValue[5];
  snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(pos * 100));
  notifyHardwareParameter(11, "STA", displayValue, (long)(pos * 100), player);
}

static void slide1_sample_end(byte inputIndex, unsigned int value, int diffToPrevious) {
  uint8_t player = appState().playerIndex;
  if (player >= 4) return;
  float pos = float(value) / 127.0f;
  AudioPlayClip &clip = getPlayerClip(player);
  clip.setEndPoint(pos);
  char displayValue[5];
  snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(pos * 100));
  notifyHardwareParameter(12, "END", displayValue, (long)(pos * 100), player);
}

static void slide1_cv_enabled(byte inputIndex, unsigned int value, int diffToPrevious) {
  uint8_t player = appState().playerIndex;
  bool enabled = (value >= 64);
  settings.setPlayerCvEnabled(player, enabled);
  char displayValue[5];
  snprintf(displayValue, sizeof(displayValue), "%s", enabled ? "ON" : "OFF");
  notifyHardwareParameter(13, "CVE", displayValue, enabled ? 1 : 0, player);
}

// Effects/Inputs parameter handlers (global, except FX Send which is per-player)
static void slide1_reverb_time(byte inputIndex, unsigned int value, int diffToPrevious) {
  float reverbTime = float(value) / 127.0f * REVERB_TIME_MAX; // 0-5.0s
  applyReverbTime(reverbTime);
  char displayValue[6];
  snprintf(displayValue, sizeof(displayValue), "%.1fs", reverbTime);
  notifyHardwareParameter(16, "TIM", displayValue, (long)(reverbTime * 1000.0f));
  settings.save();
}

static void slide1_reverb_level(byte inputIndex, unsigned int value, int diffToPrevious) {
  float reverbLevel = float(value) / 127.0f * LEVEL_MAX; // 0-2.0
  applyReverbLevel(reverbLevel);
  char displayValue[6];
  snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(reverbLevel * 100.0f));
  notifyHardwareParameter(17, "LVL", displayValue, (long)(reverbLevel * 255.0f));
  settings.save();
}

static void slide1_reverb_damping(byte inputIndex, unsigned int value, int diffToPrevious) {
  float reverbDamping = float(value) / 127.0f; // 0-1.0
  applyReverbDamping(reverbDamping);
  char displayValue[6];
  snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(reverbDamping * 100.0f));
  notifyHardwareParameter(18, "DMP", displayValue, (long)(reverbDamping * 255.0f));
  settings.save();
}

static void slide1_fx_send(byte inputIndex, unsigned int value, int diffToPrevious) {
  uint8_t player = appState().playerIndex;
  float send = float(value) / 127.0f * LEVEL_MAX; // 0-2.0
  applySend(send);
  settings.setPlayerToFxSend(send / LEVEL_MAX); // settings stores 0-1.0
  char displayValue[6];
  snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(send * 100.0f));
  notifyHardwareParameter(19, "SND", displayValue, (long)(send * 255.0f), player);
}

static void slide1_input_gain(byte inputIndex, unsigned int value, int diffToPrevious) {
  float inputGain = float(value) / 127.0f * INPUT_GAIN_MAX; // 0-5.0
  applyInputGain(inputGain);
  char displayValue[6];
  snprintf(displayValue, sizeof(displayValue), "%.1f", inputGain);
  notifyHardwareParameter(20, "ING", displayValue, (long)(inputGain * 100.0f));
  settings.save();
}

static void slide1_i2s2_volume(byte inputIndex, unsigned int value, int diffToPrevious) {
  float volume = float(value) / 127.0f * LEVEL_MAX * 2; // 0-4.0 (0-2.0 scaled)
  volume = constrain(volume, 0.0f, LEVEL_MAX * 2);
  applyI2s2Volume(volume);
  char displayValue[6];
  snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(volume * 100.0f));
  notifyHardwareParameter(21, "I2S", displayValue, (long)(volume * 255.0f));
  settings.save();
}

static void slide1_i2s2_fx_send(byte inputIndex, unsigned int value, int diffToPrevious) {
  float send = float(value) / 127.0f * LEVEL_MAX; // 0-2.0
  applyI2s2FxSend(send);
  char displayValue[6];
  snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(send * 100.0f));
  notifyHardwareParameter(22, "I2S", displayValue, (long)(send * 255.0f));
  settings.save();
}

static void slide1_usb_volume(byte inputIndex, unsigned int value, int diffToPrevious) {
  float volume = float(value) / 127.0f * LEVEL_MAX * 2; // 0-4.0 (0-2.0 scaled)
  volume = constrain(volume, 0.0f, LEVEL_MAX * 2);
  applyUsbVolume(volume);
  char displayValue[6];
  snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(volume * 100.0f));
  notifyHardwareParameter(23, "USB", displayValue, (long)(volume * 255.0f));
  settings.save();
}

static void slide1_usb_fx_send(byte inputIndex, unsigned int value, int diffToPrevious) {
  float send = float(value) / 127.0f * LEVEL_MAX; // 0-2.0
  applyUsbFxSend(send);
  char displayValue[6];
  snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(send * 100.0f));
  notifyHardwareParameter(24, "USB", displayValue, (long)(send * 255.0f));
  settings.save();
}

// Remap SLIDE1 (mux channel 0) based on current menu function
void remapSlide1ForMenuFunction(uint8_t functionId) {
  MuxControlChangeCallback handler = nullptr;

  switch (functionId) {
  case 4:  handler = slide1_player_volume;      break;
  case 5:  handler = slide1_player_pan;         break;
  case 6:  handler = slide1_player_speed;       break;
  case 7:  handler = slide1_loop_start;         break;
  case 8:  handler = slide1_loop_end;           break;
  case 9:  handler = slide1_loop_crossfade;     break;
  case 10: handler = slide1_loop_enabled;       break;
  case 11: handler = slide1_sample_start;       break;
  case 12: handler = slide1_sample_end;         break;
  case 13: handler = slide1_cv_enabled;         break;
  // Effects parameters
  case 16: handler = slide1_reverb_time;        break;
  case 17: handler = slide1_reverb_level;       break;
  case 18: handler = slide1_reverb_damping;     break;
  case 19: handler = slide1_fx_send;            break;
  case 20: handler = slide1_input_gain;         break;
  case 21: handler = slide1_i2s2_volume;        break;
  case 22: handler = slide1_i2s2_fx_send;       break;
  case 23: handler = slide1_usb_volume;         break;
  case 24: handler = slide1_usb_fx_send;        break;
  default: handler = nullptr;                  break;
  }

  if (handler) {
    NervousSuperMother::getInstance()->setHandleMuxControlChange(0, handler);
  }
}

// Restore SLIDE1 to default (playClip1 setStart)
void restoreSlide1Default() {
  NervousSuperMother::getInstance()->setHandleMuxControlChange(0, setStart1);
}