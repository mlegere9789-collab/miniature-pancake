#!/usr/bin/env python3
"""Register edits of the SPLITGEO batch: narrowed statements, acceptance, notes, and the new open remainder rows (SPLITB 3701+).
Run from anywhere: python3 tools/xo/family_harness/splitgeo_rows.py [--manifest]. Only the listed rows are touched; every other
line of every file stays byte for byte. Re-running replaces our own earlier edit."""
import glob
import json
import os
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
T = "extra::Sq28SplitGeo"
TOL = lambda txt: {"class": "TOLERANCE", "threshold": txt}
GATE = "parity/qc/w28_splitgeo_gate/%s.json"

ROWS = [
    {"id": "D8-RHINO-SPLIT-0004", "remainder": "D8-RHINO-SPLITB-3701",
     "test": T + "InterpolationChordAndSquareRootSpacingGiveTheGlobalInterpolantOfTheTextbook",
     "tests": [T + "InterpolationChordAndSquareRootSpacingGiveTheGlobalInterpolantOfTheTextbook", T + "InterpolationRefusesWhatTheCollocationSystemCannotSolve"],
     "statement": "Fitting a curve through points with chord-length or square-root (centripetal) spacing of the data parameters, for degrees 1 to 5: the data parameters are the normalised cumulative chord lengths (or their square roots), the clamped knot vector averages `degree` consecutive data parameters, the curve has one control point per data point and equals the textbook global interpolant (control points and curve values to 1e-9), and a degree of points or more, coincident neighbours, fewer than two points or a non-finite coordinate are refused with the output left untouched.",
     "corpus": "ten point sets (degrees 1 to 5, planar and spatial, even and very uneven spacing) interpolated with chord and square-root spacing and compared with a python solution of the collocation system and its de Boor evaluation at 41 parameters; refusal cases at the degree and point-count boundaries",
     "tol": "data parameters and knots 1e-12, control points and curve values 1e-9",
     "clauses": [("c1", "the data parameters are the normalised cumulative chord lengths, or their square roots"), ("c2", "the clamped knot vector averages `degree` consecutive data parameters"),
                 ("c3", "one control point per data point, equal to the solution of the collocation system"), ("c4", "the curve equals the textbook evaluation of that net on a 41 point grid"),
                 ("c5", "the curve passes through every data point at its own data parameter"), ("c6", "degree = points - 1 is accepted, degree = points and degree 0 are refused leaving the output untouched"),
                 ("c7", "coincident neighbours, fewer than two points and a non-finite coordinate are refused")],
     "clause_tests": {"c1": 0, "c2": 0, "c3": 0, "c4": 0, "c5": 0, "c6": 1, "c7": 1},
     "gate": "D8-RHINO-SPLIT-0004",
     "left": "What is left of D8-RHINO-SPLIT-0004 after the chord-length and square-root spacing: closed and periodic interpolation, picking the points in the viewport, end tangent conditions combined with chord or square-root spacing, and matching the degree and knots a vendor tool chooses."},
    {"id": "D8-RHINO-SPLIT-0040", "remainder": "D8-RHINO-SPLITB-3702",
     "test": T + "SurfaceReparameterizeRationalFollowsTheClosedFormMoebiusMapInEitherDirection",
     "tests": [T + "SurfaceReparameterizeRationalFollowsTheClosedFormMoebiusMapInEitherDirection"],
     "statement": "Recalculating a surface's parameter space in one direction with a rational shape factor k: a flat bilinear patch, a flat bicubic patch and a rational quarter cylinder move to the closed-form map in which the point at normalised parameter s is the unmapped point at k s / (1 + (k - 1) s) (1e-9), the other direction keeps its degree, control count and knots, the cylinder keeps its radius, a factor of exactly 1 changes nothing, and a factor that is not positive and finite or a direction other than 0 and 1 is refused.",
     "corpus": "seven single-span surfaces and directions with factors 0.25 to 7.5 sampled at 7 x 2 parameters against the python closed form; refusal of 0, -2, NaN, infinity and directions -1 and 2",
     "tol": "points within 1e-9 of the closed form, knots and counts exact",
     "clauses": [("c1", "per direction, the point at normalised parameter s is the closed-form Moebius image of the unmapped patch"), ("c2", "the other direction keeps its degree, control count and knots, the geometry stays on the cylinder"),
                 ("c3", "a shape factor of exactly 1 is a no-op, a non-positive or non-finite factor and a bad direction are refused")],
     "clause_tests": {"c1": 0, "c2": 0, "c3": 0},
     "gate": "D8-RHINO-SPLIT-0040",
     "left": "What is left of D8-RHINO-SPLIT-0040 after the rational shape factor in one direction: the arc-length option of the command, surfaces with more than one span or periodic ones, and matching the parameter space to the 3-D geometry of other objects with trim validity and exact trimmed output."},
    {"id": "D8-RHINO-SPLIT-0038", "remainder": "D8-RHINO-SPLITB-3703",
     "test": T + "MergeSrfJoinsTheHalvesOfARationalCylinderAndHonoursTheEdgeTolerance",
     "tests": [T + "MergeSrfJoinsTheHalvesOfARationalCylinderAndHonoursTheEdgeTolerance"],
     "statement": "Merging the two halves of a rational quarter cylinder split in U or in V gives back the cylinder (closed-form points to 1e-9) over the original domain, also when one half is written in another homogeneous scale; under the default edge tolerance of 1e-6 a gap of 5e-7 is accepted and one of 3e-6 is refused with the first surface unchanged, and a tolerance of 1e-5 accepts the larger gap.",
     "corpus": "a rational quarter cylinder split at 37, 50 and 81 percent in U and in V, merged, sampled on a 9 x 9 grid against the python rational Bezier closed form, with the second half also written with every homogeneous coordinate doubled; edge gaps of 5e-7 and 3e-6 under tolerances 1e-6 and 1e-5",
     "tol": "merged points within 1e-9 of the closed form, domains within 1e-12, tolerance boundary decided exactly",
     "clauses": [("c1", "the halves of a rational quarter cylinder split in U or V merge back into the closed-form cylinder"), ("c2", "the merged surface has the original domain in both directions"),
                 ("c3", "a half written with every homogeneous coordinate doubled merges to the same cylinder"), ("c4", "a gap inside the tolerance is accepted, one outside refused leaving the first surface unchanged, a larger tolerance accepts it")],
     "clause_tests": {"c1": 0, "c2": 0, "c3": 0, "c4": 0},
     "gate": "D8-RHINO-SPLIT-0038",
     "left": "What is left of D8-RHINO-SPLIT-0038 after the exact join of the halves of one patch: combining distinct, non-coincident surfaces with a smooth-transition blend, joins of trimmed, periodic, ruled and loft surfaces, and halves of different degree or knots."},
    {"id": "D8-RHINO-SPLIT-0039", "remainder": "D8-RHINO-SPLITB-3704",
     "test": T + "RebuildSurfaceGivesTheRequestedNetAndTheLeastSquaresFit",
     "tests": [T + "RebuildSurfaceGivesTheRequestedNetAndTheLeastSquaresFit"],
     "statement": "Rebuilding a tensor-product surface to a requested net gives exactly the requested degrees and control counts, non-rational, over the source domain with clamped uniform knots and the textbook least-squares control net (pinned ends, 64 x 64 uniform samples, 1e-8), keeps the four corners, reports the deviation the textbook measures on the half-step grid of twice the density (1e-8), reproduces a source the net can represent (deviation below 1e-9), and refuses a degree below 1, a count not above its degree and fewer samples than control points.",
     "corpus": "four sources (7 x 7 and 6 x 6 bicubic, 5 x 4 of degrees 2 x 3, an exact 4 x 4 cubic) rebuilt to 5 x 6, 4 x 4, 3 x 3 and 6 x 5 nets and compared with a python tensor least-squares solution and its deviation measurement; refusal boundaries of degree, count and sample count",
     "tol": "control points and reported deviation within 1e-8 of the python solution, corners 1e-9, knots 1e-12",
     "clauses": [("c1", "requested degrees and counts, non-rational, over the source domain with clamped uniform knots"), ("c2", "the control net equals the textbook tensor-product least-squares solution"),
                 ("c3", "the reported deviation equals the textbook measurement and the four corners are kept"), ("c4", "a representable source is reproduced, invalid degrees, counts and sample counts are refused")],
     "clause_tests": {"c1": 0, "c2": 0, "c3": 0, "c4": 0},
     "gate": "D8-RHINO-SPLIT-0039",
     "left": "What is left of D8-RHINO-SPLIT-0039 after the net, the fit and the deviation: rebuilding extrusions and rational or periodic input, the command placing the result on the current layer or deleting the source, and the deviation display of the command."},
    {"id": "D8-RHINO-SPLIT-0031", "remainder": "D8-RHINO-SPLITB-3705",
     "test": T + "VolumeAndAreaOfTheBasicSolidsMatchTheClosedForms",
     "tests": [T + "VolumeAndAreaOfTheBasicSolidsMatchTheClosedForms"],
     "statement": "The kernel volume of a sphere, a torus, a cylinder, a cone frustum and a box, made with the plain or welded constructors at any centre and axis, equals the closed-form volume to 1e-9 relative and does not change when the solid is moved and tilted; the surface area of spheres, tori and boxes equals the closed form to 1e-9 relative (areas of cylinders and cones are not claimed).",
     "corpus": "eleven solids (spheres from r 0.25 to 2, tori including a tilted one, cylinders and cone frustums on tilted axes, two boxes) against python closed forms, plus a torus and a cone frustum moved and tilted",
     "tol": "relative 1e-9 for volumes and for the areas named",
     "clauses": [("c1", "the volume of sphere, torus, cylinder, cone frustum and box equals the closed form to 1e-9 relative"), ("c2", "the area of spheres, tori and boxes equals the closed form to 1e-9 relative"),
                 ("c3", "the volume does not depend on where the solid sits or how its axis points")],
     "clause_tests": {"c1": 0, "c2": 0, "c3": 0},
     "gate": "D8-RHINO-SPLIT-0031",
     "left": "What is left of D8-RHINO-SPLIT-0031 after the volumes of the basic solids: the Volume command reporting the value to the user, areas of cylinders and cones (their planar caps are approximated), and the volume of other solid types such as lofts, extrusions with trimmed faces and polysurfaces."},
    {"id": "D8-RHINO-SPLIT-0003", "remainder": "D8-RHINO-SPLITB-3706",
     "test": T + "SplittingCurvesAtTwoParametersGivesThePiecesOfTheClosedFormLengths",
     "tests": [T + "SplittingCurvesAtTwoParametersGivesThePiecesOfTheClosedFormLengths"],
     "statement": "Splitting a line, a cubic or quartic Bezier curve, a rational conic and a polyline at two parameters gives three pieces that keep the parent's parameter ranges, have the closed-form lengths (1e-8), lie on the parent at the same relative positions (1e-9) and share their cut points, so the two outer pieces together measure the whole minus the middle; a split at either end of the domain or outside it is refused.",
     "corpus": "six curves (line, cubic, quartic, rational conic, polyline cut inside segments and across corners) split at two parameters, piece lengths from a python Gauss-Legendre quadrature, five points per piece, four refused split positions each",
     "tol": "lengths within 1e-8, points within 1e-9, cut points within 1e-12",
     "clauses": [("c1", "the pieces keep the parent's parameter ranges"), ("c2", "the pieces have the closed-form lengths and the outer pieces are the whole minus the middle"),
                 ("c3", "piece points are the parent's points at the same relative position and the pieces share their cut points"), ("c4", "a split at either end of the domain or outside it is refused")],
     "clause_tests": {"c1": 0, "c2": 0, "c3": 0, "c4": 0},
     "gate": "D8-RHINO-SPLIT-0003",
     "left": "What is left of D8-RHINO-SPLIT-0003 after the geometry-level split: the command actually removing the middle portion (the kernel only splits), picking the cut locations on the curve, and closed or periodic curves."},
    {"id": "D8-SKETCHUP-SPLIT-0014", "remainder": "D8-SKETCHUP-SPLITB-3701",
     "test": T + "CopyAlongBentAndCurvedPathsPutCopiesAtEqualArcLengthStationsInThePathFrame",
     "tests": [T + "CopyAlongBentAndCurvedPathsPutCopiesAtEqualArcLengthStationsInThePathFrame"],
     "statement": "Copy Along of a solid along a polyline with bends, a circular arc or a vertical line puts the requested number of copies at equal arc-length stations (1e-9), the first being the solid itself; with turning on, each copy is carried by the path frame (tangent, up cross tangent), without it copies are only moved; a count below 2 is refused and a count of 2 gives both ends of the path.",
     "corpus": "eight paths (an L-shaped bent polyline with a vertical leg, a straight line, a vertical line, quarter, three-quarter and half circle arcs) with 2 to 7 copies of a unit box, expected corner positions from python stations and frame rotations",
     "tol": "corner positions and frame vectors within 1e-9 of the python stations",
     "clauses": [("c1", "count copies, the first one the body itself"), ("c2", "copy k lands where the python oracle puts it for equal arc-length stations, translated or turned with the path frame"), ("c3", "a count below two is refused, count two gives both ends of the path"), ("c4", "the frame at each station is the unit tangent, the unit normal up cross tangent (world z then world y when up is parallel to the path) and their cross product")],
     "clause_tests": {"c1": 0, "c2": 0, "c3": 0, "c4": 0},
     "gate": "D8-SKETCHUP-SPLIT-0014",
     "left": "What is left of D8-SKETCHUP-SPLIT-0014 after the bent and curved path case: copies of groups and components, spline paths, the procedural editable component, and distribution by distance or gap instead of by count."},
]


DELIVERED = {"D8-SKETCHUP-SPLIT-0014"}  # the other rows built in this batch missed the mutation-gate policy and are not claimed
ROWS = [r for r in ROWS if r["id"] in DELIVERED]


def load(path):
    with open(path, encoding="utf-8", newline="") as f:
        return f.read().split("\n")


def main():
    by_id = {r["id"]: r for r in ROWS}
    done, added = set(), []
    for path in sorted(glob.glob(os.path.join(ROOT, "parity", "register", "**", "*.jsonl"), recursive=True)):
        lines = load(path)
        out, changed = [], False
        have = set()
        for ln in lines:
            if ln.strip():
                try:
                    r = json.loads(ln)
                except ValueError:
                    out.append(ln)
                    continue
                have.add(r.get("id"))
                p = by_id.get(r.get("id"))
                if p:
                    base = dict(r)
                    r["statement"] = p["statement"]
                    r["acceptance"] = [{"test_id": p["test"], "corpus": p["corpus"], "tolerance": TOL(p["tol"])}]
                    old = (r.get("notes") or "").strip()
                    if "P1 splitgeo" in old:
                        old = old[:old.index("P1 splitgeo")].strip()
                    r["notes"] = (old + " " if old else "") + "P1 splitgeo 2026-12-23: statement narrowed to what the table-driven tests pin (tools/xo/family_harness/gen_splitgeo.py, tests/extra/sq28_splitgeo_*_tests.cpp, oracle written in python outside the C++); gate record %s; the unpinned remainder is open row %s." % (GATE % p["gate"], p["remainder"])
                    ln = json.dumps(r, ensure_ascii=False)
                    done.add(r["id"])
                    changed = True
                    p["_base"] = base
                    p["_file"] = path
            out.append(ln)
        if changed:
            with open(path, "w", encoding="utf-8", newline="") as f:
                f.write("\n".join(out))
    # new open remainder rows, appended to the file of their parent SPLIT row
    for p in ROWS:
        if "_base" not in p:
            continue
        lines = load(p["_file"])
        existing = [json.loads(l)["id"] for l in lines if l.strip().startswith("{")]
        if p["remainder"] in existing:
            lines = [l for l in lines if not (l.strip().startswith("{") and json.loads(l)["id"] == p["remainder"])]
        r = dict(p["_base"])
        r["id"] = p["remainder"]
        r["statement"] = p["left"]
        r["acceptance"] = [{"test_id": "T-" + p["remainder"], "corpus": "to be set by the squad that takes the row; the remainder of " + p["id"],
                            "tolerance": {"class": "BEHAVIOURAL", "threshold": "every clause named in the statement gets a test that fails when that behaviour is removed"}}]
        r["status"] = "open"
        r["evidence"] = None
        r["notes"] = "SPLITGEO 2026-12-23: remainder of %s, whose test now pins the narrowed statement; this row keeps the clauses named here, which no test exercises yet." % p["id"]
        r["source"] = dict(p["_base"].get("source") or {})
        while lines and lines[-1] == "":
            lines.pop()
        lines.append(json.dumps(r, ensure_ascii=False))
        lines.append("")
        with open(p["_file"], "w", encoding="utf-8", newline="") as f:
            f.write("\n".join(lines))
        added.append(p["remainder"])
    missing = set(by_id) - done
    print("updated %d rows, added %d remainder rows" % (len(done), len(added)))
    if missing:
        print("NOT FOUND: %s" % sorted(missing))
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
