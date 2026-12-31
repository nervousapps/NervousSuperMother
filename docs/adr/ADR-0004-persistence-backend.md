# ADR-0004: Persistence backend — QSPI settings sector, SRAM-exec firmware

Status: accepted (2026-12-31)

## Context

The NervousSuperGirl migration (Teensy 4.1 → Daisy Seed3) removes the
emulated EEPROM the T41 firmware persists `AppSettings` (addr 0) and the
`ControlMap` (addr 512) to. The Seed3 has no EEPROM and its internal flash
is tiny: the STM32H750IB carries **128 kB**, and with the Daisy bootloader
installed (`APP_TYPE = BOOT_SRAM` / `BOOT_QSPI`) that space belongs to the
bootloader — libDaisy's own docs note a bootloader program "can't use that
region" at all.

The plan (§3/§4) requires the T41 persistence semantics to survive the move:
magic + version + migration for both blobs, debounced saves, and a small
`PersistentStore` wrapper with **magic + version + CRC**. It also asked Phase
0 to decide between internal-flash sectors and QSPI sectors, "depends on
where libDaisy places Seed3 firmware".

Verified libDaisy v9.0.0 facts that decide it:

- Program images live on the 8 MB QSPI flash (IS25LP064A), memory-mapped at
  `0x90000000`; the bootloader stores them at `0x90040000` and leaves the
  first four 64 kB sectors (0x000000–0x3FFFF) untouched.
- `QSPIHandle` **refuses erase/write while the program executes from QSPI**
  (`CheckProgramMemory()` returns `E_INVALID_MODE`) — a `BOOT_QSPI` (XIP)
  firmware cannot use the QSPI flash for runtime persistence at all.
- `BOOT_SRAM` executes from SRAM (≤ 480 kB) with the image stored on QSPI,
  leaving the whole QSPI chip available for runtime writes.
- libDaisy ships a `PersistentStorage<T>` helper, but it has no magic, no
  version, no CRC, no wear strategy, and defaults to QSPI offset 0 — inside
  the bootloader's reserved-first-sectors region its own docs say "may be
  used in the future for additional features".

## Decision

- **Firmware build type: `APP_TYPE = BOOT_SRAM`** (Daisy bootloader, program
  in SRAM, image on QSPI at 0x90040000). This is the only configuration in
  which libDaisy's `QSPIHandle` will write at runtime.
- **Persistence backend: one 64 kB QSPI sector per blob** — AppSettings at
  offset `0x00100000` (1 MiB), ControlMap at `0x00110000` — via
  `src/PersistentStore.h` (pure framing) + `src/PersistentStoreQspi.h`
  (backend). Both offsets are 64 kB-aligned, beyond the bootloader-reserved
  first four sectors, and beyond any possible program image (BOOT_SRAM caps
  the image at 480 kB starting at 256 kB → ends by 736 kB < 1 MiB).
- **Layout inside the sector: two 4 kB slots** (the IS25LP064A erase
  granularity). A save erases the older/invalid slot, writes the payload,
  then commits a 16-byte header (magic `NSG1`, format version, sequence
  number, payload size, CRC32) **last** — a slot is valid only when its CRC
  checks out, so a power cut mid-save leaves the previous slot intact. Load
  picks the valid slot with the newest sequence (wrap-safe comparison).
- Both blobs keep their own magic/version/migration semantics (`AppSettings`
  v6→v7 with the new CV-mode fields, `ControlMap` v3→v4 with the 14-entry
  inventory); the store header validates the *container*, the struct validates
  its *contents*. The T41 debounced-save logic (`requestSettingsSave`)
  carries over unchanged — QSPI sector erases take milliseconds.

## Alternatives rejected

- **Internal-flash sectors**: 128 kB total, consumed by the bootloader under
  any bootable configuration; no room, and `BOOT_NONE` (app in internal
  flash, no bootloader) cannot hold a real libDaisy application.
- **`BOOT_QSPI` (XIP) + QSPI persistence**: libDaisy's QSPI driver rejects
  runtime writes when executing from QSPI; working around it needs a
  RAM-resident flash driver fork — not worth it when BOOT_SRAM already works.
- **libDaisy `PersistentStorage<T>`**: no magic/version/CRC (the plan
  explicitly requires them), no wear strategy, default offset 0 sits in the
  region the bootloader reserves for future use.
- **SD card for settings**: removable media, slow, and the card already owns
  `/SAMPLES/` + patches; settings must survive card removal.
- **QSPI offset 0 (libDaisy's default)**: inside the first four sectors the
  bootloader documents as "left untouched … may be used in the future".

## Consequences

- The firmware image must stay under ~1 MiB (first data sector − 256 kB
  image base); the BOOT_SRAM 480 kB cap binds first in practice. A future
  switch to `BOOT_QSPI` (bigger program, no runtime persistence) would have
  to move the store or add a RAM-resident flash driver.
- Saves are asynchronous-safe but not free: keep them debounced (the T41
  pattern), never call from the audio ISR.
- The bring-up program (`src/bringup/main.cpp`) round-trips a test blob
  through the same sector — it is destructive to that sector and is for
  bring-up only.
- Host tests cover the pure framing (`test/test_persistent_store`): CRC32
  check vector, slot validation, every rejection path, sequence wraparound.