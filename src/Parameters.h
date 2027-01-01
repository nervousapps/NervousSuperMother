#ifndef PARAMETERS_H
#define PARAMETERS_H

// ============================================================
// PARAMETERS — one row per user-controllable value.
//
// A Parameter is a value with exactly one owner, one range and one
// formatting, reachable from three places:
//   - menu pages (page ids == ParamId values, src/ui/MenuTree.h)
//   - hardware controls, via the persisted control map (ControlMap.h)
//   - patches (loadPlayerPatchSamples)
//
// This header is PURE: no Arduino/Audio/LCDML/EEPROM includes. The table and
// all conversions live in ParametersFormat.cpp (host-compilable); the audio /
// settings wiring lives in Parameters.cpp (target only).
//
// Normalized values are always 0..1 across the parameter's real range.
// The encoder domain is the integer range the menu page programs on the
// encoder (e.g. volume 0..100, reverb time 100..5000 ms); conversions between
// normalized and encoder values are linear and shared by every caller.
// ============================================================

#include <stdint.h>

// Ids are FROZEN: the persisted control map (QSPI, ControlMap.h) stores them.
// Menu page ids (src/ui/MenuTree.h) use the same numbers by design.
enum ParamId : uint8_t {
  PARAM_NONE = 0,
  PARAM_PLAY = 1,
  PARAM_STOP = 2,
  PARAM_VOLUME = 4,
  PARAM_PAN = 5,
  PARAM_SPEED = 6,
  PARAM_LOOP_START = 7,
  PARAM_LOOP_END = 8,
  PARAM_LOOP_XFADE = 9,
  PARAM_LOOP_ENABLE = 10,
  PARAM_SAMPLE_START = 11,
  PARAM_SAMPLE_END = 12,
  PARAM_CV_ENABLE = 13,
  PARAM_REVERB_TIME = 16,
  PARAM_REVERB_LEVEL = 17,
  PARAM_REVERB_DAMPING = 18,
  PARAM_FX_SEND = 19,
  PARAM_INPUT_GAIN = 20,
  PARAM_I2S2_VOLUME = 21,
  PARAM_I2S2_FX_SEND = 22,
  PARAM_USB_VOLUME = 23,
  PARAM_USB_FX_SEND = 24,
  // Auto-pan (ids 146-148; the submenu 146 + its two pages live in
  // src/ui/MenuTree.h). Fresh ids: the frozen numbering ends at 144 and the
  // classic globals at 24, so the animation parameters start past 145.
  PARAM_PAN_SPEED = 147,
  PARAM_PAN_MODE = 148,
};

enum ParamFlags : uint8_t {
  PARAM_PLAYER_PAGE = 1 << 0, // page has a player selector; notify passes the player
  PARAM_MAP_PLAYER = 1 << 1,  // control-map target carries a player index
  PARAM_PERSIST = 1 << 2,     // settings.save() immediately after write
  PARAM_CENTER_BAR = 1 << 3,  // center-origin (pan) bar
  PARAM_BOOLEAN = 1 << 4,     // ON/OFF semantics
  PARAM_CLIP_ONLY = 1 << 5,   // valid only for clip players 0-3
};

struct ParamDef {
  ParamId id;
  const char *label3; // 3-char label for the control-map overview
  const char *name;   // full name for the control-map editor list
  const char *title;  // page title (player pages append " P<n>")
  int encoderMin;
  int encoderMax;
  uint8_t flags;
  float (*read)(uint8_t player);                   // normalized 0..1
  void (*write)(uint8_t player, float normalized); // audio + settings
  void (*format)(float normalized, char *buf, uint8_t size);
};

static const uint8_t PARAM_COUNT = 24;
extern const ParamDef kParams[PARAM_COUNT];

// Lookup (nullptr for ids with no row)
const ParamDef *paramDef(ParamId id);

// Page predicates, derived from the table (replace the hand-maintained id
// ranges that used to live in MenuCallbacks.cpp)
inline bool paramHasPlayerPage(uint8_t id) {
  const ParamDef *def = paramDef((ParamId)id);
  return def && (def->flags & PARAM_PLAYER_PAGE);
}
inline bool paramIsClipOnly(uint8_t id) {
  const ParamDef *def = paramDef((ParamId)id);
  return def && (def->flags & PARAM_CLIP_ONLY);
}

// Normalized <-> encoder-domain conversions (pure, linear, shared)
float paramNormalizedFromEncoder(ParamId id, long encoderValue);
long paramEncoderFromNormalized(ParamId id, float normalized);

// Value application (wiring lives in Parameters.cpp)
float paramRead(ParamId id, uint8_t player);
void paramApply(ParamId id, uint8_t player, float normalized);
void paramFormat(ParamId id, float normalized, char *buf, uint8_t size);

// THE player -> clip resolver (players 0-3 only; nullptr for SD players 4-7).
// Every caller uses this one; there is no fallback-to-player-0 variant.
namespace nsg {
namespace audio {
class AudioPlayClip;
}
} // namespace nsg
nsg::audio::AudioPlayClip *clipForPlayer(uint8_t player);

// ---- per-player parameter pages ----
// Menu structure: Players -> the 10 parameter pages directly (one level, no
// P1..P8 submenus). The player parameter page ids are the ParamIds
// 4-13 (PARAM_VOLUME..PARAM_CV_ENABLE); the effects/inputs pages keep their
// classic ids 16-24. Structural entries (lists, submenus) carry fresh ids
// >= 150 in src/ui/MenuTree.h; the old LCDML ids (P1..P8, the hidden
// per-player pages 65-144) are dead — only the parameter-page ids are
// frozen (the persisted control map + patches reference those).
inline bool isPlayerParamPage(uint8_t pageId) {
  return pageId >= PARAM_VOLUME && pageId <= PARAM_CV_ENABLE;
}

// The parameter a page displays: page ids ARE ParamIds by design (the
// persisted control map and the menu tree share the numbering).
inline ParamId paramIdForPage(uint8_t pageId) {
  return (ParamId)pageId;
}

// The player a page is bound to, or -1 when the page follows the selected
// player. No page is bound to a fixed player anymore: ENC1 selects the player
// (UiContext, same control as the Samples menu) and every page edits it.
inline int playerForPage(uint8_t pageId) {
  (void)pageId;
  return -1;
}

// A (target, player) assignment — same field layout as ControlMapEntry.
struct ParamTarget {
  uint8_t target;
  int8_t player;
};

// Page slider maps: the 10 sliders while a mapping page is open.
enum PageMapKind : uint8_t {
  PAGE_MAP_NONE = 0,
  PAGE_MAP_PER_PLAYER,  // S1-8 = param for P1-P8, S9-10 none
  PAGE_MAP_PAIRS,       // S1-2 = a/b for P1, S3-4 = a/b for P2, ... (4 players)
  PAGE_MAP_SEQUENCE,    // S1 = a, S2 = b, S3 = c, S4 = d (globals)
  PAGE_MAP_BOOL_SPREAD, // S1-8 = boolean param for P1-P8
  PAGE_MAP_SINGLE,      // S1 = param, rest none
};

struct PageMapDef {
  uint8_t pageId; // menu page id (== ParamId for parameter pages)
  PageMapKind kind;
  ParamId a;
  ParamId b;
  ParamId c;
  ParamId d;
  uint8_t players; // PER_PLAYER / PAIRS: how many players the map spans
};

extern const PageMapDef kPageMaps[];
extern const uint8_t kPageMapCount;

// Fill the 10 slider targets for a page. Returns false when the page has no
// slider map (sliders then follow the user control map).
bool paramPageSliderMap(uint8_t pageId, ParamTarget out[10]);

// ---- per-parameter wiring (defined in Parameters.cpp, target only) ----
float readVolume(uint8_t player);
void writeVolume(uint8_t player, float normalized);
float readPan(uint8_t player);
void writePan(uint8_t player, float normalized);
float readSpeed(uint8_t player);
void writeSpeed(uint8_t player, float normalized);
float readLoopStart(uint8_t player);
void writeLoopStart(uint8_t player, float normalized);
float readLoopEnd(uint8_t player);
void writeLoopEnd(uint8_t player, float normalized);
float readLoopXFade(uint8_t player);
void writeLoopXFade(uint8_t player, float normalized);
float readLoopEnable(uint8_t player);
void writeLoopEnable(uint8_t player, float normalized);
float readSampleStart(uint8_t player);
void writeSampleStart(uint8_t player, float normalized);
float readSampleEnd(uint8_t player);
void writeSampleEnd(uint8_t player, float normalized);
float readCvEnable(uint8_t player);
void writeCvEnable(uint8_t player, float normalized);
float readReverbTime(uint8_t player);
void writeReverbTime(uint8_t player, float normalized);
float readReverbLevel(uint8_t player);
void writeReverbLevel(uint8_t player, float normalized);
float readReverbDamping(uint8_t player);
void writeReverbDamping(uint8_t player, float normalized);
float readFxSend(uint8_t player);
void writeFxSend(uint8_t player, float normalized);
float readInputGain(uint8_t player);
void writeInputGain(uint8_t player, float normalized);
float readI2s2Volume(uint8_t player);
void writeI2s2Volume(uint8_t player, float normalized);
float readI2s2FxSend(uint8_t player);
void writeI2s2FxSend(uint8_t player, float normalized);
float readUsbVolume(uint8_t player);
void writeUsbVolume(uint8_t player, float normalized);
float readUsbFxSend(uint8_t player);
void writeUsbFxSend(uint8_t player, float normalized);
float readPanSpeed(uint8_t player);
void writePanSpeed(uint8_t player, float normalized);
float readPanMode(uint8_t player);
void writePanMode(uint8_t player, float normalized);

// ---- shared pure formatters (defined in ParametersFormat.cpp) ----
void formatPercent(float normalized, char *buf, uint8_t size);
void formatOnOff(float normalized, char *buf, uint8_t size);
void formatSpeed(float normalized, char *buf, uint8_t size);
void formatSeconds(float normalized, char *buf, uint8_t size);
void formatGain(float normalized, char *buf, uint8_t size);
void formatLevel2(float normalized, char *buf, uint8_t size);
void formatPanSpeed(float normalized, char *buf, uint8_t size);
void formatPanMode(float normalized, char *buf, uint8_t size);

// Effect ranges (single definition for the whole firmware)
#define PARAM_REVERB_TIME_MIN 0.1f
#define PARAM_REVERB_TIME_MAX 5.0f
#define PARAM_LEVEL_MAX 2.0f
#define PARAM_INPUT_GAIN_MAX 5.0f
#define PARAM_SPEED_MAX 5.0f
// Auto-pan rate: full left-right sweep cycles per second (PanAnimator.h)
#define PARAM_PAN_SPEED_MAX 10.0f

#endif // PARAMETERS_H
