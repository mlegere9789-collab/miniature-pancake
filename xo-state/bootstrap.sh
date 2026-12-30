#!/bin/bash
# bootstrap.sh <new-scratchpad-dir> : recreate the old XO's working layout in a fresh container.
# Run from the repo root on a checkout that contains xo-state/ (branch w0-xo-handoff).
set -e
NEW=${1:?usage: bootstrap.sh <scratchpad dir>}
OLD=/tmp/claude-0/s/182825443961/scratchpad
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(git -C "$HERE" rev-parse --show-toplevel)
mkdir -p "$NEW"/{kb,briefs,hb,w,b,triage,workflows,results}
cp -r "$HERE"/kb/. "$NEW"/kb/
cp "$HERE"/briefs/*.md "$NEW"/briefs/
cp "$HERE"/workflows/*.js "$NEW"/workflows/
cp "$HERE"/COORD_STATE.md "$HERE"/XO_PLAN.md "$HERE"/USAGE_LEDGER.md "$NEW"/
cp "$HERE"/data/triage.json "$NEW"/triage/triage.json
mkdir -p "$NEW"/crb36/credit && cp "$HERE"/data/credits_crb36.jsonl "$NEW"/crb36/credit/credits.json
cp "$HERE"/data/rejfix_spec.json "$NEW"/ 2>/dev/null || true
cp "$HERE"/results/* "$NEW"/results/
# rewrite the hard-coded old scratchpad path everywhere
grep -rIl "$OLD" "$NEW" 2>/dev/null | while read -r f; do sed -i "s#$OLD#$NEW#g" "$f"; done
chmod +x "$NEW"/kb/*.sh "$NEW"/kb/xo/*.sh 2>/dev/null || true
ln -sf xo/integrate.py "$NEW"/kb/integrate.py 2>/dev/null || true
ln -sf xo/presubmit.sh "$NEW"/kb/presubmit.sh 2>/dev/null || true
# worktrees: persistent lanes + integration candidate worktree
git -C "$REPO" fetch -q origin
for n in 1 2 3 4 5; do
  [ -d "$NEW/w/lane$n" ] || git -C "$REPO" worktree add -q --detach "$NEW/w/lane$n" origin/claude/pdf-audit-i2bvwm
  mkdir -p "$NEW/b/lane$n" "$NEW/b/lane$n-mg"
done
[ -d "$NEW/w/cand13" ] || git -C "$REPO" worktree add -q --detach "$NEW/w/cand13" origin/claude/pdf-audit-i2bvwm
echo "bootstrap done. scratchpad=$NEW ; PR head=$(git -C "$REPO" rev-parse --short origin/claude/pdf-audit-i2bvwm)"
echo "NOTE: kb/xo/*.py read S from env or constants; if a tool still shows the old path run: grep -rn 182825443961 $NEW"
echo "Next: read xo-state/HANDOFF.md, run: python3 $NEW/kb/monitor.py --once"
