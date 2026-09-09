# 01 — Wire effects output to PT8211 DAC

**What to build:** Effects mode produces audible output through PT8211 DAC. User switches to Effects mode via SW3, selects and toggles effects, and hears processed audio from i2s2 input routed through the effects chain to the DAC.

**Blocked by:** None — can start immediately

**Status:** ready-for-agent

- [ ] Uncomment and correctly wire `fxOutMixL/R → pt8211_2_1` AudioConnections in `src/AudioConnections.h`
- [ ] Ensure `EffectsProcessor::rebuildChain` creates/maintains the final AudioConnection to DAC, not only mixer gains
- [ ] Verify in build that effects mode routes i2s2 input → effects chain → fxOutMix → pt8211_2_1
- [ ] Sample player audio remains unchanged and still routes to PT8211
