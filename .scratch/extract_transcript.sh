#!/bin/bash
F=".omo/senpi-task/children/st_01a105e6/sessions/st_01a105e6/2026-10-04T07-53-12.672Z_9532ae4a-e7b5-49bc-ad87-27a649c28d72.jsonl"
echo "=== Total lines ==="
wc -l "$F"
echo ""
echo "=== Line numbers with read tool calls ==="
grep -n '"toolName":"read"' "$F" | head -30
echo ""
echo "=== Line numbers mentioning Settings.h ==="
grep -n 'Settings.h' "$F" | head -20
echo ""
echo "=== Line numbers mentioning main.cpp ==="
grep -n 'main.cpp' "$F" | head -20
echo ""
echo "=== Line numbers mentioning version = 4 ==="
grep -n 'version = 4' "$F" | head -20
echo ""
echo "=== Line numbers mentioning applySettingsToAudio ==="
grep -n 'applySettingsToAudio' "$F" | head -20
echo ""
echo "=== Line numbers with toolName read and their content snippets ==="
grep -n '"toolName":"read"' "$F" | while read line; do
  lineno=$(echo "$line" | cut -d: -f1)
  next=$((lineno + 1))
  echo "--- Line $lineno ---"
  sed -n "${lineno}p" "$F" | head -c 200
  echo ""
done
