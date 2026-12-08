#ifndef CONTROL_MAP_H
#define CONTROL_MAP_H

// ============================================================
// CONTROL MAP — persisted hardware-control -> parameter mapping
//
// Every hardware control (15 mux channels, 3 switches, 2 triggers,
// 4 CVs = 24 entries) is assigned a target parameter (menu function
// id) plus an optional player. The map lives in its own EEPROM block
// (AppSettings keeps address 0) and is applied live on every event.
//
// While a menu page with a slider map is open, SLIDE1-10 follow the
// page map; all other controls always follow the user map.
// ============================================================

#include <Arduino.h>
#include <Audio.h>
#include <EEPROM.h>
#include <LiquidCrystal.h>

#include "AppState.h"
#include "BankManager.h"
#include "Settings.h"
#include "SharedTypes.h"
#include "custom-objects/play_clip.h"
#include "menu/MenuInit.h"

// Effect ranges (guarded: EffectsProcessor.h / MenuCallbacks.cpp define
// the same macros in their own translation units)
#ifndef REVERB_TIME_MIN
#define REVERB_TIME_MIN 0.1f
#endif
#ifndef REVERB_TIME_MAX
#define REVERB_TIME_MAX 5.0f
#endif
#ifndef LEVEL_MAX
#define LEVEL_MAX 2.0f
#endif
#ifndef INPUT_GAIN_MAX
#define INPUT_GAIN_MAX 5.0f
#endif

// ============================================================
// EEPROM PERSISTENCE — separate block from AppSettings (addr 0)
// ============================================================

#define EEPROM_CONTROL_MAP_ADDR 512
#define CONTROL_MAP_MAGIC 0x4E4D // "NM"
#define CONTROL_MAP_VERSION 1

// AppSettings must not grow into the control map block
static_assert(sizeof(AppSettings) <= EEPROM_CONTROL_MAP_ADDR,
              "AppSettings overlaps the control map EEPROM block");

// ============================================================
// CONTROL INVENTORY (24 entries)
//
// Control index layout:
//   0..14  = mux channels 0..14 (SLIDE1-8 = {0,1,2,3,8,9,10,11},
//            SLIDE9 = 4, SLIDE10 = 5, POT1-5 = {6,7,12,13,14})
//   15..17 = switches SW1-SW3 (reader indices 0-2)
//   18..19 = triggers TRIG1-2
//   20..23 = CV1-CV4
// ============================================================

#define NB_CONTROLS 24
#define NB_MUX_CHANNELS 15
#define NB_SWITCHES 3
#define NB_TRIGGERS 2
#define NB_CVS 4

// Target ids: 0 = none, 1 = action play, 2 = action stop/clear,
// 4-13 = player-scoped params, 16-24 = global params (menu ids, do not renumber)
#define TARGET_NONE 0
#define TARGET_PLAY 1
#define TARGET_STOP 2

struct ControlMapEntry {
  uint8_t target; // menu function id / action id, 0 = none
  int8_t player;  // 0-7, -1 = n/a (global targets)
};

struct ControlMap {
  uint16_t magic;
  uint8_t version;
  ControlMapEntry controls[NB_CONTROLS];
};

inline ControlMap &controlMap() {
  static ControlMap map;
  return map;
}

// Mux channel of slider s (SLIDE1-10 -> channel)
static const uint8_t SLIDER_MUX_CHANNEL[10] = {0, 1, 2, 3, 8, 9, 10, 11, 4, 5};
// Mux channels of POT1-5
static const uint8_t POT_MUX_CHANNEL[5] = {6, 7, 12, 13, 14};

// Display order of the 24 controls in the customization submenu
// (S1-S10, P1-P5, SW1-3, T1-2, CV1-4) -> control index
static const uint8_t CONTROL_ORDER[NB_CONTROLS] = {0,  1,  2,  3,  8,  9,  10, 11, 4,  5,  6,  7,
                                                   12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23};

inline int sliderIndexForChannel(uint8_t ch) {
  for (int s = 0; s < 10; s++)
    if (SLIDER_MUX_CHANNEL[s] == ch)
      return s;
  return -1;
}

inline int potIndexForChannel(uint8_t ch) {
  for (int p = 0; p < 5; p++)
    if (POT_MUX_CHANNEL[p] == ch)
      return p;
  return -1;
}

// ============================================================
// TARGET HELPERS
// ============================================================

inline bool targetIsAction(uint8_t t) {
  return t == TARGET_PLAY || t == TARGET_STOP;
}
inline bool targetIsBoolean(uint8_t t) {
  return t == 10 || t == 13;
}
inline bool targetIsPlayerScoped(uint8_t t) {
  return t >= 1 && t <= 13;
}

// 3-char labels for display
inline const char *paramLabel3(uint8_t target) {
  switch (target) {
  case 1:
    return "PLY";
  case 2:
    return "STP";
  case 4:
    return "VOL";
  case 5:
    return "PAN";
  case 6:
    return "SPD";
  case 7:
    return "LST";
  case 8:
    return "LND";
  case 9:
    return "XFD";
  case 10:
    return "LOP";
  case 11:
    return "STA";
  case 12:
    return "END";
  case 13:
    return "CVE";
  case 16:
    return "TIM";
  case 17:
    return "LVL";
  case 18:
    return "DMP";
  case 19:
    return "SND";
  case 20:
    return "ING";
  case 21:
    return "I2S";
  case 22:
    return "I2S";
  case 23:
    return "USB";
  case 24:
    return "USB";
  default:
    return "---";
  }
}

// Short control name: S1-S10, P1-P5, SW1-3, T1-2, CV1-4 (buf >= 4 bytes)
inline void controlLabel(uint8_t controlIndex, char *buf) {
  if (controlIndex < NB_MUX_CHANNELS) {
    int s = sliderIndexForChannel(controlIndex);
    if (s >= 0) {
      buf[0] = 'S';
      buf[1] = (char)('1' + s);
      buf[2] = '\0';
      return;
    }
    int p = potIndexForChannel(controlIndex);
    buf[0] = 'P';
    buf[1] = (char)('1' + p);
    buf[2] = '\0';
    return;
  }
  if (controlIndex < NB_MUX_CHANNELS + NB_SWITCHES) {
    buf[0] = 'S';
    buf[1] = 'W';
    buf[2] = (char)('1' + controlIndex - NB_MUX_CHANNELS);
    buf[3] = '\0';
    return;
  }
  if (controlIndex < NB_MUX_CHANNELS + NB_SWITCHES + NB_TRIGGERS) {
    buf[0] = 'T';
    buf[1] = (char)('1' + controlIndex - NB_MUX_CHANNELS - NB_SWITCHES);
    buf[2] = '\0';
    return;
  }
  buf[0] = 'C';
  buf[1] = 'V';
  buf[2] = (char)('1' + controlIndex - NB_MUX_CHANNELS - NB_SWITCHES - NB_TRIGGERS);
  buf[3] = '\0';
}

// Selectable targets in the customization menu: none, actions, params
#define CONTROL_TARGET_COUNT 22
static const uint8_t CONTROL_TARGET_LIST[CONTROL_TARGET_COUNT] = {
  0, 1, 2, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 16, 17, 18, 19, 20, 21, 22, 23, 24};

// Which targets can actually be mapped to a control (dispatchers ignore the
// rest): sliders/pots = continuous + boolean params (no actions);
// switches/triggers = none + actions + boolean params; CVs = everything.
inline bool targetValidForControl(uint8_t controlIndex, uint8_t target) {
  if (controlIndex < NB_MUX_CHANNELS)
    return !targetIsAction(target);
  if (controlIndex < NB_MUX_CHANNELS + NB_SWITCHES + NB_TRIGGERS)
    return target == TARGET_NONE || targetIsAction(target) || targetIsBoolean(target);
  return true;
}

// Full parameter names for the mapping list (fits the 17-char text area)
inline const char *paramName(uint8_t target) {
  switch (target) {
  case 0:
    return "none";
  case 1:
    return "play";
  case 2:
    return "stop";
  case 4:
    return "volume";
  case 5:
    return "pan";
  case 6:
    return "speed";
  case 7:
    return "loop start";
  case 8:
    return "loop end";
  case 9:
    return "loop xfade";
  case 10:
    return "loop enable";
  case 11:
    return "sample start";
  case 12:
    return "sample end";
  case 13:
    return "cv enable";
  case 16:
    return "reverb time";
  case 17:
    return "reverb level";
  case 18:
    return "reverb damping";
  case 19:
    return "fx send";
  case 20:
    return "input gain";
  case 21:
    return "i2s2 volume";
  case 22:
    return "i2s2 fx send";
  case 23:
    return "usb volume";
  case 24:
    return "usb fx send";
  default:
    return "---";
  }
}

// ============================================================
// DEFAULTS (fresh EEPROM) = previous hardcoded behavior + locked decisions
// ============================================================

inline void defaultsControlMap(ControlMap &m) {
  m.magic = CONTROL_MAP_MAGIC;
  m.version = CONTROL_MAP_VERSION;
  for (int i = 0; i < NB_CONTROLS; i++)
    m.controls[i] = {TARGET_NONE, -1};

  // SLIDE1-4 -> P1: STA, END, SPD, LST ; SLIDE5-8 -> P2 (mux ch 8-11)
  m.controls[0] = {11, 0};
  m.controls[1] = {12, 0};
  m.controls[2] = {6, 0};
  m.controls[3] = {7, 0};
  m.controls[8] = {11, 1};
  m.controls[9] = {12, 1};
  m.controls[10] = {6, 1};
  m.controls[11] = {7, 1};
  // SLIDE9 (ch 4) = reverb damping, SLIDE10 (ch 5) = reverb time
  m.controls[4] = {18, -1};
  m.controls[5] = {16, -1};
  // POT1 = none, POT2 = USB FX send, POT3 = I2S2 FX send,
  // POT4 = player->FX send, POT5 = reverb level
  m.controls[6] = {TARGET_NONE, -1};
  m.controls[7] = {24, -1};
  m.controls[12] = {22, -1};
  m.controls[13] = {19, -1};
  m.controls[14] = {17, -1};
  // TRIG1 -> play P1 (rising edge = stop), TRIG2 -> play P5
  m.controls[18] = {TARGET_PLAY, 0};
  m.controls[19] = {TARGET_PLAY, 4};
  // CV1-4 -> speed P1-P4
  m.controls[20] = {6, 0};
  m.controls[21] = {6, 1};
  m.controls[22] = {6, 2};
  m.controls[23] = {6, 3};
}

inline void loadControlMap() {
  ControlMap &m = controlMap();
  EEPROM.get(EEPROM_CONTROL_MAP_ADDR, m);
  if (m.magic != CONTROL_MAP_MAGIC || m.version != CONTROL_MAP_VERSION) {
    defaultsControlMap(m);
    EEPROM.put(EEPROM_CONTROL_MAP_ADDR, m);
  }
}

inline void saveControlMap() {
  EEPROM.put(EEPROM_CONTROL_MAP_ADDR, controlMap());
}

// ============================================================
// PAGE SLIDER MAPS — a mapping page overrides all 10 sliders while open
// ============================================================

inline const ControlMapEntry *pageSliderMapFor(uint8_t functionId) {
  // Player pages: S1-8 = param for P1-P8, S9-10 none
  static const ControlMapEntry mapVol[10] = {{4, 0}, {4, 1}, {4, 2}, {4, 3},  {4, 4},
                                             {4, 5}, {4, 6}, {4, 7}, {0, -1}, {0, -1}};
  static const ControlMapEntry mapPan[10] = {{5, 0}, {5, 1}, {5, 2}, {5, 3},  {5, 4},
                                             {5, 5}, {5, 6}, {5, 7}, {0, -1}, {0, -1}};
  static const ControlMapEntry mapSpd[10] = {{6, 0}, {6, 1}, {6, 2}, {6, 3},  {6, 4},
                                             {6, 5}, {6, 6}, {6, 7}, {0, -1}, {0, -1}};
  // Loop start/end pages: pairs of LST/LND for P1-P4
  static const ControlMapEntry mapLoopSE[10] = {{7, 0}, {8, 0}, {7, 1}, {8, 1},  {7, 2},
                                                {8, 2}, {7, 3}, {8, 3}, {0, -1}, {0, -1}};
  // Crossfade / loop-enabled: P1-P4 on S1-4
  static const ControlMapEntry mapXfd[10] = {{9, 0},  {9, 1},  {9, 2},  {9, 3},  {0, -1},
                                             {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}};
  static const ControlMapEntry mapLop[10] = {{10, 0}, {10, 1}, {10, 2}, {10, 3}, {0, -1},
                                             {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}};
  // Sample start/end pages: pairs of STA/END for P1-P4
  static const ControlMapEntry mapStaEnd[10] = {{11, 0}, {12, 0}, {11, 1}, {12, 1}, {11, 2},
                                                {12, 2}, {11, 3}, {12, 3}, {0, -1}, {0, -1}};
  static const ControlMapEntry mapCve[10] = {{13, 0}, {13, 1}, {13, 2}, {13, 3}, {13, 4},
                                             {13, 5}, {13, 6}, {13, 7}, {0, -1}, {0, -1}};
  // Reverb pages: S1=TIM S2=LVL S3=DMP S4=SND
  static const ControlMapEntry mapReverb[10] = {{16, -1}, {17, -1}, {18, -1}, {19, -1}, {0, -1},
                                                {0, -1},  {0, -1},  {0, -1},  {0, -1},  {0, -1}};
  // Input pages
  static const ControlMapEntry mapInGain[10] = {{20, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1},
                                                {0, -1},  {0, -1}, {0, -1}, {0, -1}, {0, -1}};
  static const ControlMapEntry mapI2sVol[10] = {{21, -1}, {22, -1}, {20, -1}, {0, -1}, {0, -1},
                                                {0, -1},  {0, -1},  {0, -1},  {0, -1}, {0, -1}};
  static const ControlMapEntry mapI2sSend[10] = {{22, -1}, {21, -1}, {0, -1}, {0, -1}, {0, -1},
                                                 {0, -1},  {0, -1},  {0, -1}, {0, -1}, {0, -1}};
  static const ControlMapEntry mapUsbVol[10] = {{23, -1}, {24, -1}, {0, -1}, {0, -1}, {0, -1},
                                                {0, -1},  {0, -1},  {0, -1}, {0, -1}, {0, -1}};
  static const ControlMapEntry mapUsbSend[10] = {{24, -1}, {23, -1}, {0, -1}, {0, -1}, {0, -1},
                                                 {0, -1},  {0, -1},  {0, -1}, {0, -1}, {0, -1}};
  switch (functionId) {
  case 4:
    return mapVol;
  case 5:
    return mapPan;
  case 6:
    return mapSpd;
  case 7:
  case 8:
    return mapLoopSE;
  case 9:
    return mapXfd;
  case 10:
    return mapLop;
  case 11:
  case 12:
    return mapStaEnd;
  case 13:
    return mapCve;
  case 16:
  case 17:
  case 18:
  case 19:
    return mapReverb;
  case 20:
    return mapInGain;
  case 21:
    return mapI2sVol;
  case 22:
    return mapI2sSend;
  case 23:
    return mapUsbVol;
  case 24:
    return mapUsbSend;
  default:
    return nullptr;
  }
}

// Effective entry for slider s: page map while a mapping page is open,
// otherwise the user map
inline ControlMapEntry activeSliderEntry(uint8_t sliderIdx) {
  if (appState().menuActive && appState().activePageFunction != 0) {
    const ControlMapEntry *pm = pageSliderMapFor(appState().activePageFunction);
    if (pm)
      return pm[sliderIdx];
  }
  return controlMap().controls[SLIDER_MUX_CHANNEL[sliderIdx]];
}

// Effective entry for mux channel ch (page map applies to sliders only)
inline ControlMapEntry activeMuxEntry(uint8_t ch) {
  int s = sliderIndexForChannel(ch);
  if (s >= 0)
    return activeSliderEntry(s);
  return controlMap().controls[ch];
}

// ============================================================
// PARAMETER APPLICATION — core of the former slide1_* handlers
// ============================================================

extern LiquidCrystal lcd;
extern AudioAmplifier *amplifiers;
extern AudioPlaySdWav *playsdwavs;
extern AudioPlayClip playclip1;
extern AudioPlayClip playclip2;
extern AudioPlayClip playclip3;
extern AudioPlayClip playclip4;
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

// Clip players 0-3 only; players 4-7 stream from SD (no clip params)
inline AudioPlayClip *clipForPlayer(int player) {
  switch (player) {
  case 0:
    return &playclip1;
  case 1:
    return &playclip2;
  case 2:
    return &playclip3;
  case 3:
    return &playclip4;
  default:
    return nullptr;
  }
}

inline int mapPlayerOf(ControlMapEntry e) {
  return (e.player >= 0) ? e.player : (int)appState().playerIndex;
}

// Apply a parameter target. normalized = 0..1 (mux: value/127, CV: value/1023).
inline void applyMenuParameter(uint8_t functionId, int player, float normalized) {
  if (player < 0)
    player = (int)appState().playerIndex;
  if (player > 7)
    player = 7;
  normalized = constrain(normalized, 0.0f, 1.0f);
  char displayValue[6];

  switch (functionId) {
  case 4: { // Volume 0-100%
    int v = constrain((int)(normalized * 100.0f), 0, 100);
    settings.setPlayerVolume(player, (float)v);
    amplifiers[player].gain(v / 10.0f);
    snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)v);
    notifyHardwareParameter(4, "VOL", displayValue, v, player);
    break;
  }
  case 5: { // Pan 0-1
    applyPan(player, normalized);
    settings.setPlayerPan(player, normalized);
    snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(normalized * 100));
    notifyHardwareParameter(5, "PAN", displayValue, (long)(normalized * 100), player);
    break;
  }
  case 6: { // Speed 0-5x (P5-8 share speedMin2, no per-clip effect)
    float speed = normalized * 5.0f;
    if (player < 4) {
      settings.setSpeedMin1(speed);
      AudioPlayClip *clip = clipForPlayer(player);
      if (clip)
        clip->setSpeed(speed);
    } else {
      settings.setSpeedMin2(speed);
    }
    snprintf(displayValue, sizeof(displayValue), "%.1f", speed);
    notifyHardwareParameter(6, "SPD", displayValue, (long)(speed * 100), player);
    break;
  }
  case 7: { // Loop start
    AudioPlayClip *clip = clipForPlayer(player);
    if (!clip)
      break;
    clip->setLoopStartPoint(normalized);
    snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(normalized * 100));
    notifyHardwareParameter(7, "LST", displayValue, (long)(normalized * 100), player);
    break;
  }
  case 8: { // Loop end
    AudioPlayClip *clip = clipForPlayer(player);
    if (!clip)
      break;
    clip->setLoopEndPoint(normalized);
    snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(normalized * 100));
    notifyHardwareParameter(8, "LND", displayValue, (long)(normalized * 100), player);
    break;
  }
  case 9: { // Loop crossfade
    AudioPlayClip *clip = clipForPlayer(player);
    if (!clip)
      break;
    clip->setLoopCrossFade(normalized);
    snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(normalized * 100));
    notifyHardwareParameter(9, "XFD", displayValue, (long)(normalized * 100), player);
    break;
  }
  case 10: { // Loop enabled
    AudioPlayClip *clip = clipForPlayer(player);
    if (!clip)
      break;
    bool enabled = normalized >= 0.5f;
    clip->loop(enabled);
    snprintf(displayValue, sizeof(displayValue), "%s", enabled ? "ON" : "OFF");
    notifyHardwareParameter(10, "LOP", displayValue, enabled ? 1 : 0, player);
    break;
  }
  case 11: { // Sample start
    AudioPlayClip *clip = clipForPlayer(player);
    if (!clip)
      break;
    clip->setStartPoint(normalized);
    snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(normalized * 100));
    notifyHardwareParameter(11, "STA", displayValue, (long)(normalized * 100), player);
    break;
  }
  case 12: { // Sample end
    AudioPlayClip *clip = clipForPlayer(player);
    if (!clip)
      break;
    clip->setEndPoint(normalized);
    snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(normalized * 100));
    notifyHardwareParameter(12, "END", displayValue, (long)(normalized * 100), player);
    break;
  }
  case 13: { // CV enabled
    bool enabled = normalized >= 0.5f;
    settings.setPlayerCvEnabled(player, enabled);
    snprintf(displayValue, sizeof(displayValue), "%s", enabled ? "ON" : "OFF");
    notifyHardwareParameter(13, "CVE", displayValue, enabled ? 1 : 0, player);
    break;
  }
  case 16: { // Reverb time 0.1-5 s
    float reverbTime = constrain(normalized * REVERB_TIME_MAX, REVERB_TIME_MIN, REVERB_TIME_MAX);
    applyReverbTime(reverbTime);
    snprintf(displayValue, sizeof(displayValue), "%.1fs", reverbTime);
    notifyHardwareParameter(16, "TIM", displayValue, (long)(reverbTime * 1000.0f));
    settings.save();
    break;
  }
  case 17: { // Reverb level 0-2
    float level = normalized * LEVEL_MAX;
    applyReverbLevel(level);
    snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(level * 100.0f));
    notifyHardwareParameter(17, "LVL", displayValue, (long)(level * 255.0f));
    settings.save();
    break;
  }
  case 18: { // Reverb damping 0-1
    applyReverbDamping(normalized);
    snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(normalized * 100.0f));
    notifyHardwareParameter(18, "DMP", displayValue, (long)(normalized * 255.0f));
    settings.save();
    break;
  }
  case 19: { // Player -> FX send 0-1
    applySend(normalized);
    snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(normalized * 100.0f));
    notifyHardwareParameter(19, "SND", displayValue, (long)(normalized * 255.0f), player);
    break;
  }
  case 20: { // Input gain 0-5
    float gain = normalized * INPUT_GAIN_MAX;
    applyInputGain(gain);
    snprintf(displayValue, sizeof(displayValue), "%.1f", gain);
    notifyHardwareParameter(20, "ING", displayValue, (long)(gain * 100.0f));
    settings.save();
    break;
  }
  case 21: { // I2S2 volume (dry) 0-2
    float volume = constrain(normalized * LEVEL_MAX * 2.0f, 0.0f, LEVEL_MAX * 2.0f);
    applyI2s2Volume(volume);
    snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(volume * 100.0f));
    notifyHardwareParameter(21, "I2S", displayValue, (long)(volume * 255.0f));
    settings.save();
    break;
  }
  case 22: { // I2S2 FX send 0-1
    applyI2s2FxSend(normalized * LEVEL_MAX);
    snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(normalized * 100.0f));
    notifyHardwareParameter(22, "I2S", displayValue, (long)(normalized * 255.0f));
    settings.save();
    break;
  }
  case 23: { // USB volume (dry) 0-2
    float volume = constrain(normalized * LEVEL_MAX * 2.0f, 0.0f, LEVEL_MAX * 2.0f);
    applyUsbVolume(volume);
    snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(volume * 100.0f));
    notifyHardwareParameter(23, "USB", displayValue, (long)(volume * 255.0f));
    settings.save();
    break;
  }
  case 24: { // USB FX send 0-1
    applyUsbFxSend(normalized * LEVEL_MAX);
    snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(normalized * 100.0f));
    notifyHardwareParameter(24, "USB", displayValue, (long)(normalized * 255.0f));
    settings.save();
    break;
  }
  default:
    break;
  }
}

// ============================================================
// ACTIONS (play / stop) for trigger, switch and CV mappings
// ============================================================

inline void controlActionPlay(int player) {
  if (player < 0)
    player = (int)appState().playerIndex;
  if (player < 4) {
    AudioPlayClip *clip = clipForPlayer(player);
    if (clip)
      clip->play();
  } else if (banks().editableBank[player][0] != '\0') {
    playsdwavs[player - 4].play(banks().editableBank[player]);
  }
  if (!appState().menuActive) {
    lcd.setCursor(17, 0);
    lcd.print("!");
  }
}

inline void controlActionStop(int player) {
  if (player < 0)
    player = (int)appState().playerIndex;
  if (player < 4) {
    AudioPlayClip *clip = clipForPlayer(player);
    if (clip)
      clip->stop();
  } else {
    playsdwavs[player - 4].stop();
  }
  if (!appState().menuActive) {
    lcd.setCursor(17, 0);
    lcd.print(" ");
  }
}

// ============================================================
// DISPATCHERS — registered once, read the active map at call time
// ============================================================

// Mux channels (sliders + pots). Actions are ignored on sliders/pots.
inline void muxDispatch(byte ch, unsigned int value, int diffToPrevious) {
  (void)diffToPrevious;
  ControlMapEntry e = activeMuxEntry(ch);
  if (e.target == TARGET_NONE || targetIsAction(e.target))
    return;
  applyMenuParameter(e.target, mapPlayerOf(e), value / 127.0f);
}

// Switches: boolean targets get the state, actions fire on rising edge
inline void switchDispatch(byte i, bool state) {
  ControlMapEntry e = controlMap().controls[NB_MUX_CHANNELS + i];
  if (e.target == TARGET_NONE)
    return;
  int player = mapPlayerOf(e);
  if (targetIsBoolean(e.target)) {
    applyMenuParameter(e.target, player, state ? 1.0f : 0.0f);
    return;
  }
  if (targetIsAction(e.target) && state) {
    if (e.target == TARGET_PLAY)
      controlActionPlay(player);
    else
      controlActionStop(player);
  }
}

// Triggers: falling edge fires the mapped action (play as today),
// rising edge fires the complementary action (stop/clear as today)
inline void triggerDispatchFalling(byte i) {
  ControlMapEntry e = controlMap().controls[NB_MUX_CHANNELS + NB_SWITCHES + i];
  if (e.target == TARGET_NONE)
    return;
  int player = mapPlayerOf(e);
  if (targetIsAction(e.target)) {
    if (e.target == TARGET_PLAY)
      controlActionPlay(player);
    else
      controlActionStop(player);
  } else if (targetIsBoolean(e.target)) {
    applyMenuParameter(e.target, player, 0.0f);
  }
}

inline void triggerDispatchRising(byte i) {
  ControlMapEntry e = controlMap().controls[NB_MUX_CHANNELS + NB_SWITCHES + i];
  if (e.target == TARGET_NONE)
    return;
  int player = mapPlayerOf(e);
  if (targetIsAction(e.target)) {
    if (e.target == TARGET_PLAY)
      controlActionStop(player);
    else
      controlActionPlay(player);
  } else if (targetIsBoolean(e.target)) {
    applyMenuParameter(e.target, player, 1.0f);
  }
}

// CVs: continuous targets get value/1023 (full 10-bit), boolean targets a
// threshold, actions fire on the rising threshold crossing
inline void cvDispatch(byte i, unsigned int value, int diffToPrevious) {
  (void)diffToPrevious;
  ControlMapEntry e = controlMap().controls[NB_MUX_CHANNELS + NB_SWITCHES + NB_TRIGGERS + i];
  if (e.target == TARGET_NONE)
    return;
  int player = mapPlayerOf(e);
  float normalized = value / 1023.0f;
  if (targetIsBoolean(e.target)) {
    applyMenuParameter(e.target, player, normalized >= 0.5f ? 1.0f : 0.0f);
    return;
  }
  if (targetIsAction(e.target)) {
    static bool prevHigh[NB_CVS] = {false, false, false, false};
    bool high = value >= 512;
    if (high && !prevHigh[i]) {
      if (e.target == TARGET_PLAY)
        controlActionPlay(player);
      else
        controlActionStop(player);
    }
    prevHigh[i] = high;
    return;
  }
  applyMenuParameter(e.target, player, normalized);
}

// ============================================================
// CONTEXT RESOLUTION / LIVE APPLY
// ============================================================

// Recompute which page slider map (if any) is active. Dispatchers read the
// maps at call time, so this only swaps the active slider source and is
// called on menu transitions (open / exit-to-base / editor reset).
inline void applyCurrentControlMapping() {
  uint8_t fid = 0;
  if (appState().menuActive) {
    uint8_t id = LCDML.FUNC_getID();
    if (id != _LCDML_NO_FUNC && UI_menuFunctionHasSliderRemap(id))
      fid = id;
  }
  appState().activePageFunction = fid;
}

// Write one entry from the customization UI, persist, apply live
inline void commitControlMapEntry(uint8_t controlIndex, uint8_t target, int8_t player) {
  if (controlIndex >= NB_CONTROLS)
    return;
  controlMap().controls[controlIndex] = {target, player};
  saveControlMap();
  applyCurrentControlMapping();
}

#endif // CONTROL_MAP_H
