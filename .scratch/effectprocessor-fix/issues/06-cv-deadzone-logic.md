# 06 — Fix CV deadzone threshold logic

**What to build:** CV inputs across full 0-1023 ADC range are reported correctly. Values above deadzone threshold are stored and passed to callbacks.

**Blocked by:** None — can start immediately

**Status:** ready-for-agent

- [ ] Fix `CVReader::read()` condition: store value when `value >= DEADZONE_THRESHOLD` or adjust threshold logic to filter noise near zero, not discard high values
- [ ] Ensure `values[0]` is updated for all valid CV ranges
- [ ] Verify with code analysis that CV values 940-1023 are no longer discarded
