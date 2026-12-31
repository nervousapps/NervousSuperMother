// ControlMap persistence wiring (target-only): the control map lives in
// its own QSPI sector (ADR-0004). The pure map model (inventory, labels,
// validity, defaults, active-entry resolution) lives in ControlMap.h and
// is host-tested. The dispatchers land with the Phase 3 hardware layer —
// they need the audio engine's play/stop hooks.

#include "ControlMap.h"

#include "PersistentStoreQspi.h"

namespace {
nsg::PersistentStoreQspi<ControlMap> controlMapStore;
bool backendReady = false;
} // namespace

void controlMapInitBackend(daisy::QSPIHandle &qspi) {
  controlMapStore.Init(qspi, nsg::kControlMapSectorOffset);
  backendReady = true;
}

void loadControlMap() {
  ControlMap &m = controlMap();
  if (backendReady && controlMapStore.Load(m)
      && m.magic == CONTROL_MAP_MAGIC && m.version == CONTROL_MAP_VERSION) {
    return; // valid persisted map
  }
  defaultsControlMap(m);
  if (backendReady) {
    controlMapStore.Save(m);
  }
}

void saveControlMap() {
  if (backendReady) {
    controlMapStore.Save(controlMap());
  }
}