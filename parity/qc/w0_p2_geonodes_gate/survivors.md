# Gate of the geonodes family (seed 97, commit 2c9b0aaa, dino8-kernel/src/geonodes_sq29.cpp)

Every candidate mutant of every executed line of the file was run: 881 candidates on 464 executed lines, run with a per-line cap of 500 (the largest line,
the Apply line of the instance transform, has 42 candidates), so nothing was sampled and the tried count equals the candidate count. Result: 867 killed
(790 by a failing check, 76 by a crash signal such as a division by zero or an unchecked read, 1 by timeout), 0 survived, 14 did not compile (arithmetic or return-default forms the compiler rejects).
Raw kill rate 100%; counting only kills by a failing check it is 790 of 867, 91.1%. There are no survivors to label, so nothing is called equivalent.

The record of the previous gate (seed 53) said 282 lines and a per-line cap of 40, while its JSON counted 464 executed lines; the 282 was a wrong figure
in this text, and the cap of 40 had sampled the Apply line (it holds 42 candidates, so 2 of its mutants were not run). The present run replaces it.

Earlier tuning runs (seeds 11, 23, 47, 53) found survivors that were closed by changing the code or the table, not by relabelling: unchecked vector reads
under loop-bound mutants now go through at() so an out-of-range read throws; dead initial values were removed; a clamp before acos was replaced by atan2;
redundant guards were deleted; and cases were added for the empty selection list, a reference count that differs from the transform count, a face
without area next to a valid edge, two faces folded flat, the straightness limit on both sides and a rectangle away from the origin whose radius is
limited by the shorter side. After the independent review this round added: a three-faces-on-one-edge case whose first two faces are not coplanar
(guard `!= 2` against `< 2`), faces that share two or three edges (distinct faces versus shared edges), chains of selected faces in every listing order
(union by root, not by vertex label), 100 equal weights and 100 equal keys plus interleaved groups (a stable sort versus an unstable one), float area,
volume and box summaries compared at 1e-12 instead of exactly, and a unit vector made by division so that opposite vectors cancel exactly under
fused multiply-add (the table case of two opposite segments gave a unit vector of the rounding residue when built with -mfma -ffp-contract=fast).
The union step in the island code was simplified to `parent[find(o)] = label` (find(label) is always label there, so the old form had an equivalent
mutant); the whole test group also passes when built with -mfma -ffp-contract=fast.

Second review round (seed 83, commit 7cd9d80b, the same 881 candidates, 867 killed, 0 survived, 14 did not compile). The reviewer's hand-made mutants, which the
generated operator set does not contain (`!=` changed to `<` on a length check), were each applied by hand, built and run against the whole family; each one was
killed by the new case with one element too many and by no other change: the mask check (`mask.size() != n`, killed in rows 0042, 0053, 0150, 0152, 0202, 0218, 0219, 0222, 0272),
the group lists of Index of Nearest and Sort Elements (0112, 0248), the cyclic flags (0183), the weights (0185), and the rotation and scale lists of Instance on Points
(0150, one case each). New refusal cases: a mask one element longer than the vertices or faces, a group list one longer than the points or keys, one cyclic flag
more than the curves, one weight more than the points, one rotation and one scale more than the points. The fillet straightness limit (sine 1e-9) is now pinned by cases at
0.9e-9 and 1.1e-9 as well as at 1e-9 and 2e-9, so a limit moved by 10% in either direction changes a result.

Third review round (seed 97, commit 2c9b0aaa, the same 881 candidates, 867 killed, 0 survived, 14 did not compile). New cases: a reference list one longer than the
transforms (rows 0152, 0202, 0219, 0272; the hand-made mutant `!=` changed to `>` on the reference-length check is killed by each of them), a face with two corners
(rows 0042 in both domains and 0053) and a negative corner index (rows 0042 in both domains, 0053, 0218, 0222) so that the mutants `< 3` changed to `< 2` and `i < 0 || i >= nv`
changed to `i >= nv` in the shared mesh check are killed by each of those rows' own test (each applied by hand, built and run against the row's test). The statements of the five rows
that take a selection now say that a non-empty selection of another length is refused and that an empty selection means all elements, which the value cases pin. The harness namespace is
spelled fam_geonodes.

