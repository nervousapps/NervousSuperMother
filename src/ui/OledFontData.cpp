// Host-test build of libDaisy's OLED font data (pure const tables).
//
// The firmware links the fonts from libdaisy.a (util/oled_fonts.c is part of
// the libDaisy build); the host tests compile this wrapper instead so the
// covenant draw helpers (which reference Font_4x6/6x8/7x10) link on the
// native platform. Not part of the firmware Makefile sources.

#include "../../lib/libDaisy/src/util/oled_fonts.c"