#!/bin/bash
F=".omo/senpi-task/children/st_01a105e6/sessions/st_01a105e6/2026-10-04T07-53-12.672Z_9532ae4a-e7b5-49bc-ad87-27a649c28d72.jsonl"
echo "=== Lines with read toolCall paths ==="
grep -n '"name":"read"' "$F" | while IFS= read -r line; do
  lineno=$(echo "$line" | cut -d: -f1)
  path=$(echo "$line" | grep -o '"path":"[^"]*"' | head -1 | sed 's/"path":"//;s/"$//')
  echo "Line $lineno: $path"
done
echo ""
echo "=== Lines with grep eval commands ==="
grep -n '"summary":"Search for\|"summary":"Find all\|"summary":"grep\|"summary":"Search' "$F" | head -20
echo ""
echo "=== All toolCall summaries ==="
grep -o '"summary":"[^"]*"' "$F" | sort -u | head -30
