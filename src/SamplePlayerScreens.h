#ifndef SamplePlayerScreens_h
#define SamplePlayerScreens_h

#include <Arduino.h>
#include <NervousSuperMother.h>
#include <stdint.h>

enum SpScreen : uint8_t {
  SP_SCREEN_PLAYER_SELECT = 0,
  SP_SCREEN_PARAM_GROUP = 1,
  SP_SCREEN_LOOP_POINTS = 2,
  SP_SCREEN_FILE_BROWSER = 3,
  SP_SCREEN_SETTINGS = 4,
  SP_SCREEN_COUNT = 5,
};

enum SliderContext : uint8_t {
  SLIDER_CTX_DEFAULT = 0,
  SLIDER_CTX_SW2 = 1,
  SLIDER_CTX_SW3 = 2,
};

inline SliderContext getSliderContext(uint8_t sw2, uint8_t sw3) {
  if (sw3)
    return SLIDER_CTX_SW3;
  if (sw2)
    return SLIDER_CTX_SW2;
  return SLIDER_CTX_DEFAULT;
}

inline const char *sliderContextLabel(SliderContext ctx) {
  switch (ctx) {
  case SLIDER_CTX_SW2:
    return "LOOP";
  case SLIDER_CTX_SW3:
    return "CV/MOD";
  default:
    return "SAMPLE";
  }
}

/*
 * Template syntax for layout strings (rendered by T5/T6 callback):
 * ${N} = player N (1-8) status icon | ${ICN} = col-19 status icon
 * ${BNK}=bank | ${PN}=player# | ${SPD}=speed | ${VOL}=vol | ${VAL}=num
 * ${PCT}=pct | ${DIR}=dir | ${FIL}=file | {bar:N}=N-char bar graph
 * ${..} placeholders render 4 chars in source → 1 char on LCD (final width 20).
 */
struct SpLayout {
  const char *primary1;
  const char *primary2;
  const char *secondary1;
  const char *secondary2;
};

static const SpLayout sp_layouts[SP_SCREEN_COUNT] = {
  {"1${1}2${2}3${3}4${4}5${5}6${6}7${7}8${8}   ${ICN}", "BNK:${BNK} P${PN} SPD:${SPD} VOL:${VOL}  ",
   "PLAYER ${PN}            SPD:${SPD}  ", "VOL:{bar:10}           LVL:${VOL}  "},
  {"1:ST 2:EN 3:SP 4:LS ", "5:ST 6:EN 7:SP 8:LS ", "POT1:${1}POT2:${2}  ",
   "SW2=LOOP SW3=CV  SHIFT ACTIVE"},
  {"PLAYHEAD: {bar:12} ${PCT}%", "LOOP: {bar:12} ${PCT}%", "START:${VAL} END:${VAL} SPD:${VAL}",
   "LP:${VAL} LPEND:${VAL} XFD:${VAL}"},
  {">${DIR}                ", "${FIL}                ", "DIR: ${VAL}/${VAL} FILE: ${VAL}",
   "BNK[${PN}]:${editableBank:16}   "},
  {"                     ", "VOL:${VAL} I2S:${VAL} SPD:${VAL}", "MASTER VOL: {bar:10} ${VOL}  ",
   "I2S2: {bar:10} ${VAL}  "},
};

static const char *const sp_param_group_primary[3][2] = {
  {"1:ST 2:EN 3:SP 4:LS ", "5:ST 6:EN 7:SP 8:LS "},
  {"1:LS 2:LE 3:XF 4:ST ", "5:LS 6:LE 7:XF 8:ST "},
  {"1:SM 2:CA 3:CO 4:SP ", "5:SM 6:CA 7:CO 8:SP "},
};

inline const char *paramGroupPrimaryLine(uint8_t ctx, uint8_t lineIdx) {
  return sp_param_group_primary[ctx][lineIdx];
}

struct SpCharAlloc {
  uint8_t primary_bars;
  uint8_t primary_icons;
  uint8_t primary_dh;
  uint8_t secondary_bars;
  uint8_t secondary_icons;
  uint8_t secondary_dh;
};

static const SpCharAlloc sp_char_allocs[SP_SCREEN_COUNT] = {
  {0, 3, 0, 5, 3, 0}, {0, 3, 0, 0, 3, 0}, {5, 3, 0, 5, 3, 0},
  {0, 3, 0, 5, 0, 0}, {0, 3, 4, 5, 3, 0},
};

/*
 * Player indicator replaces inverted_numbers[] at col 19, line 0.
 * State→icon: playing→PLAY(slot5), stopped→STOP(slot6), looping→LOOP(slot7),
 * recording→REC(slot0). AudioPlayClip::isLoop is private; T5 must track loop
 * state externally via bool playerLoop[NB_PLAYERS].
 *
 * Navigation: enc0 turn=cycle screens, short=ENTER, dbl=BACK to PLAYER_SELECT.
 * enc1 turn=cycle param, short=toggle view, dbl=reset to primary.
 * SW2+SW3 = slider shift modifiers; SW1 = loop toggle (unchanged).
 */

#endif
