# NervousSuperGirl — Daisy Seed3 firmware (Eurorack module)
#
# Build:   make              (builds libDaisy/DaisySP on first run, then app)
# Flash:   make program-dfu  (app image via the Daisy bootloader, QSPI)
#          make program-boot (the Daisy bootloader itself, internal flash)
# Clean:   make clean        (app)   /   make clean-all (app + libs)
#
# First checkout needs the (nested) submodules:
#          git submodule update --init --recursive
# (libDaisy carries the CMSIS/HAL/USB sources as submodules of its own.)
#
# Host-side unit tests for the pure modules stay on PlatformIO:
#          pio test -e native
#
# Memory layout (ADR-0004): APP_TYPE=BOOT_SRAM keeps the program in SRAM
# (image stored on QSPI at 0x90040000, <= 480 kB) so the QSPI flash stays
# writable at runtime for the PersistentStore settings sector.

# Project Name
TARGET = NervousSuperGirl

# Release build: DEBUG stays UNDEFINED (core/Makefile tests `ifdef DEBUG`,
# so even `DEBUG = 0` would enable it) and OPT = -O2. For gdb sessions use
# `make OPT=-Og` (debug symbols are always emitted).
OPT = -O2

# Run from SRAM, image stored on QSPI flash — see ADR-0004.
APP_TYPE = BOOT_SRAM

# Sources
CPP_SOURCES = \
	src/main.cpp \
	src/audio/AudioEngine.cpp \
	src/Settings.cpp \
	src/Parameters.cpp \
	src/ParametersFormat.cpp \
	src/ControlMap.cpp \
	src/ui/MenuTree.cpp \
	src/ui/MenuEngine.cpp \
	src/ui/OledTarget.cpp \
	src/ui/MenuScreens.cpp \
	src/ui/ClipLoadController.cpp \
	src/ui/PatchStore.cpp \
	lib/NervousSuperGirl/NervousSuperGirl.cpp

LIBDAISY_DIR = lib/libDaisy
DAISYSP_DIR  = lib/DaisySP

# FatFS (SD card) support from libDaisy
USE_FATFS = 1

# Toolchain: use a system arm-none-eabi-gcc when present; otherwise fall
# back to the one PlatformIO bundles (no sudo install needed).
PIO_GCC_DIR := $(HOME)/.platformio/packages/toolchain-gccarmnoneeabi-teensy/bin
ifeq ($(wildcard $(PIO_GCC_DIR)/arm-none-eabi-gcc),)
  # No bundled toolchain: rely on whatever arm-none-eabi-* is on PATH.
else
  GCC_PATH ?= $(PIO_GCC_DIR)
endif

# Core location, and generic Makefile.
SYSTEM_FILES_DIR = $(LIBDAISY_DIR)/core

BOOT_BIN = $(SYSTEM_FILES_DIR)/dsy_bootloader_v6_4-extdfu-2000ms.bin

include $(SYSTEM_FILES_DIR)/Makefile

# Project include paths (src/ for the ported pure modules, src/audio for
# the Phase 2 engine, src/ui for the Phase 4 display/menu layer,
# lib/NervousSuperGirl for the Phase 3 hardware layer). Appended after the
# core Makefile so they extend CPPFLAGS, which is what the .cpp compile
# rule uses.
CPPFLAGS += -Isrc -Isrc/audio -Isrc/ui -Ilib/NervousSuperGirl -Ilib/NervousSuperMother

# ---------------------------------------------------------------------------
# Convenience: build the pinned libraries on demand (first `make` run).
# ---------------------------------------------------------------------------
LIB_GCC_ARG = $(if $(GCC_PATH),GCC_PATH=$(GCC_PATH))

.PHONY: libs clean-all

libs: $(LIBDAISY_DIR)/build/libdaisy.a $(DAISYSP_DIR)/build/libdaisysp.a

$(LIBDAISY_DIR)/build/libdaisy.a:
	$(MAKE) -C $(LIBDAISY_DIR) all $(LIB_GCC_ARG)

$(DAISYSP_DIR)/build/libdaisysp.a:
	$(MAKE) -C $(DAISYSP_DIR) all $(LIB_GCC_ARG)

# Link needs both static libraries.
$(BUILD_DIR)/$(TARGET).elf: $(LIBDAISY_DIR)/build/libdaisy.a $(DAISYSP_DIR)/build/libdaisysp.a

clean-all: clean
	-$(MAKE) -C $(LIBDAISY_DIR) clean
	-$(MAKE) -C $(DAISYSP_DIR) clean