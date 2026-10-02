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
#include <NervousSuperMother.h>
#include <SD.h>

extern LiquidCrystal lcd;
extern LCDMenuLib2 LCDML;
extern NervousSuperMother *device;

extern int totalDirectories;
extern int numDirectory;
extern int numFile;
extern long player_index;
extern bool hasSD;
extern const char *sampleplayerBaseDir;
extern char editableBank[8][100];
extern float speedMin1;
extern float speedMin2;
extern bool playerLoop[8];
extern int playerVolume[8];
extern float player1Pan;
extern float player2Pan;
extern float playerPan[8];
extern void setPlayerPan(byte playerIndex, float pan);
extern Directories directoriesList[20];
extern AudioAmplifier *amplifiers;
extern AudioMixer4 samplemixL;
extern AudioMixer4 samplemixR;
extern AudioPlayClip playclip1;
extern AudioPlayClip playclip2;
extern AudioRecordClip *recordclips;
extern long loadingClipIndex;
extern void load_sd_sample(long clipIndex);
extern void sampleplay(byte inputIndex);
extern AudioPlaySdWav *playsdwavs;

extern float fxReverbTime;
extern float fxReverbLevel;
extern float fxReverbDamping;
extern float playerToFxSend;
extern float fxInputGain;
extern void setFxReverbTime(float);
extern void setFxReverbLevel(float);
extern void setFxReverbDamping(float);
extern void setPlayerToFxSend(float);
extern void setFxInputGain(float);
extern AudioMixer4 masterMixL;
extern AudioMixer4 masterMixR;
extern AudioControlSGTL5000 sgtl5000_1;
extern AudioAmplifier input_amplifier_L;
extern AudioAmplifier input_amplifier_R;

#define REVERB_TIME_MIN 0.1f
#define REVERB_TIME_MAX 5.0f
#define LEVEL_MIN 0.0f
#define LEVEL_MAX 1.0f
#define INPUT_GAIN_MAX 5.0f

static void setMenuEncoder0(long maxValue, long value) {
  device->updateEncodeursMaxValue(0, maxValue);
  device->updateEncodeursValue(0, value);
  nmmEnc0Val = value;
}

static void drawMenuValueBar(byte percent, const char *valueLabel, bool playerScoped = false) {
  if (percent > 100)
    percent = 100;

  byte barWidth = playerScoped ? 14 : 16;
  device->drawBarGraph(1, 0, barWidth, percent);
  lcd.setCursor(barWidth, 1);
  lcd.print(playerScoped ? "     " : "    ");
  lcd.setCursor(barWidth, 1);
  lcd.print(valueLabel);
  if (playerScoped) {
    lcd.setCursor(19, 1);
    lcd.print(player_index + 1);
  }
}

static void drawMenuPanBar(byte percent, const char *valueLabel) {
  if (percent > 100)
    percent = 100;

  device->allocateBarChars();
  for (byte column = 0; column < 13; column++) {
    lcd.setCursor(column, 1);
    lcd.write((uint8_t)0);
  }

  lcd.setCursor(6, 1);
  lcd.write('|');

  byte distance = percent > 50 ? percent - 50 : 50 - percent;
  byte filledUnits = (distance * 24 + 25) / 50;
  byte fullCells = filledUnits / 4;
  byte partialFill = filledUnits % 4;
  bool fillRight = percent > 50;

  for (byte cell = 0; cell < fullCells; cell++) {
    byte column = fillRight ? 7 + cell : 5 - cell;
    lcd.setCursor(column, 1);
    lcd.write((uint8_t)4);
  }

  if (partialFill > 0 && fullCells < 6) {
    byte column = fillRight ? 7 + fullCells : 5 - fullCells;
    lcd.setCursor(column, 1);
    lcd.write(partialFill);
  }

  lcd.setCursor(14, 1);
  lcd.print("     ");
  lcd.setCursor(14, 1);
  lcd.print(valueLabel);
  lcd.setCursor(19, 1);
  lcd.print(player_index + 1);
}

// Helper: get player's clip
inline AudioPlayClip &getPlayerClip(long idx) {
  return (idx < 4) ? playclip1 : playclip2;
}

bool UI_menuFunctionHasPlayer(uint8_t functionId) {
  return functionId >= 3 && functionId <= 9;
}

void UI_menuSelectPlayer(uint8_t selectedPlayer) {
  if (selectedPlayer >= 8 || selectedPlayer == player_index)
    return;

  player_index = selectedPlayer;
  uint8_t functionId = LCDML.FUNC_getID();
  long value = 0;
  const char *title = "";

  switch (functionId) {
  case 3:
    value = playerVolume[player_index];
    title = "Vol P%ld";
    break;
  case 4:
    value = (long)(playerPan[player_index] * 100.0f);
    title = "Pan P%ld";
    break;
  case 5:
    value = (long)(((player_index < 4) ? speedMin1 : speedMin2) * 100.0f);
    title = "Speed P%ld";
    break;
  case 6:
    value = (long)(getPlayerClip(player_index).getLoopStartNormalized() * 100.0f);
    title = "Loop Start P%ld";
    break;
  case 7:
    value = (long)(getPlayerClip(player_index).getLoopEndNormalized() * 100.0f);
    title = "Loop End P%ld";
    break;
  case 8:
    value = (long)(getPlayerClip(player_index).getLoopCrossFade() * 100.0f);
    title = "Loop XFade P%ld";
    break;
  case 9:
    value = getPlayerClip(player_index).isLooping() ? 1 : 0;
    title = "Loop Enable P%ld";
    break;
  default:
    return;
  }

  nmmEnc0Val = value;
  device->updateEncodeursValue(0, value);
  char label[21];
  snprintf(label, sizeof(label), title, player_index + 1);
  lcd.setCursor(0, 0);
  lcd.print("                    ");
  lcd.setCursor(0, 0);
  lcd.print(label);
  lcd.setCursor(19, 1);
  lcd.print(player_index + 1);
}

void UI_menuRefreshHardwareParameter(uint8_t functionId) {
  char valueLabel[6];

  switch (functionId) {
  case 4: {
    float pan = playerPan[player_index];
    snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(pan * 100.0f));
    drawMenuPanBar((byte)(100.0f - pan * 100.0f), valueLabel);
    break;
  }
  case 5: {
    float speed = (player_index < 4) ? speedMin1 : speedMin2;
    snprintf(valueLabel, sizeof(valueLabel), "%.2fx", speed);
    drawMenuValueBar((byte)(speed * 20.0f), valueLabel, true);
    break;
  }
  case 6: {
    AudioPlayClip &clip = getPlayerClip(player_index);
    float loopStart = clip.getLoopStartNormalized();
    snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(loopStart * 100.0f));
    drawMenuValueBar((byte)(loopStart * 100.0f), valueLabel, true);
    break;
  }
  case 14:
    snprintf(valueLabel, sizeof(valueLabel), "%.1fs", fxReverbTime);
    drawMenuValueBar((byte)((fxReverbTime - REVERB_TIME_MIN) * 100.0f /
                            (REVERB_TIME_MAX - REVERB_TIME_MIN)),
                     valueLabel);
    break;
  case 15:
    snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(fxReverbLevel * 100.0f));
    drawMenuValueBar((byte)(fxReverbLevel * 100.0f), valueLabel);
    break;
  case 16:
    snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(fxReverbDamping * 100.0f));
    drawMenuValueBar((byte)(fxReverbDamping * 100.0f), valueLabel);
    break;
  case 17:
    snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(playerToFxSend * 100.0f));
    drawMenuValueBar((byte)(playerToFxSend * 100.0f), valueLabel);
    break;
  case 18:
    snprintf(valueLabel, sizeof(valueLabel), "%.1f", fxInputGain);
    drawMenuValueBar((byte)(fxInputGain * 100.0f / INPUT_GAIN_MAX), valueLabel);
    break;
  }
}

// ============================================================
// 1. Player Select FUNC (Wave 2)
// ============================================================

void UI_func_player_select(uint8_t param) {
  if (LCDML.FUNC_setup()) {
    setMenuEncoder0(7, player_index);
    lcd.clear();
    lcd.setCursor(0, 0);
    char buf[21];
    snprintf(buf, 21, "P%ld Bank:%s", player_index + 1,
             directoriesList[numDirectory].directory.c_str());
    lcd.print(buf);
    lcd.setCursor(0, 1);
    lcd.print("Enc0:Select Player");
  }

  if (LCDML.FUNC_loop()) {
    if (nmmEnc0Val != player_index) {
      player_index = constrain(nmmEnc0Val, 0, 7);
      device->updateEncodeursValue(0, player_index);
      char buf[21];
      snprintf(buf, 21, "P%ld Bank:%s", player_index + 1,
               directoriesList[numDirectory].directory.c_str());
      lcd.setCursor(0, 0);
      lcd.print(buf);
    }

    if (LCDML.BT_checkEnter()) {
      // Lock selection - persist player_index
      settings.getData().player_index = (int8_t)player_index;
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
    setMenuEncoder0(100, playerVolume[player_index]);
    lastEncVal = nmmEnc0Val;
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Vol P");
    lcd.print(player_index + 1);
    byte pct = (byte)playerVolume[player_index];
    char valueLabel[6];
    snprintf(valueLabel, sizeof(valueLabel), "%u%%", pct);
    drawMenuValueBar(pct, valueLabel, true);
    lastPercent = pct;
  }

  if (LCDML.FUNC_loop()) {
    if (nmmEnc0Val != lastEncVal) {
      lastEncVal = nmmEnc0Val;
      int vol = constrain(nmmEnc0Val, 0, 100);
      playerVolume[player_index] = vol;
      amplifiers[player_index].gain(vol / 10.0f);
      byte pct = (byte)vol;
      if (pct != lastPercent) {
        char valueLabel[6];
        snprintf(valueLabel, sizeof(valueLabel), "%u%%", pct);
        drawMenuValueBar(pct, valueLabel, true);
        lastPercent = pct;
      }
    }

    if (LCDML.BT_checkEnter() || LCDML.BT_checkQuit()) {
      settings.getData().playerVolume[player_index] = (int8_t)playerVolume[player_index];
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
    float pan = playerPan[player_index];
    setMenuEncoder0(100, (long)(pan * 100));
    lastEncVal = nmmEnc0Val;
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Pan P");
    lcd.print(player_index + 1);
    char valueLabel[6];
    snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(pan * 100));
    drawMenuPanBar((byte)(100-(pan * 100)), valueLabel);
  }

  if (LCDML.FUNC_loop()) {
    if (nmmEnc0Val != lastEncVal) {
      lastEncVal = nmmEnc0Val;
      float pan = constrain(nmmEnc0Val / 100.0f, 0.0f, 1.0f);
      setPlayerPan(player_index, pan);
      settings.getData().playerPan[player_index] = (uint16_t)(pan * 1023.0f);
      char valueLabel[6];
      snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(pan * 100));
      drawMenuPanBar((byte)(100-(pan * 100)), valueLabel);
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
    float &speed = (player_index < 4) ? speedMin1 : speedMin2;
    setMenuEncoder0(500, (long)(speed * 100));
    lastEncVal = nmmEnc0Val;
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Speed P");
    lcd.print(player_index + 1);
    char valueLabel[6];
    snprintf(valueLabel, sizeof(valueLabel), "%.2fx", speed);
    drawMenuValueBar((byte)(speed * 20), valueLabel, true);
  }

  if (LCDML.FUNC_loop()) {
    if (nmmEnc0Val != lastEncVal) {
      lastEncVal = nmmEnc0Val;
      float speed = constrain(nmmEnc0Val / 100.0f, 0.0f, 5.0f);
      if (player_index < 4) {
        speedMin1 = speed;
        playclip1.setSpeed(speed);
        settings.getData().speedMin1 = (uint16_t)(speedMin1 / 5.0f * 65535.0f);
      } else {
        speedMin2 = speed;
        playclip2.setSpeed(speed);
        settings.getData().speedMin2 = (uint16_t)(speedMin2 / 5.0f * 65535.0f);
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
    AudioPlayClip &clip = getPlayerClip(player_index);
    setMenuEncoder0(100, (long)(clip.getLoopStartNormalized() * 100));
    lastEncVal = nmmEnc0Val;
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Loop Start P");
    lcd.print(player_index + 1);
    char valueLabel[6];
    snprintf(valueLabel, sizeof(valueLabel), "%u%%",
         (unsigned)(clip.getLoopStartNormalized() * 100));
    drawMenuValueBar((byte)(clip.getLoopStartNormalized() * 100), valueLabel, true);
  }

  if (LCDML.FUNC_loop()) {
    if (nmmEnc0Val != lastEncVal) {
      lastEncVal = nmmEnc0Val;
      float pos = constrain(nmmEnc0Val / 100.0f, 0.0f, 1.0f);
      AudioPlayClip &clip = getPlayerClip(player_index);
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
    AudioPlayClip &clip = getPlayerClip(player_index);
    setMenuEncoder0(100, (long)(clip.getLoopEndNormalized() * 100));
    lastEncVal = nmmEnc0Val;
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Loop End P");
    lcd.print(player_index + 1);
    char valueLabel[6];
    snprintf(valueLabel, sizeof(valueLabel), "%u%%",
         (unsigned)(clip.getLoopEndNormalized() * 100));
    drawMenuValueBar((byte)(clip.getLoopEndNormalized() * 100), valueLabel, true);
  }

  if (LCDML.FUNC_loop()) {
    if (nmmEnc0Val != lastEncVal) {
      lastEncVal = nmmEnc0Val;
      float pos = constrain(nmmEnc0Val / 100.0f, 0.0f, 1.0f);
      AudioPlayClip &clip = getPlayerClip(player_index);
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
    AudioPlayClip &clip = getPlayerClip(player_index);
    setMenuEncoder0(100, (long)(clip.getLoopCrossFade() * 100));
    lastEncVal = nmmEnc0Val;
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Loop XFade P");
    lcd.print(player_index + 1);
    char valueLabel[6];
    snprintf(valueLabel, sizeof(valueLabel), "%u%%",
         (unsigned)(clip.getLoopCrossFade() * 100));
    drawMenuValueBar((byte)(clip.getLoopCrossFade() * 100), valueLabel, true);
  }

  if (LCDML.FUNC_loop()) {
    if (nmmEnc0Val != lastEncVal) {
      lastEncVal = nmmEnc0Val;
      float ratio = constrain(nmmEnc0Val / 100.0f, 0.0f, 1.0f);
      AudioPlayClip &clip = getPlayerClip(player_index);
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
    AudioPlayClip &clip = getPlayerClip(player_index);
    lastLoopState = clip.isLooping();
    setMenuEncoder0(1, lastLoopState ? 1 : 0);
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Loop Enable P");
    lcd.print(player_index + 1);
    drawMenuValueBar(lastLoopState ? 100 : 0, lastLoopState ? "ON" : "OFF", true);
  }

  if (LCDML.FUNC_loop()) {
    if (nmmEnc0Val != (lastLoopState ? 1 : 0)) {
      lastLoopState = (nmmEnc0Val >= 1);
      AudioPlayClip &clip = getPlayerClip(player_index);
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
    if (totalDirectories > 0) {
      device->updateEncodeursMaxValue(0, totalDirectories - 1);
      device->updateEncodeursValue(0, numDirectory);
    }
    lcd.clear();
    // Initial bank list render
    UI_func_banks_renderList();
  }

  if (LCDML.FUNC_loop()) {
    if (browserLevel == 0) {
      // Directory selection on encoder 0
      if (nmmEnc0Val != numDirectory) {
        numDirectory = constrain(nmmEnc0Val, 0, totalDirectories - 1);
        device->updateEncodeursValue(0, numDirectory);
        UI_func_banks_renderList();
      }

      if (LCDML.BT_checkEnter()) {
        // Go to file selection
        browserLevel = 1;
        if (directoriesList[numDirectory].numberFile > 0) {
          device->updateEncodeursMaxValue(0, directoriesList[numDirectory].numberFile - 1);
          device->updateEncodeursValue(0, 0);
          nmmEnc0Val = 0;
          numFile = 0;
        }
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("FILE SELECT");
        lcd.setCursor(0, 1);
        if (directoriesList[numDirectory].numberFile > 0) {
          lcd.print(directoriesList[numDirectory].files[numFile].c_str());
        } else {
          lcd.print("No files");
        }
      }
    } else {
      // File selection on encoder 0
      if (directoriesList[numDirectory].numberFile > 0 && nmmEnc0Val != numFile) {
        numFile = constrain(nmmEnc0Val, 0, directoriesList[numDirectory].numberFile - 1);
        device->updateEncodeursValue(0, numFile);
        lcd.setCursor(0, 1);
        lcd.print(directoriesList[numDirectory].files[numFile].c_str());
        lcd.print("   ");
      }
    }

    // Navigate back
    if (LCDML.BT_checkQuit()) {
      if (browserLevel == 1) {
        browserLevel = 0;
        device->updateEncodeursMaxValue(0, totalDirectories - 1);
        device->updateEncodeursValue(0, numDirectory);
        nmmEnc0Val = numDirectory;
        lcd.clear();
        UI_func_banks_renderList();
      } else {
        LCDML.FUNC_goBackToMenu();
      }
    }
  }

  if (LCDML.FUNC_close()) {
    // Save directory selection
    settings.getData().numDirectory = numDirectory;
    settings.getData().numFile = numFile;
    settings.save();
  }
}

// Helper: render bank list with left scrollbar
// Line 0: current bank (inverted if selected)
// Line 1: next bank
// Scrollbar at column 0
inline void UI_func_banks_renderList() {
  lcd.clear();

  if (totalDirectories == 0) {
    lcd.setCursor(1, 0);
    lcd.print("No banks found");
    return;
  }

  // Draw bank names starting at column 1 (leave col 0 for scrollbar)
  // Current bank (inverted)
  device->defineCustomChar(7, inverted_numbers[numDirectory]);
  lcd.setCursor(1, 0);
  lcd.write((char)7); // inverted number
  lcd.print(directoriesList[numDirectory].directory.c_str());

  // Next bank (normal)
  if (numDirectory + 1 < totalDirectories) {
    lcd.setCursor(1, 1);
    lcd.print('0' + (numDirectory + 1 + 1)); // 1-based
    lcd.print(directoriesList[numDirectory + 1].directory.c_str());
  }

  // Draw scrollbar on left (column 0)
  // For 2 rows, show position indicator
  device->allocateBarChars();
  byte scrollPos = 0;
  if (totalDirectories > 2) {
    // Map current position to 0-4 (5 bar chars)
    scrollPos = (byte)((numDirectory * 4) / (totalDirectories - 1));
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
    device->updateEncodeursMaxValue(0, 7); // 8 triggers/samples
    device->updateEncodeursValue(0, 0);
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Trig/Sample P");
    lcd.print(player_index + 1);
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
  return hasSD && SD.exists(patchPath);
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
    device->updateEncodeursMaxValue(0, PATCH_SLOT_COUNT - 1);
    device->updateEncodeursValue(0, selectedPatchSlot);
    nmmEnc0Val = selectedPatchSlot;
    renderPatchSlotScreen("LOAD");
  }

  if (LCDML.FUNC_loop()) {
    if (nmmEnc0Val != selectedPatchSlot) {
      selectedPatchSlot = constrain(nmmEnc0Val, 0, PATCH_SLOT_COUNT - 1);
      device->updateEncodeursValue(0, selectedPatchSlot);
      renderPatchSlotScreen("LOAD");
    }

    if (LCDML.BT_checkEnter()) {
      if (patchSlotExists(selectedPatchSlot) && loadingClipIndex < 0) {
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
    device->updateEncodeursMaxValue(0, PATCH_SLOT_COUNT - 1);
    device->updateEncodeursValue(0, selectedPatchSlot);
    nmmEnc0Val = selectedPatchSlot;
    renderPatchSlotScreen("SAVE");
  }

  if (LCDML.FUNC_loop()) {
    if (nmmEnc0Val != selectedPatchSlot) {
      selectedPatchSlot = constrain(nmmEnc0Val, 0, PATCH_SLOT_COUNT - 1);
      device->updateEncodeursValue(0, selectedPatchSlot);
      renderPatchSlotScreen("SAVE");
    }

    if (LCDML.BT_checkEnter()) {
      bool hasSamples = false;
      bool saveReady = hasSD;
      for (byte player = 0; player < 8; player++) {
        if (editableBank[player][0] != '\0') {
          hasSamples = true;
          if (!SD.exists(editableBank[player]))
            saveReady = false;
        }
      }

      saveReady = saveReady && hasSamples;

      if (!saveReady) {
        lcd.setCursor(0, 1);
        lcd.print(hasSD ? "No valid samples  " : "SD unavailable   ");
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
            patchFile.println(editableBank[player]);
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
    setMenuEncoder0(5000, (long)(fxReverbTime * 1000)); // 0.1-5.0s in ms
    lastEncVal = nmmEnc0Val;
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Reverb Time");
    char valueLabel[6];
    snprintf(valueLabel, sizeof(valueLabel), "%.1fs", fxReverbTime);
    drawMenuValueBar((byte)((fxReverbTime - REVERB_TIME_MIN) * 100.0f /
                (REVERB_TIME_MAX - REVERB_TIME_MIN)), valueLabel);
  }

  if (LCDML.FUNC_loop()) {
    if (nmmEnc0Val != lastEncVal) {
      lastEncVal = nmmEnc0Val;
      fxReverbTime = constrain(nmmEnc0Val / 1000.0f, REVERB_TIME_MIN, REVERB_TIME_MAX);
      setFxReverbTime(fxReverbTime);
      char valueLabel[6];
      snprintf(valueLabel, sizeof(valueLabel), "%.1fs", fxReverbTime);
      drawMenuValueBar((byte)((fxReverbTime - REVERB_TIME_MIN) * 100.0f /
              (REVERB_TIME_MAX - REVERB_TIME_MIN)), valueLabel);
    }

    if (LCDML.BT_checkEnter() || LCDML.BT_checkQuit()) {
      settings.getData().fxReverbTime = (uint16_t)(fxReverbTime * 1000.0f);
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
    setMenuEncoder0(255, (long)(fxReverbLevel * 255)); // 0-1.0 mapped to 0-255
    lastEncVal = nmmEnc0Val;
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Reverb Level");
    char valueLabel[6];
    snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(fxReverbLevel * 100));
    drawMenuValueBar((byte)(fxReverbLevel * 100), valueLabel);
  }

  if (LCDML.FUNC_loop()) {
    if (nmmEnc0Val != lastEncVal) {
      lastEncVal = nmmEnc0Val;
      fxReverbLevel = constrain(nmmEnc0Val / 255.0f, LEVEL_MIN, LEVEL_MAX);
      setFxReverbLevel(fxReverbLevel);
      char valueLabel[6];
      snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(fxReverbLevel * 100));
      drawMenuValueBar((byte)(fxReverbLevel * 100), valueLabel);
    }

    if (LCDML.BT_checkEnter() || LCDML.BT_checkQuit()) {
      settings.getData().fxReverbLevel = (uint8_t)(fxReverbLevel * 255.0f);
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
    setMenuEncoder0(255, (long)(fxReverbDamping * 255));
    lastEncVal = nmmEnc0Val;
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Reverb Damp");
    char valueLabel[6];
    snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(fxReverbDamping * 100));
    drawMenuValueBar((byte)(fxReverbDamping * 100), valueLabel);
  }

  if (LCDML.FUNC_loop()) {
    if (nmmEnc0Val != lastEncVal) {
      lastEncVal = nmmEnc0Val;
      fxReverbDamping = constrain(nmmEnc0Val / 255.0f, LEVEL_MIN, LEVEL_MAX);
      setFxReverbDamping(fxReverbDamping);
      char valueLabel[6];
      snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(fxReverbDamping * 100));
      drawMenuValueBar((byte)(fxReverbDamping * 100), valueLabel);
    }

    if (LCDML.BT_checkEnter() || LCDML.BT_checkQuit()) {
      settings.getData().fxReverbDamping = (uint8_t)(fxReverbDamping * 255.0f);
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
    setMenuEncoder0(255, (long)(playerToFxSend * 255));
    lastEncVal = nmmEnc0Val;
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("FX Send P");
    lcd.print(player_index + 1);
    char valueLabel[6];
    snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(playerToFxSend * 100));
    drawMenuValueBar((byte)(playerToFxSend * 100), valueLabel);
  }

  if (LCDML.FUNC_loop()) {
    if (nmmEnc0Val != lastEncVal) {
      lastEncVal = nmmEnc0Val;
      playerToFxSend = constrain(nmmEnc0Val / 255.0f, LEVEL_MIN, LEVEL_MAX);
      setPlayerToFxSend(playerToFxSend);
      char valueLabel[6];
      snprintf(valueLabel, sizeof(valueLabel), "%u%%", (unsigned)(playerToFxSend * 100));
      drawMenuValueBar((byte)(playerToFxSend * 100), valueLabel);
    }

    if (LCDML.BT_checkEnter() || LCDML.BT_checkQuit()) {
      settings.getData().playerToFxSend = (uint8_t)(playerToFxSend * 255.0f);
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
    setMenuEncoder0(500, (long)(fxInputGain * 100)); // 0.0-5.0
    lastEncVal = nmmEnc0Val;
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Input Gain");
    char valueLabel[6];
    snprintf(valueLabel, sizeof(valueLabel), "%.1f", fxInputGain);
    drawMenuValueBar((byte)(fxInputGain * 100.0f / INPUT_GAIN_MAX), valueLabel);
  }

  if (LCDML.FUNC_loop()) {
    if (nmmEnc0Val != lastEncVal) {
      lastEncVal = nmmEnc0Val;
      fxInputGain = constrain(nmmEnc0Val / 100.0f, 0.0f, INPUT_GAIN_MAX);
      setFxInputGain(fxInputGain);
      char valueLabel[6];
      snprintf(valueLabel, sizeof(valueLabel), "%.1f", fxInputGain);
      drawMenuValueBar((byte)(fxInputGain * 100.0f / INPUT_GAIN_MAX), valueLabel);
    }

    if (LCDML.BT_checkEnter() || LCDML.BT_checkQuit()) {
      settings.getData().fxInputGain = (uint8_t)(fxInputGain / INPUT_GAIN_MAX * 255.0f);
      settings.save();
      LCDML.FUNC_goBackToMenu();
    }
  }

  if (LCDML.FUNC_close()) {
    // Persisted in loop
  }
}

// ============================================================
// 16. Save Settings FUNC (Wave 6)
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
// Main Screen FUNC - idle screen with nav state machine
// Button/encoder handling is in lcdml_menu_control()
// ============================================================

void UI_func_main_screen(uint8_t param) {
  if (LCDML.FUNC_setup()) {
    // Initialize encoder 1 for player selection (0-7)
    device->updateEncodeursMaxValue(1, 7);
    device->updateEncodeursValue(1, player_index);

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