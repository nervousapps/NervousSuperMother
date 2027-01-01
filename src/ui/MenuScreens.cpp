// ============================================================
// MENU SCREENS — target-side menu implementation (Phase 4).
//
// Ports the T41 LCDMenuLib2 screens (src/menu/MenuCallbacks.cpp,
// src/UiContext.cpp) onto the pure MenuEngine + OLED covenant. The menu
// STRUCTURE is identical (MenuTree.h); the rendering is the 128x64 pixel
// rewrite. Action-screen behavior follows the T41 callbacks:
//   - Patch Load/Save     -> PatchStore (T41 UI_func_patch_load/save)
//   - Samples browser     -> banks() + ClipLoadController (T41 UI_func_sample_select)
//   - Control Map         -> ControlMap editor/overview (T41 UI_func_map_edit/slides_view)
//   - CV Mode             -> settings cvMode/cvThreshold (plan §3, new)
//   - MIDI Channel        -> settings (T41 UI_func_midi_channel)
//   - Save Settings       -> settings.save() (T41 UI_func_save_settings)
// ============================================================

// The bank table lives in SDRAM (main.cpp owns the instance) — the macro
// must be set before BankManager.h so this TU links to that instance
// instead of constructing a second one.
#define NSG_BANKS_SDRAM_STORAGE 1

#include "MenuScreens.h"

#include "MenuEngine.h"
#include "MenuTree.h"
#include "OledCovenant.h"

#include "AppState.h"
#include "BankManager.h"
#include "ControlMap.h"
#include "ControlMapDispatch.h"
#include "Parameters.h"
#include "Settings.h"
#include "SharedTypes.h"

#include "ClipLoadController.h"
#include "PatchStore.h"

#include "audio/AudioEngine.h"

#include "NervousSuperGirl.h" // lib/NervousSuperGirl (on the include path)

#include "daisy_seed.h"

#include <stdio.h>
#include <string.h>

namespace nsg {
namespace ui {

using daisy::System;
using nsg::audio::AudioEngine;

// Forward declarations (defined in the rendering section below).
static void overviewLabel(uint8_t controlIndex, char *buf, size_t size);

// ============================================================
// Transient display state (covenant state machines).
// ============================================================

static HwOverlayState g_hwOverlay;   // hardware-parameter overlay (2 s window)
static XFlashState g_xFlash;         // blocked-row / no-player "X" flash
static BootAnimState g_bootAnim;     // boot reveal animation

HwOverlayState &uiHwOverlayState() { return g_hwOverlay; }

// Footer status line (short messages: "Patch saved", "Empty slot", ...).
static char g_statusMsg[24] = {};
static uint32_t g_statusUntilMs = 0;

static void setStatus(const char *msg, uint32_t nowMs) {
  snprintf(g_statusMsg, sizeof(g_statusMsg), "%s", msg);
  g_statusUntilMs = nowMs + 1500;
}

// ============================================================
// Action-screen state.
// ============================================================

static uint8_t g_patchSlot = 0;          // Patch Load/Save slot (0..9)
static uint8_t g_mapOverviewCursor = 0;  // Control Map overview cursor

// Control-map editor (per control): step 0 = parameter list, 1 = player list.
static uint8_t g_mapEditStep = 0;
static uint8_t g_mapEditCursor = 0;
static uint8_t g_mapEditPlayer = 0;
static uint8_t g_mapEditValid[CONTROL_TARGET_COUNT];
static uint8_t g_mapEditValidCount = 0;

// CV Mode screen: selected jack + edit step.
static uint8_t g_cvIndex = 0;   // 0..3
static uint8_t g_cvStep = 0;    // 0 = role, 1 = threshold

// MIDI Channel screen cursor (1..16).
static uint8_t g_midiCursor = 16;

// ============================================================
// Small helpers.
// ============================================================

static bool playerLacksParam(uint8_t pageId) {
  return isPlayerParamPage(pageId) && paramIsClipOnly(paramIdForPage(pageId)) &&
         appState().playerIndex >= 4;
}

static void setPlayerIndex(int player) {
  if (player < 0)
    player = 0;
  if (player > 7)
    player = 7;
  appState().playerIndex = player;
}

// Structural screen names (list rows + titles).
static void structuralScreenName(uint8_t screenId, char *buf, size_t size) {
  switch (screenId) {
  case SCREEN_ROOT: snprintf(buf, size, "Main"); break;
  case SCREEN_PATCH: snprintf(buf, size, "Patch"); break;
  case SCREEN_PATCH_LOAD: snprintf(buf, size, "Load"); break;
  case SCREEN_PATCH_SAVE: snprintf(buf, size, "Save"); break;
  case SCREEN_PLAYERS: snprintf(buf, size, "Players"); break;
  case SCREEN_EFFECTS: snprintf(buf, size, "Effects"); break;
  case SCREEN_REVERB: snprintf(buf, size, "Reverb"); break;
  case SCREEN_AUTOPAN: snprintf(buf, size, "Auto Pan"); break;
  case SCREEN_INPUTS: snprintf(buf, size, "Inputs"); break;
  case SCREEN_CV_MODE: snprintf(buf, size, "CV Mode"); break;
  case SCREEN_CONTROL_MAP: snprintf(buf, size, "Control Map"); break;
  case SCREEN_MAP_OVERVIEW: snprintf(buf, size, "Overview"); break;
  case SCREEN_MIDI_CHANNEL: snprintf(buf, size, "MIDI Channel"); break;
  case SCREEN_SAVE_SETTINGS: snprintf(buf, size, "Save Settings"); break;
  case SCREEN_SAMPLES: snprintf(buf, size, "Samples"); break;
  default:
    if (screenId >= SCREEN_MAP_EDIT_BASE &&
        screenId < SCREEN_MAP_EDIT_BASE + NB_CONTROLS) {
      controlLabel(screenId - SCREEN_MAP_EDIT_BASE, buf);
    } else {
      snprintf(buf, size, "?");
    }
  }
}

// One list row's label.
static void listRowLabel(uint8_t screenId, uint8_t row, char *buf,
                         size_t size) {
  uint8_t child = menuListChild(screenId, row);
  if (child == 0) {
    buf[0] = '\0';
    return;
  }
  // Control Map rows 1..14 are the 14 controls (P1-4, S1-4, CV1-4, E1-2).
  if (screenId == SCREEN_CONTROL_MAP && row >= 1) {
    controlLabel(row - 1, buf);
    return;
  }
  // Parameter pages use the table title.
  const ParamDef *def = paramDef((ParamId)child);
  if (def && def->title[0] != '\0') {
    snprintf(buf, size, "%s", def->title);
    return;
  }
  structuralScreenName(child, buf, size);
}

// ============================================================
// Engine hooks.
// ============================================================

static void onContractChanged(const UiContract &c, uint8_t screenId) {
  NervousSuperGirl *dev = NervousSuperGirl::getInstance();
  const MenuScreenDef *d = menuScreenDef(screenId);
  bool isAction = d && d->kind == SCREEN_KIND_ACTION;

  if (c.enc0 == ENC_ROLE_PLAYER) {
    dev->updateEncodeursMaxValue(0, 7);
    dev->updateEncodeursValue(0, appState().playerIndex);
  }
  if (isAction) {
    // Action screens program ENC2 themselves (screenOpened / state change).
    return;
  }
  switch (c.enc1) {
  case ENC_ROLE_PLAYER:
    dev->updateEncodeursMaxValue(1, 7);
    dev->updateEncodeursValue(1, appState().playerIndex);
    break;
  case ENC_ROLE_MENU_NAV:
    dev->updateEncodeursMaxValue(1, MenuEngine::kNavEncoderMax);
    dev->updateEncodeursValue(1, 0);
    break;
  case ENC_ROLE_PAGE_VALUE: {
    ParamId id = (ParamId)screenId;
    const ParamDef *def = paramDef(id);
    if (def) {
      int player = playerForPage(screenId);
      if (player < 0)
        player = appState().playerIndex;
      dev->updateEncodeursMaxValue(1, def->encoderMax);
      dev->updateEncodeursValue(
          1, paramEncoderFromNormalized(id, paramRead(id, (uint8_t)player)));
    }
    break;
  }
  default:
    break;
  }
}

static void onPlayerSelected(int player) {
  if (player == (int)appState().playerIndex)
    return;
  setPlayerIndex(player);
  // Re-pin an open player page's ENC2 to the new player's value so the next
  // turn does not jump from the old player's position.
  uint8_t pageId = ::ui().activePageId();
  if (pageId != 0 && paramHasPlayerPage(pageId)) {
    ParamId id = paramIdForPage(pageId);
    const ParamDef *def = paramDef(id);
    if (def)
      NervousSuperGirl::getInstance()->updateEncodeursValue(
          1, paramEncoderFromNormalized(id, paramRead(id, (uint8_t)player)));
  }
}

static void onPageValueChanged(uint8_t screenId, long encoderValue) {
  ParamId id = paramIdForPage(screenId);
  const ParamDef *def = paramDef(id);
  if (!def || !def->write)
    return;
  int player = playerForPage(screenId);
  if (player < 0)
    player = appState().playerIndex;
  paramApply(id, (uint8_t)player, paramNormalizedFromEncoder(id, encoderValue));
}

static bool onListEnterVeto(uint8_t screenId, uint8_t row) {
  // Players list: refuse rows the selected player lacks (clip-only params
  // for the SD stream players 4-7) with the X flash at the player spot.
  if (screenId != SCREEN_PLAYERS)
    return false;
  uint8_t child = menuListChild(SCREEN_PLAYERS, row);
  if (child == 0 || !playerLacksParam(child))
    return false;
  xFlashStart(g_xFlash, System::GetNow());
  return true;
}

static void onScreenClosed(uint8_t screenId) {
  // A parameter page persists on exit (the T41 saved on Enter/Quit).
  const MenuScreenDef *d = menuScreenDef(screenId);
  if (d && d->kind == SCREEN_KIND_PARAM_PAGE)
    settings.save();
}

static void onScreenOpened(uint8_t screenId) {
  g_statusMsg[0] = '\0';
  g_statusUntilMs = 0;
  switch (screenId) {
  case SCREEN_PATCH_LOAD:
  case SCREEN_PATCH_SAVE:
    g_patchSlot = 0;
    break;
  case SCREEN_SAMPLES: {
    appState().sampleMenuLevel = 0;
    appState().sampleMenuCursor = 0;
    xFlashStop(g_xFlash);
    // ENC1 = player (contractChanged already programmed it); ENC2 = folder
    // list (absolute to the bank count).
    int count = banks().totalDirectories;
    if (count > 0) {
      NervousSuperGirl::getInstance()->updateEncodeursMaxValue(1, count - 1);
      NervousSuperGirl::getInstance()->updateEncodeursValue(1, 0);
    }
    break;
  }
  case SCREEN_MAP_OVERVIEW:
    g_mapOverviewCursor = 0;
    NervousSuperGirl::getInstance()->updateEncodeursMaxValue(1, NB_CONTROLS - 1);
    NervousSuperGirl::getInstance()->updateEncodeursValue(1, 0);
    break;
  case SCREEN_CV_MODE:
    g_cvStep = 0;
    break;
  case SCREEN_MIDI_CHANNEL:
    g_midiCursor = (uint8_t)settings.getMidiChannel();
    NervousSuperGirl::getInstance()->updateEncodeursMaxValue(1, 16);
    NervousSuperGirl::getInstance()->updateEncodeursValue(1, g_midiCursor);
    break;
  default:
    break;
  }
  // Control-map editor: build the valid-target list for this control.
  if (screenId >= SCREEN_MAP_EDIT_BASE &&
      screenId < SCREEN_MAP_EDIT_BASE + NB_CONTROLS) {
    uint8_t controlIndex = screenId - SCREEN_MAP_EDIT_BASE;
    g_mapEditStep = 0;
    g_mapEditValidCount = 0;
    for (uint8_t i = 0; i < CONTROL_TARGET_COUNT; i++) {
      uint8_t target = kParams[i].id;
      if (targetValidForControl(controlIndex, target))
        g_mapEditValid[g_mapEditValidCount++] = target;
    }
    // Start the cursor on the currently-assigned target (if any).
    ControlMapEntry e = controlMap().controls[controlIndex];
    g_mapEditCursor = 0;
    for (uint8_t i = 0; i < g_mapEditValidCount; i++)
      if (g_mapEditValid[i] == e.target) {
        g_mapEditCursor = i;
        break;
      }
    g_mapEditPlayer = (e.player >= 0) ? (uint8_t)e.player
                                      : (uint8_t)appState().playerIndex;
    NervousSuperGirl::getInstance()->updateEncodeursMaxValue(
        1, g_mapEditValidCount > 0 ? g_mapEditValidCount - 1 : 0);
    NervousSuperGirl::getInstance()->updateEncodeursValue(1, g_mapEditCursor);
  }
}

// Action-screen event handling (the engine delegates every action event).
static bool onActionEvent(uint8_t screenId, const MenuEvent &ev) {
  uint32_t now = System::GetNow();
  switch (screenId) {

  // ---- Patch Load / Save ----
  case SCREEN_PATCH_LOAD:
  case SCREEN_PATCH_SAVE: {
    if (ev.type == MENU_EVT_ENCODER && ev.encoder == 1) {
      int slot = (int)ev.value;
      if (slot < 0)
        slot = 0;
      if (slot > PATCH_SLOT_COUNT - 1)
        slot = PATCH_SLOT_COUNT - 1;
      g_patchSlot = (uint8_t)slot;
      return true;
    }
    if (ev.type == MENU_EVT_PRESS && ev.encoder == 1) {
      if (screenId == SCREEN_PATCH_LOAD) {
        // Load: read the patch, apply parameters, queue clip loads.
        if (!patchSlotExists(g_patchSlot) || appState().loadingClipIndex >= 0) {
          setStatus(patchSlotExists(g_patchSlot) ? "Busy" : "Empty slot", now);
          return true;
        }
        char path[32];
        buildPatchPath(g_patchSlot, path, sizeof(path));
        PatchPlayerData playerData[8];
        if (readPatchPlayerData(path, playerData)) {
          const char *samplePaths[8];
          for (int p = 0; p < 8; p++)
            samplePaths[p] = playerData[p].samplePath;
          ClipLoadController::instance().loadPlayerPatchSamples(
              samplePaths, playerData, now);
          setStatus("Patch loaded", now);
        } else {
          setStatus("Patch invalid", now);
        }
      } else {
        // Save.
        char status[24];
        if (patchSave(g_patchSlot, status, sizeof(status)))
          setStatus(status, now);
        else
          setStatus(status, now);
      }
      menu().back();
      return true;
    }
    return true; // consume everything else on patch screens
  }

  // ---- Samples browser ----
  case SCREEN_SAMPLES: {
    // ENC1 picks the player (turn) — the press is the engine's lock toggle,
    // but on an action screen the engine delegates it here too.
    if (ev.type == MENU_EVT_ENCODER && ev.encoder == 0) {
      if (!::ui().isPlayerLocked())
        setPlayerIndex((int)ev.value);
      return true;
    }
    if (ev.type == MENU_EVT_PRESS && ev.encoder == 0) {
      ::ui().togglePlayerLock();
      return true;
    }
    int level = appState().sampleMenuLevel;
    int count = 0;
    if (level == 0) {
      count = banks().totalDirectories;
    } else if (appState().numDirectory >= 0 &&
               appState().numDirectory < banks().totalDirectories) {
      count = banks().directoriesList[appState().numDirectory].numberFile;
    }

    if (ev.type == MENU_EVT_ENCODER && ev.encoder == 1) {
      int cursor = (int)ev.value;
      if (cursor < 0)
        cursor = 0;
      if (cursor > (count > 0 ? count - 1 : 0))
        cursor = count > 0 ? count - 1 : 0;
      appState().sampleMenuCursor = (uint8_t)cursor;
      return true;
    }
    if (ev.type == MENU_EVT_PRESS && ev.encoder == 1) {
      if (count <= 0)
        return true;
      if (level == 0) {
        // Open the selected folder's sample list.
        appState().numDirectory = appState().sampleMenuCursor;
        appState().sampleMenuLevel = 1;
        appState().sampleMenuCursor = 0;
        int scount = banks().directoriesList[appState().numDirectory].numberFile;
        if (scount > 0) {
          NervousSuperGirl::getInstance()->updateEncodeursMaxValue(1, scount - 1);
          NervousSuperGirl::getInstance()->updateEncodeursValue(1, 0);
        }
        return true;
      }
      // Sample list: load into the selected player.
      if (!::ui().isPlayerLocked()) {
        xFlashStart(g_xFlash, now); // no player selected
        return true;
      }
      int player = appState().playerIndex;
      // /SAMPLES/ (9) + bank (<=23) + / + file (<=31) = <=64 chars; the
      // editableBank slot is 100, so this never truncates.
      char path[80];
      snprintf(path, sizeof(path), "%s%s/%s", banks().sampleplayerBaseDir,
               banks().directoriesList[appState().numDirectory].directory,
               banks().directoriesList[appState().numDirectory]
                   .files[appState().sampleMenuCursor]);
      snprintf(banks().editableBank[player],
               sizeof(banks().editableBank[player]), "%s", path);
      if (player < 4) {
        ClipLoadController::instance().begin((uint8_t)player, path, now);
      } else {
        // Stream players: assigning the path IS the load; confirm at once.
        okFlashStart(appState().okFlash, now);
      }
      settings.getData().player_index = (int8_t)player;
      settings.save();
      return true;
    }
    if (ev.type == MENU_EVT_DOUBLE_PRESS && ev.encoder == 1) {
      // One level back: samples -> folders.
      if (level == 1) {
        appState().sampleMenuLevel = 0;
        appState().sampleMenuCursor = 0;
        int fcount = banks().totalDirectories;
        if (fcount > 0) {
          NervousSuperGirl::getInstance()->updateEncodeursMaxValue(1, fcount - 1);
          NervousSuperGirl::getInstance()->updateEncodeursValue(1, 0);
        }
        return true;
      }
    }
    return true;
  }

  // ---- Control Map overview (view only) ----
  case SCREEN_MAP_OVERVIEW: {
    if (ev.type == MENU_EVT_ENCODER && ev.encoder == 1) {
      int cursor = (int)ev.value;
      if (cursor < 0)
        cursor = 0;
      if (cursor > NB_CONTROLS - 1)
        cursor = NB_CONTROLS - 1;
      g_mapOverviewCursor = (uint8_t)cursor;
      return true;
    }
    // Enter or double-press leaves the overview.
    if ((ev.type == MENU_EVT_PRESS && ev.encoder == 1) ||
        (ev.type == MENU_EVT_DOUBLE_PRESS && ev.encoder == 1)) {
      menu().back();
      return true;
    }
    return true;
  }

  // ---- Control Map editor (one per control) ----
  case SCREEN_MAP_EDIT_BASE ... SCREEN_MAP_EDIT_BASE + NB_CONTROLS - 1: {
    uint8_t controlIndex = screenId - SCREEN_MAP_EDIT_BASE;
    if (g_mapEditStep == 0) {
      if (ev.type == MENU_EVT_ENCODER && ev.encoder == 1) {
        int cursor = (int)ev.value;
        if (cursor < 0)
          cursor = 0;
        if (g_mapEditValidCount > 0 && cursor > g_mapEditValidCount - 1)
          cursor = g_mapEditValidCount - 1;
        g_mapEditCursor = (uint8_t)cursor;
        return true;
      }
      if (ev.type == MENU_EVT_PRESS && ev.encoder == 1) {
        if (g_mapEditValidCount == 0)
          return true;
        uint8_t target = g_mapEditValid[g_mapEditCursor];
        if (targetIsPlayerScoped(target)) {
          g_mapEditStep = 1;
          NervousSuperGirl::getInstance()->updateEncodeursMaxValue(1, 7);
          NervousSuperGirl::getInstance()->updateEncodeursValue(1, g_mapEditPlayer);
        } else {
          commitControlMapEntry(controlIndex, target, -1);
          menu().back();
        }
        return true;
      }
      if (ev.type == MENU_EVT_DOUBLE_PRESS && ev.encoder == 1) {
        menu().back();
        return true;
      }
      return true;
    }
    // Step 1: player list.
    if (ev.type == MENU_EVT_ENCODER && ev.encoder == 1) {
      int p = (int)ev.value;
      if (p < 0)
        p = 0;
      if (p > 7)
        p = 7;
      g_mapEditPlayer = (uint8_t)p;
      return true;
    }
    if (ev.type == MENU_EVT_PRESS && ev.encoder == 1) {
      uint8_t target = g_mapEditValid[g_mapEditCursor];
      commitControlMapEntry(controlIndex, target, (int8_t)g_mapEditPlayer);
      menu().back();
      return true;
    }
    if (ev.type == MENU_EVT_DOUBLE_PRESS && ev.encoder == 1) {
      // Back to the parameter list without saving.
      g_mapEditStep = 0;
      NervousSuperGirl::getInstance()->updateEncodeursMaxValue(
          1, g_mapEditValidCount > 0 ? g_mapEditValidCount - 1 : 0);
      NervousSuperGirl::getInstance()->updateEncodeursValue(1, g_mapEditCursor);
      return true;
    }
    return true;
  }

  // ---- CV Mode ----
  case SCREEN_CV_MODE: {
    if (g_cvStep == 0) {
      // Jack list: ENC2 selects, Enter edits the role.
      if (ev.type == MENU_EVT_ENCODER && ev.encoder == 1) {
        int idx = (int)ev.value;
        if (idx < 0)
          idx = 0;
        if (idx > CV_COUNT - 1)
          idx = CV_COUNT - 1;
        g_cvIndex = (uint8_t)idx;
        return true;
      }
      if (ev.type == MENU_EVT_PRESS && ev.encoder == 1) {
        g_cvStep = 1;
        return true;
      }
      if (ev.type == MENU_EVT_DOUBLE_PRESS && ev.encoder == 1) {
        menu().back();
        return true;
      }
      return true;
    }
    // Step 1: role / threshold editing for g_cvIndex.
    if (ev.type == MENU_EVT_ENCODER && ev.encoder == 1) {
      // ENC2 toggles the role (CV <-> Trigger) and, in trigger mode, the
      // threshold follows the encoder value (mV).
      if (settings.getCvMode(g_cvIndex) == CV_ROLE_CV) {
        // Nothing to adjust while continuous; a turn flips to trigger.
        if (ev.value != 0) {
          settings.setCvMode(g_cvIndex, CV_ROLE_TRIGGER);
          settings.save();
        }
      } else {
        uint16_t mv = (uint16_t)ev.value;
        settings.setCvThresholdMv(g_cvIndex, mv);
        settings.save();
      }
      return true;
    }
    if (ev.type == MENU_EVT_PRESS && ev.encoder == 1) {
      // Toggle the role on Enter; commit.
      uint8_t mode = settings.getCvMode(g_cvIndex);
      settings.setCvMode(g_cvIndex,
                         mode == CV_ROLE_CV ? CV_ROLE_TRIGGER : CV_ROLE_CV);
      settings.save();
      return true;
    }
    if (ev.type == MENU_EVT_DOUBLE_PRESS && ev.encoder == 1) {
      g_cvStep = 0;
      return true;
    }
    return true;
  }

  // ---- MIDI Channel ----
  case SCREEN_MIDI_CHANNEL: {
    if (ev.type == MENU_EVT_ENCODER && ev.encoder == 1) {
      int ch = (int)ev.value;
      if (ch < 1)
        ch = 1;
      if (ch > 16)
        ch = 16;
      g_midiCursor = (uint8_t)ch;
      settings.setMidiChannel((float)ch);
      return true;
    }
    if (ev.type == MENU_EVT_PRESS && ev.encoder == 1) {
      settings.setMidiChannel((float)g_midiCursor);
      settings.save();
      menu().back();
      return true;
    }
    if (ev.type == MENU_EVT_DOUBLE_PRESS && ev.encoder == 1) {
      settings.save();
      menu().back();
      return true;
    }
    return true;
  }

  // ---- Save Settings ----
  case SCREEN_SAVE_SETTINGS: {
    if (ev.type == MENU_EVT_PRESS && ev.encoder == 1) {
      settings.save();
      setStatus("Saved", now);
      menu().back();
      return true;
    }
    if (ev.type == MENU_EVT_DOUBLE_PRESS && ev.encoder == 1) {
      menu().back();
      return true;
    }
    return true;
  }

  default:
    return false;
  }
}

// ============================================================
// Rendering.
// ============================================================

// The player-box spot: spinner > OK flash > X flash > player number.
static void renderPlayerSpot(OledCanvas &c, uint32_t now) {
  (void)now;
  ClipLoadController &clc = ClipLoadController::instance();
  if (clc.isLoading()) {
    drawSpinner(c, clc.spinner());
  } else if (okFlashVisible(appState().okFlash)) {
    drawOkCheck(c);
  } else if (xFlashVisible(g_xFlash)) {
    drawXFlash(c);
  } else {
    drawPlayerNumber(c, (uint8_t)appState().playerIndex, ::ui().isPlayerLocked());
  }
}

static void renderListScreen(OledCanvas &c, uint8_t screenId) {
  char title[24];
  structuralScreenName(screenId, title, sizeof(title));
  drawTitle(c, title);

  const MenuScreenDef *d = menuScreenDef(screenId);
  if (!d)
    return;
  uint8_t count = d->rowCount;
  uint8_t cursor = menu().cursor();
  uint8_t first = menu().firstVisible();
  bool playersList = (screenId == SCREEN_PLAYERS);

  for (uint8_t slot = 0; slot < kVisibleRows; slot++) {
    uint8_t idx = (uint8_t)(first + slot);
    if (idx >= count)
      break;
    char label[24];
    listRowLabel(screenId, idx, label, sizeof(label));
    bool selected = (idx == cursor);
    if (playersList) {
      uint8_t child = menuListChild(SCREEN_PLAYERS, idx);
      if (child != 0 && playerLacksParam(child)) {
        char marked[24];
        snprintf(marked, sizeof(marked), "%s%s", selected ? "X" : "x", label);
        snprintf(label, sizeof(label), "%s", marked);
      }
    }
    drawListRow(c, slot, label, selected);
  }
  drawListScrollbar(c, cursor, count, (int)(uint8_t)(cursor - first));
}

static void renderParamPage(OledCanvas &c, uint8_t pageId) {
  ParamId id = paramIdForPage(pageId);
  const ParamDef *def = paramDef(id);
  if (!def)
    return;
  int player = playerForPage(pageId);
  if (player < 0)
    player = appState().playerIndex;

  char title[24];
  if (paramHasPlayerPage(pageId))
    snprintf(title, sizeof(title), "%s P%d", def->title, player + 1);
  else
    snprintf(title, sizeof(title), "%s", def->title);
  drawTitle(c, title);

  if (paramIsClipOnly(id) && player >= 4) {
    OledCanvas::textCenter(c, 0, 28, OledCanvas::kWidth, Font_6x8,
                           "N/A: SD player", true);
    return;
  }

  float n = paramRead(id, (uint8_t)player);
  uint8_t percent = (uint8_t)(n * 100.0f);
  if (percent > 100)
    percent = 100;
  // Value bar across the content band; the formatted value sits below it.
  uint16_t barX = 8, barY = 24, barW = 112, barH = 10;
  if (def->flags & PARAM_CENTER_BAR)
    drawPanBar(c, percent, barX, barY, barW, barH);
  else
    drawValueBar(c, percent, barX, barY, barW, barH);

  char valueLabel[12];
  paramFormat(id, n, valueLabel, sizeof(valueLabel));
  OledCanvas::textCenter(c, 0, 40, OledCanvas::kWidth, Font_6x8, valueLabel,
                         true);
}

// Generic two-line action screen (title + status/body line).
static void renderActionSimple(OledCanvas &c, const char *title,
                               const char *line1, const char *line2) {
  drawTitle(c, title);
  if (line1 && line1[0])
    OledCanvas::textCenter(c, 0, 24, OledCanvas::kWidth, Font_6x8, line1, true);
  if (line2 && line2[0])
    OledCanvas::textCenter(c, 0, 38, OledCanvas::kWidth, Font_6x8, line2, true);
}

static void renderActionScreen(OledCanvas &c, uint8_t screenId,
                               uint32_t now) {
  char buf[24];
  switch (screenId) {
  case SCREEN_PATCH_LOAD:
    snprintf(buf, sizeof(buf), "LOAD PATCH %02u", g_patchSlot + 1);
    renderActionSimple(c, "Patch", buf,
                       patchSlotExists(g_patchSlot) ? "Enter loads" : "Empty slot");
    break;
  case SCREEN_PATCH_SAVE:
    snprintf(buf, sizeof(buf), "SAVE PATCH %02u", g_patchSlot + 1);
    renderActionSimple(c, "Patch", buf,
                       patchSlotExists(g_patchSlot) ? "Enter overwrites" : "Enter saves");
    break;
  case SCREEN_SAMPLES: {
    drawTitle(c, "Samples");
    int level = appState().sampleMenuLevel;
    int count;
    const char *name;
    char label[24];
    if (level == 0) {
      count = banks().totalDirectories;
      uint8_t cursor = appState().sampleMenuCursor;
      uint8_t first = (count > kVisibleRows)
                          ? (uint8_t)((cursor / kVisibleRows) * kVisibleRows)
                          : 0;
      for (uint8_t slot = 0; slot < kVisibleRows; slot++) {
        uint8_t idx = (uint8_t)(first + slot);
        if (idx >= (uint8_t)count)
          break;
        name = banks().directoriesList[idx].directory;
        snprintf(label, sizeof(label), "%s", name);
        drawListRow(c, slot, label, idx == cursor);
      }
      drawListScrollbar(c, cursor, count, (int)(uint8_t)(cursor - first));
    } else {
      if (appState().numDirectory < 0 ||
          appState().numDirectory >= banks().totalDirectories) {
        OledCanvas::textCenter(c, 0, 28, OledCanvas::kWidth, Font_6x8,
                               "No banks", true);
        break;
      }
      count = banks().directoriesList[appState().numDirectory].numberFile;
      uint8_t cursor = appState().sampleMenuCursor;
      uint8_t first = (count > kVisibleRows)
                          ? (uint8_t)((cursor / kVisibleRows) * kVisibleRows)
                          : 0;
      for (uint8_t slot = 0; slot < kVisibleRows; slot++) {
        uint8_t idx = (uint8_t)(first + slot);
        if (idx >= (uint8_t)count)
          break;
        name = banks().directoriesList[appState().numDirectory].files[idx];
        snprintf(label, sizeof(label), "%s", name);
        drawListRow(c, slot, label, idx == cursor);
      }
      drawListScrollbar(c, cursor, count, (int)(uint8_t)(cursor - first));
    }
    break;
  }
  case SCREEN_MAP_OVERVIEW: {
    drawTitle(c, "Control Map");
    uint8_t cursor = g_mapOverviewCursor;
    uint8_t first = (cursor >= kVisibleRows)
                        ? (uint8_t)((cursor / kVisibleRows) * kVisibleRows)
                        : 0;
    for (uint8_t slot = 0; slot < kVisibleRows; slot++) {
      uint8_t idx = (uint8_t)(first + slot);
      if (idx >= NB_CONTROLS)
        break;
      char label[24];
      overviewLabel(idx, label, sizeof(label));
      drawListRow(c, slot, label, idx == cursor);
    }
    drawListScrollbar(c, cursor, NB_CONTROLS, (int)(uint8_t)(cursor - first));
    break;
  }
  case SCREEN_MAP_EDIT_BASE ... SCREEN_MAP_EDIT_BASE + NB_CONTROLS - 1: {
    uint8_t controlIndex = screenId - SCREEN_MAP_EDIT_BASE;
    char cname[8];
    controlLabel(controlIndex, cname);
    if (g_mapEditStep == 0) {
      drawTitle(c, cname);
      uint8_t cursor = g_mapEditCursor;
      uint8_t first = (g_mapEditValidCount > kVisibleRows && cursor >= kVisibleRows)
                          ? (uint8_t)((cursor / kVisibleRows) * kVisibleRows)
                          : 0;
      for (uint8_t slot = 0; slot < kVisibleRows; slot++) {
        uint8_t idx = (uint8_t)(first + slot);
        if (idx >= g_mapEditValidCount)
          break;
        char label[24];
        snprintf(label, sizeof(label), "%s", paramName(g_mapEditValid[idx]));
        drawListRow(c, slot, label, idx == cursor);
      }
      drawListScrollbar(c, cursor, g_mapEditValidCount,
                        (int)(uint8_t)(cursor - first));
    } else {
      drawTitle(c, cname);
      uint8_t cursor = g_mapEditPlayer;
      uint8_t first = (cursor >= kVisibleRows)
                          ? (uint8_t)((cursor / kVisibleRows) * kVisibleRows)
                          : 0;
      for (uint8_t slot = 0; slot < kVisibleRows; slot++) {
        uint8_t idx = (uint8_t)(first + slot);
        if (idx >= 8)
          break;
        char label[24];
        snprintf(label, sizeof(label), "player %u", idx + 1);
        drawListRow(c, slot, label, idx == cursor);
      }
      drawListScrollbar(c, cursor, 8, (int)(uint8_t)(cursor - first));
    }
    break;
  }
  case SCREEN_CV_MODE: {
    if (g_cvStep == 0) {
      drawTitle(c, "CV Mode");
      for (uint8_t slot = 0; slot < CV_COUNT && slot < kVisibleRows; slot++) {
        char label[24];
        snprintf(label, sizeof(label), "CV%u  %s", slot + 1,
                 settings.getCvMode(slot) == CV_ROLE_TRIGGER ? "TRIGGER" : "CV");
        drawListRow(c, slot, label, slot == g_cvIndex);
      }
    } else {
      char line[24];
      drawTitle(c, "CV Mode");
      snprintf(line, sizeof(line), "CV%u  %s", g_cvIndex + 1,
               settings.getCvMode(g_cvIndex) == CV_ROLE_TRIGGER ? "TRIGGER" : "CV");
      OledCanvas::textCenter(c, 0, 20, OledCanvas::kWidth, Font_6x8, line, true);
      snprintf(line, sizeof(line), "thr %umV", settings.getCvThresholdMv(g_cvIndex));
      OledCanvas::textCenter(c, 0, 34, OledCanvas::kWidth, Font_6x8, line, true);
    }
    break;
  }
  case SCREEN_MIDI_CHANNEL: {
    drawTitle(c, "MIDI Channel");
    snprintf(buf, sizeof(buf), "%u", g_midiCursor);
    OledCanvas::textCenter(c, 0, 28, OledCanvas::kWidth, Font_11x18, buf, true);
    break;
  }
  case SCREEN_SAVE_SETTINGS:
    renderActionSimple(c, "Save Settings", "ENTER=Yes", "DOUBLE=No");
    break;
  default:
    break;
  }
  (void)now;
}

// Control-map overview row label (control -> assigned parameter).
static void overviewLabel(uint8_t controlIndex, char *buf, size_t size) {
  char label[4];
  controlLabel(controlIndex, label);
  ControlMapEntry e;
  if (controlIndex >= CTRL_SLIDE_FIRST && controlIndex < CTRL_CV_FIRST)
    e = activeSliderEntry(controlIndex - CTRL_SLIDE_FIRST);
  else
    e = controlMap().controls[controlIndex];
  if (targetIsPlayerScoped(e.target) && e.player >= 0)
    snprintf(buf, size, "%s>%s p%u", label, paramLabel3(e.target),
             (unsigned)(e.player + 1));
  else
    snprintf(buf, size, "%s>%s", label, paramLabel3(e.target));
}

static void renderBootAnim(OledCanvas &c, uint32_t now) {
  uint8_t revealed = bootAnimRevealed(g_bootAnim, now);
  char text[20];
  uint8_t len = revealed;
  if (len > sizeof(BOOT_TEXT) - 1)
    len = (uint8_t)(sizeof(BOOT_TEXT) - 1);
  memcpy(text, BOOT_TEXT, len);
  text[len] = '\0';
  uint16_t tw = OledCanvas::textWidth(Font_6x8, text);
  OledCanvas::drawText(c, (uint16_t)((OledCanvas::kWidth - tw) / 2), 28, Font_6x8,
                       text, true);
}

static void renderOverlay(OledCanvas &c, uint32_t now) {
  // Peak meter (right edge, every screen).
  AudioEngine &engine = AudioEngine::instance();
  uint8_t left = (uint8_t)(engine.peakLeft() * 100.0f);
  uint8_t right = (uint8_t)(engine.peakRight() * 100.0f);
  drawPeakMeter(c, left, right);

  // Player-box spot.
  renderPlayerSpot(c, now);

  // Hardware-parameter overlay (footer right, 2 s window).
  if (hwOverlayVisible(g_hwOverlay, now))
    drawHwOverlay(c, g_hwOverlay);

  // Footer status line.
  if (g_statusMsg[0] != '\0' && now < g_statusUntilMs)
    drawFooterStatus(c, g_statusMsg);
}

// ============================================================
// Public entry points.
// ============================================================

void menuScreensInit() {
  // Reset transient state.
  g_hwOverlay = HwOverlayState();
  g_xFlash = XFlashState();
  g_statusMsg[0] = '\0';
  g_statusUntilMs = 0;
  g_patchSlot = 0;
  g_mapOverviewCursor = 0;
  g_mapEditStep = 0;
  g_mapEditCursor = 0;
  g_mapEditPlayer = 0;
  g_mapEditValidCount = 0;
  g_cvIndex = 0;
  g_cvStep = 0;
  g_midiCursor = 16;

  // Engine hooks.
  MenuEngineHooks hooks;
  hooks.contractChanged = onContractChanged;
  hooks.playerSelected = onPlayerSelected;
  hooks.pageValueChanged = onPageValueChanged;
  hooks.listEnterVeto = onListEnterVeto;
  hooks.actionEvent = onActionEvent;
  hooks.screenOpened = onScreenOpened;
  hooks.screenClosed = onScreenClosed;
  menu().setHooks(hooks);

  // Hardware encoder + switch callbacks -> the engine.
  NervousSuperGirl *io = NervousSuperGirl::getInstance();
  io->setHandleEncoderChange(
      0, [](uint8_t index, long value) { menu().onEncoderTurn(index, value); });
  io->setHandleEncoderChange(
      1, [](uint8_t index, long value) { menu().onEncoderTurn(index, value); });
  io->setHandlePress(0, uiEncoderPress);
  io->setHandlePress(1, uiEncoderPress);
  io->setHandleLongPress(
      0, [](uint8_t index) { menu().onLongPress(index); });
  io->setHandleLongPress(
      1, [](uint8_t index) { menu().onLongPress(index); });
  io->setHandleDoublePress(
      0, [](uint8_t index) { menu().onDoublePress(index); });
  io->setHandleDoublePress(
      1, [](uint8_t index) { menu().onDoublePress(index); });

  // Boot: the boot animation plays, then the menu (Players screen).
  bootAnimStart(g_bootAnim, System::GetNow());
  menu().init(SCREEN_PLAYERS);
}

void menuScreensTick(uint32_t nowMs) {
  xFlashTick(g_xFlash, nowMs);
  ClipLoadController::instance().update(nowMs);
  if (g_bootAnim.active && bootAnimDone(g_bootAnim, nowMs))
    g_bootAnim.active = false;
}

void menuScreensRender(OledCanvas &c, uint32_t nowMs) {
  c.clear();

  if (g_bootAnim.active) {
    renderBootAnim(c, nowMs);
    return; // the boot animation owns the screen
  }

  uint8_t screenId = menu().current();
  const MenuScreenDef *d = menuScreenDef(screenId);
  if (d) {
    switch (d->kind) {
    case SCREEN_KIND_LIST:
      renderListScreen(c, screenId);
      break;
    case SCREEN_KIND_PARAM_PAGE:
      renderParamPage(c, screenId);
      break;
    case SCREEN_KIND_ACTION:
      renderActionScreen(c, screenId, nowMs);
      break;
    default:
      break;
    }
  }

  renderOverlay(c, nowMs);
}

void uiEncoderPress(uint8_t index) {
  // Menu first (navigation / player lock).
  if (menu().onPress(index))
    return;
  // The menu has no role for this press: fire the mapped control target
  // (ENC1_SW on a non-player screen -> e.g. auto-pan mode).
  encSwitchDispatch(index, true);
}

} // namespace ui
} // namespace nsg