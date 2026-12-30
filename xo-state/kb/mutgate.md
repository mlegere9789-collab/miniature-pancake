# mutgate: mechanical mutation gate for the Dino 8 kernel test binary

`mutgate.py` (python3, standard library only, no LLM, no network when a finished Release build is under `--build`) answers one
question about a row's test: when single lines of the code the test executes are changed mechanically, does the test fail?

```
python3 mutgate.py --worktree <dir> --build <build root> --filter <test name | name,name | substring | @file> \
    --files <src file or glob relative to the worktree> [...] [--max N] [--seed S] [--jobs J] [--timeout SEC] --out <json>
    [--control <test>] [--lines FILE:A-B[,C-D]] [--max-per-line 2] [--reuse-cov] [--dry-run] [--cov-all] [--cov-opt -O0]
```

Example (row D8-RHINO-CURVE-0075):

```
S=/tmp/claude-0/s/182825443961/scratchpad
python3 $S/kb/mutgate.py --worktree $S/w/mg0 --build $S/build --jobs 2 --max 40 --seed 1 \
   --filter extra::Sq6GeoLineOptionsGiveTheClosedFormEndPoints --files dino8-kernel/src/geom_ops.cpp --out /tmp/x.json
```

One summary line is printed (stderr carries a progress log), the JSON has everything else.  Exit code 0 = ran and every worktree
is clean, 3 = a worktree was not clean at the end, 1/2 = aborted (baseline does not pass, filter matches nothing, build broken).

## What it does

1. **Coverage guide.**  A second build container (`<build>/mutgate-cov`) compiles only the translation units that contain `--files`
   with `--coverage -O0` (everything else, and OpenNURBS/Manifold, keep ordinary Release flags; if `--files` has a header all kernel and
   test TUs are instrumented).  The test names are run one process each (`DINO8_TEST_FILTER=<name>`), `gcov --json-format` is read, and
   a line counts as executed only if the named tests run it MORE OFTEN than a control run does (control = a filter that matches
   nothing, plus any `--control` tests).  Only executed lines are mutated.
2. **Operators** (textual, on a comment/string/preprocessor-masked line; declaration, `template`, `static_assert` and `operator` lines
   are skipped; one line changes per mutant, line count never changes):
   relational flips (`< <= > >= == !=`, two neighbours each; `<`/`>` only when written with spaces, so templates are not touched),
   `loop-bound` (`i < n` -> `i + 1 < n` in `for`/`while` headers: drops the last iteration), arithmetic swaps (`+ - * /` and
   `+= -= *= /=`, one operator per mutant), unary minus removal and insertion before a non-zero literal, `&&`<->`||`, `if (c)` ->
   `if (!(c))` and `!` removal, numeric literals (`0<->1`, `n -> n+1 / n-1`, floats `x -> 2x`, `0.0->1.0`, `1.0->0.0/2.0`, tolerance
   `1e-N -> 1e-(N-3)`), `return expr;` -> `return {};`, deletion of a complete assignment / call / `++` statement (not `reserve`),
   `break`<->`continue`, `true`<->`false`.
3. **Sampling.**  Candidates are de-duplicated, at most `--max-per-line` (2) per line with distinct operator classes preferred, then
   ordered slot-major (every line's first mutant before any second one) and round-robin over (file, demangled function), all driven by
   `--seed`.  A batch of `--max` mutants is run; mutants that do not compile are replaced from the pool (up to 8 rounds), so
   `killed + survived` reaches `--max` when the pool is large enough.
4. **Execution.**  `--jobs` workers, each a private git worktree + build dir + run dir (a container `<build>/mutgate-wN/{src,bld,run}`).
   Per mutant: write the mutated line, `ninja dino8_kernel_tests` (one translation unit + link), run each test name with a timeout
   (default `max(20, 10 x baseline)` s), then restore the file (bytes written back and `git checkout --`).  Killed = any `FAILED:`
   line or non-zero exit; a timeout or a signal is also killed but tagged `timeout` / `crash` (counts are in the JSON).  Build failure =
   `compile_failed` (not counted in the rate).  The unmutated binary must pass every named test and print `ok:` lines first, else abort.
   Restoration runs in `finally`, `atexit` and the SIGINT/SIGTERM handler (tested: SIGINT in the middle of a run leaves all worktrees
   clean); at the end `git status --porcelain` of every worker and of `--worktree` is compared with its start state (`worktrees_clean`).
5. **Output JSON**: `tests, files, commit, executed_line_count, mutants_tried, killed, survived, compile_failed, timeout_killed,
   crash_killed, kill_rate (= killed/(killed+survived)), survivors[] (file, line, function, original, mutated, operator, desc),
   kills[] (same plus tag, killed_by, first_failing_check), compile_failures[], by_operator, by_function, seconds{...}, baseline{...},
   all_mutants[]`.

## Deviations from the brief and things to know

* `--worktree` is only READ (commit, uncommitted changes and untracked files are replayed into the workers).  Worker worktrees are
  `<build>/mutgate-wN/src`, not `<dir>.mgN`: with this layout ccache sees identical relative paths (`../src/...`, base dir = the
  container), so a second worker or the coverage build costs seconds, not a full rebuild (a new path otherwise costs about 11 minutes
  for the kernel + 200 test TUs on this machine).  They are registered git worktrees: remove with `git worktree remove --force`.
* `--build` is a ROOT.  Containers: `mutgate-cov`, `mutgate-w0..`, plus `mutgate-deps`.  Only one run per `--build` at a time (flock;
  a second run waits).
* Dependencies are not rebuilt: on first use the static libraries of any finished Release kernel build under `--build` (or
  `--deps-from <dir>`) are copied to `mutgate-deps` and linked through two tiny shim CMakeLists (FETCHCONTENT_SOURCE_DIR_*).  Without a
  finished build the dependencies are fetched and compiled (about an hour on a loaded 4-core machine).
* Coverage is instrumented per source file rather than with a global `CMAKE_CXX_FLAGS=--coverage` (that would also instrument
  OpenNURBS, 400 TUs).  gcov 13 (`gcov --json-format --stdout`) is used; llvm-cov is not needed.
* Node rows (`dino8-app/src/flow/*.cpp`): the palette registers every component each time a graph is built, so a node test "executes"
  hundreds of registration lines that have nothing to do with its row (first try: 370 lines, 17.5% kill rate, meaningless).  Always pass
  `--control <another node row's test>` (used below: `extra::Sq6NodesMeshAreaSumsFaces`) and/or `--lines FlowNodesSq6.cpp:482-560` to
  confine the mutants to the component.  Lines the control also runs are not credited to the row (this also drops helper code both
  tests share).
* Cached results: ccache keys on the mutated source, so an identical re-run (same seed) is 5 to 10 times faster.  The seconds figures
  below are cold.

## How to read the number

The gate is a FLOOR, not a certificate.  Textual mutants are broad (they change a line for every input), so they are easier to kill than
the QC's hand-designed semantic mutants ("only for quads", "only above 170 degrees").  Measured on the same rows the gate gave 70 to 83%
where the QC gave 0 to 1 kills out of 3, and 93 to 100% on rows whose tests are strong.  A weak-probe test that runs the code but asserts
nothing gave 2.5%.  So:

* below about 60%: the test is weak (a probe that asserts nothing is at 0 to 5%);
* 60 to 90%: look at every survivor (the JSON gives line, original, mutated text, function); expect 15 to 30% of survivors to be
  equivalent mutants (capacity hints, `>` -> `>=` on a float tolerance, redundant clamps);
* above 90%: no mechanical weakness found.  It says nothing about input classes the test never feeds in (the quad closing edge of
  D8-RHINO-MESH-0021 survived the QC but the gate scored 100% on that row).
* small `executed_line_count` (below about 30) or `--max` larger than the pool: the rate rests on few mutants, see `mutants_tried`.

## Validation (commit 0595723a = cand17 HEAD, seed 1, `--max 40`, `--jobs 2`, 4 loaded cores, load 4 to 9)

| row, test | file | executed lines | killed / valid | rate | notes |
|---|---|---|---|---|---|
| D8-RHINO-CURVE-0075 `extra::Sq6GeoLineOptionsGiveTheClosedFormEndPoints` | geom_ops.cpp | 58 | 30 / 40 | 75.0% | QC: 0 of 3 killed. Full pool (all 66 candidates): 48 / 61 = 78.7% |
| D8-BLENDER-SPLIT-0124 `extra::Sq6SplMeshSelectLinkedFlatSeedOrNeighbour` | mesh_edit.cpp | 97 | 33 / 40 | 82.5% | QC: 0 of 3. 2 timeout kills. Full pool: 79 / 96 = 82.3% |
| D8-GH-VECTOR-0051 `extra::Sq6NodesPlaneFitLeastSquares` (`--control extra::Sq6NodesMeshAreaSumsFaces`) | FlowNodesSq6.cpp | 46 | 28 / 40 | 70.0% | QC: 1 of 3 |
| D8-GH-XSECT-0029 `extra::Sq6NodesSplitBrepWithCutters` (same control), the strong row | FlowNodesSq6.cpp | 36 | 26 / 28 | 92.9% | pool exhausted at 28 |
| D8-RHINO-MESH-0021 `extra::Sq6GeoFacesByEdgeLength...BeyondTheThreshold` (extra) | geom_ops.cpp | 82 | 40 / 40 | 100% | QC survivors are quad-only semantic mutants the gate cannot produce |
| weak probe `extra::MutgateWeakProbe` (runs three line functions, asserts nothing) | geom_ops.cpp | 44 | 1 / 40 | 2.5% | the one kill is an exception |

Known QC survivors reproduced (a gate mutant on the same line survived the same test):
CURVE-0075: tolerance `1e-6` in LinePerpendicularToCurve (line 960, `1e-6 -> 1e-3`), `samples = 720` (line 974, `720 -> 721`,
full pool), duplicate-touch-point suppression (line 993, `1e-7 -> 1e-4` and `|| -> &&`).  SPLIT-0124: dot-product clamp (line 929,
`1.0 -> 2.0`), angle tolerance (line 930, `1e-9 -> 1e-6`); the third QC survivor (`fl.size() != 2` -> `< 2`, line 925) is not a gate
operator and the gate's own mutants on that line were killed.  VECTOR-0051: sign-rule `eps = 1e-9` (line 505, `-> 1e-6`) survived.
Reports: `/tmp/claude-0/s/182825443961/scratchpad/mgout3/*.json` (logs next to them).

Cost (cold, one translation unit + link per mutant): 5.6 to 7.0 s of build per mutant per worker, test time 0.0 to 1.5 s, so 2.8 to
4.5 s wall per mutant at `--jobs 2` (a timeout kill costs 20 to 30 s).  40 mutants take 2 to 3 minutes plus a fixed 10 s for baseline
and coverage when the containers are built.  First use on a new `--build` root: about 11 minutes (kernel + tests, ccache cold, deps
harvested).  Header mutants rebuild every translation unit that includes the header: tested on `object_transform.h` (2 including units,
4 to 5 s per mutant, `extra::Sq6SplXformVertexSlideChoosesTheNeighbourEdge`: 15 / 17 = 88.2%; its survivors include the `>` -> `>=` of
the tie test in ChooseSlideNeighbour that the QC also found); a header included by dozens of units (bimdoc_calc.h) is untested and
will cost one rebuild of each of them per mutant.  For a header the coverage build instruments only the units that include it
(from `ninja -t deps`), or all units when that is not possible (`--cov-all`).

## Limits

* Operators are textual and line-local: multi-line statements are not deleted or `return`-replaced; conditions spanning lines are not
  negated; declarations are never mutated; semantic "only for this input class" mutants are out of reach.
* Equivalent mutants cannot be told apart; survivors need triage.  Deleting a statement that initialises a variable can read garbage
  (flaky survivor); rerun with another `--seed` if a survivor looks suspicious.
* Test processes run one test name each in a per-worker run dir (`<container>/run`), not from the repo root; a test that reads files by
  a path relative to the repo root would fail its baseline and the run aborts (not met in the rows tried).
* Tested options: `--filter` as a list and as `@file` (two tests, 12 mutants, 83.3%), `--lines` and `--control` (PlaneFit confined to
  lines 482-560: 8 / 10), `--dry-run`, `--jobs 1` and `2`, SIGINT in the middle of a run (all four worktrees clean afterwards).
* Coverage comes from an `-O0` build; the gate itself runs the Release (`-O3`) binary, as the QC did.
