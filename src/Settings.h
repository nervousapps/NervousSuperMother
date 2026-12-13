#ifndef SETTINGS_H
#define SETTINGS_H

#include <Arduino.h>
#include <EEPROM.h>

// ============================================================
// EEPROM SETTINGS PERSISTENCE
// Teensy 4.1 emulates 4KB EEPROM in flash
// ============================================================

// EEPROM address for settings storage
#define EEPROM_SETTINGS_ADDR 0

// Magic bytes for corruption detection: 0x4E56 ("NV")
#define SETTINGS_MAGIC 0x4E56

/**
 * AppSettings struct - stores all user-facing parameters that persist across reboots.
 * Float values are stored as integers to avoid struct alignment issues:
 *   - Pan (0.0-1.0) -> uint16_t (0-1023)
 *   - Speed (0.0-5.0) -> uint16_t (0-65535)
 *   - Reverb time (0.1-5.0) -> uint16_t (0-5000)
 *   - Level/gain (0.0-1.0 or 0.0-5.0) -> uint8_t (0-255)
 */
struct AppSettings {
  uint16_t magic;  // Magic bytes for corruption detection (0x4E56)
  uint8_t version; // Settings version (for future migrations)

  // Player volumes (0-100%, default 50%)
  int8_t playerVolume[8];

  // Legacy player1Pan/player2Pan: still read by the v1->v5 migration below.
  // Kept so the persisted EEPROM layout (addr 0) does not shift.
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

  // Auto-pan animation (PanAnimator.h), one global effect over all players:
  // sweep rate 0..255 -> 0.05..2.0 Hz (0 = off, pans stay at the stored
  // values) and the mode (false = spatial phase-offset sweep, true = random
  // re-picks). Appended so the persisted layout (EEPROM addr 0) does not
  // shift; v5 blobs get these defaults in load()'s migration.
  uint8_t panSpeed; // Default: 0 (animation off until the pot moves)
  bool panMode;     // Default: false (spatial)

  // Constructor to initialize defaults
  AppSettings() {
    magic = SETTINGS_MAGIC;
    version = 6;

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
 * Settings class - manages EEPROM persistence for AppSettings.
 */
class Settings {
private:
  AppSettings data;
  bool loaded = false;

public:
  /**
   * Load settings from EEPROM.
   * If magic bytes don't match or version is wrong, use defaults.
   */
  void load() {
    EEPROM.get(EEPROM_SETTINGS_ADDR, data);

    // Check magic bytes and version for corruption detection
    if (data.magic != SETTINGS_MAGIC) {
      // Corrupted or uninitialized EEPROM - use defaults
      data = AppSettings();
    } else if (data.version == 1 || data.version == 2) {
      if (data.version == 1) {
        for (int i = 0; i < 4; i++) {
          data.playerPan[i] = data.reservedPanLegacy[0];
          data.playerPan[i + 4] = data.reservedPanLegacy[1];
        }
      }
      for (int i = 0; i < 8; i++) {
        data.playerVolume[i] = constrain(data.playerVolume[i], 0, 10) * 10;
      }
      // Migrate directly to v6 with nmmMasterVolume initialized and the
      // auto-pan fields defaulted (added in v6)
      data.nmmMasterVolume = 409;
      data.panSpeed = 0;
      data.panMode = false;
      data.version = 6;
      EEPROM.put(EEPROM_SETTINGS_ADDR, data);
    } else if (data.version == 4) {
      // Migration from v4 to v6: add nmmMasterVolume and the auto-pan fields
      data.nmmMasterVolume = 409;
      data.midiChannel = 16;
      data.panSpeed = 0;
      data.panMode = false;
      data.version = 6;
      EEPROM.put(EEPROM_SETTINGS_ADDR, data);
    } else if (data.version == 5) {
      // Migration from v5 to v6: the auto-pan animation fields (appended, so
      // every earlier offset is unchanged). A v5 blob has no bytes for them,
      // so default the animation off and re-persist.
      data.panSpeed = 0;
      data.panMode = false;
      data.version = 6;
      EEPROM.put(EEPROM_SETTINGS_ADDR, data);
    } else if (data.version != 6) {
      data = AppSettings();
    }

    loaded = true;
  }

  /**
   * Save current settings to EEPROM.
   */
  void save() {
    // Write to EEPROM
    EEPROM.put(EEPROM_SETTINGS_ADDR, data);
  }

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
    data.playerPan[index] = (uint16_t)constrain(value * 1023.0f, 0.0f, 1023.0f);
  }

  // Speed: 0.0-5.0 <-> uint16_t 0-65535
  float getSpeedMin1() const {
    return data.speedMin1 / 65535.0f * 5.0f;
  }
  void setSpeedMin1(float value) {
    data.speedMin1 = (uint16_t)constrain(value / 5.0f * 65535.0f, 0.0f, 65535.0f);
  }

  float getSpeedMin2() const {
    return data.speedMin2 / 65535.0f * 5.0f;
  }
  void setSpeedMin2(float value) {
    data.speedMin2 = (uint16_t)constrain(value / 5.0f * 65535.0f, 0.0f, 65535.0f);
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
    data.playerVolume[index] = (int8_t)constrain(value, 0.0f, 100.0f);
  }

  // Reverb time: 0.1-5.0 <-> uint16_t 0-5000
  float getFxReverbTime() const {
    return data.fxReverbTime / 1000.0f;
  }
  void setFxReverbTime(float value) {
    data.fxReverbTime = (uint16_t)constrain(value * 1000.0f, 0.0f, 5000.0f);
  }

  // Reverb level: 0.0-1.0 <-> uint8_t 0-255
  float getFxReverbLevel() const {
    return data.fxReverbLevel / 255.0f;
  }
  void setFxReverbLevel(float value) {
    data.fxReverbLevel = (uint8_t)constrain(value * 255.0f, 0.0f, 255.0f);
  }

  // Reverb damping: 0.0-1.0 <-> uint8_t 0-255
  float getFxReverbDamping() const {
    return data.fxReverbDamping / 255.0f;
  }
  void setFxReverbDamping(float value) {
    data.fxReverbDamping = (uint8_t)constrain(value * 255.0f, 0.0f, 255.0f);
  }

  // Player to FX send: 0.0-1.0 <-> uint8_t 0-255
  float getPlayerToFxSend() const {
    return data.playerToFxSend / 255.0f;
  }
  void setPlayerToFxSend(float value) {
    data.playerToFxSend = (uint8_t)constrain(value * 255.0f, 0.0f, 255.0f);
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
    data.fxInputGain = (uint8_t)constrain(value / 5.0f * 255.0f, 0.0f, 255.0f);
  }

  // I2S2 volume (dry): 0.0-2.0 <-> uint8_t 0-255
  float getI2s2Volume() const {
    return data.i2s2Volume / 127.5f;
  }
  void setI2s2Volume(float value) {
    data.i2s2Volume = (uint8_t)constrain(value * 127.5f, 0.0f, 255.0f);
  }

  // I2S2 FX send: 0.0-1.0 <-> uint8_t 0-255
  float getI2s2FxSend() const {
    return data.i2s2FxSend / 255.0f;
  }
  void setI2s2FxSend(float value) {
    data.i2s2FxSend = (uint8_t)constrain(value * 255.0f, 0.0f, 255.0f);
  }

  // USB volume (dry): 0.0-2.0 <-> uint8_t 0-255
  float getUsbVolume() const {
    return data.usbVolume / 127.5f;
  }
  void setUsbVolume(float value) {
    data.usbVolume = (uint8_t)constrain(value * 127.5f, 0.0f, 255.0f);
  }

  // USB FX send: 0.0-1.0 <-> uint8_t 0-255
  float getUsbFxSend() const {
    return data.usbFxSend / 255.0f;
  }
  void setUsbFxSend(float value) {
    data.usbFxSend = (uint8_t)constrain(value * 255.0f, 0.0f, 255.0f);
  }

  // Master volume: 0.0-2.0 <-> uint16_t 0-1023
  float getMasterVolume() const {
    return data.nmmMasterVolume / 511.5f;
  }
  void setMasterVolume(float value) {
    data.nmmMasterVolume = (uint16_t)constrain(value * 511.5f, 0.0f, 1023.0f);
  }

  // Auto-pan speed: 0.0-1.0 <-> uint8_t 0-255 (0 = animation off; the pan
  // speed parameter's physical range is getPanSpeed() * PARAM_PAN_SPEED_MAX Hz)
  float getPanSpeed() const {
    return data.panSpeed / 255.0f;
  }
  void setPanSpeed(float value) {
    data.panSpeed = (uint8_t)constrain(value * 255.0f, 0.0f, 255.0f);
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
    data.midiChannel = (uint8_t)constrain(value + 0.5f, 1.0f, 16.0f);
  }

  // ============================================================
  // Navigation state (3) - for save/load sync
  // ============================================================

  // player_index: 0-7 (int8_t) <-> float (no scaling)
  float getPlayerIndex() const {
    return (float)data.player_index;
  }
  void setPlayerIndex(float value) {
    data.player_index = (int8_t)constrain(value + 0.5f, 0.0f, 7.0f);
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