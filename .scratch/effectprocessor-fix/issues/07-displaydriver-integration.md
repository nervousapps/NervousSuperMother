# 07 — Integrate DisplayDriver for display output

**What to build:** Display updates use `DisplayDriver` scrolling and batch mode. User sees correct scrolling text on 20x2 LCD without direct `lcd` calls scattered in NervousSuperMother.

**Blocked by:** 05 — Remove memory leaks and dead allocations

**Status:** ready-for-agent

- [ ] Route `updateLine`, `updateOneChar`, `refreshDisplay` in `NervousSuperMother` through `displayDriver`
- [ ] Remove direct `lcd` usage from those methods or delegate to DisplayDriver
- [ ] Ensure `setCustomDisplayRefresh` uses DisplayDriver callback API
- [ ] Build passes and display shows correct lines with scrolling support
