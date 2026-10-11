#!/bin/bash
cd /Users/achillepenet/Documents/Arduino/NervousSuperMother

files=$(git diff --name-only $(git merge-base main HEAD) | grep -E '\.(h|cpp|ino)$' | grep -v DS_Store)

echo "=== Type-1 /** */ doc comments per file ==="
total=0
for f in $files; do
  c=$(grep -cE '/\*\*.*\*/' "$f" 2>/dev/null)
  if [ "$c" -gt 0 ] 2>/dev/null; then
    echo "$f: $c"
    total=$((total + c))
  fi
done
echo "Total Type-1 comments: $total"

echo ""
echo "=== Section divider lines per file ==="
for f in $files; do
  c=$(grep -cE '/\*[*]{10,}' "$f" 2>/dev/null)
  if [ "$c" -gt 0 ] 2>/dev/null; then
    echo "$f: $c"
  fi
done

echo ""
echo "=== Files with Type-1 comments (detail) ==="
for f in $files; do
  matches=$(grep -nE '^\s*/\*\*.*\*/\s*$' "$f" 2>/dev/null)
  if [ -n "$matches" ]; then
    echo "--- $f ---"
    echo "$matches"
  fi
done
