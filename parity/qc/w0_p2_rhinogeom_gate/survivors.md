# Gate of the rhinogeom batch (seed 92, commit 4873a70e3, final run at the tip of the code; earlier runs used seeds 71, 73, 74 and 91)

Every candidate mutant of every executed line inside the claimed ranges was run (nothing sampled; per-line cap 50 was never reached, tried count equals the candidate count).
The filter was the nine registered tests extra::FamRhinogeom* (all run for every mutant). Five gate files:

| file (claimed ranges) | valid | killed | survived |
|---|---|---|---|
| dino8-kernel/include/dino8/kernel/rhinogeom_calc.h (1-125, hdr1) | 180 | 178 | 2 |
| dino8-kernel/include/dino8/kernel/rhinogeom_calc.h (126-277, hdr2) | 253 | 245 | 8 |
| dino8-kernel/include/dino8/kernel/cad2d_sketch.h (47-73: DistToSegment, Simplify) | 70 | 56 | 14 |
| dino8-kernel/src/mesh.cpp (108-129: Mesh::Volume) | 33 | 33 | 0 |
| dino8-kernel/src/curve.cpp (1716-1722, 1756-1764, 1777-1784, 2927-2930, 3065-3069: the accessors the rows read curves through) | 20 | 20 | 0 |
| total | 556 | 532 | 24 (raw rate 95.7%) |

Survivors (24), each labelled. Tolerance arguments of the polyline reduction and the polygon plane test are claimed for values of 0 or more.

cad2d_sketch.h (14):
- 58 `{0, p.size() + 1}` and `{0, p.size() - 0}`: undefined behaviour (reads and writes past the vertex vector). Replayed under -fsanitize=address,undefined -D_GLIBCXX_ASSERTIONS in
  parity/qc/w0_p2_rhinogeom_gate/ub_sketch_driver.cpp (all table cases of the polyline reduction): both abort (parity/qc/w0_p2_rhinogeom_gate/ub_sketch.json). Killed.
- 50 `l2 >= 0` and `: 1` (equivalent): the branch only differs when the base segment has length 0 (a == b, dx = dy = 0), where a + t*d = a for every t, so the distance is the same.
- 57 `keep... = -1` and `= 2` (equivalent): `keep` is a vector<char> that is only ever tested for truth, never compared with 1.
- 62 `worst = -0` and `worst = -2` (equivalent for tolerance >= 0): `worst` is only used to pick the first strictly farther vertex and compared with the tolerance; with -0 a vertex at distance 0 is not chosen but a vertex at distance 0 is never kept (0 > tol is false), and the choice among vertices with positive distance is unchanged.
- 64 `i <= b` and `i = a + 0` (equivalent for tolerance >= 0): the extra candidate is an end vertex of the segment, whose distance is exactly 0 and never exceeds the tolerance or beats a candidate already chosen.
- 68 `keep[at] = -1`, `= 2` (equivalent, truthiness as for 57); `b >= a + 1` and `b > a + 0` (equivalent for tolerance >= 0): with b = a + 1 there is no interior vertex, worst stays -1, and -1 > tol is false.

rhinogeom_calc.h (10):
- 45 `a <= c` (outside the claim): a == c happens only for a point on the focal axis, whose perpendicular part the next lines reject (table case (8,0,0)); a tilted axis with a rounding residue in the perpendicular part is not tested. The accepted side is pinned from below (a = 0.9996 c accepted; a hair-wide loosening such as `a < c*1.001` cannot be observed because a > c is impossible for a point, by the triangle inequality, and a == c is refused through the zero perpendicular part).
- 70 `>= 1e-9 * c` (outside the claim): differs only when a computed length equals the threshold to the last bit; both sides of the threshold are pinned by table cases at 0.99e-9 c (accepted) and 1.01e-9 c (refused).
- 186 `return true` on a failed read of a control point (equivalent): GetCV fails only for an index outside 0..CVCount-1, and the loop index is always inside; the branch is never taken.
- 157 `n < 1` (equivalent): differs only for a curve with exactly one control point, which openNURBS cannot represent (a curve has at least its order, 2, control points); the empty curve (0 points) is refused by both.
- 210 `iota(..., 1)` (equivalent): the group numbers are only compared for equality and used as labels.
- 211 `i <= n` (equivalent): the inner loop starts at j = n + 1 and does not run.
- 212 `j = i + 0` (equivalent): a curve paired with itself touches itself and is in its own group, so the pair is skipped.
- 260 `i = 0` (equivalent): the fan triangle (p0 - p0) x (p1 - p0) is the zero vector.
- 264 `i = 1` (equivalent): the vertex 0 has distance 0 from its own plane, and any vertex refusing at i = 1 refuses the same polygon.
- 267 `i = 0` (equivalent): u = p0 - p0 = 0 gives s = 0 and a zero contribution.
