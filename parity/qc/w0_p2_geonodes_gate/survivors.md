# Gate of the geonodes family (seed 53, commit 87722962, dino8-kernel/src/geonodes_sq29.cpp)

Every candidate mutant of every executed line of the file was run (884 candidates on 282 lines, max-per-line 40, so no sampling): 882 in the pool,
867 killed, 0 survived, 15 did not compile. Raw kill rate 100%. There are no survivors to label, so nothing is called equivalent.

Earlier tuning runs (seeds 11, 23, 47; the tool's per-line cap was 9 in those) found survivors that were closed by changing the code or the table, not
by relabelling: unchecked vector reads under loop-bound mutants now go through at() so an out-of-range read throws (no undefined behaviour is left
to run unchecked); dead initial values were removed (a vector that is fully overwritten has no literal default); a clamp before acos was replaced by
atan2 (no clamp to mutate); redundant guards were deleted (the zero-normal and zero-length cases follow from atan2(0, 0) = 0 and from the sine test);
and cases were added for the empty selection list, a reference count that differs from the transform count, a face without area next to a valid edge,
two faces folded flat, the straightness limit on both sides (sine exactly 1e-9 left alone, 2e-9 filleted) and a rectangle away from the origin whose
radius is limited by the shorter side.
