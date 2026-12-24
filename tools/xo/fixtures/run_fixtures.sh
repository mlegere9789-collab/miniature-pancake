#!/bin/bash
# run_fixtures.sh <scratch-worktree> <manifest.json> [integration-ref]
# Applies one deliberate defect at a time to a SCRATCH worktree (it is reset with git reset --hard / git clean -fd
# after each case, so never point this at a worktree with work in it) and checks that presubmit.sh fails with the
# expected message. Prints one result line per case; exit 0 only if every case failed in the expected way.
set -u
WT=$(cd "$1" && pwd); MAN=$(cd "$(dirname "$2")" && pwd)/$(basename "$2"); IREF=${3:-08f059eb}
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
rc_all=0
reset() { git -C "$WT" reset -q --hard HEAD; git -C "$WT" clean -qfd; }
runcase() { # name, only-checks, expected-regex, manifest
  local name=$1 only=$2 want=$3 man=${4:-$MAN}
  out=$("$HERE/presubmit.sh" --worktree "$WT" --manifest "$man" --integration-ref "$IREF" --only "$only" 2>&1); rc=$?
  line=$(echo "$out" | grep -E "$want" | head -1)
  if [ $rc -ne 0 ] && [ -n "$line" ]; then echo "EXPECTED-FAIL ok  [$name] exit=$rc :: $line"
  else echo "UNEXPECTED   [$name] exit=$rc, wanted /$want/"; echo "$out" | tail -5; rc_all=1; fi
}
reset
# 1. floating std::to_chars in an added line of a test file
F=dino8-kernel/tests/extra/sq26_bim_units_tests.cpp
printf '\n#include <charconv>\nstatic void fx_to_chars() { char b[32]; std::to_chars(b, b + 32, 1.5); }\n' >> "$WT/$F"
runcase to_chars 5 "FAIL \[5 .*to_chars"; reset
# 2. a diff that deletes an assert from a pre-existing test file
G=$(git -C "$WT" grep -l 'd8test::Check(' 08f059eb -- dino8-kernel/tests/extra | grep -v sq26 | head -1 | sed 's/^[^:]*://')
python3 - "$WT/$G" <<'P'
import sys
p = sys.argv[1]; L = open(p).read().split("\n")
i = next(k for k, l in enumerate(L) if "d8test::Check(" in l); del L[i]; open(p, "w").write("\n".join(L))
P
runcase deleted_assert 4 "FAIL \[4 .*(assert/test line) deleted or changed"; reset
# 3. an added file that uses std::sort without <algorithm>
cat > "$WT/dino8-kernel/tests/extra/fx_missing_algorithm_tests.cpp" <<'P'
#include <vector>

#include "test_registry.h"

D8_EXTRA_TEST(FxSortWithoutAlgorithm) {
  std::vector<int> v{3, 1, 2};
  std::sort(v.begin(), v.end());
  d8test::Check(v[0] == 1, "sorted");
}
P
runcase missing_algorithm 5 "FAIL \[5 .*std::sort used but <algorithm> is not included"; reset
# 4. a clause with no tag (manifest variant with a clause on the first row)
python3 - "$MAN" "$HERE/fixtures/clause_batch.json" <<'P'
import json, sys
m = json.load(open(sys.argv[1]))
m["rows"][0]["clauses"] = [{"id": "1", "text": "clause one of the row statement"}, {"id": "2", "text": "clause two of the row statement"}]
json.dump(m, open(sys.argv[2], "w"), indent=1)
P
runcase missing_clause_tag 3 "FAIL \[3 .*clause 1 has no tag" "$HERE/fixtures/clause_batch.json"; reset
# 5. SPLIT id collisions: (a) an id that already exists at the integration ref, (b) an id owned by a sibling branch
python3 - "$MAN" "$HERE/fixtures/split_batch.json" <<'P'
import json, sys
m = json.load(open(sys.argv[1])); m["split_rows"] = m.get("split_rows", []) + ["D8-GH-SPLITB-1601"]
json.dump(m, open(sys.argv[2], "w"), indent=1)
P
runcase split_exists_at_head 7 "FAIL \[7 .*D8-GH-SPLITB-1601: SPLIT row id already exists" "$HERE/fixtures/split_batch.json"; reset
SIB=$(git -C "$WT" show origin/w0-sq26-mesh:parity/register/blender/SPLIT.jsonl | python3 -c "
import sys, json
base = set(json.loads(l)['id'] for l in __import__('subprocess').run(['git','-C','$WT','show','08f059eb:parity/register/blender/SPLIT.jsonl'],capture_output=True,text=True).stdout.splitlines() if l.strip())
for l in sys.stdin:
    if l.strip() and json.loads(l)['id'] not in base: print(json.loads(l)['id']); break")
git -C "$WT" show origin/w0-sq26-mesh:parity/register/blender/SPLIT.jsonl | grep "\"id\": \"$SIB\"" >> "$WT/parity/register/grasshopper/SPLIT.jsonl"
python3 - "$MAN" "$HERE/fixtures/split_batch2.json" "$SIB" <<'P'
import json, sys
m = json.load(open(sys.argv[1])); m["split_rows"] = m.get("split_rows", []) + [sys.argv[3]]
json.dump(m, open(sys.argv[2], "w"), indent=1)
P
runcase split_collides_with_sibling 7 "FAIL \[7 .*$SIB: SPLIT row id collides with branch origin/w0-sq26-mesh" "$HERE/fixtures/split_batch2.json"; reset
# 6. a gate below 90 percent
GF=$(python3 -c "import json;print(json.load(open('$MAN'))['rows'][0]['gate_files'][0])")
python3 - "$WT/$GF" <<'P'
import json, sys
p = sys.argv[1]; g = json.load(open(p))
if "mutants_valid" in g: g["raw_killed"] = int(g["mutants_valid"] * 0.5)
else: g["killed"] = int((g["mutants_tried"] - g.get("compile_failed", 0)) * 0.5)
json.dump(g, open(p, "w"))
P
runcase gate_below_90 6 "FAIL \[6 .*mutation gate below policy"; reset
# 7. the clause convention, positive case: with both tags inside the test function the same manifest passes check 3
sed -i 's|^D8_EXTRA_TEST(Sq26UnitsConductivityAndSpecificHeat) {$|&\n  // clause: D8-GH-SPLITB-1603 1\n  // clause: D8-GH-SPLITB-1603 2|' "$WT/dino8-kernel/tests/extra/sq26_bim_units_tests.cpp"
out=$("$HERE/presubmit.sh" --worktree "$WT" --manifest "$HERE/fixtures/clause_batch.json" --integration-ref "$IREF" --only 3 2>&1); rc=$?
if [ $rc -eq 0 ] && echo "$out" | grep -q "PASS check 3"; then echo "EXPECTED-PASS ok  [clause_tags_present] exit=0 :: $(echo "$out" | grep 'PASS check 3')"; else echo "UNEXPECTED   [clause_tags_present] exit=$rc"; echo "$out" | tail -4; rc_all=1; fi
reset
# 8. oracle independence (WARN only, exit stays 0): an expected value built by calling the function under test
cat > "$WT/dino8-kernel/tests/extra/fx_oracle_tests.cpp" <<'P'
#include "dino8/kernel/sq26_bim_units.h"
#include "test_registry.h"

D8_EXTRA_TEST(FxOracleFromCode) {
  using namespace dino8::kernel;
  double out = 0.0;
  double expected = 0.0;
  ConvertUnitExt(1.0, "Btu/h-ft-F", "W/m-K", expected, nullptr);
  ConvertUnitExt(1.0, "Btu/h-ft-F", "W/m-K", out, nullptr);
  DataTypeUnits u;
  bool wantOk = DataTypeUnitsOf("Conductivity", u);
  d8test::Check(out == expected && wantOk, "same call twice");
}
P
python3 - "$MAN" "$HERE/fixtures/oracle_batch.json" <<'P'
import json, sys
m = json.load(open(sys.argv[1])); m["rows"][0]["tests"] = ["extra::FxOracleFromCode"]
json.dump(m, open(sys.argv[2], "w"), indent=1)
P
out=$("$HERE/presubmit.sh" --worktree "$WT" --manifest "$HERE/fixtures/oracle_batch.json" --integration-ref "$IREF" --only 8 2>&1); rc=$?
line=$(echo "$out" | grep -E "WARN \[8" | head -1)
if [ $rc -eq 0 ] && [ -n "$line" ]; then echo "EXPECTED-WARN ok  [oracle_from_code] exit=0 :: $line"; else echo "UNEXPECTED   [oracle_from_code] exit=$rc"; echo "$out" | tail -4; rc_all=1; fi
reset
exit $rc_all
