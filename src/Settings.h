#ifndef SETTINGS_H
#define SETTINGS_H

// ============================================================
// APP SETTINGS — user-facing persisted parameters + migration
//
// Daisy Seed3 port (Phase 1): no Arduino.h / EEPROM.h. Persistence runs
// through the QSPI PersistentStore (ADR-0004); the backend wiring lives in
// Settings.cpp (target-only), while the struct, the migration chain and the
// typed accessors below stay pure and host-tested (test/test_settings).
// ============================================================

#include <stdint.h>

// Settings magic bytes for corruption detection: 0x4E56 ("NV")
#define SETTINGS_MAGIC 0x4E56

// CV jack roles (plan §3): each CV1-4 jack is either continuous modulation
// (the T41 behavior) or a trigger source (threshold detect with hysteresis).
#define CV_ROLE_CV 0
#define CV_ROLE_TRIGGER 1
#define CV_COUNT 4
// Trigger threshold in millivolts at the jack. Idle reads 2.2 V, a +5 V gate
// pulls to ~0.55 V and a +12 V gate clips to ~0 V, so ~1.5 V detects both
// (Phase 5 calibrates the exact value + hysteresis).
#define CV_THRESHOLD_DEFAULT_MV 1500

// Forward declaration keeps this header libDaisy-free (Settings.cpp owns
// the PersistentStoreQspi<AppSettings> instance).
namespace daisy {
class QSPIHandle;
}

// Pure clamp (replaces Arduino's constrain; host-safe).
template <typename T>
inline T settingsConstrain(T value, T low, T high) {
  if (value < low)
    return low;
  if (value > high)
    return high;
  return value;
}

/**
 * AppSettings struct - stores all user-facing parameters that persist across reboots.
 * Float values are stored as integers to avoid struct alignment issues:
 *   - Pan (0.0-1.0) -> uint16_t (0-1023)
 *   - Speed (0.0-5.0) -> uint16_t (0-65535)
 *   - Reverb time (0.1-5.0) -> uint16_t (0-5000)
 *   - Level/gain (0.0-1.0 or 0.0-5.0) -> uint8_t (0-255)
 *
 * Layout is append-only: new fields go at the end and the migration chain
 * (settingsMigrate below) defaults them for older blobs. Do not reorder or
 * resize existing fields.
 */
struct AppSettings {
  uint16_t magic;  // Magic bytes for corruption detection (0x4E56)
  uint8_t version; // Settings version (for migrations)

  // Player volumes (0-100%, default 50%)
  int8_t playerVolume[8];

  // Legacy player1Pan/player2Pan: still read by the v1->v5 migration below.
  // Kept so the persisted layout does not shift.
  uint16_t reservedPanLegacy[2];

  // Speed floor for CV modulation (0.0-5.0 mapped to 0-65535)
  uint16_t speedMin1; // Default: 13107 (1.0f)
  uint16_t speedMin2; // Default: 13107 (1.0f)

  // Directory/file selection (default 0)
  int16_t numDirectory; // Default: 0
  int16_t numFile;      // Default: 0

  // Player index (0-7, stored as int8_t)
  int8_t player_index; // Default: 0

  // Effects reverb parameters
  uint16_t fxReverbTime;    // 0-5000 mapped to 0.1-5.0 seconds, default: 2500 (2.5f)
  uint8_t fxReverbLevel;    // 0-255 mapped to 0.0-1.0, default: 127 (0.5f)
  uint8_t fxReverbDamping;  // 0-255 mapped to 0.0-1.0, default: 127 (0.5f)
  uint8_t playerToFxSend;   // 0-255 mapped to 0.0-1.0, default: 0 (0.0f)
  uint8_t fxInputGain;      // 0-255 mapped to 0.0-5.0, default: 51 (1.0f)
  uint8_t i2s2Volume;       // 0-255 mapped to 0.0-1.0, default: 127 (0.5f)
  uint8_t i2s2FxSend;       // 0-255 mapped to 0.0-1.0, default: 0 (0.0f)
  uint8_t usbVolume;        // 0-255 mapped to 0.0-1.0, default: 127 (0.5f)
  uint8_t usbFxSend;        // 0-255 mapped to 0.0-1.0, default: 0 (0.0f)
  uint16_t nmmMasterVolume; // 0-1023 mapped to 0.0-1.0, default: 819 (0.8f)
  uint8_t midiChannel;      // 1-16 MIDI channel, default: 16

  // Per-player pan (0.0-1.0 mapped to 0-1023)
  uint16_t playerPan[8];

  // Per-player CV enabled (default true)
  bool playerCvEnabled[8];

  // Auto-pan animation (PanAnimator), one global effect over all players:
  // sweep rate 0..255 -> 0.05..10.0 Hz (0 = off, pans stay at the stored
  // values) and the mode (false = spatial phase-offset sweep, true = random
  // re-picks). Appended in v6.
  uint8_t panSpeed; // Default: 0 (animation off until the pot moves)
  bool panMode;     // Default: false (spatial)

  // CV jack roles + trigger thresholds (appended in v7, plan §3). Default:
  // every jack is a continuous CV with the ~1.5 V trigger threshold.
  uint8_t cvMode[CV_COUNT];          // CV_ROLE_CV / CV_ROLE_TRIGGER
  uint16_t cvThresholdMv[CV_COUNT];  // millivolts at the jack

  // Constructor to initialize defaults
  AppSettings() {
    magic = SETTINGS_MAGIC;
    version = 7;

    // Player volumes default to 50%
    for (int i = 0; i < 8; i++) {
      playerVolume[i] = 50;
    }

    // Pan defaults to center (0.5f = 512)
    reservedPanLegacy[0] = 512;
    reservedPanLegacy[1] = 512;
    for (int i = 0; i < 8; i++) {
      playerPan[i] = 512;
    }
    // CV enabled defaults to true
    for (int i = 0; i < 8; i++) {
      playerCvEnabled[i] = true;
    }

    // Auto-pan off by default: the effect engages when POT1 moves
    panSpeed = 0;
    panMode = false;

    // CV jacks default to continuous modulation with the ~1.5 V threshold
    for (int i = 0; i < CV_COUNT; i++) {
      cvMode[i] = CV_ROLE_CV;
      cvThresholdMv[i] = CV_THRESHOLD_DEFAULT_MV;
    }

    // Speed defaults to 1.0f (13107/65535 * 5.0 = 1.0)
    speedMin1 = 13107;
    speedMin2 = 13107;

    // Directory/file defaults
    numDirectory = 0;
    numFile = 0;

    // Player index default
    player_index = 0;

    // Reverb defaults
    fxReverbTime = 2500;   // 2.5f seconds
    fxReverbLevel = 127;   // 0.5f
    fxReverbDamping = 127; // 0.5f
    playerToFxSend = 0;    // 0.0f
    fxInputGain = 51;      // 1.0f (51/255 * 5.0 = 1.0)
    i2s2Volume = 64;       // 0.5f (64/127.5 = 0.5)
    i2s2FxSend = 0;        // 0.0f
    usbVolume = 64;        // 0.5f (64/127.5 = 0.5)
    usbFxSend = 0;         // 0.0f
    nmmMasterVolume = 409; // 0.8f (409/511.5 = 0.8)
    midiChannel = 16;      // Default MIDI channel 16
  }
};

/**
 * Pure migration chain: bring any loaded blob up to the current version.
 *
 * Fields are append-only, so older blobs map onto the current struct at the
 * same offsets; each step only defaults the fields its version lacks.
 * Returns true when `data` was modified (the caller should re-persist).
 * Unknown versions reset to defaults. Magic checking is the caller's job
 * (a bad magic means "use defaults", not "migrate").
 */
inline bool settingsMigrate(AppSettings &data) {
  bool changed = false;
  if (data.version == 1 || data.version == 2) {
    if (data.version == 1) {
      // v1 stored two legacy pan values instead of per-player pans.
      for (int i = 0; i < 4; i++) {
        data.playerPan[i] = data.reservedPanLegacy[0];
        data.playerPan[i + 4] = data.reservedPanLegacy[1];
      }
    }
    // v1/v2 stored volumes on a 0-10 scale.
    for (int i = 0; i < 8; i++) {
      int v = data.playerVolume[i];
      v = settingsConstrain(v, 0, 10);
      data.playerVolume[i] = (int8_t)(v * 10);
    }
    // Migrate directly to v6 with nmmMasterVolume initialized and the
    // auto-pan fields defaulted (added in v6).
    data.nmmMasterVolume = 409;
    data.panSpeed = 0;
    data.panMode = false;
    data.version = 6;
    changed = true;
  } else if (data.version == 4) {
    // v4 -> v6: add nmmMasterVolume and the auto-pan fields
    data.nmmMasterVolume = 409;
    data.midiChannel = 16;
    data.panSpeed = 0;
    data.panMode = false;
    data.version = 6;
    changed = true;
  } else if (data.version == 5) {
    // v5 -> v6: the auto-pan animation fields (appended, so every earlier
    // offset is unchanged). A v5 blob has no bytes for them, so default the
    // animation off.
    data.panSpeed = 0;
    data.panMode = false;
    data.version = 6;
    changed = true;
  }

  if (data.version == 6) {
    // v6 -> v7: CV jack roles + trigger thresholds (appended). Default every
    // jack to continuous modulation with the ~1.5 V threshold.
    for (int i = 0; i < CV_COUNT; i++) {
      data.cvMode[i] = CV_ROLE_CV;
      data.cvThresholdMv[i] = CV_THRESHOLD_DEFAULT_MV;
    }
    data.version = 7;
    changed = true;
  } else if (data.version != 7) {
    // Unknown version: unusable, reset.
    data = AppSettings();
    return true;
  }
  return changed;
}

/**
 * Settings class - owns the AppSettings instance, its migration and the
 * typed accessors. Persistence (load/save) is target-only and implemented
 * in Settings.cpp on top of the QSPI PersistentStore (ADR-0004).
 */
class Settings {
private:
  AppSettings data;
  bool loaded = false;

public:
  // ---- target-only persistence wiring (Settings.cpp) ----

  /** Bind the QSPI backend (call once at boot, before load()). */
  void initBackend(daisy::QSPIHandle &qspi);

  /**
   * Load settings from the persistent store.
   * Missing/corrupt blobs fall back to defaults; older versions are migrated
   * (settingsMigrate) and re-persisted.
   */
  void load();

  /** Save current settings to the persistent store. */
  void save();

  /**
   * Check if settings have been loaded.
   */
  bool isLoaded() const {
    return loaded;
  }

  /**
   * Get the settings data (mutable access for handlers to update).
   */
  AppSettings &getData() {
    return data;
  }

  /**
   * Get the settings data (read-only access).
   */
  const AppSettings &getData() const {
    return data;
  }

  // ============================================================
  // Typed float accessor methods
  // Pure parameters (11)
  // ============================================================

  // Pan: 0.0-1.0 <-> uint16_t 0-1023
  float getPlayerPan(int index) const {
    if (index < 0 || index >= 8)
      return 0.5f;
    return data.playerPan[index] / 1023.0f;
  }
  void setPlayerPan(int index, float value) {
    if (index < 0 || index >= 8)
      return;
    data.playerPan[index] = (uint16_t)settingsConstrain(value * 1023.0f, 0.0f, 1023.0f);
  }

  // Speed: 0.0-5.0 <-> uint16_t 0-65535
  float getSpeedMin1() const {
    return data.speedMin1 / 65535.0f * 5.0f;
  }
  void setSpeedMin1(float value) {
    data.speedMin1 = (uint16_t)settingsConstrain(value / 5.0f * 65535.0f, 0.0f, 65535.0f);
  }

  float getSpeedMin2() const {
    return data.speedMin2 / 65535.0f * 5.0f;
  }
  void setSpeedMin2(float value) {
    data.speedMin2 = (uint16_t)settingsConstrain(value / 5.0f * 65535.0f, 0.0f, 65535.0f);
  }

  // Volume: 0-100 (int8_t) <-> float (no scaling)
  float getPlayerVolume(int index) const {
    if (index < 0 || index >= 8)
      return 50.0f;
    return (float)data.playerVolume[index];
  }
  void setPlayerVolume(int index, float value) {
    if (index < 0 || index >= 8)
      return;
    data.playerVolume[index] = (int8_t)settingsConstrain(value, 0.0f, 100.0f);
  }

  // Reverb time: 0.1-5.0 <-> uint16_t 0-5000
  float getFxReverbTime() const {
    return data.fxReverbTime / 1000.0f;
  }
  void setFxReverbTime(float value) {
    data.fxReverbTime = (uint16_t)settingsConstrain(value * 1000.0f, 0.0f, 5000.0f);
  }

  // Reverb level: 0.0-1.0 <-> uint8_t 0-255
  float getFxReverbLevel() const {
    return data.fxReverbLevel / 255.0f;
  }
  void setFxReverbLevel(float value) {
    data.fxReverbLevel = (uint8_t)settingsConstrain(value * 255.0f, 0.0f, 255.0f);
  }

  // Reverb damping: 0.0-1.0 <-> uint8_t 0-255
  float getFxReverbDamping() const {
    return data.fxReverbDamping / 255.0f;
  }
  void setFxReverbDamping(float value) {
    data.fxReverbDamping = (uint8_t)settingsConstrain(value * 255.0f, 0.0f, 255.0f);
  }

  // Player to FX send: 0.0-1.0 <-> uint8_t 0-255
  float getPlayerToFxSend() const {
    return data.playerToFxSend / 255.0f;
  }
  void setPlayerToFxSend(float value) {
    data.playerToFxSend = (uint8_t)settingsConstrain(value * 255.0f, 0.0f, 255.0f);
  }

  // CV enabled per player: bool <-> uint8_t 0/1
  bool getPlayerCvEnabled(int index) const {
    if (index < 0 || index >= 8)
      return true;
    return data.playerCvEnabled[index];
  }
  void setPlayerCvEnabled(int index, bool value) {
    if (index < 0 || index >= 8)
      return;
    data.playerCvEnabled[index] = value;
  }

  // FX input gain: 0.0-5.0 <-> uint8_t 0-255 (scaled by 5.0)
  float getFxInputGain() const {
    return data.fxInputGain / 255.0f * 5.0f;
  }
  void setFxInputGain(float value) {
    data.fxInputGain = (uint8_t)settingsConstrain(value / 5.0f * 255.0f, 0.0f, 255.0f);
  }

  // I2S2 volume (dry): 0.0-2.0 <-> uint8_t 0-255
  float getI2s2Volume() const {
    return data.i2s2Volume / 127.5f;
  }
  void setI2s2Volume(float value) {
    data.i2s2Volume = (uint8_t)settingsConstrain(value * 127.5f, 0.0f, 255.0f);
  }

  // I2S2 FX send: 0.0-1.0 <-> uint8_t 0-255
  float getI2s2FxSend() const {
    return data.i2s2FxSend / 255.0f;
  }
  void setI2s2FxSend(float value) {
    data.i2s2FxSend = (uint8_t)settingsConstrain(value * 255.0f, 0.0f, 255.0f);
  }

  // USB volume (dry): 0.0-2.0 <-> uint8_t 0-255
  float getUsbVolume() const {
    return data.usbVolume / 127.5f;
  }
  void setUsbVolume(float value) {
    data.usbVolume = (uint8_t)settingsConstrain(value * 127.5f, 0.0f, 255.0f);
  }

  // USB FX send: 0.0-1.0 <-> uint8_t 0-255
  float getUsbFxSend() const {
    return data.usbFxSend / 255.0f;
  }
  void setUsbFxSend(float value) {
    data.usbFxSend = (uint8_t)settingsConstrain(value * 255.0f, 0.0f, 255.0f);
  }

  // Master volume: 0.0-2.0 <-> uint16_t 0-1023
  float getMasterVolume() const {
    return data.nmmMasterVolume / 511.5f;
  }
  void setMasterVolume(float value) {
    data.nmmMasterVolume = (uint16_t)settingsConstrain(value * 511.5f, 0.0f, 1023.0f);
  }

  // Auto-pan speed: 0.0-1.0 <-> uint8_t 0-255 (0 = animation off; the pan
  // speed parameter's physical range is getPanSpeed() * PARAM_PAN_SPEED_MAX Hz)
  float getPanSpeed() const {
    return data.panSpeed / 255.0f;
  }
  void setPanSpeed(float value) {
    data.panSpeed = (uint8_t)settingsConstrain(value * 255.0f, 0.0f, 255.0f);
  }

  // Auto-pan mode: false = spatial (phase-offset sweep), true = random
  bool getPanMode() const {
    return data.panMode;
  }
  void setPanMode(bool value) {
    data.panMode = value;
  }

  // MIDI channel: 1-16 (uint8_t) <-> float (no scaling)
  float getMidiChannel() const {
    return (float)data.midiChannel;
  }
  void setMidiChannel(float value) {
    data.midiChannel = (uint8_t)settingsConstrain(value + 0.5f, 1.0f, 16.0f);
  }

  // ============================================================
  // CV jack roles + trigger thresholds (v7)
  // ============================================================

  // CV role per jack: CV_ROLE_CV (continuous) / CV_ROLE_TRIGGER (edges)
  uint8_t getCvMode(int index) const {
    if (index < 0 || index >= CV_COUNT)
      return CV_ROLE_CV;
    return data.cvMode[index];
  }
  void setCvMode(int index, uint8_t mode) {
    if (index < 0 || index >= CV_COUNT)
      return;
    data.cvMode[index] = mode;
  }

  // Trigger threshold per jack, millivolts at the jack (see
  // CV_THRESHOLD_DEFAULT_MV). Clamped to the 0-5000 mV range.
  uint16_t getCvThresholdMv(int index) const {
    if (index < 0 || index >= CV_COUNT)
      return CV_THRESHOLD_DEFAULT_MV;
    return data.cvThresholdMv[index];
  }
  void setCvThresholdMv(int index, uint16_t mv) {
    if (index < 0 || index >= CV_COUNT)
      return;
    data.cvThresholdMv[index] = settingsConstrain(mv, (uint16_t)0, (uint16_t)5000);
  }

  // ============================================================
  // Navigation state (3) - for save/load sync
  // ============================================================

  // player_index: 0-7 (int8_t) <-> float (no scaling)
  float getPlayerIndex() const {
    return (float)data.player_index;
  }
  void setPlayerIndex(float value) {
    data.player_index = (int8_t)settingsConstrain(value + 0.5f, 0.0f, 7.0f);
  }

  // numDirectory: int16_t <-> float (no scaling)
  float getNumDirectory() const {
    return (float)data.numDirectory;
  }
  void setNumDirectory(float value) {
    data.numDirectory = (int16_t)(value + 0.5f);
  }

  // numFile: int16_t <-> float (no scaling)
  float getNumFile() const {
    return (float)data.numFile;
  }
  void setNumFile(float value) {
    data.numFile = (int16_t)(value + 0.5f);
  }
};

extern Settings settings;

#endif // SETTINGS_H