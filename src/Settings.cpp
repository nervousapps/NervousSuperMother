// Settings persistence wiring (target-only): the QSPI PersistentStore
// backend for AppSettings (ADR-0004). The struct, migration chain and
// accessors live in Settings.h (pure, host-tested).

#include "Settings.h"

#include "PersistentStoreQspi.h"

// Global settings instance - defined here to avoid multiple definitions
Settings settings;

namespace {
nsg::PersistentStoreQspi<AppSettings> settingsStore;
bool backendReady = false;
} // namespace

void Settings::initBackend(daisy::QSPIHandle &qspi) {
  settingsStore.Init(qspi, nsg::kSettingsSectorOffset);
  backendReady = true;
}

void Settings::load() {
  AppSettings raw;
  if (backendReady && settingsStore.Load(raw) && raw.magic == SETTINGS_MAGIC) {
    data = raw;
    // Migrated blobs are re-persisted so the next boot skips the chain.
    if (settingsMigrate(data)) {
      save();
    }
  } else {
    // Missing, corrupt or backend-not-ready: factory defaults.
    data = AppSettings();
  }
  loaded = true;
}

void Settings::save() {
  if (backendReady) {
    settingsStore.Save(data);
  }
}