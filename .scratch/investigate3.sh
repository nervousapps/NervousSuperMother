#!/bin/bash
echo "=== git worktree list ==="
git worktree list 2>&1
echo ""
echo "=== git fsck dangling ==="
git fsck --full --dangling --no-reflogs 2>&1 | head -30
echo ""
echo "=== git reflog all ==="
git reflog --all --oneline 2>&1 | head -30
echo ""
echo "=== children transcript files ==="
find .omo/senpi-task/children -name "*.jsonl" -exec wc -l {} \; 2>/dev/null | sort -rn | head -20
echo ""
echo "=== st_01a0e2d2 log ==="
cat .omo/senpi-task/logs/st_01a0e2d2.jsonl 2>/dev/null | head -20
echo ""
echo "=== st_01a0e298 log ==="
cat .omo/senpi-task/logs/st_01a0e298.jsonl 2>/dev/null | head -20
echo ""
echo "=== st_01a0e2a4 log ==="
cat .omo/senpi-task/logs/st_01a0e2a4.jsonl 2>/dev/null | head -20
echo ""
echo "=== st_01a0f1a0 log ==="
cat .omo/senpi-task/logs/st_01a0f1a0.jsonl 2>/dev/null | head -20
