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
#define LEVEL_MAX 1.0f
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

// Helper: get player's clip
inline AudioPlayClip &getPlayerClip(long idx) {
  return (idx < 4) ? playclip1 : playclip2;
}

bool UI_menuFunctionHasPlayer(uint8_t functionId) {
  return functionId >= 3 && functionId <= 9;
}

void UI_menuSelectPlayer(uint8_t selectedPlayer) {
  if (selectedPlayer >= 8 || selectedPlayer == appState().playerIndex)
    return;

  appState().playerIndex = selectedPlayer;
  uint8_t functionId = LCDML.FUNC_getID();
  long value = 0;
  const char *title = "";

  switch (functionId) {
  case 3:
    value = (long)settings.getPlayerVolume(appState().playerIndex);
    title = "Vol P%ld";
    break;
  case 4:
    value = (long)(settings.getPlayerPan(appState().playerIndex) * 100.0f);
    title = "Pan P%ld";
    break;
  case 5:
    value =
      (long)(((appState().playerIndex < 4) ? settings.getSpeedMin1() : settings.getSpeedMin2()) * 100.0f);
    title = "Speed P%ld";
    break;
  case 6:
    value = (long)(getPlayerClip(appState().playerIndex).getLoopStartNormalized() * 100.0f);
    title = "Loop Start P%ld";
    break;
  case 7:
    value = (long)(getPlayerClip(appState().playerIndex).getLoopEndNormalized() * 100.0f);
    title = "Loop End P%ld";
    break;
  case 8:
    value = (long)(getPlayerClip(appState().playerIndex).getLoopCrossFade() * 100.0f);
    title = "Loop XFade P%ld";
    break;
  case 9:
    value = getPlayerClip(appState().playerIndex).isLooping() ? 1 : 0;
    title = "Loop Enable P%ld";
    break;
  default:
    return;
  }

  appState().enc0Val = value;
  NervousSuperMother::getInstance()->updateEncodeursValue(0, value);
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

  switch (functionId) {
  case 4: {
    float pan = settings.getPlayerPan(appState().playerIndex);
    snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(pan * 100.0f));
    drawMenuPanBar((byte)(pan * 100.0f), valueLabel);
    break;
  }
  case 5: {
    float speed = (appState().playerIndex < 4) ? settings.getSpeedMin1() : settings.getSpeedMin2();
    snprintf(valueLabel, sizeof(valueLabel), "%.2fx", speed);
    drawMenuValueBar((byte)(speed * 20.0f), valueLabel, true);
    break;
  }
  case 6: {
    AudioPlayClip &clip = getPlayerClip(appState().playerIndex);
    float loopStart = clip.getLoopStartNormalized();
    snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(loopStart * 100.0f));
    drawMenuValueBar((byte)(loopStart * 100.0f), valueLabel, true);
    break;
  }
  case 14:
    snprintf(valueLabel, sizeof(valueLabel), "%.1fs", settings.getFxReverbTime());
    drawMenuValueBar((byte)((settings.getFxReverbTime() - REVERB_TIME_MIN) * 100.0f /
                            (REVERB_TIME_MAX - REVERB_TIME_MIN)),
                     valueLabel);
    break;
  case 15:
    snprintf(valueLabel, sizeof(valueLabel), "%u%%",
             (unsigned)(settings.getFxReverbLevel() * 100.0f));
    drawMenuValueBar((byte)(settings.getFxReverbLevel() * 100.0f), valueLabel);
    break;
  case 16:
    snprintf(valueLabel, sizeof(valueLabel), "%u%%",
             (unsigned)(settings.getFxReverbDamping() * 100.0f));
    drawMenuValueBar((byte)(settings.getFxReverbDamping() * 100.0f), valueLabel);
    break;
  case 17:
    snprintf(valueLabel, sizeof(valueLabel), "%u%%",
             (unsigned)(settings.getPlayerToFxSend() * 100.0f));
    drawMenuValueBar((byte)(settings.getPlayerToFxSend() * 100.0f), valueLabel);
    break;
  case 18:
    snprintf(valueLabel, sizeof(valueLabel), "%.1f", settings.getFxInputGain());
    drawMenuValueBar((byte)(settings.getFxInputGain() * 100.0f / INPUT_GAIN_MAX), valueLabel);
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
      settings.setPlayerVolume(appState().playerIndex, (float)vol);
      amplifiers[appState().playerIndex].gain(vol / 10.0f);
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
      applyPan(appState().playerIndex, pan);
      settings.setPlayerPan(appState().playerIndex, pan);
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
    float speed = (appState().playerIndex < 4) ? settings.getSpeedMin1() : settings.getSpeedMin2();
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
      if (appState().playerIndex < 4) {
        settings.setSpeedMin1(speed);
        playclip1.setSpeed(speed);
      } else {
        settings.setSpeedMin2(speed);
        playclip2.setSpeed(speed);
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
// 5. Loop Start FUNC (Wave 3) - RAM only
// ============================================================

void UI_func_loop_start(uint8_t param) {
  static long lastEncVal = -1;

  if (LCDML.FUNC_setup()) {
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
      AudioPlayClip &clip = getPlayerClip(appState().playerIndex);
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
// 6. Loop End FUNC (Wave 3) - RAM only
// ============================================================

void UI_func_loop_end(uint8_t param) {
  static long lastEncVal = -1;

  if (LCDML.FUNC_setup()) {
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
      AudioPlayClip &clip = getPlayerClip(appState().playerIndex);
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
// 7. Loop Crossfade FUNC (Wave 3) - RAM only
// ============================================================

void UI_func_loop_crossfade(uint8_t param) {
  static long lastEncVal = -1;

  if (LCDML.FUNC_setup()) {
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
      AudioPlayClip &clip = getPlayerClip(appState().playerIndex);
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
// 8. Loop Enabled FUNC (Wave 3) - RAM only
// ============================================================

void UI_func_loop_enabled(uint8_t param) {
  static bool lastLoopState = false;

  if (LCDML.FUNC_setup()) {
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
      AudioPlayClip &clip = getPlayerClip(appState().playerIndex);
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

static bool readPatchSamplePaths(const char *patchPath, char samplePaths[8][100]) {
  File patchFile = SD.open(patchPath, FILE_READ);
  if (!patchFile)
    return false;

  bool valid = true;
  for (byte player = 0; player < 8; player++) {
    if (!patchFile.available()) {
      valid = false;
      break;
    }

    String samplePath = patchFile.readStringUntil('\n');
    samplePath.trim();
    if (samplePath.length() >= sizeof(samplePaths[player])) {
      valid = false;
      break;
    }
    if (samplePath.length() > 0 &&
        (!samplePath.startsWith("/SAMPLES/") || !SD.exists(samplePath.c_str()) ||
         (player < 4 && recordclips[player].getClip() == NULL))) {
      valid = false;
      break;
    }
    snprintf(samplePaths[player], sizeof(samplePaths[player]), "%s", samplePath.c_str());
  }

  patchFile.close();
  return valid;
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
      if (patchSlotExists(selectedPatchSlot) && appState().loadingClipIndex < 0) {
        char patchPath[32];
        buildPatchPath(selectedPatchSlot, patchPath, sizeof(patchPath));
        char samplePaths[8][100] = {};
        if (readPatchSamplePaths(patchPath, samplePaths)) {
          const char *samplePathPointers[8];
          for (byte player = 0; player < 8; player++)
            samplePathPointers[player] = samplePaths[player];
          loadPlayerPatchSamples(samplePathPointers);
        } else {
          lcd.clear();
          lcd.print("Patch invalid/missing");
        }
      } else if (!patchSlotExists(selectedPatchSlot)) {
        lcd.setCursor(0, 1);
        lcd.print("Empty slot        ");
      }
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
          for (byte player = 0; player < 8; player++)
            patchFile.println(banks().editableBank[player]);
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
    setMenuEncoder0(255, (long)(settings.getI2s2Volume() * 255)); // 0.0-1.0 mapped to 0-255
    lastEncVal = appState().enc0Val;
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("I2S2 Volume");
    char valueLabel[6];
    snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(settings.getI2s2Volume() * 100));
    drawMenuValueBar((byte)(settings.getI2s2Volume() * 100), valueLabel);
  }

  if (LCDML.FUNC_loop()) {
    if (appState().enc0Val != lastEncVal) {
      lastEncVal = appState().enc0Val;
      float volume = constrain(appState().enc0Val / 255.0f, LEVEL_MIN, LEVEL_MAX);
      applyI2s2Volume(volume);
      char valueLabel[6];
      snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(volume * 100));
      drawMenuValueBar((byte)(volume * 100), valueLabel);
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
    setMenuEncoder0(255, (long)(settings.getUsbVolume() * 255)); // 0.0-1.0 mapped to 0-255
    lastEncVal = appState().enc0Val;
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("USB Volume");
    char valueLabel[6];
    snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(settings.getUsbVolume() * 100));
    drawMenuValueBar((byte)(settings.getUsbVolume() * 100), valueLabel);
  }

  if (LCDML.FUNC_loop()) {
    if (appState().enc0Val != lastEncVal) {
      lastEncVal = appState().enc0Val;
      float volume = constrain(appState().enc0Val / 255.0f, LEVEL_MIN, LEVEL_MAX);
      applyUsbVolume(volume);
      char valueLabel[6];
      snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(volume * 100));
      drawMenuValueBar((byte)(volume * 100), valueLabel);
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