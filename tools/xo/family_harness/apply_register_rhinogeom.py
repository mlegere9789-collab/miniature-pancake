#!/usr/bin/env python3
"""Applies the nine rhinogeom rows to the Register: narrowed statement, acceptance (registered test ids, corpus, tolerance object) and one
'P2 rhinogeom' notes line, plus one open remainder row D8-RHINO-SPLITB-65nn per narrowed row (series 6501+), appended to
parity/register/rhino/SPLIT.jsonl. Writes tools/xo/family_harness/rhinogeom_rows.json for the manifest maker. Only the listed rows are
touched; every other line stays byte for byte. Then run parity/tools/normalize_register.py and validate_register.py --strict."""
import glob
import json
import os
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen_rhinogeom as G  # noqa: E402

TOL = {"class": "TOLERANCE", "threshold": "relative 1e-12 (scaled by max(1, |value|)) on every compared number; counts, indices, flags and chain lists exact"}

ROWS = [
    {"id": "D8-RHINO-ANNOT-0006", "tests": ["extra::FamRhinogeomAnnot0006"], "src": "polygon", "n": lambda: len(G.poly_cases()),
     "statement": "Dimension the area of a closed curve, modelled for a closed planar polygon in space (vertices in order, closing edge implied): the measured area is the length of the vector area of the fan triangles about the first vertex, the same in every plane orientation and for either vertex order, and the centroid is the area-weighted mean of the fan triangle centroids; a vertex farther from the plane than the tolerance, or fewer than three distinct non-collinear vertices, give no value.",
     "clauses": [("c1", "the area and centroid of the table's polygons (rectangle, reversed order, closed with a repeated vertex, right triangle, concave L, far from the origin, tilted planes, small area below 1, skew polygons accepted just above their largest plane distance) are the stated closed-form values"),
                 ("c2", "a polygon with a vertex farther than the tolerance from the plane (just below the largest plane distance), collinear vertices, a closed pair of points, two points or none gives no value")],
     "rest": "the area of curved closed curves, surfaces, meshes and hatches, polygons whose vertices are not coplanar within the model plane definition of the reference application, and the placed dimension object: its text, units, style and association with the measured geometry"},
    {"id": "D8-RHINO-ANNOT-0008", "tests": ["extra::FamRhinogeomAnnot0008"], "src": "length", "n": lambda: len(G.length_cases()),
     "statement": "Dimension the length of a curve, modelled for a curve of degree 1 (a polyline curve): the measured value is the sum of the lengths of its straight pieces between consecutive control points, in 3-D, the same for the reversed curve, unaffected by weights and by repeated points, closed polylines included; a curve of higher degree gets no value from this measure.",
     "clauses": [("c1", "the length of the table's polyline curves (single piece 3-4-5, three pieces in space, closed 6 x 8 rectangle, weighted, reversed, repeated point, far from the origin) is the sum of their piece lengths"),
                 ("c2", "a quadratic or cubic curve gets no value from this measure")],
     "rest": "the length of curved curves of any degree to a stated tolerance, and the placed dimension object: its text, units, style and association with the curve"},
    {"id": "D8-RHINO-ANNOT-0014", "tests": ["extra::FamRhinogeomAnnot0014"], "src": "mesh", "n": lambda: len(G.mesh_cases()),
     "statement": "Dimension the volume of a closed solid, modelled for a mesh of triangles and quads: the signed volume is the sum over faces of the divergence-theorem tetrahedron volumes about the origin (a quad is split along its first diagonal), positive for faces oriented outward, negative when every face is flipped, independent of where the solid sits, and 0 for a mesh without faces.",
     "clauses": [("c1", "the volume of boxes (triangles, quads, mixed, away from the origin, straddling it, half-unit size, and one non-planar quad split along its vertices 0 and 2) and tetrahedra is the stated closed-form value"),
                 ("c2", "flipping every face gives the negative volume, an open mesh gives the sum of its tetrahedra, and a mesh without faces gives 0")],
     "rest": "the volume of curved solids, surfaces, SubD and breps, the unsigned dimension value, mesh coordinates beyond single precision, and the placed dimension object: its text, units, style and association with the solid"},
    {"id": "D8-RHINO-CURVE-0011", "tests": ["extra::FamRhinogeomCurve0011"], "src": "meet", "n": lambda: len(G.meet_cases()),
     "statement": "Extend and trim a set of curves so their ends meet exactly at endpoints, modelled for pairs of straight curves in 3-D: two lines whose infinite lines meet (within a stated tolerance, taking the midpoint of the closest points) both get the end nearer to the common point (the start on a tie) moved onto it, whether that extends or trims the line, and the other end of each line is untouched; parallel lines (relative cross product of the directions at most 1e-12), lines of zero length and lines farther apart than the tolerance do not meet.",
     "clauses": [("c1", "for the table's crossing, T, L, skew-within-tolerance, tie and far-away cases the common point, the moved end of each line and the unchanged other ends are as stated"),
                 ("c2", "parallel, collinear, zero-length, near-parallel below the 1e-12 relative cross product and skew lines beyond the tolerance (just beyond) are refused; a relative cross product of 0.999e-12 is refused and 1.001e-12 meets")],
     "rest": "curves that are not straight (arcs, splines, extension by curve continuation), sets of more than two curves joined in one step, closed and periodic cases, and the choice of which curve of a set is moved"},
    {"id": "D8-RHINO-CURVE-0060", "tests": ["extra::FamRhinogeomCurve0060"], "src": "hyperbola", "n": lambda: len(G.build_tables()) + len(G.HYP_ARCS),
     "statement": "Draw a hyperbola from foci, vertices or coefficient, modelled as: from two foci and one point of the curve, from two vertices and a focus on their line, or from the coefficients A and B of x^2/A - y^2/B = 1 in a stated frame, the centre, transverse and conjugate axes, a and b are determined; an arc of either branch between the parameters -r and r (0 < r <= 50) is built as an exact rational quadratic curve with weights 1, cosh r, 1 whose every point has the difference 2a of the distances to the foci.",
     "clauses": [("c1", "from two foci and a point: centre, axes, a and b are as stated for the table cases; coincident foci, equal distances, a point on the focal axis are refused; a = 0.9996 c is accepted"),
                 ("c2", "from two vertices and a focus: the frame is as stated (either vertex order, either side); a focus off the vertex line by 0.99e-9 of its distance from the centre is accepted and by 1.01e-9 refused; c = 1.0004 a is accepted, and c = a, c = 0.9996 a and inside a vertex are refused; coincident vertices or a hint parallel to the axis are refused"),
                 ("c3", "from the coefficients: a = sqrt(A), b = sqrt(B) and the frame as stated; non-positive coefficients, a zero direction or a parallel hint are refused"),
                 ("c4", "the arc of branch +1 or -1 has degree 2, dimension 3, domain [0, 1], the stated control points and weights, and points equal to the Bernstein evaluation; a branch other than +1 or -1, r <= 0 or r > 50 are refused"),
                 ("c5", "every sampled point of every arc has the difference 2a of the distances to the two foci")],
     "rest": "the interactive input of the command (picking, previews), further input forms, a curve over the whole infinite extent or trimmed to a view, other conic types, and equality of the control net with the reference application's curve"},
    {"id": "D8-RHINO-CURVE-0105", "tests": ["extra::FamRhinogeomCurve0105"], "src": "dp", "n": lambda: len(G.dp_cases()),
     "statement": "Reduce polyline vertices with the Douglas-Peucker algorithm within a tolerance, modelled for planar (x, y) vertex lists and a tolerance of 0 or more: the first and last vertex are always kept; between two kept vertices the vertex farthest from the segment joining them (measured to the nearest point of the segment, ends included; the earlier one on equal distances) is kept when that distance is strictly greater than the tolerance, and the rule is applied to both halves; the result is the list of kept vertex indices in order.",
     "clauses": [("c1", "the kept indices of the table (collinear points, a bump exactly the tolerance high, a hair above and below it, tolerance 0, clamped distances past both ends, a closed list, staircases, zigzag, one and two points) are as stated"),
                 ("c2", "when two vertices are equally far, the earlier is kept first; the three table cases are chosen so that taking the later one would give a different result")],
     "rest": "3-D polylines, polyline curve objects with the delete-input option, closed curves treated as periodic, and the reference application's handling of the tolerance units"},
    {"id": "D8-RHINO-CURVE-0125", "tests": ["extra::FamRhinogeomCurve0125"], "src": "chain", "n": lambda: len(G.chain_cases()),
     "statement": "Select curves or surface edges that touch end to end as a continuous chain, modelled for curves given by their two end points: two curves are linked when an end of one is within a tolerance (inclusive) of an end of the other, a chain is a connected set of linked curves, listed in increasing index and ordered by smallest member; an end touching the interior of another curve does not link.",
     "clauses": [("c1", "the chains of the table (in order, out of order and reversed, separate chains and a loose curve, three curves at one point, a closed loop, a chain joined through a middle member, none, one) are as stated"),
                 ("c2", "ends exactly the tolerance apart link for each of the four end pairings, and ends a hair farther do not")],
     "rest": "curves whose ends meet only after choosing a branch at a junction, the start-picked chain of the command with its tangency options, surface edges, periodic and closed curves treated as one"},
    {"id": "D8-RHINO-CURVE-0133", "tests": ["extra::FamRhinogeomCurve0133", "extra::FamRhinogeomCurve0133Empty"], "src": "greville", "n": lambda: len(G.greville_cases()),
     "statement": "Duplicate curve control or edit points as point objects, modelled for NURBS curves: the control points as points are the Euclidean control points in order (weights ignored); the edit points of a curve whose Greville abscissae lie in its domain (a clamped curve) are the curve evaluated at g_i = (K_i + ... + K_(i+p-1)) / p over the stored knots, for degree p and rational curves too; any abscissa outside the domain, or an empty curve, gives no edit points and an empty list.",
     "clauses": [("c1", "the control points as points of the table's curves (degrees 1 to 3, rational, with interior knots) are the stated points in order"),
                 ("c2", "the edit points of the clamped curves are the stated points at the stated Greville abscissae"),
                 ("c3", "a curve clamped at the start only, one with uniform knots, one whose first or last Greville abscissa is 2e-12 outside the domain, and an empty curve give no edit points and leave the list empty")],
     "rest": "surface control points and mesh vertices as points, periodic curves, the object attributes of the created points (layer, colour), and equality with the reference application's edit points for curves with other parameterizations"},
    {"id": "D8-RHINO-SURF-0035", "tests": ["extra::FamRhinogeomSurf0035"], "src": "project", "n": lambda: len(G.proj_cases()),
     "statement": "Project surface edges onto the construction plane to create planar curves, modelled for NURBS edge curves: orthogonal projection onto the plane through a point with a given normal (any length) moves every control point along the normal onto the plane and keeps degree, weights and knots, so that every point of the new curve is the projection of the point of the original at the same parameter and lies in the plane; a zero normal is refused.",
     "clauses": [("c1", "the projected control points, weights, knots and degree of the table's curves (degree 1, 2 rational, 3, interior knots, on five planes) are as stated"),
                 ("c2", "points of the projected curve equal the projection of the original curve's points at the same parameters and have distance 0 from the plane, including a curve already in the plane"),
                 ("c3", "a zero normal is refused")],
     "rest": "extracting the edges of surfaces and polysurfaces (trimmed edges, seams), the construction plane of a view, and the grouping and layer of the created curves"},
]

SPLIT_BASE = 6501
rows_out = []
for i, r in enumerate(sorted(ROWS, key=lambda r: r["id"])):
    r["split_id"] = "D8-RHINO-SPLITB-%d" % (SPLIT_BASE + i)
    r["test"] = r["tests"][0]
    n = r["n"]()
    r["corpus"] = "%d table cases generated in pure Python by tools/xo/family_harness/gen_rhinogeom.py (%s); groups: %s" % (
        n, r["src"], "; ".join("%s %s" % (c, t) for c, t in r["clauses"]))
    r["tolerance"] = TOL
    rows_out.append({k: v for k, v in r.items() if k != "n"})
rows = {r["id"]: r for r in rows_out}
done, parents = set(), {}
for path in sorted(glob.glob(os.path.join(ROOT, "parity", "register", "**", "*.jsonl"), recursive=True)):
    out, changed = [], False
    with open(path, encoding="utf-8", newline="") as f:
        lines = f.read().split("\n")
    for ln in lines:
        if ln.strip():
            r = json.loads(ln)
            p = rows.get(r.get("id"))
            if p:
                r["statement"] = p["statement"]
                r["acceptance"] = [{"test_id": t, "corpus": p["corpus"], "tolerance": p["tolerance"]} for t in p["tests"]]
                old = (r.get("notes") or "").strip()
                if "P2 rhinogeom" in old:
                    old = old[:old.index("P2 rhinogeom")].strip()
                r["notes"] = (old + " " if old else "") + (
                    "P2 rhinogeom 2026-12-30: statement narrowed to the model the table pins (small closed-form kernel geometry, see the corpus); "
                    "equality with the reference application's command and the unpinned behaviour are kept in the open remainder row %s." % p["split_id"])
                parents[r["id"]] = r
                ln = json.dumps(r, ensure_ascii=False)
                done.add(r["id"])
                changed = True
        out.append(ln)
    if changed:
        with open(path, "w", encoding="utf-8", newline="") as f:
            f.write("\n".join(out))
split_path = os.path.join(ROOT, "parity", "register", "rhino", "SPLIT.jsonl")
lines = [ln for ln in open(split_path, encoding="utf-8").read().split("\n") if ln.strip()]
mine = {p["split_id"] for p in rows.values()}
lines = [ln for ln in lines if json.loads(ln).get("id") not in mine]
for rid, p in sorted(rows.items(), key=lambda kv: kv[1]["split_id"]):
    par = parents[rid]
    new = {"id": p["split_id"], "program": ["rhino"],
           "statement": "The part of %s not covered by its narrowed test: %s; and, for the whole command, equality of its results with the reference application's for the same inputs, and its behaviour in the application (picking, options, previews, undo, the objects it creates with their attributes)." % (rid, p["rest"]),
           "source": par["source"], "tier_now": "None", "target": "Strong", "superiority": par.get("superiority", "Match the reference application's results and exceed them with exact-kernel precision."),
           "acceptance": [{"test_id": "T-" + p["split_id"], "corpus": "to be set by the squad that takes the row; the remainder of %s" % rid,
                           "tolerance": {"class": "BEHAVIOURAL", "threshold": "every clause named in the statement gets a test that fails when that behaviour is removed"}}],
           "budget_ref": None, "factory": par.get("factory", "kernel-geometry"), "domain": "SPLIT", "alias_of": None, "status": "open", "evidence": None,
           "notes": "SPLIT 2026-12-30 by P2 rhinogeom: remainder of %s, whose test pins the narrowed statement; this row keeps the clauses named here, which no test exercises yet." % rid}
    lines.append(json.dumps(new, ensure_ascii=False))
with open(split_path, "w", encoding="utf-8", newline="") as f:
    f.write("\n".join(lines) + "\n")
json.dump(rows_out, open(os.path.join(ROOT, "tools", "xo", "family_harness", "rhinogeom_rows.json"), "w", encoding="utf-8"), indent=1, ensure_ascii=False)
print("split rows written: %d" % len(rows))
print("updated %d rows" % len(done))
missing = set(rows) - done
if missing:
    print("NOT FOUND: %s" % sorted(missing))
    sys.exit(1)
