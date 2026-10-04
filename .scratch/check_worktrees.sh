#!/bin/bash
echo "=== WORKTREE: menu-refactor-w7 ==="
git --git-dir=.git --work-tree=../NervousSuperMother-wt/menu-refactor-w7 log --oneline -5 2>&1
echo ""
echo "=== Check Settings.h in menu-refactor-w7 worktree ==="
head -65 ../NervousSuperMother-wt/menu-refactor-w7/src/Settings.h 2>&1 | tail -10
echo ""
echo "=== WORKTREE: ui-ux-wave1 ==="
git --git-dir=.git --work-tree=../NervousSuperMother-wt/ui-ux-wave1 log --oneline -5 2>&1
echo ""
echo "=== Check Settings.h in ui-ux-wave1 worktree ==="
head -65 ../NervousSuperMother-wt/ui-ux-wave1/src/Settings.h 2>&1 | tail -10
echo ""
echo "=== WORKTREE: nsm-review ==="
git --git-dir=.git --work-tree=/private/tmp/nsm-review-worktree log --oneline -5 2>&1
echo ""
echo "=== Check Settings.h in nsm-review worktree ==="
head -65 /private/tmp/nsm-review-worktree/src/Settings.h 2>&1 | tail -10
echo ""
echo "=== Check applySettingsToAudio in all worktrees ==="
grep -rl "applySettingsToAudio" ../NervousSuperMother-wt/ /private/tmp/nsm-review-worktree/ 2>/dev/null
echo ""
echo "=== Check version = 4 in all worktrees ==="
grep -n "version = 4" ../NervousSuperMother-wt/*/src/Settings.h /private/tmp/nsm-review-worktree/src/Settings.h 2>/dev/null
