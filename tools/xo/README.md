# tools/xo: author presubmit and automated integration

Two tools, standard library only (python 3.9), both fail closed.

| tool | who | what |
|---|---|---|
| `presubmit.sh` | the **author** of a batch (squad / agent), before reporting it ready | 8 checks on the branch; non-zero exit on any failure |
| `integrate.py` | the **XO** | collects squad branches, applies the gate policy, merges, verifies, credits, pushes (only with `--push`) |

Files: `presubmit.sh`, `presubmit.py`, `lint_cpp.py`, `integrate.py`, `xo_common.py` (gate policy, git helpers),
`merge3_jsonl.py` (row-level merge of SPLIT files), `manifest_from_raw.py` (rebuild a manifest from squad results),
`test_xo.py` (unit tests: `python3 tools/xo/test_xo.py`), `fixtures/` (deliberately broken cases and drivers).

---------------------------------------------------------------------------------------------------------------

## 1. For authors: `presubmit.sh`

```
tools/xo/presubmit.sh [--manifest tools/xo/batch.json] [--worktree DIR] [--integration-ref REF] [--base REF]
                      [--test-binary PATH] [--only N,N] [--skip N,N] [--legacy-ok]
```

Run it from your worktree after you commit, with the manifest filled in. It prints one line per failure
(`FAIL [check-number name] subject: message`), `WARN` lines for things the reviewer must look at, one
`PASS/FAIL check N` line per check, and last `PRESUBMIT PASS` or `PRESUBMIT FAIL`. Exit 0 only on PASS.
**Your batch is not ready until the last line is `PRESUBMIT PASS` with no `SKIPPED` checks.** Paste that line
in your result. Defaults: integration ref `origin/claude/pdf-audit-i2bvwm`; base = `base` in the manifest, else the
merge base of HEAD with the integration ref. It reads the working tree, so commit (or at least save) first.
Typical run time 1 to 2 minutes (the compile check is most of it).

### Manifest `tools/xo/batch.json`

```json
{
  "batch_id": "sq27-bim",                 // required, free text
  "branch": "w0-sq27-bim",                // required, your branch name (without origin/)
  "base": "bfb1ebd6",                     // optional, commit you branched from
  "split_rows": ["D8-GH-SPLITB-2801"],    // optional, every NEW row id you added to the Register
  "legacy": false,                        // true only for reconstructed old batches (clauses unknown)
  "allow_test_edits": ["path:reason"],    // optional, pre-existing test files you must edit (reviewer reads the diff)
  "rows": [                               // required, one entry per row you claim is ready
    {
      "id": "D8-GH-EXAMPLE-0001",
      "tests": ["extra::Sq27BimExampleDoesTheThing"],      // every acceptance test of the row
      "clauses": [{"id": "1", "text": "..."}, {"id": "2", "text": "..."}],   // every clause of the statement
      "gate_files": ["parity/qc/w27_bim_gate/D8-GH-EXAMPLE-0001.json"],     // mutation-gate JSON(s) for the row
      "own_mutants": 9, "own_killed": 9,                    // your own hand-written mutants (see check 6)
      "split_rows": ["D8-GH-SPLITB-2801"]                   // new SPLIT rows spawned by this row
    }
  ]
}
```
(`//` comments are not valid JSON; `batch.example.json` is the plain file.) Rules checked at load time: `batch_id`, `branch`,
`rows` present; row ids unique; every row has `tests[]` and `gate_files[]`; every clause has an `id` and a non-empty `text`.

### The clause tag convention

A clause is covered when this comment, with exactly that shape, stands **inside the body of one of the row's test
functions, or in the comment block directly above its `D8_EXTRA_TEST(...)` line**:

```cpp
D8_EXTRA_TEST(Sq27BimExampleDoesTheThing) {
  // clause: D8-GH-EXAMPLE-0001 1
  d8test::Check(Conv(1.0, "Btu/h-ft-F", "W/m-K", 1.7307346663713912), "conductivity 1 Btu/h-ft-F");
  // clause: D8-GH-EXAMPLE-0001 2
  d8test::Check(Refused("W/m-K", "m3/s"), "unit of another family refused, output untouched");
}
```
Put the tag directly above the assertion(s) that prove that clause. One tag per (row, clause). A tag for a clause
that is not in the manifest is a WARN (typo guard). For tests that are not `extra::` (RunTest in test_basic.cpp, app
sections) the tag may stand anywhere in the file that defines the test.

### The 8 checks

| # | check | fails when |
|---|---|---|
| 1 | register | `normalize_register.py --check`, `validate_register.py --strict`, `tools/check_vendor_text.py` or `test_evidence_summary.py` exits non-zero |
| 2 | row-to-test linkage | a row is not in the Register; a manifest test is not in the row's `acceptance[]`; an `extra::` test is not registered by exactly one `D8_EXTRA_TEST`; a non-extra id is not found in `dino8-kernel/tests` or `dino8-app/tests`; an acceptance `extra::` test of the Register row is unregistered (row could never be credited). With `--test-binary PATH` each `extra::` test is run through `DINO8_TEST_FILTER` and must print `ok:` and no `FAILED:` (without it an INFO line says the local run was not requested: do it before submitting) |
| 3 | clause coverage | a manifest clause has no tag (above). A manifest row without clauses fails, unless `legacy` / `--legacy-ok` (then one WARN) |
| 4 | no weakened tests | against the base: a test file is deleted; in a pre-existing test file a line with an assert / `Check(` / `D8_EXTRA_TEST` / `RunTest(` / `EXPECT` / `grep` etc., or with a tolerance token (`tol`, `eps`, `rel`, `abs`, `threshold`, `1e-N`, `Near(`) is removed or changed (an identical line moved or re-indented is fine); a skip/disable token is added. New files are always fine |
| 5 | portability lint | in **added/changed lines** of C++ files: `__int128`; any `to_chars`/`from_chars` (floating versions are unavailable on macOS < 13.3; for an integer-only call add `// d8lint: ok integer` on that line); `near`, `far`, `small`, `min`, `max`, `interface` declared as variable, parameter or member (Windows macro names; comments and strings are ignored). In **added files**: every `std::` facility needs its header included directly in the file or in a project header it includes at depth one (a table of about 450 names; `std::pair` needs `<utility>`, `std::sort` needs `<algorithm>`, ...). Then `g++ -std=c++17 -fsyntax-only -Wall -Wextra -Werror` on every added/changed file under `dino8-kernel` (headers are compiled standalone), and the same with `clang++ -stdlib=libc++` when it works (it is skipped, with an INFO line, when libc++ headers are not installed, as on the current build machine; a plain libstdc++ clang pass is run instead and labelled as such). openNURBS headers are found under `$D8_ONURBS_INC`, `<repo>/build*/_deps/opennurbs-src`, or `$S/build*/mutgate-deps/opennurbs-src`; if they are needed and not found the compile fails closed with that hint |
| 6 | mutation gate | a gate file is missing / not JSON, or the policy fails. valid = `mutants_tried - compile_failed` (or `mutants_valid`), killed = `killed` (or `raw_killed`), raw counts, files of one row added up. Clean: valid >= 20 and kill rate >= 0.90; or valid < 20 and rate >= 0.90 and `own_mutants` >= 8 and `own_killed/own_mutants` >= 0.90 |
| 7 | merge dry-run + split ids | (a) `git merge --no-commit --no-ff HEAD` in a temporary worktree at the integration ref has a conflict that is not an auto-resolvable `SPLIT.jsonl` file (the SPLIT ones are test-resolved with `merge3_jsonl.py`); (b) a row id that is new in the Register since the base is not declared in `split_rows`; (c) a declared split id is missing from your Register, already exists at the integration ref, or exists on any other unmerged `origin/w0-*` branch (branches that contain your HEAD or are already merged are skipped; ids already present in the shared history are not collisions) |
| 8 | oracle independence | **WARN only**, the reviewer decides: in a row's test function an expected-value variable (`want*`, `expect*`, `exp*`, `ref*`, `oracle*`, `golden*`, `truth*`, `correct*`, `exact*`) is initialised by, or passed as output argument to, a function declared in the project headers the test includes |

`--skip` is for tooling problems only; skipped checks are printed on the final line and the XO treats a skipped
batch as not submitted. `--only 3,5` runs just those checks (fast iteration).

### Fixtures (what the checks look like when they fire)

`tools/xo/fixtures/run_fixtures.sh <scratch worktree> tools/xo/fixtures/sq26_bim_batch.json` applies, one at a
time, to a **scratch** worktree: floating `std::to_chars`, a deleted assert, a missing `<algorithm>`, a missing clause tag, a
SPLIT id that exists at head, a SPLIT id owned by a sibling branch, a gate at 50 %; plus the passing clause-tag case and the
oracle WARN. Each case prints `EXPECTED-FAIL ok ...` with the real message. `sq26_bim_batch.json` is a manifest
reconstructed with `manifest_from_raw.py` from the wave-26 squad results (legacy: no clause lists).

---------------------------------------------------------------------------------------------------------------

## 2. For the XO: `integrate.py`

```
python3 tools/xo/integrate.py --results RAW.json --base-commit BASE --branch-prefix origin/w0-sq27- \
    --squads bim,mesh,outscape,flow --worktree DIR --cand-branch cand42 --prev-credits S/crb24/credits.json \
    --out-dir S/crb25 --wave-label "wave 27" --batch-id sq27 [--tokens N --tool-calls N --hours H]
    [--stage | --push | (default: dry-run)]
```

`RAW.json` is the list of squad result dicts (`squad`, `branch`, `rows_ready[]` with `id`, `tests`, `split_row`...), as in
`S/w26_raw_full.json`. The squad branch for a squad is `<branch-prefix><squad>`. Every step prints one line; the last
line is `PASS: ...` or `FAIL: <reason>`; exit 0 only on PASS. Run it in the background; it wakes nobody.

| step | what |
|---|---|
| 1 policy | gate policy per row (same code as presubmit check 6; gate files resolved through the branch's `parity/qc/*_mutants.jsonl` `gate_files`, else `parity/qc/**/<row>.json`) -> `out-dir/policy.json` (clean, hold, why). `--policy-expect FILE` aborts if clean/hold differ from FILE |
| 2 candidate | `--cand-branch` from `--pr-head` (default `origin/claude/pdf-audit-i2bvwm`) in `--worktree` (created if missing; reset with `checkout -B` if it exists and is clean). `git fetch origin` first unless `--no-fetch`. The PR head sha is recorded |
| 3 merge | `git merge --no-ff` each squad branch in `--squads` order. Conflicts only in `parity/register/**/SPLIT.jsonl` are resolved by `merge3_jsonl.py` and committed; any other conflict aborts the merge and stops the run |
| 4 holds | for held rows **not** in `--prev-credits`: append `{"test_id": "T-<id minus D8->-FULLSCOPE", "corpus": "QC hold: <wave label> gate below the 90 percent raw kill rate", "tolerance": {"class": "BEHAVIOURAL", "threshold": "hold lifted by the XO after QC"}}` to the row's acceptance and commit. Already-credited held rows are left alone (holding them would drop credit) and reported |
| 5 checks | the four register checks of presubmit check 1 |
| 6 verify | `kb/kv.sh push <cand> <label>`, then poll `gh api .../actions/runs/<id>` every 120 s (no model tokens, no log fetching), time out after 2 h (`--poll`, `--verify-timeout`); the run must finish `success`. `--verify-run RUN --verify-sha SHA8` resumes a run that is already pushed |
| 7 | `kb/credit_pass.sh <run> <sha8> <out-dir>/credit <worktree>` with the sha that kv.sh printed |
| 8 invariants | against `--prev-credits`: **lost == 0**; **gained == clean set** (clean rows that were already credited are not expected as gains); **held credited == 0** (held rows that step 4 actually held); **all 26 verification jobs `success`** (`jobs.tsv`, count from `--expect-jobs`); **PR head unchanged** since step 2 (re-fetched). Every violation is printed with names |
| 9 push | only with `--push` and every invariant true: `git push <cand>:claude/pdf-audit-i2bvwm` (never forced), then `git merge --ff-only` in `--main-checkout` (must be on `claude/pdf-audit-i2bvwm`). Without `--push`: `DRY-RUN: would ...` |
| 10 log | with `--push` (or `--write-logs`): one entry appended to `S/COORD_STATE.md` and one line to `S/USAGE_LEDGER.md` (created with a header: batch id, tokens, tool calls, hours, rows submitted, rows credited, tokens per credited row; unknown unless given). On a failed `--push` run a FAIL entry is appended too |

Modes: default **dry-run** (steps 1-8 run, nothing is ever pushed, logs are printed not written); `--stage` runs steps
1-5 only; `--push` is the only way to push, and it is refused together with `--skip-verify` or `--stage`.
`--check-invariants-only --skip-verify DIR` runs steps 1 and 8 offline. Test switch: `--skip-verify DIR` replaces steps 6-7
with a precomputed credit-pass directory (`DIR/credits.json`, `DIR/jobs.tsv`).

### Replays (acceptance record)

```
# steps 1-5 of wave 26 from the wave-25 head
python3 tools/xo/integrate.py --results S/w26_raw_full.json --base-commit 08f059eb --branch-prefix origin/w0-sq26- \
   --squads bim,mesh,outscape,flow --worktree S/w/p0-tools-cand --cand-branch w0-p0-tools-replay26 --pr-head 08f059eb \
   --no-fetch --prev-credits S/crb23/credits.json --out-dir S/p0tools_out --wave-label "wave 26" \
   --policy-expect S/w26_policy.json --stage
git -C S/w/p0-tools-cand diff --stat 76f87d32 HEAD     # empty: the tree equals the XO's cand41 before its include commit
# offline invariants, real and doctored
bash tools/xo/fixtures/run_integrate_fixtures.sh S/w26_raw_full.json S/w26_policy.json S/crb23/credits.json S/crb24 S/p0tools_fx
```

Commit trailers: put the attribution lines you want on the merge and hold commits in `--trailer-file` (default `$S/kb/commit_trailer.txt`).

### Failure messages and what to do

| message | meaning / action |
|---|---|
| `merge of X stopped: conflict in F` | a non-SPLIT conflict: resolve by hand in the candidate worktree (`git merge X`), commit, then resume from step 4 by re-running with `--no-fetch` on a fresh candidate, or ask the squad to rebase |
| `invariant violated: lost N ...` | a credited row stopped passing: do **not** push; find the row in the message and its test in the kernel logs |
| `gained N != clean set M (credited but not clean: ...; clean but not credited: ...)` | a clean row failed in CI, or a row nobody lifted got credited |
| `held row(s) credited` | a hold did not hold: check step 4's test id |
| `PR branch head moved` | somebody pushed to the PR branch: rebuild the candidate on the new head |
| `kernel verification run N not completed after 7200 s` | resume later with `--verify-run N --verify-sha SHA8` |
