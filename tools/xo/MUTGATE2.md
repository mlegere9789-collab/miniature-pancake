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

## Fallback delivery

(see the end of this file for results of the acceptance runs)
