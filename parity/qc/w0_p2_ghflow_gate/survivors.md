# Gate of the ghflow batch (seed 91, commit 4071cb7f, final run at the branch tip of the code; the earlier run, seed 83, preceded the review fixes)

Every candidate mutant of every executed line inside the claimed ranges was run (nothing sampled; per-line cap 500, tried count equals candidate count). All 29 registered tests
(extra::FamGrasshopperFlow*) were the filter. Six gate files, one per source file and range:

| file (claimed ranges) | candidates | killed | survived | rate |
|---|---|---|---|---|
| dino8-app/src/flow/FlowNodesRows2.cpp (19-40, 54-59, 62-69, 97-119, 126-148, 151-170, 173-174, 176-194, 198-286, 320-334) | 365 | 351 | 14 | 96.2% |
| dino8-app/src/flow/FlowNodesCore.cpp (16-22, 247-283) | 48 | 44 | 4 | 91.7% |
| dino8-app/src/flow/FlowGraph.cpp (24-29, 32-33, 42-49, 64-67, 70, 72-77) | 26 | 23 | 3 | 88.5% |
| dino8-app/src/flow/FlowData.cpp (127-129, 137-139, 141, 148-152) | 11 | 9 | 2 | 81.8% |
| dino8-app/src/flow/FlowGraph.h (59-60, 62, 70-76, 79) | 19 | 14 | 5 | 73.7% |
| dino8-app/src/flow/FlowData.h (67-69, 72: the Value factories Number, Integer, Boolean, Vector, which set the output kind every row pins) | 4 | 4 | 0 | 100% |
| total | 473 | 445 | 28 | 94.1% |

Lines left out of the ranges are not claimed by any row: other components of the same files, the list-flag bookkeeping of OutList (FlowGraph.cpp 30-31, read only by the graph
solver), the id, type name and position written by Graph::Add (68, 69, 71), the text and point branches of the value conversions (FlowData.cpp 130-136, 142-147), the Text,
Pt and PlaneIn accessors of the evaluation context, and the graph solver itself (matching of lists and trees, evaluation order), which the table does not run (the harness calls the
component's evaluation function on the table's items; the matching of lists of different lengths and of trees is kept in the open remainder rows).

## Survivors, each labelled

Equivalent (proof):
1. FlowNodesRows2.cpp:19 and FlowNodesCore.cpp:16, `optional = false` to `true` in the port-definition helper In; FlowNodesCore.cpp:251, `optional` of the Values port `true` to
   `false`. The field PortDef::optional is only ever assigned (`p.optional = optional`): a search of dino8-app/src and dino8-kernel/tests for the word shows no read of it in code
   (only comments and help text), so no observable behaviour depends on it.
2. FlowNodesRows2.cpp:35, `double out = 0` to `1`: `out` is written by the unary function before every read (every function assigns `o` before returning true; on false the value is not read).
3. FlowNodesRows2.cpp:55 and 58, `-1` to `-2` in Resolve: every caller (Cull Index, Replace Items) tests the result with `i >= 0`, so any negative value means "no position".
4. FlowNodesRows2.cpp:111, unary minus on `Value::Integer(1)`, the default of Modulus B: A modulo 1 and A modulo -1 are both 0 for every integer A.
5. FlowNodesRows2.cpp:145, `two ? c.Bool(1) : false` to `: true`: the branch is taken only for Gate Not, whose function ignores its second argument.
6. FlowNodesRows2.cpp:269, `at(l.size() + 1)` to `+ 2`: the extra slot is never indexed (the index is limited to at most the list length) and is never read.
7. FlowNodesRows2.cpp:323, default vector `(0, 0, 1)` to `(0, 0, 2)`: Amplitude uses only the direction of the vector, which is the same.
8. FlowNodesCore.cpp:256, fill value of the key array `0.0` to `1.0`: every entry is overwritten by AsNumber before it is read (a failing entry returns before any read).
9. FlowNodesCore.cpp:261, loop start `0` to `1` in the index fill: `idx` is already zero-filled and entry 0 must be 0.
10. FlowGraph.cpp:66, `return nullptr` to `return {}` (a null pointer either way).
11. FlowGraph.h:59 and 60, `i < size` to `i <= size` in In and List: differs only for an index equal to the number of inputs; every claimed component reads constant port indices below its number of inputs, so the case is never reached.
12. FlowGraph.h:72, `return fallback` to `return {}` in Int: every claimed caller uses the default fallback 0, which equals `{}`.
13. FlowGraph.h:79, default vector `(0, 0, 1)` to `(0, 0, 2)` in Vec: same direction, and Amplitude is the only claimed caller.

Undefined behaviour, run under -fsanitize=address (abort = kill):
14. FlowGraph.cpp:75, deleting `nodes_.push_back(std::move(n))` in Graph::Add leaves the returned node pointer dangling. A build with the mutated file and the test translation unit
    instrumented (asan1 helper, same commit) aborts with `heap-use-after-free` in fam_grasshopperflow::RunCase: killed.

Outside the claim (reason):
15. FlowNodesRows2.cpp:209, 250, 273 (six mutants), the bounds 2.0e9 of the index clamp: they differ only for indices larger in size than two thousand million, which the narrowed
    statements of Cull Index, Replace Items and Insert Items exclude (an overflow guard, not part of the stated model).
16. FlowGraph.cpp:76, deleting SetModified(): the document-modified flag is not read by any claimed behaviour.
17. FlowData.cpp:149 (two mutants): the conversion of a non-numeric, non-empty item (text that is not a number) to a boolean; the tables feed booleans and numbers only and the
    conversion rules between types are a different row's subject.
18. FlowGraph.h:73, deleting the clamp of Int to the range of a 32-bit integer: whole numbers beyond plus or minus 2147483647 are outside the statements of Integer Division and Modulus.

## Review fixes (seed 91 run)
Added cases: 88 and 60 tied keys in Sort List (a std::sort mutant fails), a text key that is not a number (refused; a mutant ignoring the AsNumber result fails), vector lengths 1.00000001e-12 and 1.5e-12 in Amplitude (threshold mutants 1.5e-12 and 1.0000001e-12 fail; each was checked by hand against the full table: 2 to 4 failed checks). The Modulus default of B is no longer claimed (survivor 4 is unobservable).

## How the tuning runs were closed (seeds 71, 72, 73; none relabelled)

The first run (80.4%, 72 survivors) was closed by tests, not labels: every unwired default of every claimed input (numbers, whole numbers, booleans, vectors, the Wrap switch),
inputs wired to nothing (which take the fallbacks of the accessors), indices that are not finite numbers (skipped, and still counted for the item order), a divisor and a vector
at the exact thresholds, a help-text check and an input count for every component, and a direct check of how output ports are collected were added to the table. The
engine-matching ranges of an earlier design were dropped from the claim instead of being gated: the final harness evaluates the component without the graph solver.
