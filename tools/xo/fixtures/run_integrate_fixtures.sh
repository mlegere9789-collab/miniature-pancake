#!/bin/bash
# run_integrate_fixtures.sh <results.json> <policy.json> <prev credits.json> <new credit dir> <scratch dir>
# Offline replay of integrate.py step 8: the real credit pass must PASS, doctored copies must FAIL (exit 1, named violation).
set -u
RES=$1; POL=$2; PREV=$3; NEW=$4; TMP=$5; mkdir -p "$TMP"
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
BASE=${BASE:-08f059eb}; PFX=${PFX:-origin/w0-sq26-}; REPO=${REPO:-/home/user/miniature-pancake}
rc_all=0
inv() { python3 "$HERE/integrate.py" --results "$RES" --base-commit "$BASE" --branch-prefix "$PFX" --prev-credits "$PREV" \
          --out-dir "$TMP/out" --policy-expect "$POL" --repo "$REPO" --check-invariants-only --skip-verify "$1" 2>&1; }
out=$(inv "$NEW"); rc=$?; echo "$out" | grep -E "invariants|PASS|FAIL" | sed 's/^/   /'
if [ $rc -eq 0 ]; then echo "EXPECTED-PASS ok  [real credit pass]"; else echo "UNEXPECTED [real credit pass] exit=$rc"; rc_all=1; fi
for mode in lost gained held job; do
  python3 "$HERE/fixtures/doctor_credits.py" "$NEW" "$TMP/$mode" $mode "$POL" "$PREV"
  case $mode in lost) want="lost 1 credited";; gained) want="credited but not clean: D8-FIXTURE-EXTRA-0001";; held) want="held row\(s\) credited";; job) want="not success";; esac
  out=$(inv "$TMP/$mode"); rc=$?; line=$(echo "$out" | grep -E "VIOLATED.*$want" | head -1)
  if [ $rc -ne 0 ] && [ -n "$line" ] && echo "$out" | tail -1 | grep -q "^FAIL"; then echo "EXPECTED-FAIL ok  [$mode] exit=$rc :: $line"
  else echo "UNEXPECTED [$mode] exit=$rc"; echo "$out" | tail -4; rc_all=1; fi
done
exit $rc_all
