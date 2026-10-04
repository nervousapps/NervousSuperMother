#!/bin/bash
echo "=== All JSONL transcript files in children ==="
find .omo/senpi-task/children -name "*.jsonl" -exec wc -l {} \; 2>/dev/null | sort -rn | head -20
echo ""
echo "=== Searching for edit/write tool calls in ALL jsonl ==="
for f in $(find .omo/senpi-task -name "*.jsonl" 2>/dev/null); do
  count=$(grep -c '"edit"\|"write"' "$f" 2>/dev/null)
  if [ "$count" -gt 0 ]; then
    echo "$f: $count edit/write calls"
  fi
done
echo ""
echo "=== Searching for pio run or build in logs ==="
for f in $(find .omo/senpi-task -name "*.jsonl" 2>/dev/null); do
  if grep -q "pio run\|FLASH\|build" "$f" 2>/dev/null; then
    echo "$f: has build/pio references"
  fi
done
echo ""
echo "=== All run-continuation content ==="
for f in .omo/run-continuation/*.json; do
  echo "--- $f ---"
  cat "$f"
  echo ""
done
