#ifndef NSG_UI_PATCH_STORE_H
#define NSG_UI_PATCH_STORE_H

// ============================================================
// PATCH STORE — patch file IO on the SD card (Phase 4, target-only).
//
// The T41 patch logic lived in src/menu/MenuCallbacks.cpp (buildPatchPath /
// patchSlotExists / readPatchPlayerData / the save body of
// UI_func_patch_save). The file format is UNCHANGED, so SD cards made on
// the Teensy stay interchangeable (plan §4):
//
//   /PATCHES/PATCH<01..10>.patch — one line per player:
//   sample_path|volume|pan|speed|loop_start|loop_end|loop_xfade|
//   loop_enabled|cv_enabled|fx_send|sample_start|sample_end
//
//   Legacy patches (path only, no pipe) still load: the other parameters
//   keep their PatchPlayerData defaults.
//
// Filesystem: libDaisy FatFS (the engine mounts the card; f_* calls run
// from the control loop, never the audio ISR).
// ============================================================

#include "SharedTypes.h"

#include <stddef.h>
#include <stdint.h>

namespace nsg {
namespace ui {

#define PATCH_DIRECTORY "/PATCHES"
#define PATCH_SLOT_COUNT 10

// "/PATCHES/PATCH<slot+1, 2 digits>.patch"
void buildPatchPath(uint8_t slot, char *buf, size_t size);

bool patchSlotExists(uint8_t slot);

// Parse a patch file into playerData (8 entries). True when the file could
// be opened and read; a truncated patch leaves the remaining players at
// their defaults. False when the file is missing.
bool readPatchPlayerData(const char *path, PatchPlayerData playerData[8]);

// Save the current bank state (editableBank paths + settings + clip points)
// to a patch slot. On validation/IO failure returns false and writes a
// short status message into status/statusSize.
bool patchSave(uint8_t slot, char *status, size_t statusSize);

} // namespace ui
} // namespace nsg

#endif // NSG_UI_PATCH_STORE_H