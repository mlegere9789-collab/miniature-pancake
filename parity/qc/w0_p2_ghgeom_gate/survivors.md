# Gate of the ghgeom batch (seed 4177, commit ec0aa236, final run at the tip of the code)

Every candidate mutant of every executed line inside the claimed ranges was run (nothing sampled, cap 100000). All 21 registered tests (extra::FamGhgeom*) were the filter.
Seven gate files, one per source file and range:

| file (claimed ranges) | candidates | killed | survived | rate |
|---|---|---|---|---|
| dino8-app/src/flow/FlowNodesGhGeom.cpp (16-483: the helpers and every node of the family) | 347 | 344 | 3 | 99.1% |
| dino8-app/src/flow/FlowNodesRows3.cpp (20-23, 31-41: In, Out, the axis nodes loop) | 10 (+1 not compiling) | 9 | 1 | 90.0% |
| dino8-app/src/flow/FlowGraph.cpp (24-29, 32-33, 42-49, 64-67, 70, 72-75, 77) | 15 | 14 | 1 | 93.3% |
| dino8-app/src/flow/FlowData.cpp (127-129, 138-139, 155-156, 163, 165-168, 170, 172-176, 179, 233-237, 243-246) | 10 (+3 not compiling) | 10 | 0 | 100% |
| dino8-app/src/flow/FlowGraph.h (59-60, 62, 71-72, 74-76, 87) | 9 | 7 | 2 | 77.8% |
| dino8-kernel/src/curve.cpp (1716-1718, 1756-1764: Degree, ControlPointCount, ControlPointAt) | 4 | 4 | 0 | 100% |
| dino8-app/src/flow/FlowNodesOutput.cpp (29, 90: the declaration and the call of RegisterGhGeomFlowNodes in RegisterBuiltinNodes) | 1 | 1 | 0 | 100% |
| total | 396 | 389 | 7 | 98.2% |

Lines left out of the ranges are not claimed by any row: other components of the same files, the list flag lines of OutList (FlowGraph.cpp 30-31), the id, type name, position and modified-flag
lines written by Graph::Add (68, 69, 71, 76), the plane line of AsVector (171), the text, curve and plane branches of the value conversions, the default argument and the clamp of values beyond
plus or minus 2147483647 in EvalContext::Int (FlowGraph.h 70, 73; whole numbers beyond that range are outside the statements), and the graph solver itself (matching of lists and trees), which the
table does not run (the harness calls the component's evaluation function on the table's items; the matching is kept in the open remainder rows). The Value factory lines (FlowData.h 67, 71-73)
produce no mutants (several statements per line); the kind of every output is pinned by the tables (a wrong kind fails the comparison).

## Survivors (7 of 396), each labelled

| file:line | mutant | label | reason |
|---|---|---|---|
| FlowNodesGhGeom.cpp:454 | Knot Vector: `i <= degree` to `i < degree` | equivalent | at i equal to degree both branches give 0 (i - degree = 0), so the value of every knot is the same; the two forms differ only in which branch computes it |
| FlowNodesGhGeom.cpp:255 | `angle = -pi` for the half turn | equivalent | a rotation by -pi about an axis equals a rotation by pi about it (their product is a full turn), so the matrix differs only in the last bit |
| FlowNodesGhGeom.cpp:435 | `before + len[i] < half` to `<=` | equivalent | when the sum equals half the total the walk would stop on the vertex shared by two segments: at the end of segment i (t = 1) or at the start of segment i+1 (t = 0), both the same point; it cannot run past the last segment because the last sum equals the total, which exceeds half of it |
| FlowNodesRows3.cpp:20 | default of `optional` false to true | outside the claim | the optional flag of a port is not part of any clause (no table case reads it); the component's inputs, kinds and defaults are pinned |
| FlowGraph.cpp:66 | `return nullptr` to `return {}` | equivalent | `{}` converts to the null pointer: the same value |
| FlowGraph.h:59 | `In`: `i < size` to `i <= size` | outside the claim | differs only for an input index equal to the number of inputs (an out-of-range read); no component under claim reads an index it does not declare |
| FlowGraph.h:60 | `List`: `i < size` to `i <= size` | outside the claim | the same, for list inputs |
