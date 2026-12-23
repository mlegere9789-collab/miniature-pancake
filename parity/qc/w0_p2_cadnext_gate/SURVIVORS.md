# Survivors of the generated mutation gate (batch p2-cadnext, seed 4, at the branch tip; tuning runs used seeds 1 to 3, and survivors that only other seeds drew are labelled too)

Raw rates per claim group (killed / valid): D8-AUTOCAD-SPLIT-0011 219/232, 0036 13/13, 0034 98/98, 0007 78/80, D8-REVIT-SPLIT-0016 13/13, 0023 15/16.
Groups with fewer than 20 valid mutants (0036, REVIT-0016, REVIT-0023) also carry 9 hand-written mutants each, all killed (own_mutants.txt, tool
tools/xo/family_harness/own_mutants_cadnext.py). Every survivor is labelled below; no survivor is discounted from the rates above.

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
- cad2d_geom.h:424 `>= -> >`: outside the claim. It differs only when the raw direction is exactly the double 180 - 1e-9; the fold itself is pinned from both sides (an axis at 180 degrees folds to 0, an axis at 180 - 1e-7 degrees is not folded).
- cad2d_geom.h:443 `< -> <=`: outside the claim. It differs only when the two scale magnitudes differ by exactly the double 1e-12 (a floating-point tie that no decimal input produces); scales that differ by 5e-12 and by 5e-13 are tested on both sides.

## D8-REVIT-SPLIT-0023
- bim4_calc.h:325 `r.step > 0 -> r.step > 1`: equivalent. A step of 1 gives 1 either way, a step above 1 gives itself either way and a step of zero or below gives 1 either way.
