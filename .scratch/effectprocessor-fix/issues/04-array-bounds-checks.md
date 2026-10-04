# 04 — Add bounds checks for external indices

**What to build:** All public APIs that accept `byte inputIndex/typeIndex/index` validate the value before using it as an array index, preventing out-of-bounds memory access.

**Blocked by:** 02 — Fix reader typeIndex state/callback handling

**Status:** ready-for-agent

- [ ] Add bounds check in `NervousSuperMother::setHandleSwitchChange`, `setHandlePress`, `setHandleEncoderChange`, etc. before indexing `switchReaders`, `buttonReaders`, etc.
- [ ] Add bounds check in `NervousSuperMother::getInput(byte index)` before `inputs[index]`
- [ ] Add bounds check in each reader `read(typeIndex)` method; MuxReader pattern is reference
- [ ] Return early / no-op on out-of-bounds instead of accessing memory
