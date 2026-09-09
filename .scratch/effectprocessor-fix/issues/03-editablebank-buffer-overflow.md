# 03 — Replace unsafe strcpy/strcat on editableBank

**What to build:** Loading WAV filenames from SD card into `editableBank` cannot overflow the 100 char buffer. User can load banks with long filenames without corrupting memory.

**Blocked by:** None — can start immediately

**Status:** ready-for-agent

- [ ] Replace `strcpy`/`strcat` on `editableBank` in `src/SamplePlayer.h` with bounded `strncpy`/`strncat` or `snprintf` with size limit 99
- [ ] Add validation that source path length < 99 before copy
- [ ] Build passes and existing bank loading tests still work
- [ ] Security audit shows no unbounded copy on editableBank
