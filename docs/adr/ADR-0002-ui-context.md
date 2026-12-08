# ADR-0002: UI context — one owner for screen identity and its control contract

Status: accepted (2026-12-08)

## Context

"What screen am I on, what does each encoder do, what do the sliders drive?"
was answered by reading five variables in five files: `appState().menuActive`,
`appState().activePageFunction`, `LCDML.FUNC_getID()`, `menuEditorFunction`
(static in MenuInit.cpp) and `appState().idleNavState`. The same derivation
chain (`selectingBank/selectingSample/selectingBase -> itemCount ->
selectedIndex -> encoder max`) was written four times — twice in one file.
Every screen transition had to remember to re-sync encoder ranges, the
previous-encoder value and the active page id, in the right order, or the UI
desynced. The idle nav machine existed in two styles at once (a value-based
one in MenuInit.cpp, a delta-based dead one in idle_render.h).

Worst, the parameter model depended on the menu framework: `ControlMap.h`
included `menu/MenuInit.h` just to poll `LCDML.FUNC_getID()`, so the core could
not be compiled off-target (the dependency ran UI-detail -> core table).

## Decision

A **UI context** module, split like the parameter module:

- `src/UiContext.h` (pure): screen identity — `inMenu`, `activePageId`,
  `navState`, `baseListIndex` — plus `deriveUiContract()`, the single pure
  derivation of the screen's control contract (`EncoderRole` per encoder).
  No Arduino/LCDML/SD includes.
- `src/UiContext.cpp` (wiring): LCDML callbacks, `applyEncoderContract()`,
  the transitions (`openMenu`, `exitToBase`, `onBaseActivate`), the idle nav
  machine, and the button handlers.

Rules:

- **Screen identity is stored, not discovered.** `lcdml_menu_control` is the
  only place that polls `LCDML.FUNC_getID()`; it stores the page id in the
  context at transitions. The control map and the parameter model read
  `ui().activePageId()` — `ControlMap.h` no longer includes the menu framework.
- **The contract is derived once and applied once** per transition
  (`applyEncoderContract()`), replacing ~50 scattered
  `updateEncodeursMaxValue`/`Value` writes and the four copies of the
  derivation chain. The `x4` detent encoding stays inside `EncoderReader`.
- **The idle nav machine lives in the context**, including both its encoder
  and button transitions; `idle_render.h` is rendering only.
- `appState()` keeps raw data only: `playerIndex`, `numDirectory/numFile`,
  `enc0Val` (the page editing value), and the patch-loading fields.
  `menuActive`, `idleNavState`, `activePageFunction`, `baseListIndex` moved out.
- Page predicates (`paramHasPlayerPage`, `paramIsClipOnly`) come from the
  parameter table, deleting the hand-maintained id-range functions.
  `applyCurrentControlMapping()` is gone: dispatchers read the stored page id
  at call time.

## Alternatives rejected

- **Derivation-only resolver** (pure functions, storage unchanged): smaller
  diff, but transitions would still manually patch five pieces of state.
- **Full absorption of appState** (menuActive/playerIndex into the context,
  appState deleted): 12 external writers migrate at once; too big a blast
  radius for this pass. `playerIndex` stays raw data.
- **Keep polling `FUNC_getID()` at call sites**: preserves the dependency
  inversion and keeps the core model uncompilable off-target.

## Consequences

- The parameter model and the control map no longer depend on LCDMenuLib2.
- The screen contract is host-tested (`test/test_ui_context`).
- New screens declare their contract once; a new encoder role is one enum
  value plus one branch in `applyEncoderContract()`.
- `EncoderReader`'s detent quantization is no longer re-derived by callers.
- `idle_render.h` lost its duplicate derivation blocks and the nav handlers.
