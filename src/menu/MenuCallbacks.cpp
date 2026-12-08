#include "AppState.h"
#include "BankManager.h"
#include "ControlMap.h"
#include "Settings.h"
#include "SharedTypes.h"
#include "UiContext.h"
#include "custom-objects/play_clip.h"
#include "custom-objects/record_clip.h"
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

extern midi::MidiInterface<midi::SerialMIDI<HardwareSerial>> MIDI;

static void setMenuEncoder0(long maxValue, long value) {
  NervousSuperMother::getInstance()->updateEncodeursMaxValue(0, maxValue);
  NervousSuperMother::getInstance()->updateEncodeursValue(0, value);
  // Inside menus ENC2 (encoder 1) is the editing encoder, so mirror the
  // programmed range/value onto it (ENC1 is base-list nav only)
  if (ui().inMenu()) {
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

// ============================================================
// PARAMETER PAGES — one shared callback for all 19 parameter pages.
// The parameter table (src/Parameters.h) owns the title, encoder domain,
// read/write, formatting and bar style. The page id comes from the UI
// context (uiFunctionId() wraps the single LCDML poll in UiContext.cpp).
// ============================================================

static void printPageTitle(const ParamDef *def, uint8_t player) {
  lcd.setCursor(0, 0);
  lcd.print("                  ");
  lcd.setCursor(0, 0);
  lcd.print(def->title);
  if (def->flags & PARAM_PLAYER_PAGE) {
    lcd.print(" P");
    lcd.print(player + 1);
  }
}

// Bar percent is always normalized*100: the table's ranges are unified, so
// every parameter's full travel maps to the full bar (pan uses the center bar).
static void drawPageBar(const ParamDef *def, float normalized) {
  char valueLabel[6];
  paramFormat(def->id, normalized, valueLabel, sizeof(valueLabel));
  byte percent = (byte)(normalized * 100.0f);
  if (percent > 100)
    percent = 100;
  if (def->flags & PARAM_CENTER_BAR)
    drawMenuPanBar(percent, valueLabel);
  else
    drawMenuValueBar(percent, valueLabel, true);
}

// Redraw the open page's value after a hardware-driven change (called from
// notifyHardwareParameter and when entering a player page).
void UI_menuRefreshHardwareParameter(uint8_t functionId) {
  const ParamDef *def = paramDef((ParamId)functionId);
  if (!def)
    return;
  if ((def->flags & PARAM_CLIP_ONLY) && appState().playerIndex >= 4) {
    lcd.setCursor(0, 0);
    lcd.print("N/A for SD player ");
    return;
  }
  drawPageBar(def, paramRead(def->id, appState().playerIndex));
}

void UI_menuSelectPlayer(uint8_t selectedPlayer) {
  if (selectedPlayer >= 8 || selectedPlayer == appState().playerIndex)
    return;

  const uint8_t functionId = uiFunctionId();
  const ParamDef *def = paramDef((ParamId)functionId);

  // Clip-only pages only work for players 0-3
  if (def && (def->flags & PARAM_CLIP_ONLY) && selectedPlayer >= 4) {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Player ");
    lcd.print(selectedPlayer + 1);
    lcd.setCursor(0, 1);
    lcd.print("N/A: SD player");
    delay(1500);
    UI_menuRefreshHardwareParameter(functionId);
    return;
  }

  appState().playerIndex = selectedPlayer;
  if (!def)
    return;

  long value = paramEncoderFromNormalized(def->id, paramRead(def->id, selectedPlayer));
  appState().enc0Val = value;
  NervousSuperMother::getInstance()->updateEncodeursValue(0, value);
  setPreviousMenuEncoder0(value);
  printPageTitle(def, selectedPlayer);
}

void UI_func_parameter_page(uint8_t param) {
  static long lastEncVal = -1;

  const uint8_t functionId = uiFunctionId();
  const ParamDef *def = paramDef((ParamId)functionId);
  if (!def) {
    LCDML.FUNC_goBackToMenu();
    return;
  }

  if (LCDML.FUNC_setup()) {
    // Clip parameters only exist for players 0-3
    if ((def->flags & PARAM_CLIP_ONLY) && appState().playerIndex >= 4) {
      lcd.clear();
      printPageTitle(def, appState().playerIndex);
      lcd.setCursor(0, 1);
      lcd.print("N/A: SD player");
      delay(1500);
      LCDML.FUNC_goBackToMenu();
      return;
    }
    float n = paramRead(def->id, appState().playerIndex);
    setMenuEncoder0(def->encoderMax, paramEncoderFromNormalized(def->id, n));
    lastEncVal = appState().enc0Val;
    lcd.clear();
    printPageTitle(def, appState().playerIndex);
    drawPageBar(def, n);
  }

  if (LCDML.FUNC_loop()) {
    if (appState().enc0Val != lastEncVal) {
      lastEncVal = appState().enc0Val;
      // paramApply also notifies -> UI_menuRefreshHardwareParameter redraws
      paramApply(def->id, appState().playerIndex,
                 paramNormalizedFromEncoder(def->id, appState().enc0Val));
    }

    if (LCDML.BT_checkEnter() || LCDML.BT_checkQuit()) {
      settings.save();
      LCDML.FUNC_goBackToMenu();
    }
  }

  if (LCDML.FUNC_close()) {
    // Persisted on Enter/Quit (and immediately for PARAM_PERSIST params)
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
              speed = clipForPlayer(player)->getSpeed(); // Per-player clip speed
              speedInt = (int)(speed * 100.0f);
            } else {
              speed = settings.getSpeedMin2(); // Global for SD players 4-7
              speedInt = (int)(speed * 100.0f);
            }

            // Get loop points from the clip (only valid for players 0-3)
            int loopStart = 0, loopEnd = 100, loopXFade = 0, loopEnabled = 0;
            int sampleStart = 0, sampleEnd = 100;
            if (player < 4) {
              AudioPlayClip &clip = *clipForPlayer(player);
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
    // Base screen: the context programs both encoders from the screen contract
    ui().applyEncoderContract();
    setPreviousMenuEncoder0(ui().baseListIndex());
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
    uint8_t target = kParams[i].id;
    if (targetValidForControl(controlIndex, target))
      validTargets[validTargetCount++] = target;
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
