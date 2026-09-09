# 02 — Fix reader typeIndex state/callback handling

**What to build:** All input readers correctly handle multiple inputs. Each Switch/Button/Encoder/CV/Trigger reader instance tracks its own state and callbacks per `typeIndex`, so changing encoder A does not trigger encoder B's handler.

**Blocked by:** None — can start immediately

**Status:** ready-for-agent

- [ ] Make ButtonReader, CVReader, EncoderReader, SwitchReader, TriggerReader use `typeIndex` for state arrays and callbacks, matching MuxReader pattern
- [ ] Ensure constructors allocate per-input arrays when parameterized, and `read()`/`setHandler()`/`getValue()` all index by `typeIndex`
- [ ] Verify multi-input scenario: two encoders with distinct handlers fire independently
- [ ] Build passes with no regression in single-input paths
