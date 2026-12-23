# mutgate2: mutation gate with schemata (one build per source file, one test run per mutant)

`tools/xo/mutgate2.py` (python3.9+, standard library only, no LLM, no network when a finished Release build is under `--build`)
keeps the CLI and the output JSON of `mutgate.py` (see `mutgate.md` for the meaning of every option and field) but does not rebuild
the code under test for every mutant.

```
python3 mutgate2.py --worktree <dir> --build <build root> --filter <test | a,b | @file> --files <src file or glob> [...] \
    [--max N] [--max-per-line 2] [--seed S] [--jobs J] [--build-jobs B<=2] [--timeout SEC] [--control T] [--lines FILE:A-B]
    [--reuse-cov] [--dry-run] [--deps-from DIR] [--no-schemata] [--dump-schemata DIR] --out <json>
python3 mutgate2.py --selftest [--max-per-line 9] [--seed 7] [--selftest-file prog.cpp]
python3 mutgate2_cmp.py old.json new.json        # verdict-by-verdict comparison + speed ratio, exit 0 only when identical
```

Everything before the mutants is the old tool: unmutated build and baseline (the plain binary must pass and print `ok:` lines),
coverage guide (the coverage cache `mutgate-cov-<key>.json` is shared with `mutgate.py`, so `--reuse-cov` works across both tools),
candidate generation (`file_candidates`), sampling (`sample_mutants`, `--seed`, `--max-per-line`, `--lines`, `--control`) and the
rounds that replace non-compiling mutants from the pool until `killed + survived == --max`.  Classification is also the old one:
killed (a `FAILED:` line, a non-zero exit, a timeout, a signal), survived, compile_failed.  The selected mutants and their order
are identical to `mutgate.py` for the same arguments.

## How a schema works

For every mutant the mutated line differs from the original in one span.  mutgate2 widens the span to the smallest expression on
that line that is bounded by an unmatched bracket, `;`, `,`, `?`, `:`, an assignment operator, or a keyword such as `return`
(a `)` that ends an `if/for/while/switch` head also bounds it), and rewrites the line so that the expression becomes

```
(::d8_mut_sel==7 ? (a <= b && c) : (a < b && c))      // several mutants of one segment chain: (sel==7 ? .. : (sel==8 ? .. : orig))
```

Statement-level operators are guarded as statements: `return expr;` becomes `{ if (::d8_mut_sel==K) return {}; return expr; }`,
a deleted statement becomes `{ if (::d8_mut_sel!=K) stmt; }`, `break`/`continue` becomes `if (::d8_mut_sel==K) continue; else break`.
The line count never changes (a `#line 1` after the added `#include` keeps `__LINE__` and diagnostics exact).  `d8_mut_sel` is an
`inline int` defined in a tiny header written into the worker container (never into the repository or the `--worktree`); a
`constructor(101)` function reads `D8_MUT` once at start-up, before any ordinary dynamic initialiser.  With `D8_MUT` unset or 0
no guard is taken: the original expression runs.  The tool checks this on every run: the schemata binary with `D8_MUT` unset and
with `D8_MUT=0` must pass every named test and print exactly the same `ok:` lines (same count and same hash) as the plain build,
otherwise it aborts.

The schemata copy lives in the private worker worktree `<build>/mutgate-ws/src`; it is restored in `finally`, `atexit` and the
SIGINT/SIGTERM handler, and `worktrees_clean` compares `git status --porcelain` of every worker and of `--worktree` with the start.

Build once per generation (a generation = the batch plus a look-ahead of the pool).  If the guarded file does not compile, the
compiler's error lines are mapped to mutated lines, the mutants on those lines (a window of 0, then 3, then 10 lines when nothing
matches) drop out of the schemata and the file is rebuilt (up to 8 iterations).

## Which mutants are NOT schemata (fallback = the old per-mutant rebuild, for that mutant only)

| reason in `fallback_reason` | what it is |
|---|---|
| `constant-expression context` | the line contains `constexpr`, `consteval`, `constinit`, `static_assert`, `alignas`, `noexcept`, `decltype`, `sizeof`, `alignof` |
| `case label` | the span is inside a `case ...:` label |
| `static scope` | the site is at namespace/class scope (initialisers of globals and members): their value must exist before any code runs |
| `expression not bounded on this line` | the expression continues on another line, so it cannot be wrapped |
| `return shape` / `delete shape` / `break shape` / `span mismatch` / `overlapping sites` | the line is not of the form the operator expects, or two sites partially overlap |
| `guarded form did not compile` | the compiler rejected the guarded line (not a constant expression, narrowing in a braced initialiser, a template argument, and so on) |
| `schemata build failed: ...` / `schemata build did not converge` | the file did not build even after dropping the lines named by the compiler |

A fallback mutant is built and run exactly as `mutgate.py` does (own worktree `<build>/mutgate-wN`, `ninja dino8_kernel_tests`, one
translation unit plus link), so a mutant that does not compile is `compile_failed` by the same compiler.  The fallback workers
are created only when one is needed, and in the background while the schemata tests run.

## Operators

Unchanged from `mutgate.py`: relational flips, `loop-bound`, arithmetic swaps (`+ - * /` and the compound forms), unary minus
removal/insertion, `&&`<->`||`, `if` negation and `!` removal, numeric literals (int, float, tolerance), `return {}`, statement
deletion, `break`<->`continue`, `true`<->`false`.  All twelve classes have a schemata form; the self-test exercises every one.

## Output

Same fields as `mutgate.py` (`tool` is `mutgate2 2.0`).  Added: per mutant `path` (`schemata` or `fallback`), `mutant_id`,
`fallback_reason`; top level `paths` = `{schemata, fallback_rebuild, fallback_compile_failed, fallback_reasons{reason: count}}`,
`schemata` = `{enabled, generations, builds, planned_in_pool, rejected_in_pool}`, `seconds.schemata_build_total`,
`seconds.end_to_end`, `baseline.<test>.ok_hash`.  `seconds.wall_total` is the mutant phase (schemata builds included), like the old tool.
`build_mean` is the mean over fallback mutants only.

## Cost model

Per mutant: one test process per named test (0.02 to 1.5 s) instead of a rebuild (3 to 12 s warm, 50 to 225 s for large units);
per file a fixed cost of one compile + link (5 to 15 s).  `--jobs` bounds the parallel test processes (default 2); every build
uses at most `--build-jobs` (cap 2) ninja jobs.  Timeouts still cost `max(20, 10 x baseline)` seconds.

## Known limits (same as the old tool plus)

* Guarded sites can change the optimiser's view (the original expression is no longer a constant), so floating-point results of
  code compiled with contraction could in principle differ in the last bit between a schema and a plain rebuild.  Not observed.
* A mutant at the start of a multi-line expression, or in a class/namespace-scope initialiser, always takes the rebuild path.
* `--files` may be a header: every translation unit that includes it is rebuilt once per generation.
* The tool assumes gcc/clang (`__attribute__((constructor(101)))`); CI portability is unaffected because nothing is committed to the repo.


## Statement-level form (second tier)

When the expression form fails with a `?:` type mismatch (for example a point plus a vector versus a point minus a vector), the
mutant is retried as `if (::d8_mut_sel==K) { mutated statement } else { original statement }` when its line is one complete
non-declaration statement.  Conditions of `if`/`while` are guarded as `static_cast<bool>(..)` on both sides, which is what the
condition does itself.  Multi-line expressions (up to 10 lines) are guarded by wrapping the whole expression and writing the mutated
alternative on one line (a segment containing comments or preprocessor lines stays a rebuild).  The tool keeps the line count and
`__LINE__` of the original.

## Safety against shared state

With `--jobs > 1` every test thread has its own run directory and its own `TMPDIR`; a kill (check/exit) seen while other test
processes ran is repeated alone in the plain environment of `mutgate.py` and the serial verdict is recorded (`--no-confirm` skips
this).  This was needed: `G3-GLTF` tests write fixed-name temporary files, and two concurrent copies of one test produced a false kill.
With `--jobs 1` the environment is exactly that of `mutgate.py`.

## Acceptance evidence (commit tip of branch w0-p0-mut; build root with warm ccache, 4 shared cores, `--jobs 2 --build-jobs 2`)

Verdict identity: mutant-by-mutant (file, line, mutated text) killed/survived/compile_failed list of mutgate2 vs the verdicts recorded
in `parity/qc/*_gate/*.json` (seed as recorded) with `tools/xo/mutgate2_cmp.py`; all lines read `IDENTICAL`.

| row (gate file) | file under test | mutants | old recorded wall | mutgate2 wall (mutant phase) | ratio | schemata / syntax-check compile_failed / rebuild |
|---|---|---|---|---|---|---|
| D8-RHINO-SPLIT-1007 | boolean.cpp (10865 lines) | 16 | 360.9 s | 2.3 s (22.6 s with a cold compiler cache) | 157x (15.5x cold) | 16 / 0 / 0 |
| G3-GLTF | gltf.cpp | 24 | 513.5 s | 2.9 s (12.9 s cold) | 177x (15.9x cold) | 24 / 0 / 0 |
| pointcloud_group | point_cloud.cpp | 60 | 831.6 s | 4.0 s (6.7 s cold) | 208x (53x cold) | 60 / 0 / 0 |
| D8-AUTOCAD-SOLID3D-0008 | mesh_sq21.cpp | 60 | 762.1 s | 10.7 s (9.7 s cold) | 71x (32.6x cold) | 59 / 0 / 1 |
| D8-RHINO-SURF-0066 | geom_ops.cpp | 27 | 262.1 s | 20.1 s (21.3 s cold) | 13.0x (11.1x cold) | 26 / 1 / 0 |
| frame-group | sq24_bim_frame.cpp | 53 | 300.4 s | 11.5 s | 26x | 50 / 3 / 0 |
| wind-group | sq24_bim_wind.cpp | 81 | 461.9 s | 9.4 s | 49x | 80 / 1 / 0 |
| D8-GH-KUKAPRC-9212 | gcode_toolpath.cpp | 64 | 491.2 s | 31.1 s (3 timeout kills of 20 s) | 15.8x | 60 / 4 / 0 |
| D8-RHINO-REQ-0030 | mesh_sq21.cpp | 61 | 733.8 s | 56.8 s (3 timeout kills of 20 s) | 12.9x | 59 / 2 / 0 |

"cold" = a second comparison at seed 77 against a fresh run of `mutgate.py` on the same machine state (so its mutants were not in
ccache: old wall 350.4 / 204.8 / 355.6 / 316.2 / 235.4 s), with `CCACHE_RECACHE=1` so the schemata compile is not a cache hit.  All five
were IDENTICAL at that seed too.  Two flow rows with `--control` and `--lines` (D8-BLENDER-SPLIT-0042, D8-REVIT-CENSUS-1555) are
IDENTICAL as well (their recorded runs were only 8 to 12 s, so no speed-up to claim).  An interrupted run (SIGINT in round 1) leaves
every worktree clean.

Rows whose tests dominate the cost cannot reach 10x with any mutation tool: D8-REVIT-CENSUS-0152 (a mutant makes the tests run for
10 to 17 s before they crash) went 258 s to 49 s (5.2x), and every 20 s timeout kill still costs 20 s.

## Fallback counts and what cannot be expressed

Across the nine rows above (460 mutants) 448 took the schemata path, 11 were mutants that do not compile on their own (settled by a
front-end-only compile of the plain mutated file, `path: "syntax"`), and 1 needed a real rebuild.  Self-test (252 mutants of a
small program, all twelve operator classes): 248 schemata, every one producing exactly the output and exit status of its plain
rebuild; 4 fallbacks.  Not expressible as a schema, so always a rebuild: sites at namespace/class scope, lines with `constexpr`-like
contexts, `case` labels, expressions continuing over more than 10 lines or containing comments/preprocessor lines, and lines whose
guarded form does not compile and is not a single non-declaration statement.  Header `--files` are supported in the same way (every
including unit is rebuilt once per generation).
