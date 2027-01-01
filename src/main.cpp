// ============================================================
// main.cpp — NervousSuperGirl firmware main (Daisy Seed3).
//
// Phase 4: wires the audio engine, settings + control-map persistence, the
// panel hardware (CD4052B pots/sliders, CVs, master volume, encoders), MIDI
// and the OLED menu engine together. The menu (MenuScreens + MenuEngine)
// renders at ~33 ms through the SSD1306 I2C target; encoder rotary + switch
// events route to the menu, and a mapped encoder-switch target fires only
// when the menu does not consume the press. MIDI notes 0-7 trigger players
// 0-7.
//
// Build target: see the Makefile CPP_SOURCES (app sources + the ui/ layer).
// ============================================================

#include "daisy_seed.h"

// The bank table lives in SDRAM on the Seed3 (see below) — must be defined
// before the first BankManager.h include.
#define NSG_BANKS_SDRAM_STORAGE 1

#include "../lib/NervousSuperGirl/NervousSuperGirl.h"
#include "AudioEngine.h"
#include "BankManager.h"
#include "ControlMap.h"
#include "ControlMapDispatch.h"
#include "GainSmoother.h"
#include "MasterVolume.h"
#include "MenuScreens.h"
#include "OledCovenant.h"
#include "OledTarget.h"
#include "Settings.h"
#include "SharedTypes.h"
#include "UiContext.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

using namespace daisy;
using namespace nsg;
using namespace nsg::audio;

// Console logging goes to the module's USB-C port, which on the Seed3 is
// wired to PB14/PB15 = USB_OTG_HS (FS PHY) — libDaisy's FS_EXTERNAL.
// DaisySeed's own logger is hardcoded to LOGGER_INTERNAL (OTG_FS, PA11/
// PA12), and the module does not route those pins at all (facts.md pin map:
// USB = D29/D30 only), so hw.StartLog/PrintLine would talk to dead pins.
using Console = Logger<LOGGER_EXTERNAL>;

// ---- globals -----------------------------------------------------------

DaisySeed hw;
MidiUartHandler midi;
SdmmcHandler sdmmc;
FatFSInterface fsi;

// ADC channel configs (AnalogChannel order — see NervousSuperGirl/PinMap.h).
AdcChannelConfig adcCfg[nsg::ANA_COUNT];

// ---- bank table in SDRAM (BankManager.h, NSG_BANKS_SDRAM_STORAGE) --------
//
// The T41 kept its directory listings in EXTMEM; the Seed3 equivalent is
// SDRAM — the ~97 KB table cannot fit DTCMRAM (link overflow). Raw NOLOAD
// storage + explicit construction: startup does not zero .sdram_bss, and a
// global C++ object's constructor would run before hw.Init() configures
// SDRAM. banksInitSdram() (called from setup right after the mount) zeroes
// the storage and constructs into it, before any consumer.
static uint8_t bankManagerStorage[sizeof(BankManager)] DSY_SDRAM_BSS
    __attribute__((aligned(8)));

BankManager &banks() {
  static BankManager *instance = nullptr; // DTCMRAM (one pointer)
  if (instance == nullptr)
    instance = new (bankManagerStorage) BankManager();
  return *instance;
}

void banksInitSdram() {
  memset(bankManagerStorage, 0, sizeof(bankManagerStorage));
  banks();
}

// Debounced settings save (master volume, auto-pan speed write continuously).
uint32_t settingsSaveAt = 0;   // System::GetNow() when save was requested
bool settingsSavePending = false;

void requestSettingsSave() {
  settingsSavePending = true;
  settingsSaveAt = System::GetNow();
}

// ---- hardware-parameter overlay (the T41 main.cpp hook) ------------------
//
// Latched on EVERY screen by notifyHardwareParameter (called from
// paramApply). The covenant's HwOverlayState holds the label/value + the 2 s
// window; the OLED renderer (menuScreensRender) draws it footer-right. The
// page-sync half (an open parameter page follows the hardware move) is live.

void notifyHardwareParameter(int menuFunctionId, const char *label,
                             const char *value, int32_t encoderValue,
                             int hardwarePlayer) {
  // Latch the overlay text (the renderer reads uiHwOverlayState()).
  nsg::ui::hwOverlayArm(nsg::ui::uiHwOverlayState(), label, value,
                        System::GetNow());

  // Page sync: only when the hardware event targets the parameter the open
  // page displays (page id -> ParamId via the table).
  uint8_t pageId = ::ui().activePageId();
  if (menuFunctionId < 0 || paramIdForPage(pageId) != menuFunctionId) {
    return;
  }
  int pp = playerForPage(pageId);
  if (pp >= 0 && hardwarePlayer >= 0 && hardwarePlayer != pp) {
    return;
  }
  appState().enc0Val = encoderValue;
  // Keep the editing encoder in sync so the next turn does not jump back to
  // a stale position (ENC2 edits parameter page values).
  if (::ui().contract().enc1 == ENC_ROLE_PAGE_VALUE) {
    NervousSuperGirl::getInstance()->updateEncodeursValue(1, encoderValue);
  }
  // The open page redraws on the next display refresh (33 ms) — it reads the
  // parameter table, so no explicit refresh hook is needed.
}

// ---- master volume (the VOL pot + boot restore) ---------------------------
//
// Every entry point (the volume pot, boot, settings restore) goes through
// here so the pot -> gain mapping lives in exactly one place
// (MasterVolume.h). The pot moves continuously: the settings save is
// debounced like on the T41.

void applyMasterVolume(float potNormalized) {
  AudioEngine::instance().writeMasterVolume(potNormalized);
  settings.setMasterVolume(potNormalized);
  requestSettingsSave();
}

void handleVolChange(float normalized) { applyMasterVolume(normalized); }

// ---- MIDI -----------------------------------------------------------------

void HandleMidiEvents() {
  while (midi.HasEvents()) {
    MidiEvent ev = midi.PopEvent();
    if (ev.type == NoteOn) {
      AudioEngine::instance().midiNoteOn(ev.channel, ev.data[0], ev.data[1]);
    } else if (ev.type == NoteOff) {
      AudioEngine::instance().midiNoteOff(ev.channel, ev.data[0], ev.data[1]);
    }
  }
}

// ---- display refresh (the T41 33 ms cadence hook) ------------------------
//
// Renders the current menu screen into the canvas and hands it to the OLED
// target (frame diff -> dirty pages). The facade calls this every ~33 ms
// from update(); the DMA flush is pumped separately from the control loop.
static void displayRefresh() {
  static nsg::ui::OledCanvas canvas;
  nsg::ui::menuScreensRender(canvas, System::GetNow());
  nsg::ui::OledTarget::instance().render(canvas);
}

// ---- entry ---------------------------------------------------------------

int main(void) {
  hw.Init();
  Console::StartLog(false);
  Console::PrintLine("=== NervousSuperGirl ===");

  // Settings persistence (QSPI, ADR-0004) + control map (its own sector).
  settings.initBackend(hw.qspi);
  settings.load();
  controlMapInitBackend(hw.qspi);
  loadControlMap();

  // Audio engine (48 kHz / 48-sample blocks, ADR-0005).
  AudioEngine::instance().Init(hw, 48000.0f);
  AudioEngine::instance().applySettingsToAudio();
  applyMasterVolume(settings.getMasterVolume());

  // Panel hardware: CD4052B pots/sliders, CVs, master volume, encoders.
  NervousSuperGirl::getInstance()->init(hw, adcCfg);

  // Control-map dispatchers: every pot, slider, CV and encoder switch is
  // routed through the persisted map (see ControlMap.h/ControlMapDispatch.h).
  // Dispatchers read the active map at call time, so menu pages can
  // override the sliders (Phase 4 stores the open page id).
  NervousSuperGirl *io = NervousSuperGirl::getInstance();
  for (uint8_t i = 0; i < NB_POTS + NB_SLIDERS; i++)
    io->setHandleMuxControlChange(i, muxDispatch);
  for (uint8_t i = 0; i < NB_CVS; i++)
    io->setHandleCVChange(i, cvDispatch);
  io->setHandleCVGate(cvGateDispatch);
  io->setHandleVolChange(handleVolChange);
  // Encoder rotary + switch presses belong to the menu layer (Phase 4):
  // menuScreensInit() registers them. A mapped encoder-switch target fires
  // only when the menu does not consume the press (uiEncoderPress), so the
  // Phase 3 setHandleSwitchChange -> encSwitchDispatch wiring is gone.

  // OLED panel + menu engine (Phase 4). The menu boots at the Players screen
  // behind the boot animation; the display hook renders at ~33 ms.
  nsg::ui::OledTarget::instance().init(hw);
  nsg::ui::menuScreensInit();
  io->setCustomDisplayRefresh(displayRefresh);

  // Start the audio callback.
  hw.StartAudio(AudioEngine::AudioCallback);

  // MIDI DIN IN on USART1 RX (D14/PB7 — polarity identical to the T41).
  MidiUartHandler::Config midi_cfg; // defaults: USART_1, 31250 baud
  midi.Init(midi_cfg);
  midi.StartReceive();

  // SD card mount (bank listing happens engine-side; scanned later).
  SdmmcHandler::Config sd_cfg;
  sd_cfg.speed = SdmmcHandler::Speed::STANDARD;
  sdmmc.Init(sd_cfg);
  FatFSInterface::Config fsi_cfg;
  fsi_cfg.media = FatFSInterface::Config::MEDIA_SD;
  fsi.Init(fsi_cfg);
  FATFS &fs = fsi.GetSDFileSystem();
  if (f_mount(&fs, "/", 0) == FR_OK) {
    Console::PrintLine("SD mounted");
    // Bank table (SDRAM): construct + scan /SAMPLES/ once at boot (the T41
    // scanned in setup too; re-scans land with the Samples browser, Phase 4).
    banksInitSdram();
    banks().scan(fs);
    Console::PrintLine("banks: %d", banks().totalDirectories);
  } else {
    Console::PrintLine("SD mount failed");
  }

  Console::PrintLine("engine running — 48 kHz, 48-sample blocks");

  // ---- control loop (~1 kHz; the input scanner cadence) ----
  while (1)
  {
    HandleMidiEvents();

    // Panel scan: mux step (with settle), CVs, volume, encoders.
    NervousSuperGirl::getInstance()->update();

    // Disk I/O for stream players + smoothed-gain ramps.
    AudioEngine::instance().ControlTick();
    GainSmoother::tick();

    // Menu state machines + the non-blocking clip-load controller (Phase 4).
    nsg::ui::menuScreensTick(System::GetNow());
    // Flush any dirty OLED pages (non-blocking DMA; no-op when clean).
    nsg::ui::OledTarget::instance().pump();

    // Debounced settings save (wears QSPI; only on pending changes).
    if (settingsSavePending
        && (System::GetNow() - settingsSaveAt) > 800) {
      settings.save();
      settingsSavePending = false;
    }

    hw.DelayMs(1);
  }
}
