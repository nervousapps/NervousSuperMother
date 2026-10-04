#!/bin/bash
echo "=== git log deleted .omo files ==="
git log --all --diff-filter=D --name-only --pretty=format:"%H %s" -- '.omo/' 2>/dev/null | head -80
echo ""
echo "=== wc -l logs ==="
wc -l .omo/senpi-task/logs/*.jsonl 2>/dev/null
echo ""
echo "=== find ulw evidence ==="
find .omo/evidence -type d -name 'ulw' 2>/dev/null
echo ""
echo "=== git log .omo drafts ==="
git log --oneline -5 -- '.omo/drafts/' 2>/dev/null
echo ""
echo "=== git log .omo plans ==="
git log --oneline -5 -- '.omo/plans/' 2>/dev/null
