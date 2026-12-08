// ============================================================
// PURE parameter module: table, formatters, conversions, page maps.
// No Arduino/Audio/LCDML/EEPROM includes — this file compiles on the host
// (see test/) and is the single source of truth for parameter ranges,
// labels, formatting and page slider maps.
// ============================================================

#include "Parameters.h"

#include <stdio.h>

// ---- shared formatters (normalized 0..1 -> display label) ----

void formatPercent(float normalized, char *buf, uint8_t size) {
  snprintf(buf, size, "%u%%", (unsigned)(normalized * 100.0f));
}

void formatOnOff(float normalized, char *buf, uint8_t size) {
  snprintf(buf, size, "%s", normalized >= 0.5f ? "ON" : "OFF");
}

void formatSpeed(float normalized, char *buf, uint8_t size) {
  snprintf(buf, size, "%.2fx", normalized * PARAM_SPEED_MAX);
}

void formatSeconds(float normalized, char *buf, uint8_t size) {
  snprintf(buf, size, "%.1fs",
           PARAM_REVERB_TIME_MIN + normalized * (PARAM_REVERB_TIME_MAX - PARAM_REVERB_TIME_MIN));
}

void formatGain(float normalized, char *buf, uint8_t size) {
  snprintf(buf, size, "%.1f", normalized * PARAM_INPUT_GAIN_MAX);
}

void formatLevel2(float normalized, char *buf, uint8_t size) {
  snprintf(buf, size, "%u%%", (unsigned)(normalized * PARAM_LEVEL_MAX * 100.0f));
}

// ---- the table ----

#define ROW(id, label, name, title, encMin, encMax, flags, read, write, format)                   \
  { id, label, name, title, encMin, encMax, flags, read, write, format }

const ParamDef kParams[PARAM_COUNT] = {
  ROW(PARAM_NONE, "---", "none", "", 0, 0, 0, nullptr, nullptr, nullptr),
  ROW(PARAM_PLAY, "PLY", "play", "", 0, 0, PARAM_MAP_PLAYER, nullptr, nullptr, nullptr),
  ROW(PARAM_STOP, "STP", "stop", "", 0, 0, PARAM_MAP_PLAYER, nullptr, nullptr, nullptr),
  ROW(PARAM_VOLUME, "VOL", "volume", "Vol", 0, 100, PARAM_PLAYER_PAGE | PARAM_MAP_PLAYER,
      readVolume, writeVolume, formatPercent),
  ROW(PARAM_PAN, "PAN", "pan", "Pan", 0, 100,
      PARAM_PLAYER_PAGE | PARAM_MAP_PLAYER | PARAM_CENTER_BAR, readPan, writePan, formatPercent),
  ROW(PARAM_SPEED, "SPD", "speed", "Speed", 0, 500,
      PARAM_PLAYER_PAGE | PARAM_MAP_PLAYER | PARAM_CLIP_ONLY, readSpeed, writeSpeed, formatSpeed),
  ROW(PARAM_LOOP_START, "LST", "loop start", "Loop Start", 0, 100,
      PARAM_PLAYER_PAGE | PARAM_MAP_PLAYER | PARAM_CLIP_ONLY, readLoopStart, writeLoopStart,
      formatPercent),
  ROW(PARAM_LOOP_END, "LND", "loop end", "Loop End", 0, 100,
      PARAM_PLAYER_PAGE | PARAM_MAP_PLAYER | PARAM_CLIP_ONLY, readLoopEnd, writeLoopEnd,
      formatPercent),
  ROW(PARAM_LOOP_XFADE, "XFD", "loop xfade", "Loop XFade", 0, 100,
      PARAM_PLAYER_PAGE | PARAM_MAP_PLAYER | PARAM_CLIP_ONLY, readLoopXFade, writeLoopXFade,
      formatPercent),
  ROW(PARAM_LOOP_ENABLE, "LOP", "loop enable", "Loop Enable", 0, 1,
      PARAM_PLAYER_PAGE | PARAM_MAP_PLAYER | PARAM_CLIP_ONLY | PARAM_BOOLEAN, readLoopEnable,
      writeLoopEnable, formatOnOff),
  ROW(PARAM_SAMPLE_START, "STA", "sample start", "Sample Start", 0, 100,
      PARAM_PLAYER_PAGE | PARAM_MAP_PLAYER | PARAM_CLIP_ONLY, readSampleStart, writeSampleStart,
      formatPercent),
  ROW(PARAM_SAMPLE_END, "END", "sample end", "Sample End", 0, 100,
      PARAM_PLAYER_PAGE | PARAM_MAP_PLAYER | PARAM_CLIP_ONLY, readSampleEnd, writeSampleEnd,
      formatPercent),
  ROW(PARAM_CV_ENABLE, "CVE", "cv enable", "CV Enable", 0, 1,
      PARAM_PLAYER_PAGE | PARAM_MAP_PLAYER | PARAM_BOOLEAN, readCvEnable, writeCvEnable,
      formatOnOff),
  ROW(PARAM_REVERB_TIME, "TIM", "reverb time", "Reverb Time", 100, 5000, PARAM_PERSIST,
      readReverbTime, writeReverbTime, formatSeconds),
  ROW(PARAM_REVERB_LEVEL, "LVL", "reverb level", "Reverb Level", 0, 510, PARAM_PERSIST,
      readReverbLevel, writeReverbLevel, formatLevel2),
  ROW(PARAM_REVERB_DAMPING, "DMP", "reverb damping", "Reverb Damp", 0, 255, PARAM_PERSIST,
      readReverbDamping, writeReverbDamping, formatPercent),
  ROW(PARAM_FX_SEND, "SND", "fx send", "FX Send", 0, 255, PARAM_PLAYER_PAGE, readFxSend,
      writeFxSend, formatPercent),
  ROW(PARAM_INPUT_GAIN, "ING", "input gain", "Input Gain", 0, 500, PARAM_PERSIST, readInputGain,
      writeInputGain, formatGain),
  ROW(PARAM_I2S2_VOLUME, "I2S", "i2s2 volume", "I2S2 Volume", 0, 510, PARAM_PERSIST,
      readI2s2Volume, writeI2s2Volume, formatLevel2),
  ROW(PARAM_I2S2_FX_SEND, "I2S", "i2s2 fx send", "I2S2 FX Send", 0, 255, PARAM_PERSIST,
      readI2s2FxSend, writeI2s2FxSend, formatPercent),
  ROW(PARAM_USB_VOLUME, "USB", "usb volume", "USB Volume", 0, 510, PARAM_PERSIST, readUsbVolume,
      writeUsbVolume, formatLevel2),
  ROW(PARAM_USB_FX_SEND, "USB", "usb fx send", "USB FX Send", 0, 255, PARAM_PERSIST, readUsbFxSend,
      writeUsbFxSend, formatPercent),
};

const ParamDef *paramDef(ParamId id) {
  for (uint8_t i = 0; i < PARAM_COUNT; i++) {
    if (kParams[i].id == id)
      return &kParams[i];
  }
  return nullptr;
}

// ---- normalized <-> encoder-domain conversions (pure, linear) ----

static float clamp01(float v) {
  return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

float paramNormalizedFromEncoder(ParamId id, long encoderValue) {
  const ParamDef *def = paramDef(id);
  if (!def || def->encoderMax <= def->encoderMin)
    return 0.0f;
  float n = (float)(encoderValue - def->encoderMin) / (float)(def->encoderMax - def->encoderMin);
  return clamp01(n);
}

long paramEncoderFromNormalized(ParamId id, float normalized) {
  const ParamDef *def = paramDef(id);
  if (!def)
    return 0;
  // Round (not truncate): truncation loses a step on round-trips, e.g. 1.0 s
  // -> 0.18367 -> 999 ms instead of 1000 ms (caught by the host tests).
  return def->encoderMin +
         (long)(clamp01(normalized) * (def->encoderMax - def->encoderMin) + 0.5f);
}

void paramFormat(ParamId id, float normalized, char *buf, uint8_t size) {
  const ParamDef *def = paramDef(id);
  if (!def || !def->format) {
    if (size > 0)
      buf[0] = '\0';
    return;
  }
  def->format(clamp01(normalized), buf, size);
}

// ---- page slider maps ----

const PageMapDef kPageMaps[] = {
  {4, PAGE_MAP_PER_PLAYER, PARAM_VOLUME, PARAM_NONE, PARAM_NONE, PARAM_NONE, 8},
  {5, PAGE_MAP_PER_PLAYER, PARAM_PAN, PARAM_NONE, PARAM_NONE, PARAM_NONE, 8},
  {6, PAGE_MAP_PER_PLAYER, PARAM_SPEED, PARAM_NONE, PARAM_NONE, PARAM_NONE, 8},
  {7, PAGE_MAP_PAIRS, PARAM_LOOP_START, PARAM_LOOP_END, PARAM_NONE, PARAM_NONE, 4},
  {8, PAGE_MAP_PAIRS, PARAM_LOOP_START, PARAM_LOOP_END, PARAM_NONE, PARAM_NONE, 4},
  {9, PAGE_MAP_PER_PLAYER, PARAM_LOOP_XFADE, PARAM_NONE, PARAM_NONE, PARAM_NONE, 4},
  {10, PAGE_MAP_PER_PLAYER, PARAM_LOOP_ENABLE, PARAM_NONE, PARAM_NONE, PARAM_NONE, 4},
  {11, PAGE_MAP_PAIRS, PARAM_SAMPLE_START, PARAM_SAMPLE_END, PARAM_NONE, PARAM_NONE, 4},
  {12, PAGE_MAP_PAIRS, PARAM_SAMPLE_START, PARAM_SAMPLE_END, PARAM_NONE, PARAM_NONE, 4},
  {13, PAGE_MAP_PER_PLAYER, PARAM_CV_ENABLE, PARAM_NONE, PARAM_NONE, PARAM_NONE, 8},
  {16, PAGE_MAP_SEQUENCE, PARAM_REVERB_TIME, PARAM_REVERB_LEVEL, PARAM_REVERB_DAMPING,
   PARAM_FX_SEND, 0},
  {17, PAGE_MAP_SEQUENCE, PARAM_REVERB_TIME, PARAM_REVERB_LEVEL, PARAM_REVERB_DAMPING,
   PARAM_FX_SEND, 0},
  {18, PAGE_MAP_SEQUENCE, PARAM_REVERB_TIME, PARAM_REVERB_LEVEL, PARAM_REVERB_DAMPING,
   PARAM_FX_SEND, 0},
  {19, PAGE_MAP_SEQUENCE, PARAM_REVERB_TIME, PARAM_REVERB_LEVEL, PARAM_REVERB_DAMPING,
   PARAM_FX_SEND, 0},
  {20, PAGE_MAP_SEQUENCE, PARAM_INPUT_GAIN, PARAM_NONE, PARAM_NONE, PARAM_NONE, 0},
  {21, PAGE_MAP_SEQUENCE, PARAM_I2S2_VOLUME, PARAM_I2S2_FX_SEND, PARAM_INPUT_GAIN, PARAM_NONE, 0},
  {22, PAGE_MAP_SEQUENCE, PARAM_I2S2_FX_SEND, PARAM_I2S2_VOLUME, PARAM_NONE, PARAM_NONE, 0},
  {23, PAGE_MAP_SEQUENCE, PARAM_USB_VOLUME, PARAM_USB_FX_SEND, PARAM_NONE, PARAM_NONE, 0},
  {24, PAGE_MAP_SEQUENCE, PARAM_USB_FX_SEND, PARAM_USB_VOLUME, PARAM_NONE, PARAM_NONE, 0},
};

const uint8_t kPageMapCount = sizeof(kPageMaps) / sizeof(kPageMaps[0]);

bool paramPageSliderMap(uint8_t pageId, ParamTarget out[10]) {
  const PageMapDef *def = nullptr;
  for (uint8_t i = 0; i < kPageMapCount; i++) {
    if (kPageMaps[i].pageId == pageId) {
      def = &kPageMaps[i];
      break;
    }
  }
  if (!def)
    return false;

  for (uint8_t i = 0; i < 10; i++)
    out[i] = {PARAM_NONE, -1};

  switch (def->kind) {
  case PAGE_MAP_PER_PLAYER:
  case PAGE_MAP_BOOL_SPREAD:
    for (uint8_t p = 0; p < def->players && p < 10; p++)
      out[p] = {(uint8_t)def->a, (int8_t)p};
    break;
  case PAGE_MAP_PAIRS:
    for (uint8_t p = 0; p < def->players && p < 5; p++) {
      out[2 * p] = {(uint8_t)def->a, (int8_t)p};
      out[2 * p + 1] = {(uint8_t)def->b, (int8_t)p};
    }
    break;
  case PAGE_MAP_SEQUENCE: {
    const ParamId entries[4] = {def->a, def->b, def->c, def->d};
    for (uint8_t i = 0; i < 4; i++) {
      if (entries[i] != PARAM_NONE)
        out[i] = {(uint8_t)entries[i], -1};
    }
    break;
  }
  case PAGE_MAP_SINGLE:
    out[0] = {(uint8_t)def->a, -1};
    break;
  case PAGE_MAP_NONE:
  default:
    return false;
  }
  return true;
}
