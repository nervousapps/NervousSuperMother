#include "AppState.h"
#include "BankManager.h"
#include "ControlMap.h"
#include "Settings.h"
#include "SharedTypes.h"
#include "UiContext.h"
#include "clip_spinner.h"
#include "custom-objects/play_clip.h"
#include "custom-objects/record_clip.h"
#include "display_utils.h"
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

// Sample player loader (defined in src/SamplePlayer.h).
void load_sd_sample(long clipIndex);

static void setMenuEncoder0(long maxValue, long value) {
  // Program encoder 0 (ENC1) only. ENC2 (encoder 1) is dedicated to menu
  // navigation and parameter value editing; it is never slaved to ENC1's
  // list-cursor domain.
  NervousSuperMother::getInstance()->updateEncodeursMaxValue(0, maxValue);
  NervousSuperMother::getInstance()->updateEncodeursValue(0, value);
  appState().enc0Val = value;
}

// Row 1 layout: bar at cols 0-13, value label at cols 14-17.
// Cols 18-19 always show the peak meter; player identity is in the row 0 title.
// Bars go through the display covenant (slots 2-3), never the global lcd.
static void drawMenuValueBar(byte percent, const char *valueLabel, bool playerScoped = false) {
  (void)playerScoped;
  drawValueBar(percent, 14);
  lcdOut().printAt(1, 14, "    ");
  lcdOut().printAt(1, 14, valueLabel);
}

static void drawMenuPanBar(byte percent, const char *valueLabel) {
  drawPanBar(percent, 14);
  lcdOut().printAt(1, 14, "    ");
  lcdOut().printAt(1, 14, valueLabel);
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

// Redraw the open page (title + value) after a hardware-driven change (called
// from notifyHardwareParameter), after ENC1 selected a different player, and
// when entering a player page.
void UI_menuRefreshHardwareParameter(uint8_t functionId) {
  const ParamId paramId = paramIdForPage(functionId);
  const ParamDef *def = paramDef(paramId);
  if (!def)
    return;
  int pp = playerForPage(functionId);
  uint8_t player = pp >= 0 ? (uint8_t)pp : (uint8_t)appState().playerIndex;
  if ((def->flags & PARAM_CLIP_ONLY) && player >= 4) {
    lcd.setCursor(0, 0);
    lcd.print("                  ");
    lcd.setCursor(0, 0);
    lcd.print("N/A for SD player");
    return;
  }
  // The title carries the player number ("Vol P3"): ENC1 changes it.
  printPageTitle(def, player);
  drawPageBar(def, paramRead(paramId, player));
}

void UI_func_parameter_page(uint8_t param) {
  const uint8_t pageId = uiFunctionId();
  const ParamId paramId = paramIdForPage(pageId);
  const ParamDef *def = paramDef(paramId);
  if (!def) {
    LCDML.FUNC_goBackToMenu();
    return;
  }

  if (LCDML.FUNC_setup()) {
    // Every parameter page follows the selected player: ENC1 picks the player
    // (the contract programs its 0-7 domain), so a page opens on the current
    // selection. (playerForPage() is the seam for a fixed-player page.)
    int pp = playerForPage(pageId);
    if (pp >= 0)
      appState().playerIndex = pp;
    uint8_t player = (uint8_t)appState().playerIndex;

    // Clip parameters only exist for players 0-3
    if ((def->flags & PARAM_CLIP_ONLY) && player >= 4) {
      lcd.clear();
      printPageTitle(def, player);
      lcd.setCursor(0, 1);
      lcd.print("N/A: SD player");
      delay(1500);
      LCDML.FUNC_goBackToMenu();
      return;
    }
    float n = paramRead(paramId, player);
    // ENC2 owns this page's value domain (applyEncoderContract leaves
    // ENC_ROLE_PAGE_VALUE to the page); ENC1 is the player selector.
    NervousSuperMother::getInstance()->updateEncodeursMaxValue(1, def->encoderMax);
    NervousSuperMother::getInstance()->updateEncodeursValue(1,
                                                            paramEncoderFromNormalized(paramId, n));
    lcd.clear();
    printPageTitle(def, player);
    drawPageBar(def, n);
  }

  if (LCDML.FUNC_loop()) {
    // Nothing to poll: value edits are applied at the source (encoder in
    // UiContext::onMenuEncoder, hardware controls via the control map), and
    // the redraw comes through notifyHardwareParameter -> refresh.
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

// PatchPlayerData lives in SharedTypes.h (shared with the patch applier).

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
      if (!patchFile.available())
        break; // Truncated patch: the remaining players keep their defaults.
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
      if (!patchFile.available())
        break; // Truncated patch: the remaining players keep their defaults.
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
      byte proposed = (byte)constrain(appState().enc0Val, 0, PATCH_SLOT_COUNT - 1);
      // Turning past the last patch (or before the first) wraps the encoder
      // around to the opposite slot. Keep the current selection instead so the
      // ends clamp hard (PATCH 1..10) rather than jumping across.
      if ((selectedPatchSlot == 0 && proposed == PATCH_SLOT_COUNT - 1) ||
          (selectedPatchSlot == PATCH_SLOT_COUNT - 1 && proposed == 0)) {
        appState().enc0Val = selectedPatchSlot; // re-pin encoder position
      } else {
        selectedPatchSlot = proposed;
      }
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
      byte proposed = (byte)constrain(appState().enc0Val, 0, PATCH_SLOT_COUNT - 1);
      // Turning past the last patch (or before the first) wraps the encoder
      // around to the opposite slot. Keep the current selection instead so the
      // ends clamp hard (PATCH 1..10) rather than jumping across.
      if ((selectedPatchSlot == 0 && proposed == PATCH_SLOT_COUNT - 1) ||
          (selectedPatchSlot == PATCH_SLOT_COUNT - 1 && proposed == 0)) {
        appState().enc0Val = selectedPatchSlot; // re-pin encoder position
      } else {
        selectedPatchSlot = proposed;
      }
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
    lcd.print("                 "); // clear cols 1-17 (cols 18-19 always show the peak meter)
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

// ============================================================
// Samples menu: folder list -> sample list -> load into player.
//   ENC1 (encoder 0): turn = pick player number (0-7); press = select
//                     (invert) / deselect (the press handler lives in
//                     UiContext's lcdml_menu_control -> ui().togglePlayerLock)
//   ENC2 (encoder 1): scroll folders / samples
//   Col 17 row 1 (just before the peak meter, cols 18-19): player number,
//   inverted via the project's inverted_numbers glyph (slot 2) when selected;
//   flashing "X" 3x if a sample is chosen with no player selected; the OK
//   tick flashing twice when a clip load completes (see display_covenant.h).
// ============================================================

namespace {
uint8_t g_sampleFlashCount = 0;
bool g_sampleFlashOn = false;
bool g_sampleFlashActive = false;
elapsedMillis g_sampleFlashTimer;
} // namespace

// Col 17 row 1, just before the peak meter (cols 18-19). Shared by the
// Samples menu and the Players parameter list.
void drawMenuPlayerNumber(bool flashingX) {
  // The clip-load spinner owns col 17 row 1 while a sample is loading; drawing
  // the player number here would freeze it on one frame.
  if (g_clipLoading)
    return;
  if (flashingX) {
    lcd.setCursor(17, 1);
    lcd.print(g_sampleFlashOn ? "X" : " ");
    return;
  }
  // A clip load that just completed flashes the OK tick here instead of the
  // player number (same spot, same shared glyph slot as the idle overlay).
  if (okFlashVisible(appState().okFlash)) {
    NervousSuperMother::getInstance()->defineCustomChar(2, OK_CHECK_GLYPH);
    lcd.setCursor(17, 1);
    lcd.write((char)2);
    return;
  }
  if (okFlashActive(appState().okFlash)) {
    lcd.setCursor(17, 1); // OFF half-cycle: hold the spot blank
    lcd.print(' ');
    return;
  }
  if (ui().isPlayerLocked()) {
    // Inverted player number, same custom char as the idle overlay.
    // NOTE: createChar() leaves the LCD address counter in CGRAM, so the
    // cursor MUST be re-set afterwards or write() lands in CGRAM, not on the
    // display (this is why the DisplayDriver::writeChar path works but a raw
    // lcd.write() does not).
    NervousSuperMother::getInstance()->defineCustomChar(2,
                                                        inverted_numbers[appState().playerIndex]);
    lcd.setCursor(17, 1);
    lcd.write((char)2);
  } else {
    lcd.setCursor(17, 1);
    lcd.print((char)('1' + appState().playerIndex));
  }
}

// ============================================================
// Players parameter list: ENC1 selects the player (as in the Samples menu),
// the list marks with "x" the parameters that player lacks, and Enter on a
// marked row flashes "X" 3x at the player-number spot instead of opening the
// page. Rows render in lcdml_menu_display; this file owns col 17 row 1.
// ============================================================

// A parameter the selected player cannot use: the clip-only parameters
// (Speed, Loop*, Sample*) exist only for the EXTMEM clip players 0-3; the SD
// players 4-7 stream WAVs and have no clip to point them at.
bool UI_playerLacksParam(uint8_t pageId) {
  return isPlayerParamPage(pageId) && paramIsClipOnly(paramIdForPage(pageId)) &&
         appState().playerIndex >= 4;
}

bool UI_playersListDisplayed() {
  return ui().inMenu() && ui().activePageId() == 0 && LCDML.MENU_getParentID(0) == PLAYERS_MENU_ID;
}

// The highlighted row cannot be opened for the player ENC1 selected.
bool UI_playersListRowBlocked() {
  if (!UI_playersListDisplayed())
    return false;
  // The highlighted row's id (the pages are default-type elements, so
  // FUNC_getID() would report "no function" on the list itself).
  return UI_playerLacksParam(LCDML.MENU_getElementIDFromCursorPos());
}

namespace {
uint8_t g_playersFlashCount = 0;
bool g_playersFlashOn = false;
bool g_playersFlashActive = false;
elapsedMillis g_playersFlashTimer;
} // namespace

void UI_playersListFlashStart() {
  g_playersFlashActive = true;
  g_playersFlashCount = 0;
  g_playersFlashOn = true;
  g_playersFlashTimer = 0;
  // Show the first "X" on this loop's display pass.
  LCDML.DISP_menuUpdate();
}

void UI_playersListDrawNumber() {
  if (g_playersFlashActive) {
    lcd.setCursor(17, 1);
    lcd.print(g_playersFlashOn ? "X" : " ");
    return;
  }
  drawMenuPlayerNumber(false);
}

// Called every loop from lcdml_menu_control. The spot changes only on state
// changes (flash half-cycle, a clip load finishing), so redraws are forced
// exactly when needed and the rows follow on the next display pass.
void UI_playersListTick() {
  if (!UI_playersListDisplayed()) {
    // Leaving the list, or opening a page, stops a running flash. No draw:
    // both transitions force an LCDML redraw, and the screen taking over owns
    // the spot (the page clears it in FUNC_setup; list rows cover col 17).
    g_playersFlashActive = false;
    return;
  }

  bool needsRedraw = false;

  // Non-blocking "X" flash: 3 flashes at the player-number spot, 200 ms per
  // half-cycle (same as the Samples menu's no-player flash).
  if (g_playersFlashActive && g_playersFlashTimer >= 200) {
    g_playersFlashTimer = 0;
    g_playersFlashOn = !g_playersFlashOn;
    needsRedraw = true;
    if (!g_playersFlashOn && ++g_playersFlashCount >= 3)
      g_playersFlashActive = false;
  }

  // A clip load finishing while the list is open flashes the OK tick in the
  // same spot; redraw when its visibility flips so it animates here too.
  static bool lastOkVisible = false;
  bool okVisible = okFlashVisible(appState().okFlash);
  if (okVisible != lastOkVisible) {
    lastOkVisible = okVisible;
    needsRedraw = true;
  }

  if (needsRedraw)
    LCDML.DISP_menuUpdate();
}

// Number of entries in the current list level.
static int sampleListCount() {
  if (appState().sampleMenuLevel == 0)
    return banks().totalDirectories;
  if (appState().numDirectory < 0 || appState().numDirectory >= banks().totalDirectories)
    return 0;
  return banks().directoriesList[appState().numDirectory].numberFile;
}

static void renderSampleMenu() {
  lcd.clear();

  const int count = sampleListCount();
  const uint8_t cursor =
    (uint8_t)constrain(appState().sampleMenuCursor, 0, count > 0 ? count - 1 : 0);
  const uint8_t first = (cursor / 2) * 2;

  for (byte row = 0; row < 2; row++) {
    const uint8_t idx = first + row;
    lcd.setCursor(1, row);
    lcd.print("                "); // clear cols 1-16 (col 17 holds the player number)
    if (idx >= (uint8_t)count)
      continue;
    String name = (appState().sampleMenuLevel == 0)
                    ? banks().directoriesList[idx].directory
                    : banks().directoriesList[appState().numDirectory].files[idx];
    char buf[18];
    name.toCharArray(buf, 18);
    if (idx == cursor) {
      for (char *p = buf; *p; p++)
        *p = (char)toupper((unsigned char)*p);
    }
    lcd.setCursor(1, row);
    lcd.print(buf);
  }
  drawLeftScrollbar(cursor, count);
  drawMenuPlayerNumber(false);
}

void UI_func_sample_select(uint8_t param) {
  if (LCDML.FUNC_setup()) {
    appState().sampleMenuLevel = 0;
    appState().sampleMenuCursor = 0;

    // ENC1 (encoder 0): player number (0-7)
    NervousSuperMother::getInstance()->updateEncodeursMaxValue(0, 7);
    NervousSuperMother::getInstance()->updateEncodeursValue(0, appState().playerIndex);
    appState().enc0Val = appState().playerIndex;

    // ENC2 (encoder 1): folder list
    if (banks().totalDirectories > 0) {
      NervousSuperMother::getInstance()->updateEncodeursMaxValue(1, banks().totalDirectories - 1);
      NervousSuperMother::getInstance()->updateEncodeursValue(1, 0);
    }

    g_sampleFlashActive = false;
    g_sampleFlashCount = 0;
    g_sampleFlashOn = false;
    // A flash still running from the previous load must not follow the menu
    // in: the player number takes its spot back on entry.
    okFlashStop(appState().okFlash);
    renderSampleMenu();
  }

  if (LCDML.FUNC_loop()) {
    // Redraw the list when the cursor or level changes.
    static uint8_t lastCursor = 255;
    static uint8_t lastLevel = 255;
    if (appState().sampleMenuCursor != lastCursor || appState().sampleMenuLevel != lastLevel) {
      lastCursor = appState().sampleMenuCursor;
      lastLevel = appState().sampleMenuLevel;
      renderSampleMenu();
    }

    // Non-blocking "X" flash: 3 flashes at the player-number spot.
    if (g_sampleFlashActive && g_sampleFlashTimer >= 200) {
      g_sampleFlashTimer = 0;
      g_sampleFlashOn = !g_sampleFlashOn;
      drawMenuPlayerNumber(true);
      if (!g_sampleFlashOn) {
        g_sampleFlashCount++;
        if (g_sampleFlashCount >= 3) {
          g_sampleFlashActive = false;
          drawMenuPlayerNumber(false);
        }
      }
    }

    // Draw the player number at col 17 row 1 last, when not flashing, so it
    // survives any menu redraw that may clobber that column. Inverted when
    // the player is locked (ENC1 button).
    if (!g_sampleFlashActive) {
      drawMenuPlayerNumber(false);
    }

    if (LCDML.BT_checkEnter()) {
      if (appState().sampleMenuLevel == 0) {
        // Folder list -> open the selected folder's sample list.
        if (banks().totalDirectories > 0) {
          appState().numDirectory = appState().sampleMenuCursor;
          appState().sampleMenuLevel = 1;
          appState().sampleMenuCursor = 0;
          const int count = sampleListCount();
          if (count > 0) {
            NervousSuperMother::getInstance()->updateEncodeursMaxValue(1, count - 1);
            NervousSuperMother::getInstance()->updateEncodeursValue(1, 0);
          }
          renderSampleMenu();
        }
      } else {
        // Sample list -> load into the selected player.
        if (sampleListCount() > 0) {
          if (!ui().isPlayerLocked()) {
            g_sampleFlashActive = true;
            g_sampleFlashCount = 0;
            g_sampleFlashOn = true;
            g_sampleFlashTimer = 0;
            drawMenuPlayerNumber(true);
            return;
          }
          snprintf(banks().editableBank[appState().playerIndex],
                   sizeof(banks().editableBank[appState().playerIndex]), "%s%s/%s",
                   banks().sampleplayerBaseDir,
                   banks().directoriesList[appState().numDirectory].directory.c_str(),
                   banks()
                     .directoriesList[appState().numDirectory]
                     .files[appState().sampleMenuCursor]
                     .c_str());
          if (appState().playerIndex < 4) {
            load_sd_sample(appState().playerIndex);
          } else {
            // Players 5-8 (playsdwavs) stream the WAV straight from SD: there
            // is no EXTMEM clip to load, assigning the path IS the load.
            // Confirm immediately so players 1-8 all get the OK tick.
            okFlashStart(appState().okFlash, millis());
          }
          settings.getData().player_index = appState().playerIndex;
          settings.save();
        }
      }
    }

    if (LCDML.BT_checkQuit()) {
      if (appState().sampleMenuLevel == 1) {
        // One level back: samples -> folders.
        appState().sampleMenuLevel = 0;
        appState().sampleMenuCursor = 0;
        if (banks().totalDirectories > 0) {
          NervousSuperMother::getInstance()->updateEncodeursMaxValue(1,
                                                                     banks().totalDirectories - 1);
          NervousSuperMother::getInstance()->updateEncodeursValue(1, 0);
        }
        renderSampleMenu();
      } else {
        LCDML.FUNC_goBackToMenu();
      }
    }
  }

  if (LCDML.FUNC_close()) {
    g_sampleFlashActive = false;
    lcd.setCursor(17, 1);
    lcd.print(' ');
  }
}
