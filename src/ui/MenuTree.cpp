// Menu tree tables (pure data — see MenuTree.h). Compiled for both the
// firmware (Makefile) and the host tests (platformio build_src_filter).

#include "MenuTree.h"

#include "Parameters.h"

namespace nsg {
namespace ui {

// ParamId is the global parameter-table enum (Parameters.h); the page ids
// below cast the frozen ParamIds into the screen-id space.

// ---- row -> child mappings (list screens) ----

static const uint8_t kRootChildren[] = {
    SCREEN_PATCH,       SCREEN_PLAYERS,   SCREEN_EFFECTS, SCREEN_INPUTS,
    SCREEN_CONTROL_MAP, SCREEN_MIDI_CHANNEL, SCREEN_SAVE_SETTINGS,
    SCREEN_SAMPLES};

static const uint8_t kPatchChildren[] = {SCREEN_PATCH_LOAD, SCREEN_PATCH_SAVE};

// Overview first (the T41 position order), then the 10 parameter pages.
static const uint8_t kPlayersChildren[] = {
    SCREEN_MAP_OVERVIEW, (uint8_t)ParamId::PARAM_VOLUME,
    (uint8_t)ParamId::PARAM_PAN,     (uint8_t)ParamId::PARAM_SPEED,
    (uint8_t)ParamId::PARAM_LOOP_START,
    (uint8_t)ParamId::PARAM_LOOP_END,   (uint8_t)ParamId::PARAM_LOOP_XFADE,
    (uint8_t)ParamId::PARAM_LOOP_ENABLE, (uint8_t)ParamId::PARAM_SAMPLE_START,
    (uint8_t)ParamId::PARAM_SAMPLE_END, (uint8_t)ParamId::PARAM_CV_ENABLE};

static const uint8_t kEffectsChildren[] = {
    SCREEN_REVERB,
    (uint8_t)ParamId::PARAM_FX_SEND,
    (uint8_t)ParamId::PARAM_I2S2_FX_SEND,
    (uint8_t)ParamId::PARAM_USB_FX_SEND,
    SCREEN_MAP_OVERVIEW,
    SCREEN_AUTOPAN};

static const uint8_t kReverbChildren[] = {
    (uint8_t)ParamId::PARAM_REVERB_TIME,
    (uint8_t)ParamId::PARAM_REVERB_LEVEL,
    (uint8_t)ParamId::PARAM_REVERB_DAMPING};

static const uint8_t kAutoPanChildren[] = {
    (uint8_t)ParamId::PARAM_PAN_SPEED, (uint8_t)ParamId::PARAM_PAN_MODE};

static const uint8_t kInputsChildren[] = {
    (uint8_t)ParamId::PARAM_INPUT_GAIN, (uint8_t)ParamId::PARAM_I2S2_VOLUME,
    (uint8_t)ParamId::PARAM_USB_VOLUME, SCREEN_CV_MODE, SCREEN_MAP_OVERVIEW};

// Overview first, then the 14 controls in CONTROL_ORDER (P1-4, S1-4,
// CV1-4, E1-2): id = SCREEN_MAP_EDIT_BASE + controlIndex.
static const uint8_t kControlMapChildren[] = {
    SCREEN_MAP_OVERVIEW,
    SCREEN_MAP_EDIT_BASE + 0,  SCREEN_MAP_EDIT_BASE + 1,
    SCREEN_MAP_EDIT_BASE + 2,  SCREEN_MAP_EDIT_BASE + 3,
    SCREEN_MAP_EDIT_BASE + 4,  SCREEN_MAP_EDIT_BASE + 5,
    SCREEN_MAP_EDIT_BASE + 6,  SCREEN_MAP_EDIT_BASE + 7,
    SCREEN_MAP_EDIT_BASE + 8,  SCREEN_MAP_EDIT_BASE + 9,
    SCREEN_MAP_EDIT_BASE + 10, SCREEN_MAP_EDIT_BASE + 11,
    SCREEN_MAP_EDIT_BASE + 12, SCREEN_MAP_EDIT_BASE + 13};

const MenuListDef kMenuLists[] = {
    {SCREEN_ROOT, sizeof(kRootChildren), kRootChildren},
    {SCREEN_PATCH, sizeof(kPatchChildren), kPatchChildren},
    {SCREEN_PLAYERS, sizeof(kPlayersChildren), kPlayersChildren},
    {SCREEN_EFFECTS, sizeof(kEffectsChildren), kEffectsChildren},
    {SCREEN_REVERB, sizeof(kReverbChildren), kReverbChildren},
    {SCREEN_AUTOPAN, sizeof(kAutoPanChildren), kAutoPanChildren},
    {SCREEN_INPUTS, sizeof(kInputsChildren), kInputsChildren},
    {SCREEN_CONTROL_MAP, sizeof(kControlMapChildren), kControlMapChildren},
};
const uint8_t kMenuListCount = sizeof(kMenuLists) / sizeof(kMenuLists[0]);

// ---- screen table ----
// Parameter pages: id == ParamId. Player pages (4-13) carry the player-role
// flag implicitly through the parameter table (paramHasPlayerPage); the flag
// below is only needed on the lists whose ENC1 picks the player.

#define PAGE(id)                                                                \
  {(uint8_t)(id), SCREEN_KIND_PARAM_PAGE, 0, 0, (uint8_t)(id)}
#define LIST(id, rows, flag)                                                    \
  {(uint8_t)(id), SCREEN_KIND_LIST, (flag), (uint8_t)(rows), 0}
#define ACTION(id, flag)                                                        \
  {(uint8_t)(id), SCREEN_KIND_ACTION, (flag), 0, 0}

const MenuScreenDef kMenuScreens[] = {
    // Structural lists.
    LIST(SCREEN_ROOT, 8, 0),
    LIST(SCREEN_PATCH, 2, 0),
    LIST(SCREEN_PLAYERS, 11, SCREEN_FLAG_PLAYER_ROLE),
    LIST(SCREEN_EFFECTS, 6, 0),
    LIST(SCREEN_REVERB, 3, 0),
    LIST(SCREEN_AUTOPAN, 2, 0),
    LIST(SCREEN_INPUTS, 5, 0),
    LIST(SCREEN_CONTROL_MAP, 15, 0),
    // Actions.
    ACTION(SCREEN_PATCH_LOAD, 0),
    ACTION(SCREEN_PATCH_SAVE, 0),
    ACTION(SCREEN_CV_MODE, 0),
    ACTION(SCREEN_MAP_OVERVIEW, 0),
    ACTION(SCREEN_MIDI_CHANNEL, 0),
    ACTION(SCREEN_SAVE_SETTINGS, 0),
    ACTION(SCREEN_SAMPLES, SCREEN_FLAG_PLAYER_ROLE),
    // The 14 control-map editors (one per Seed3 control).
    ACTION(SCREEN_MAP_EDIT_BASE + 0, 0),
    ACTION(SCREEN_MAP_EDIT_BASE + 1, 0),
    ACTION(SCREEN_MAP_EDIT_BASE + 2, 0),
    ACTION(SCREEN_MAP_EDIT_BASE + 3, 0),
    ACTION(SCREEN_MAP_EDIT_BASE + 4, 0),
    ACTION(SCREEN_MAP_EDIT_BASE + 5, 0),
    ACTION(SCREEN_MAP_EDIT_BASE + 6, 0),
    ACTION(SCREEN_MAP_EDIT_BASE + 7, 0),
    ACTION(SCREEN_MAP_EDIT_BASE + 8, 0),
    ACTION(SCREEN_MAP_EDIT_BASE + 9, 0),
    ACTION(SCREEN_MAP_EDIT_BASE + 10, 0),
    ACTION(SCREEN_MAP_EDIT_BASE + 11, 0),
    ACTION(SCREEN_MAP_EDIT_BASE + 12, 0),
    ACTION(SCREEN_MAP_EDIT_BASE + 13, 0),
    // Player parameter pages (ENC1 picks the player via the table flags).
    PAGE(ParamId::PARAM_VOLUME),
    PAGE(ParamId::PARAM_PAN),
    PAGE(ParamId::PARAM_SPEED),
    PAGE(ParamId::PARAM_LOOP_START),
    PAGE(ParamId::PARAM_LOOP_END),
    PAGE(ParamId::PARAM_LOOP_XFADE),
    PAGE(ParamId::PARAM_LOOP_ENABLE),
    PAGE(ParamId::PARAM_SAMPLE_START),
    PAGE(ParamId::PARAM_SAMPLE_END),
    PAGE(ParamId::PARAM_CV_ENABLE),
    // Global parameter pages.
    PAGE(ParamId::PARAM_REVERB_TIME),
    PAGE(ParamId::PARAM_REVERB_LEVEL),
    PAGE(ParamId::PARAM_REVERB_DAMPING),
    PAGE(ParamId::PARAM_FX_SEND),
    PAGE(ParamId::PARAM_INPUT_GAIN),
    PAGE(ParamId::PARAM_I2S2_VOLUME),
    PAGE(ParamId::PARAM_I2S2_FX_SEND),
    PAGE(ParamId::PARAM_USB_VOLUME),
    PAGE(ParamId::PARAM_USB_FX_SEND),
    PAGE(ParamId::PARAM_PAN_SPEED),
    PAGE(ParamId::PARAM_PAN_MODE),
};
const uint8_t kMenuScreenCount =
    sizeof(kMenuScreens) / sizeof(kMenuScreens[0]);

const MenuScreenDef *menuScreenDef(uint8_t id) {
  for (uint8_t i = 0; i < kMenuScreenCount; i++)
    if (kMenuScreens[i].id == id)
      return &kMenuScreens[i];
  return nullptr;
}

const MenuListDef *menuListFor(uint8_t screenId) {
  for (uint8_t i = 0; i < kMenuListCount; i++)
    if (kMenuLists[i].screenId == screenId)
      return &kMenuLists[i];
  return nullptr;
}

uint8_t menuListChild(uint8_t screenId, uint8_t row) {
  const MenuListDef *list = menuListFor(screenId);
  if (!list || row >= list->rowCount)
    return 0;
  return list->children[row];
}

} // namespace ui
} // namespace nsg