#!/bin/bash
cd /Users/achillepenet/Documents/Arduino/NervousSuperMother

files=$(git diff --name-only $(git merge-base main HEAD) | grep -E '\.(h|cpp|ino)$' | grep -v DS_Store)

echo "=== Commented-out code (// followed by code-like patterns) ==="
for f in $files; do
  matches=$(grep -nE '^\s*//\s*(if|for|while|return|int|void|byte|float|bool|char|const|else|switch|case|break|continue).*;' "$f" 2>/dev/null | head -10)
  if [ -n "$matches" ]; then
    echo "--- $f ---"
    echo "$matches"
  fi
done

echo ""
echo "=== Restating action-verb // comments across ALL files ==="
for f in $files; do
  matches=$(grep -nE '^\s*//\s*(Get|Set|Handle|Update|Init|Initialize|Load|Draw|Compute|Configure|Read|Store|Save|Reset|Map|Apply|Check) ' "$f" 2>/dev/null | head -15)
  if [ -n "$matches" ]; then
    echo "--- $f ---"
    echo "$matches"
  fi
done

echo ""
echo "=== All section dividers ==="
for f in $files; do
  matches=$(grep -nE '/\*{10,}|/{10,}|\.{5,}|^===|^---' "$f" 2>/dev/null | head -5)
  if [ -n "$matches" ]; then
    echo "--- $f ---"
    echo "$matches"
  fi
done
