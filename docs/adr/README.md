# Architecture Decision Records

One ADR per significant architectural decision, numbered sequentially
(`ADR-0001-...md`). Each record captures the context, the decision, the
alternatives that were considered and rejected (and why), and the consequences —
so that future architecture reviews don't re-suggest a settled design.

Records:

| ADR | Decision | Status |
|-----|----------|--------|
| 0001 | Parameter module: one table owns every user-controllable value | accepted |
| 0002 | UI context: one owner for screen identity and its control contract | accepted |
| 0003 | Display covenant: CGRAM/column ownership in code, not comments | accepted |
| 0004 | Persistence backend: QSPI settings sector, SRAM-exec firmware | accepted |
| 0005 | Engine sample rate: 48 kHz (libDaisy v9 exposes no 44.1 kHz) | accepted |
