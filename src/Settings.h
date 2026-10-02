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

  // Pan settings (0.0-1.0 mapped to 0-1023)
  uint16_t player1Pan; // Default: 512 (0.5f)
  uint16_t player2Pan; // Default: 512 (0.5f)

  // Speed floor for CV modulation (0.0-5.0 mapped to 0-65535)
  uint16_t speedMin1; // Default: 0 (0.0f)
  uint16_t speedMin2; // Default: 0 (0.0f)

  // Directory/file selection (default 0)
  int16_t numDirectory; // Default: 0
  int16_t numFile;      // Default: 0

  // Player index (0-7, stored as int8_t)
  int8_t player_index; // Default: 0

  // Effects reverb parameters
  uint16_t fxReverbTime;   // 0-5000 mapped to 0.1-5.0 seconds, default: 2500 (2.5f)
  uint8_t fxReverbLevel;   // 0-255 mapped to 0.0-1.0, default: 127 (0.5f)
  uint8_t fxReverbDamping; // 0-255 mapped to 0.0-1.0, default: 127 (0.5f)
  uint8_t playerToFxSend;  // 0-255 mapped to 0.0-1.0, default: 0 (0.0f)
  uint8_t fxInputGain;     // 0-255 mapped to 0.0-5.0, default: 51 (1.0f)

  // i2s2 input gain (0-100 range, default 5)
  int8_t i2s2VolumeValue; // Default: 5

  // Per-player pan (0.0-1.0 mapped to 0-1023)
  uint16_t playerPan[8];

  // Constructor to initialize defaults
  AppSettings() {
    magic = SETTINGS_MAGIC;
    version = 3;

    // Player volumes default to 50%
    for (int i = 0; i < 8; i++) {
      playerVolume[i] = 50;
    }

    // Pan defaults to center (0.5f = 512)
    player1Pan = 512;
    player2Pan = 512;
    for (int i = 0; i < 8; i++) {
      playerPan[i] = 512;
    }

    // Speed defaults to 0
    speedMin1 = 0;
    speedMin2 = 0;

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

    // i2s2 volume default
    i2s2VolumeValue = 5;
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
          data.playerPan[i] = data.player1Pan;
          data.playerPan[i + 4] = data.player2Pan;
        }
      }
      for (int i = 0; i < 8; i++) {
        data.playerVolume[i] = constrain(data.playerVolume[i], 0, 10) * 10;
      }
      data.version = 3;
      EEPROM.put(EEPROM_SETTINGS_ADDR, data);
    } else if (data.version != 3) {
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
};

extern Settings settings;

#endif // SETTINGS_H