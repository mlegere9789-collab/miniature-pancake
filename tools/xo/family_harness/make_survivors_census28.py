#!/usr/bin/env python3
"""Labels every survivor of the census28 gate runs (written next to the gate JSONs in parity/qc/w0_p2_census28_gate) into census28_survivor_labels.json.

    python3 tools/xo/family_harness/make_survivors_census28.py NAME=PATH ...      (the same NAME=PATH pairs as make_manifest_census28.py)

A survivor must match a rule below (file, line, operator); an unlabelled survivor is an error. Labels: 'equivalent' (provably the same behaviour, reason given),
'UB: killed under AddressSanitizer' (the mutant reads or writes outside an array; the gate's own test binary was rebuilt with the mutant and -fsanitize=address, which aborts),
'outside the claim' (a different behaviour that no clause of a row claims, reason given).
"""
import json
import os
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
EQ, UB, OUT = "equivalent", "UB: killed under AddressSanitizer (abort)", "outside the claim"

# (file suffix, line) -> (label, reason); an optional operator filter is the third element of the key tuple (None = any operator)
R = {
    ("cad2d_sq11_geom.h", 301, None): (EQ, "'return {}' and 'return out' both return an empty vector: out has not been filled when the refusal is taken"),
    ("cad2d_sq19_edit.h", 114, None): (EQ, "with exactly two points the two cross terms are exact negatives of each other (q.x r.y - r.x q.y and r.x q.y - q.x r.y), so the doubled area is exactly 0 and line 124 refuses the same way"),
    ("cad2d_sq19_edit.h", 58, None): (OUT, "the rotation is skipped when the edge directions differ by no more than 1e-12 radian; a difference of exactly 1e-12 cannot be produced through unit vectors, and no row claims a result for directions that close (both outcomes give points on the destination edge to within 1e-12 of the edge length)"),
    ("cad2d_sq19_edit.h", 59, None): (EQ, "'c > 0' and 'c >= 0' differ only for c == 0, which cannot occur when the cross product is below 1e-12 (then c is +1 or -1 to within 1e-24); 'return {}' value-initialises the same identity rotation as 'Rot{}'"),
    ("cad2d_sq19_edit.h", 60, None): (OUT, "for two pairs the turn about the edge (the roll) is not part of the claim: any half turn about an axis perpendicular to the edge puts the edge on the destination edge, and the mutant picks another such axis; with three pairs the roll is fixed afterwards (cases of clause c4 pass)"),
    ("cad2d_sq19_edit.h", 83, None): (EQ, "src[1] - src[0] differs from the replaced vector by a multiple of the edge direction, which line 84 removes (a = w - (w.v) v), so a is unchanged"),
    ("cad2d_sq19_edit.h", 85, None): (EQ, "dst[1] - dst[0] is a multiple of the edge direction v, which line 86 removes (b = e2 - (e2.v) v), so b is unchanged"),
    ("cad2d_sq19_edit.h", 88, None): (OUT, "equality of a computed distance with 1e-9 times an edge length cannot be constructed from inputs; both sides of the threshold are tested for the source and the destination (cases of clause c5)"),
    ("cad2d_sq23_mass.h", 50, None): (EQ, "cos(-pi x) equals cos(pi x), so the initial guesses are the same"),
    ("cad2d_sq23_mass.h", 53, None): (EQ, "dp is a dead store: the Newton loop that follows always runs at least once and assigns it before any use"),
    ("cad2d_sq23_mass.h", 54, None): (EQ, "the Newton iteration leaves through its break after at most 5 passes for all 24 nodes (checked), far below every changed bound"),
    ("cad2d_sq23_mass.h", 56, None): (OUT, "the mutant starts the recurrence one term early; it finds the same nodes to 6e-17 (checked) and the rule still integrates t^0..t^47 exactly (clause c8 passes), so the claim holds"),
    ("cad2d_sq23_mass.h", 64, None): (OUT, "stopping tolerance of the Newton iteration: the nodes are the same to far better than the 1e-14 of the claim (Newton converges quadratically, an error below 1e-13 becomes below 1e-26)"),
    ("cad2d_sq23_mass.h", 72, None): (EQ, "the weight uses dp squared and p1 is about 0 at a root, so x*p1 + p0 and x*p1 - p0 give dp of opposite sign; deleting the line keeps the dp of the last Newton pass, equal to the converged one to 1e-16"),
    ("cad2d_sq23_mass.h", 86, None): (EQ, "a loop of one vertex has chord 0 on its only side, which is skipped; the area is 0 and line 132 refuses it the same way"),
    ("cad2d_sq23_mass.h", 92, None): (EQ, "every non-finite coordinate or bulge makes the sums non-finite and line 132 refuses the loop (finite check); the changed condition only moves the refusal one line later"),
    ("cad2d_sq23_mass.h", 96, None): (EQ, "cx, cy, r, a0 and sweep are only read in the arc branch, which assigns all of them first"),
    ("cad2d_sq23_mass.h", 132, None): (OUT, "equality of the area with 1e-12 times the squared perimeter cannot be constructed from inputs; both sides of the threshold are tested (a sliver of 1e-8 accepted, 1e-9 refused, clause c5 and c6)"),
    ("cad2d_sq23_mass.h", 133, None): (EQ, "the area is not 0 here (line 132 refused 0), so '<= 0' equals '< 0'"),
    ("cad2d_sq23_mass.h", 143, None): (EQ, "m is the default MassProps at that point, equal to the '{}' that the mutant returns"),
    ("cad2d_sq23_mass.h", 147, None): (EQ, "m is the default MassProps at that point, equal to the '{}' that the mutant returns"),
    ("cad2d_sq23_mass.h", 156, None): (EQ, "m is the default MassProps at that point, equal to the '{}' that the mutant returns"),
    ("cad2d_geom.h", 363, None): (EQ, "the angles reach NormDeg from atan2 (-180 to 180 degrees), where fmod by 720 changes nothing, and fmod ignores the sign of its divisor"),
    ("cad2d_geom.h", 363, "relational"): (EQ, "'d <= 0' differs from 'd < 0' only at d == 0, where the mutant adds 360 and the fold 'd >= 360 gives 0' on the same line returns 0 again, the same result"),
    ("cad2d_geom.h", 370, None): (EQ, "the included angle is only used through std::fabs"),
    ("cad2d_geom.h", 377, None): (OUT, "a bulge of exactly 0 is a straight segment, which the arc function is not asked for (the claim covers non-zero bulges); with 0 both branches give NaN angles"),
    ("cad2d_units_calc.h", 57, None): (EQ, "Gcd is called with a positive remainder and a power of two, so the result is at least 1 and the sign branch never takes the negative side"),
    ("cad2d_units_calc.h", 59, None): (OUT, "the 96 character scratch buffer truncates text longer than 95 characters (only values above 1e90); that limit is an implementation detail, not a claim"),
    ("cad2d_units_calc.h", 62, None): (EQ, "'return {}' and 'return \"\"' both give the empty string"),
    ("cad2d_units_calc.h", 95, None): (EQ, "whole_in is not negative here, so whole_in % -12 equals whole_in % 12"),
    ("cad2d_units_calc.h", 120, None): (EQ, "tm is not negative here, so tm % -60 equals tm % 60"),
    ("cad2d_units_calc.h", 122, None): (EQ, "the precision is limited to 8 by SetAuprec, so prec - 4 is at most 4 and the caps 5, 6 and 7 never apply; at precision 4 both 'prec <= 4' and 'prec <= 3' or 'prec < 4' give 0 decimals because prec - 4 is 0"),
    ("cad2d_units_calc.h", 139, None): (EQ, "fmod ignores the sign of its divisor"),
    ("cad2d_units_calc.h", 152, None): (EQ, "the text starts with the degrees, so '360d' can only be found at position 0; rfind with a limit of 1 still finds position 0 and cannot find another"),
    ("cad2d_units_calc.h", 163, None): (OUT, "the boundary value of exactly 1e-9 degrees cannot be produced through the conversion to radians and back; both sides of the tolerance are tested (5e-10 and 2e-9 degrees)"),
    ("cad2d_units_calc.h", 164, None): (OUT, "the boundary value of exactly 1e-9 degrees cannot be produced through the conversion to radians and back; both sides of the tolerance are tested"),
    ("cad2d_units_calc.h", 165, None): (OUT, "the boundary value of exactly 1e-9 degrees cannot be produced through the conversion to radians and back; both sides of the tolerance are tested"),
    ("cad2d_units_calc.h", 166, None): (OUT, "the boundary value of exactly 1e-9 degrees cannot be produced through the conversion to radians and back; both sides of the tolerance are tested"),
    ("cad2d_units_calc.h", 169, None): (EQ, "a bearing of exactly 90 degrees is returned as N by the axis test before this line, so '<' and '<=' agree"),
    ("cad2d_units_calc.h", 170, None): (EQ, "a bearing of exactly 180 degrees is returned as W by the axis test before this line, so '<' and '<=' agree"),
    ("cad2d_units_calc.h", 171, None): (EQ, "a bearing of exactly 270 degrees is returned as S by the axis test before this line, so '<' and '<=' agree"),
}
UB_LINES = {("cad2d_sq19_edit.h", 39), ("cad2d_sq19_edit.h", 40), ("cad2d_sq19_edit.h", 93), ("cad2d_sq19_edit.h", 94), ("cad2d_sq23_mass.h", 51), ("cad2d_sq23_mass.h", 109)}


def main():
    out, missing = [], []
    for spec in sys.argv[1:]:
        name, path = spec.split("=", 1)
        g = json.load(open(path, encoding="utf-8"))
        for s in g["survivors"]:
            base = os.path.basename(s["file"])
            key = (base, s["line"])
            mut = (s.get("mutated") or "").replace(" ", "")
            if key in UB_LINES and ("<4" in mut or "<=3" in mut or "<=n" in mut or "<=g.t.size()" in mut):
                label, reason = UB, "the mutant indexes an array one past its end (%s); the test binary rebuilt with the mutant and -fsanitize=address aborts on the first run of the family" % s.get("mutated", "").strip()[:80]
            else:
                hit = None
                for (f, ln, op), v in R.items():
                    if f == base and ln == s["line"] and (op is None or op == s.get("operator")):
                        hit = v
                if hit is None:
                    missing.append("%s:%s %s %s" % (base, s["line"], s.get("operator"), s.get("mutated", "").strip()[:80]))
                    continue
                label, reason = hit
            out.append({"gate": name, "file": s["file"], "line": s["line"], "operator": s.get("operator"), "mutation": s.get("desc") or s.get("mutated", "").strip()[:100], "label": label, "reason": reason})
    if missing:
        print("UNLABELLED SURVIVORS:\n  " + "\n  ".join(missing))
        sys.exit(1)
    with open(os.path.join(ROOT, "tools", "xo", "family_harness", "census28_survivor_labels.json"), "w", encoding="utf-8", newline="\n") as f:
        json.dump(out, f, indent=1)
        f.write("\n")
    print("labelled %d survivors" % len(out))


main()
