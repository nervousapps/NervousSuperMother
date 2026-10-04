#!/bin/bash
echo "=== version=4 in transcripts ==="
grep -rl "version = 4" .omo/senpi-task/ 2>/dev/null
echo "=== applySettingsToAudio in transcripts ==="
grep -rl "applySettingsToAudio" .omo/senpi-task/ 2>/dev/null
echo "=== getPlayerPan in transcripts ==="
grep -rl "getPlayerPan" .omo/senpi-task/ 2>/dev/null
echo "=== i2s2VolumeValue in transcripts ==="
grep -rl "i2s2VolumeValue" .omo/senpi-task/ 2>/dev/null
echo "=== transcripts with Settings.h ==="
for f in $(find .omo/senpi-task/children -name "*.jsonl"); do
  if grep -q "Settings.h" "$f"; then
    echo "$f: $(wc -l < "$f") lines"
  fi
done
echo "=== transcripts with main.cpp ==="
for f in $(find .omo/senpi-task/children -name "*.jsonl"); do
  if grep -q "main.cpp" "$f"; then
    echo "$f: $(wc -l < "$f") lines"
  fi
done
