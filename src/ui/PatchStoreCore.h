#ifndef NSG_UI_PATCH_STORE_CORE_H
#define NSG_UI_PATCH_STORE_CORE_H

// ============================================================
// PATCH STORE CORE — pure patch-line parse/format (host-tested).
//
// The T41 patch logic lived in src/menu/MenuCallbacks.cpp
// (readPatchPlayerData + the save body of UI_func_patch_save). The line
// format is UNCHANGED, so SD cards made on the Teensy stay
// interchangeable (plan §4 / Phase 5 cross-compatibility):
//
//   /PATCHES/PATCH<01..10>.patch — one line per player:
//   sample_path|volume|pan|speed|loop_start|loop_end|loop_xfade|
//   loop_enabled|cv_enabled|fx_send|sample_start|sample_end
//
//   Legacy patches (path only, no pipe) still load: the other parameters
//   take their PatchPlayerData defaults (the T41 legacy branch resets them
//   explicitly — parsePatchLine does the same, so the result never depends
//   on the caller's buffer state).
//
// T41 wrote the lines with Arduino Print::println, i.e. CRLF terminators;
// the parser trims trailing \r\n (and leading/trailing whitespace, the
// String::trim semantics T41 had) so both line endings load.
//
// This header has NO target dependencies (FatFS IO stays in PatchStore.cpp),
// so the byte-level format is host-testable (`pio test -e native`).
// ============================================================

#include "SharedTypes.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace nsg {
namespace ui {

// T41 PatchPlayerData defaults, applied to every parsed line before its
// fields are filled (the T41 legacy branch sets them explicitly).
inline void resetPatchPlayerDefaults(PatchPlayerData &out) {
  out.samplePath[0] = '\0';
  out.volume = 50;
  out.pan = 512;
  out.speed = 100;
  out.loopStart = 0;
  out.loopEnd = 100;
  out.loopXFade = 0;
  out.loopEnabled = false;
  out.cvEnabled = true;
  out.fxSend = 0;
  out.sampleStart = 0;
  out.sampleEnd = 100;
}

// Trim leading + trailing whitespace in place (the Arduino String::trim
// semantics the T41 parser applied to every line and field); returns the
// trimmed length. Handles the \r\n that T41's println wrote.
inline size_t patchTrimLine(char *s) {
  size_t len = strlen(s);
  while (len > 0 && (s[len - 1] == ' ' || s[len - 1] == '\t' ||
                     s[len - 1] == '\r' || s[len - 1] == '\n'))
    len--;
  s[len] = '\0';
  size_t start = 0;
  while (start < len && (s[start] == ' ' || s[start] == '\t'))
    start++;
  if (start > 0) {
    memmove(s, s + start, len - start + 1);
  }
  return len - start;
}

// Parse a patch field as an integer with the Arduino String::toInt
// semantics the T41 parser had: leading whitespace skipped, optional sign,
// digits; 0 when no digits are present. `len` bounds the field.
inline int patchFieldInt(const char *s, size_t len) {
  while (len > 0 && (*s == ' ' || *s == '\t')) {
    s++;
    len--;
  }
  int sign = 1;
  if (len > 0 && (*s == '-' || *s == '+')) {
    if (*s == '-')
      sign = -1;
    s++;
    len--;
  }
  int value = 0;
  bool any = false;
  while (len > 0 && *s >= '0' && *s <= '9') {
    value = value * 10 + (*s - '0');
    s++;
    len--;
    any = true;
  }
  return any ? sign * value : 0;
}

// One pipe-delimited line -> PatchPlayerData (the T41 field order).
// `line` is modified in place (trimmed). The line is reset to the T41
// defaults first, then the fields it carries are applied: a truncated or
// legacy line leaves the remaining fields at their defaults regardless of
// the buffer's prior content. A line without a pipe is the legacy format
// (the whole line is the sample path).
inline void parsePatchLine(char *line, PatchPlayerData &out) {
  patchTrimLine(line);
  resetPatchPlayerDefaults(out);
  if (!strchr(line, '|')) {
    // Legacy format: the whole line is the sample path.
    snprintf(out.samplePath, sizeof(out.samplePath), "%s", line);
    return;
  }

  char pathBuf[100] = {};
  const char *p = line;
  int field = 0;
  while (field <= 11) {
    const char *pipe = strchr(p, '|');
    size_t len = pipe ? (size_t)(pipe - p) : strlen(p);
    // Trim the field (trailing whitespace first, then leading).
    while (len > 0 && (p[len - 1] == ' ' || p[len - 1] == '\t' ||
                       p[len - 1] == '\r'))
      len--;
    while (len > 0 && (*p == ' ' || *p == '\t')) {
      p++;
      len--;
    }
    switch (field) {
    case 0:
      snprintf(pathBuf, sizeof(pathBuf), "%.*s", (int)len, p);
      break;
    case 1:
      out.volume = patchFieldInt(p, len);
      break;
    case 2:
      out.pan = patchFieldInt(p, len);
      break;
    case 3:
      out.speed = patchFieldInt(p, len);
      break;
    case 4:
      out.loopStart = patchFieldInt(p, len);
      break;
    case 5:
      out.loopEnd = patchFieldInt(p, len);
      break;
    case 6:
      out.loopXFade = patchFieldInt(p, len);
      break;
    case 7:
      out.loopEnabled = (patchFieldInt(p, len) != 0);
      break;
    case 8:
      out.cvEnabled = (patchFieldInt(p, len) != 0);
      break;
    case 9:
      out.fxSend = patchFieldInt(p, len);
      break;
    case 10:
      out.sampleStart = patchFieldInt(p, len);
      break;
    case 11:
      out.sampleEnd = patchFieldInt(p, len);
      break;
    default:
      break;
    }
    field++;
    if (!pipe)
      break;
    p = pipe + 1;
  }
  snprintf(out.samplePath, sizeof(out.samplePath), "%s", pathBuf);
}

// The 12 values of one save line (the T41 UI_func_patch_save body computes
// them from settings + clip state; the formatter only renders the bytes).
struct PatchLineValues {
  const char *samplePath;
  int volume;     // 0-100
  int pan;        // 0-1023
  int speed;      // speed * 100
  int loopStart;  // 0-100 (%)
  int loopEnd;    // 0-100 (%)
  int loopXFade;  // 0-100 (%)
  int loopEnabled;
  int cvEnabled;
  int fxSend; // 0-255
  int sampleStart;
  int sampleEnd;
};

// Render one save line (the T41 snprintf format, byte-identical so a card
// saved here loads on the Teensy and vice versa). No line terminator — the
// caller writes it (T41 used println -> "\r\n"; this firmware writes "\n").
inline void formatPatchLine(char *buf, size_t size, const PatchLineValues &v) {
  snprintf(buf, size, "%s|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d", v.samplePath,
           v.volume, v.pan, v.speed, v.loopStart, v.loopEnd, v.loopXFade,
           v.loopEnabled, v.cvEnabled, v.fxSend, v.sampleStart, v.sampleEnd);
}

} // namespace ui
} // namespace nsg

#endif // NSG_UI_PATCH_STORE_CORE_H