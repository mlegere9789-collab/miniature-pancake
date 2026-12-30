# Gate of the geonodes2 batch (seed 53, commit 7968c9c8, dino8-kernel/src/geonodes_more_sq29.cpp and dino8-kernel/src/shadernodes_more_sq29.cpp)

Every candidate mutant of every executed line of both files was run: 881 candidates on 343 executed lines, run with a per-line cap of 500 (no line has that
many), so nothing was sampled and the tried count equals the candidate count. All 22 registered tests of the batch were the filter. Result: 872 killed
(829 by a failing check, 41 by a crash signal, 2 by timeout), 5 survived, 4 did not compile (arithmetic or return-default forms the compiler rejects).
Raw kill rate 872 of 877 = 99.4%; counting only kills by a failing check it is 829 of 877 = 94.5%. Both files are claimed whole (every function and every helper of
the two files is used by one of the 22 rows), so no line is outside the gate. The same tests also pass when built with -mfma -ffp-contract=fast and with
-fsanitize=address,undefined (435 ok lines, 0 failures in both).

## The five survivors, each an equivalent mutant with its proof

1. geonodes_more_sq29.cpp:92, `wa >= 0.0` to `wa > 0.0`, `wb >= 0.0` to `wb > 0.0`, `wc >= 0.0` to `wc > 0.0` (three survivors, one per weight; the inside test of the
   closest-point routine of a triangle). The two forms differ only when a weight is exactly 0. Then q, the orthogonal projection of the query onto the triangle's plane,
   lies on the line of one edge, and with the other two weights not negative it lies on that edge's segment. The fallback then takes the closest point of each edge
   segment to the query; for the edge holding q that is q itself (the foot of the perpendicular from p onto a line in the plane is the foot of q, since p - q is normal
   to the plane), so the fallback returns the same point and the same squared distance, to rounding of the foot formula (about 1e-16, far below the 1e-11 tolerance of the table).
2. geonodes_more_sq29.cpp:94, `<` to `<=` in the comparator of the three edge candidates. Candidates with equal squared distance tie only at the minimum, and every
   candidate at the minimum distance from the query is a point of the (convex) triangle nearest to it; the nearest point of a convex set is unique, so all tied candidates are
   the same point and the choice among them cannot change the result.
3. shadernodes_more_sq29.cpp:63, `b < 0.5` to `b <= 0.5` (exponent of the facing output). At b = 0.5 exactly the two branches are 2.0 * 0.5 = 1.0 and
   0.5 / (1.0 - 0.5) = 1.0, bit for bit the same, so the exponent, the facing and the reflectance do not change.

## How the earlier tuning runs were closed (seeds 11, 12, 13; none relabelled)

The first run (835 candidates under a per-line cap of 9, 53 survivors) was closed by changing the code and the table, not by labels: the vector and array reads that a loop-bound
mutant pushed out of range now go through at() (matrix product, side walk of a face, merged flags, curve lookup) so an out-of-range access throws; dead initial values
and a dead store were removed; clamps became std::min and std::max so that no boundary comparison with an equal result remains; the weights of the triangle test lost a
division by a positive number that cannot change a sign; the reflectance uses the square of the index so that a sign flip is visible; the face-group helpers share one side
walk. Cases added to the table: translations in every rotation and scale case (so an axis length taken from a wrong matrix entry changes a result), a cosine of y of exactly 1e-9
with a matrix whose two branches give different angles, a general UV triangle with no zero coordinate difference, a barycentric weight of exactly -1e-12, end control points
beside infinite neighbours (an interpolation there gives not-a-number), points closer than one unit to a camera, and a face-group case on triangles (the side walk).

## Review round 2 (what changed since the first gate)

Reviewer findings closed with tests, not labels: the rotation claim now covers matrices of perpendicular columns with positive determinant only (the mirrored case is dropped from
the claim and named in D8-BLENDER-SPLITB-5605); the gimbal threshold is pinned on both sides by cosines of 5e-10, exactly 1e-9 (a proper rotation turned by pi/2 about z, so that a
`>=` mutant changes z and x; the first version of this case had z = 0 and let that mutant survive, which this gate's earlier run showed) and 1.001e-9 (z reported); the barycentric
slack of the UV sampler is pinned between -1e-12 (inside) and -1.001e-12 on each of the three weights (outside; an exact-rational check in the generator proves each query is more than 1e-15 beyond
the slack); tiny valid inputs are accepted by every exact-zero refusal (axis lengths 1e-12 and 1e-100, a triangle with edges of 1e-7, a UV triangle with edges of 1e-7, matrices with
determinant 1e-15 and 1e-13). The five survivors above are the same five as in the first gate (same lines, same proofs).

## Relied-on code of another file

The face-group rows and the triangle-mesh rows refuse an invalid mesh through geonodes::MeshEdges and its mesh check in dino8-kernel/src/geonodes_sq29.cpp (CheckMesh lines 29-37, the edge key line 50 and MeshEdges lines 154-164), and the
face-group rows number their edges with MeshEdges. A second gate ran every mutant of those lines with the 22 tests of this batch as the filter (seed 59, commit 7968c9c8): 22 candidates, 22 killed, 0 survived.
Line 50 (the edge key, min and max of the two ends) is inside the range but has no mutable operator (only calls), so it adds no candidate; a reviewer's non-symmetric key mutants were killed by FamGeoNodesMore0052 and 0169.
