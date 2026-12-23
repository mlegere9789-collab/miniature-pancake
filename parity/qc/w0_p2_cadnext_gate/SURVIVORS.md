# Survivors of the generated mutation gate (batch p2-cadnext, final run seed 12 at the branch tip 40a3f763; tuning runs used seeds 1 to 4 and 11)

Every run is exhaustive: `--max 5000 --max-per-line 9`, so all mutants of the claimed ranges are tried and the seed does not change the set (the candidate pool is exhausted).
Claimed ranges (files under dino8-kernel/include/dino8/kernel/):
- 0007: cad2d_geom.h 363 (NormDeg), 406-409 (Mat2::Apply), 414-428 (EllipseSemiAxes), 440-447 and 457-485 (ExplodeBlock: scale matrix, uniform and mirrored tests, the equal-scale branch with its push and continue, the unequal-scale branch)
- 0011: cad2d_sq16_input.h 22-37, cad2d_sq11_geom.h 315-378, cad2d_sysvars.h 71-76 and 86-94
- 0034: cad2d_model.h 386-392 and 410-453, cad2d_units_calc.h 214-221 (StandardLineweights and IsStandardLineweight)
- 0036: cad2d_geom.h 176-180 (RotateAbout), cad2d_sq11_geom.h 391, cad2d_expr.h 22-29 (V3 and its operator+, operator-, operator*, Dot, Cross)
- REVIT-0016: bim4_calc.h 362-371; REVIT-0023: bim4_calc.h 315-334 (FormatNumber, NumberRooms)

Raw rates per claim group (killed / valid): D8-AUTOCAD-SPLIT-0011 218/232, 0036 27/27, 0034 99/99, 0007 115/126, D8-REVIT-SPLIT-0016 13/13, 0023 21/23.
Groups with fewer than 20 valid mutants (0016) carry 9 hand-written mutants; 0036, 0023, 0011 and 0034 carry more (own_mutants.txt, tool tools/xo/family_harness/own_mutants_cadnext.py,
all killed): 9 for 0036, 9 for 0016, 10 for 0023 (the earlier 31-character buffer among them), 10 for 0011 (the plain-number mutants on the r, g and d suffix branches, the base direction and sense,
the bearing quadrants, and the sanitizer mutant), 24 for 0034. The last are needed because the generator makes no mutant inside the braced initialiser of the lineweight table (line 215): each of its 24 entries
is changed by hand and every change is killed by the accepted case of that width. Every survivor is labelled below; no survivor is discounted from the rates above.

## D8-AUTOCAD-SPLIT-0011
- cad2d_sq11_geom.h:321 `ew = 0 -> 1`: equivalent. `ew` is read only after `ew = t.back()` in the same branch that sets `ns`; its initial value is a dead store.
- cad2d_sq11_geom.h:325 `3 -> 2`: equivalent. A two-character text N? or S? leaves one character after the pop; `number` fails on the empty remainder and the function returns false either way.
- cad2d_sq11_geom.h:337, 340, 352, 357 (`a`, `deg`, `m`, `sec` start at 1): equivalent. Each is assigned by `number` or by a branch before any read; when `number` fails the function has already returned false.
- cad2d_sq11_geom.h:353 `>= -> >`: equivalent. For `i == t.size()` the next test reads the terminating NUL, which is not an apostrophe, and refuses just the same.
- cad2d_sq16_input.h:30 `lt + 1 -> lt + 2`: equivalent. A second bracket directly after the first leaves an angle text that starts with `<`, which the angle parser refuses.
- cad2d_sq16_input.h:31 (`dist`, `ang` start at 1): equivalent dead stores (both are assigned by the parsers or the function returns false first).
- cad2d_sysvars.h:73 `< -> <=`: equivalent. The extra pass at `a == b` reads the terminating NUL, which is not a blank.
- cad2d_sysvars.h:73 loop bound `a + 1 < b`: equivalent. It differs only when `a + 1 == b` and that character is a blank, i.e. the whole text is blank, and the result is the empty text either way.
- cad2d_sysvars.h:74 `> -> >=`: undefined behaviour survivor (reads before the start of an empty text). Closed under `-fsanitize=address,undefined -D_GLIBCXX_ASSERTIONS`: the hand-written mutant `ub` aborts (killed), see own_mutants.txt.
- cad2d_sysvars.h:75 `b - a -> b + a`: outside the claim. It differs only for a text with both leading and trailing blanks; the callers of this claim (the polar parser and the real parser it calls) remove the leading blanks before the real parser sees the text, so the claim cannot reach it.

## D8-AUTOCAD-SPLIT-0007
- cad2d_geom.h:363 `fmod(d, 360.0) -> fmod(d, -360.0)`: equivalent. The C library defines the result of `fmod(x, y)` with the sign of `x` and a magnitude that does not depend on the sign of `y`.
- cad2d_geom.h:424 `>= -> >`: outside the claim. It differs only when the raw direction is exactly the double 180 - 1e-9; the fold itself is pinned from both sides (an axis at 180 degrees folds to 0, an axis at 180 - 1e-7 degrees is not folded).
- cad2d_geom.h:443 `< -> <=`: outside the claim. It differs only when the two scale magnitudes differ by exactly the double 1e-12 (a floating-point tie that no decimal input produces for scales of ordinary size); scales that differ by 5e-12 and by 5e-13 are tested on both sides.
- cad2d_geom.h:444 `< -> <=` and `462 < -> <=`: outside the claim. They differ only when a scale is exactly zero (a degenerate block whose arcs collapse to a point), which the claim does not cover.
- cad2d_geom.h:444 `* -> /`: outside the claim. `sx / sy < 0` and `sx * sy < 0` agree for every pair of scales of ordinary size; they differ only for a zero scale or for scales so small (below about 1e-154) that the product underflows, which the claim does not cover (named in the open remainder row D8-AUTOCAD-SPLITB-4004).
- cad2d_geom.h:462 `180.0 -> -180.0` and 463, 465, 466 `+ off -> - off` (4 mutants): equivalent. `off` is 0 or 180 and the angle goes through `NormDeg`, which is periodic with the full turn, so `x + 180` and `x - 180` name the same direction (for whole-degree inputs the two results are bit-identical; otherwise they differ by rounding below 1e-13 degrees, below the 1e-9 degree tolerance of the test).

## D8-REVIT-SPLIT-0023
- bim4_calc.h:318 `len + 1 -> len + 2`: equivalent. The buffer is one byte longer than needed; `snprintf` writes the same text and the terminating NUL inside the first `len + 1` bytes and `resize(len)` drops the rest.
- bim4_calc.h:328 `r.step > 0 -> r.step > 1`: equivalent. A step of 1 gives 1 either way, a step above 1 gives itself either way and a step of zero or below gives 1 either way.
