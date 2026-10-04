# 05 — Remove memory leaks and dead allocations

**What to build:** NervousSuperMother constructor no longer leaks or allocates unused state. Memory usage is correct for Teensy 4.1 limits.

**Blocked by:** None — can start immediately

**Status:** ready-for-agent

- [ ] Remove duplicate `new DisplayDriver(lcd)` allocation in `NervousSuperMother` constructor
- [ ] Remove allocation of unused old state arrays: switches, buttons, encoders, muxcontrols, cvs and associated callback arrays if readers now own state
- [ ] Verify build memory reports show reduced RAM usage and no leak warnings
