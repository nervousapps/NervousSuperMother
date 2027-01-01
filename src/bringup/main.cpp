/** NervousSuperGirl — Phase 0 bring-up ("does it live").
 *
 *  Runs the acceptance checks from the migration plan on the real module:
 *
 *   1. board    — Daisy Seed3 auto-detection + libDaisy version
 *   2. audio    — 48 kHz stereo loopback AUDIOIN -> AUDIOOUT (ADR-0005:
 *                 libDaisy v9 exposes no 44.1 kHz rate; the engine runs
 *                 48 kHz and the SD stream path resamples)
 *   3. sd       — SDMMC1 mount + listing of / and /SAMPLES/
 *   4. oled     — SSD1306-family hello over I2C1 (PB8=SCL, PB9=SDA).
 *                 Address 0x3C is the family default; the A-7007's pin
 *                 order / address are an open hardware item (schematic
 *                 report F1/F3) — if the display stays blank, change
 *                 kOledAddress to 0x3D and reflash.
 *   5. midi     — DIN IN on USART1 RX (D14/PB7, 5V-tolerant per the
 *                 schematic review); events are echoed to serial.
 *   6. qspi     — PersistentStore round-trip in the ADR-0004 settings
 *                 sector. DESTRUCTIVE to that sector — bring-up only.
 *
 *  Build:  make            (builds libDaisy on first run, then the app)
 *  Flash:  make program-dfu
 *  Serial: USB CDC over the module's USB-C port (PB14/PB15 = OTG_HS,
 *          libDaisy FS_EXTERNAL — see the Console alias below), any baud
 *          (115200 typical).
 */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "daisy_seed.h"
#include "dev/oled_ssd130x.h"
#include "fatfs.h"
#include "util/oled_fonts.h"
#include "version.h"

#include "../PersistentStoreQspi.h"

using namespace daisy;

// The module's USB-C is wired to PB14/PB15 = USB_OTG_HS (FS PHY) —
// libDaisy's FS_EXTERNAL. DaisySeed's logger is hardcoded to
// LOGGER_INTERNAL (OTG_FS, PA11/PA12), which the module does not route
// (facts.md pin map), so the console must use the external logger.
using Console = Logger<LOGGER_EXTERNAL>;

DaisySeed       hw;
SdmmcHandler    sdmmc;
FatFSInterface  fsi;
MidiUartHandler midi;

/** SSD1306-family I2C address. 0x3C default; try 0x3D if blank (F1/F3). */
static constexpr uint8_t kOledAddress = 0x3C;

// ---------------------------------------------------------------------------
// Check reporting
// ---------------------------------------------------------------------------

struct CheckResult
{
   const char* name;
   bool        ok;
   char        detail[112];
};

static CheckResult results[8];
static int         numResults = 0;

static void RecordCheck(const char* name, bool ok, const char* fmt, ...)
{
   CheckResult& r = results[numResults++];
   r.name         = name;
   r.ok           = ok;
   va_list        ap;
   va_start(ap, fmt);
   vsnprintf(r.detail, sizeof(r.detail), fmt, ap);
   va_end(ap);
   Console::PrintLine("[%s] %-12s %s", ok ? "PASS" : "FAIL", name, r.detail);
}

static void PrintSummary()
{
   int pass = 0;
   Console::PrintLine("----------------------------------------------------");
   for(int i = 0; i < numResults; i++)
   {
      Console::PrintLine("  %-4s %s", results[i].ok ? "ok" : "FAIL",
                         results[i].name);
      pass += results[i].ok ? 1 : 0;
   }
   Console::PrintLine("  %d/%d checks passed — see detail lines above", pass,
                      numResults);
   Console::PrintLine("----------------------------------------------------");
}

// ---------------------------------------------------------------------------
// Audio: stereo loopback (check 2)
// ---------------------------------------------------------------------------

static void AudioCallback(AudioHandle::InputBuffer  in,
                          AudioHandle::OutputBuffer out,
                          size_t                    size)
{
   for(size_t i = 0; i < size; i++)
   {
      out[0][i] = in[0][i];
      out[1][i] = in[1][i];
   }
}

// ---------------------------------------------------------------------------
// SD: mount + list / and /SAMPLES/ (check 3)
// ---------------------------------------------------------------------------

static void ListDir(const char* path)
{
   DIR    dir;
   FILINFO fno;
   if(f_opendir(&dir, path) != FR_OK)
   {
      Console::PrintLine("SD: cannot open %s", path);
      return;
   }
   Console::PrintLine("SD: %s contains:", path);
   for(;;)
   {
      FRESULT r = f_readdir(&dir, &fno);
      if(r != FR_OK || fno.fname[0] == 0)
      {
         break;
      }
      Console::PrintLine("    %s%s", fno.fname,
                         (fno.fattrib & AM_DIR) ? "/" : "");
   }
   f_closedir(&dir);
}

// ---------------------------------------------------------------------------
// QSPI test payload (check 6)
// ---------------------------------------------------------------------------

struct TestBlob
{
   uint32_t magic;
   uint32_t value;
   uint16_t seq;
};

// ---------------------------------------------------------------------------

int main(void)
{
   hw.Init();
   Console::StartLog(false);

   Console::PrintLine("");
   Console::PrintLine("=== NervousSuperGirl Phase 0 bring-up ===");

   // -- 1. board detection ------------------------------------------------
   DaisySeed::BoardVersion board = hw.CheckBoardVersion();
   bool                    seed3 = (board == DaisySeed::BoardVersion::DAISY_SEED_3);
   RecordCheck("board", seed3,
               "libDaisy %d.%d.%d, board enum %d (DAISY_SEED_3=%d)",
               LIBDAISY_VER_MAJ, LIBDAISY_VER_MIN, LIBDAISY_VER_PATCH,
               static_cast<int>(board),
               static_cast<int>(DaisySeed::BoardVersion::DAISY_SEED_3));

   // -- 2. audio loopback --------------------------------------------------
   hw.StartAudio(AudioCallback);
   RecordCheck("audio", true,
               "48000 Hz stereo loopback running (48-sample blocks); "
               "patch AUDIOIN->AUDIOOUT and listen");

   // -- 3. SD --------------------------------------------------------------
   SdmmcHandler::Config sd_cfg;
   sd_cfg.speed = SdmmcHandler::Speed::STANDARD;
   sdmmc.Init(sd_cfg);

   FatFSInterface::Config fsi_cfg;
   fsi_cfg.media = FatFSInterface::Config::MEDIA_SD;
   fsi.Init(fsi_cfg);

   FATFS& fs = fsi.GetSDFileSystem();
   bool   mounted = (f_mount(&fs, "/", 0) == FR_OK);
   if(mounted)
   {
      ListDir("/");
      ListDir("/SAMPLES");
   }
   RecordCheck("sd", mounted, mounted ? "mounted; see listing above"
                                      : "mount failed (card present?)");

   // -- 4. OLED hello ------------------------------------------------------
   OledDisplay<SSD130xI2c128x64Driver>         display;
   OledDisplay<SSD130xI2c128x64Driver>::Config display_cfg;
   display_cfg.driver_config.transport_config.i2c_address = kOledAddress;
   // Defaults already match the module: I2C_1, 1 MHz, PB8=SCL, PB9=SDA.
   display.Init(display_cfg);
   display.Fill(false);
   display.SetCursor(0, 0);
   display.WriteString("NervousSuperGirl", Font_6x8, true);
   display.SetCursor(0, 12);
   display.WriteString("Phase 0 bring-up", Font_4x6, true);
   display.SetCursor(0, 22);
   display.WriteString("I2C1 0x3C PB8/PB9", Font_4x6, true);
   display.Update();
   RecordCheck("oled", true,
               "hello written @0x%02X — verify visually (blank => try "
               "0x3D, see header)",
               kOledAddress);

   // -- 5. MIDI UART -------------------------------------------------------
   MidiUartHandler::Config midi_cfg; // defaults: D14 / USART1 RX
   midi.Init(midi_cfg);
   midi.StartReceive();
   RecordCheck("midi", true,
               "listening on D14 (USART1 RX) — send DIN MIDI, events "
               "echo below");

   // -- 6. QSPI PersistentStore round-trip ---------------------------------
   nsg::PersistentStoreQspi<TestBlob> store;
   store.Init(hw.qspi);
   TestBlob blob_in  = {0x12345678u, 0x9ABCDEF0u, 42};
   bool     saved    = store.Save(blob_in);
   TestBlob blob_out = {};
   bool     loaded   = store.Load(blob_out);
   bool     store_ok = saved && loaded && blob_out.magic == blob_in.magic
                       && blob_out.value == blob_in.value
                       && blob_out.seq == blob_in.seq;
   RecordCheck("qspi", store_ok,
               "sector 0x%06X save/load round-trip %s",
               nsg::kPersistentStoreSectorOffset,
               store_ok ? "ok" : "FAILED");

   PrintSummary();

   // -- idle: blink, keep serving MIDI -------------------------------------
   while(1)
   {
      hw.SetLed((System::GetNow() & 511) > 255);

      midi.Listen();
      while(midi.HasEvents())
      {
         MidiEvent msg = midi.PopEvent();
         Console::PrintLine("MIDI: type=%d data=%02X %02X",
                            static_cast<int>(msg.type), msg.data[0],
                            msg.data[1]);
      }

      System::Delay(1);
   }
}