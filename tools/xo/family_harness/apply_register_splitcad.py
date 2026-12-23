#!/usr/bin/env python3
"""Applies the SPLITCAD batch to the Register: narrows eight SPLIT rows of the cad-2d family to what the tests pin, sets their
acceptance, adds one notes line each and creates the remainder rows D8-AUTOCAD-SPLITB-3601..3608 (open, uncredited).
Idempotent: run it again and nothing changes.  Python 3.9, standard library only."""
import json
import os
import sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
FILE = os.path.join(ROOT, "parity", "register", "autocad", "SPLIT.jsonl")
NOTE_DATE = "P1 splitcad 2026-12-23"

TOL = "TOLERANCE"
ROWS = [
    {
        "id": "D8-AUTOCAD-SPLIT-0026", "remainder": "D8-AUTOCAD-SPLITB-3601",
        "test": "extra::Sq28SplitcadRectArrayGridBaseSpacingAxisAndEdits",
        "statement": "The grid of a rectangular array in the kernel, in 2-D and in 3-D: item (row r, column k) lies at the base point plus k times the column distance along the array axis plus r times the row distance along the axis turned a quarter turn, with independent signed spacings, any base point and axis angle, no turning of the items and no items for fewer than one row or column; an associative array re-evaluates every item when its rows and columns, its spacing or its base point change (a request that would leave no items is refused and changes nothing), while an independent array refuses every edit and keeps its items; the 3-D array adds levels stepped along the UCS Z axis, so the elevation rises by the level distance from level to level.",
        "corpus": "sq28_splitcad_arrays_tests.cpp with data/sq28_splitcad_data.h (gen_splitcad.py): 16 grids (base points, separate and negative spacings, axis angles 0 to 405 degrees, empty requests), a hand-worked 6-item array edited through rows, columns, spacing and base point then detached, and 9 3-D arrays with levels, turned and permuted UCS axes and empty requests",
        "tolerance": {"class": TOL, "threshold": "item positions within 1e-12 of the closed-form positions; hand-worked object points within 1e-9"},
        "remainder_text": "Everything in the statement of D8-AUTOCAD-SPLIT-0026 that its tests leave unpinned: spacing and counts given as expressions, editing the array through its grips or a dialog, the prompt flow of the command, a base point picked in the drawing, the item limit when levels are included, and rectangular arrays of objects other than the point lists the kernel moves.",
        "note": "narrowed to the kernel grid (RectItems, ArrayObject edits, ArrayRect3d levels); expressions, grips, prompts and picked base points are in D8-AUTOCAD-SPLITB-3601.",
    },
    {
        "id": "D8-AUTOCAD-SPLIT-0027", "remainder": "D8-AUTOCAD-SPLITB-3602",
        "test": "extra::Sq28SplitcadPathArrayStationsOnPolylinesArcsAndCircles",
        "statement": "Path arrays by division in the kernel: a given number of items is placed at evenly divided arc-length stations of a polyline (open or closed), an arc or a circle, the first at the start, the last at the end on an open path (spacing length over count less one) and evenly all round on a closed path (length over count); an aligned item turns by the change of direction of the path since its start, taking the direction of the piece that ends at a station on a corner, otherwise it is only moved; one item stays at the start; no items for a count below one or a path without length, radius or positive sweep; a path of two points is open even when flagged closed and a sweep of 360 degrees or more is closed; an associative path array re-evaluates when its count or its path changes, refuses an edit that leaves no items, and an independent array refuses every edit.",
        "corpus": "sq28_splitcad_arrays_tests.cpp with data/sq28_splitcad_data.h (gen_splitcad.py): 17 polyline cases (open L, closed square, 3-4-5 pieces, one point, no length, count 0 and negative) and 13 arc and circle cases, computed in exact rational arc length for polylines and from the angle for arcs, plus a hand-worked edit sequence",
        "tolerance": {"class": TOL, "threshold": "positions and turn angles within 1e-9 of the closed-form stations"},
        "remainder_text": "Everything in the statement of D8-AUTOCAD-SPLIT-0027 that its tests leave unpinned: path arrays with items spaced by a measured distance instead of a count, rows and levels of a path array, the Z-direction and base point options, the tangent-direction option, paths that are ellipses, helixes or splines, and the prompt flow of the command.",
        "note": "narrowed to division stations on polylines, arcs and circles (PathItemsDivide, PathCurve, path-array edits); measured spacing, rows and levels and other path curves are in D8-AUTOCAD-SPLITB-3602.",
    },
    {
        "id": "D8-AUTOCAD-SPLIT-0039", "remainder": "D8-AUTOCAD-SPLITB-3603",
        "test": "extra::Sq28SplitcadPolarArrayItemsAngleAndCentre",
        "statement": "Polar arrays in the kernel by number of items, fill angle and centre: in 2-D the items are spread about the centre over the fill angle (a full turn within 1e-9 spreads them evenly with no item at the end, any other angle puts the first and last items at its two ends, a negative angle runs clockwise, one item stays on the base point), turning with the array or only moved, with no items for a count below one, and as an array object with an associative count edit; in 3-D the items are placed about a vertical axis through the centre or a two-point axis, by fill angle or angle between items, with rows outward from the axis and levels along it, and refused with a message for a count, row or level number below one, coincident axis points, a zero step or rows with the original on the axis.",
        "corpus": "sq28_splitcad_arrays_tests.cpp with data/sq28_splitcad_data.h (gen_splitcad.py): 17 two-dimensional polar cases (full turns, partial fills, clockwise, the 1e-9 full-turn boundary, empty requests), 18 three-dimensional cases (Rodrigues rotation about vertical and oblique axes, rows, levels, refusals) and a hand-worked array object",
        "tolerance": {"class": TOL, "threshold": "positions and turn angles within 1e-9 of the closed-form rotations"},
        "remainder_text": "Everything in the statement of D8-AUTOCAD-SPLIT-0039 that its tests leave unpinned: the order of the rows, columns and spacing prompts of the ARRAY command, the prompts of its polar option, the item limit being only a default, the command leaving out path arrays and levels, and picking the centre in the drawing.",
        "note": "narrowed to polar item placement (PolarItems, polar array object, PolarArray); command prompts, the item limit default and the exclusions are in D8-AUTOCAD-SPLITB-3603.",
    },
    {
        "id": "D8-AUTOCAD-SPLIT-0047", "remainder": "D8-AUTOCAD-SPLITB-3604",
        "test": "extra::Sq28SplitcadAreaFiguresOfPolygonsCirclesRegionsAndTotals",
        "statement": "The figures behind the area command in the kernel: a polygon of three or more corner points in either sense has the shoelace area, a perimeter that includes the closing side and the area centroid (nothing for fewer than three points, collinear points or a doubled area under 1e-14, leaving the result untouched); a circle has area pi r squared, perimeter 2 pi r and its centre as centroid; a region is its outer loop less its islands, with every boundary counted in the perimeter and an area-weighted centroid, refused when an island is not a polygon or leaves no area; the running total adds and subtracts figures in turn and can go negative.",
        "corpus": "sq28_splitcad_measure_tests.cpp with data/sq28_splitcad_data.h (gen_splitcad.py): 19 polygon and region cases computed in exact rational arithmetic (triangle, L, far-away rectangle, concave arrow, repeated vertex, one and two holes, refusals and the 1e-14 boundary), 4 circles and 4 running totals",
        "tolerance": {"class": TOL, "threshold": "area, perimeter and centroid within a relative 1e-12 of the exact values"},
        "remainder_text": "Everything in the statement of D8-AUTOCAD-SPLIT-0047 that its tests leave unpinned: entering the area by picking points on screen, the add and subtract mode prompts and the object option, the printed report with the perimeter, and the area of other objects such as arcs, ellipses, splines and polylines with arc sides.",
        "note": "narrowed to the kernel figures (PolygonMeasure, CircleMeasure, RegionMeasure, AreaTotal); picking, prompts, report text and curved objects other than circles are in D8-AUTOCAD-SPLITB-3604.",
    },
    {
        "id": "D8-AUTOCAD-SPLIT-0048", "remainder": "D8-AUTOCAD-SPLITB-3605",
        "test": "extra::Sq28SplitcadMassPropertiesOfGeneralRegionsAndPrincipalMoments",
        "statement": "Mass properties of planar regions in the kernel for loops that are not an upright rectangle: triangles, an L, a rectangle turned by 30 degrees and moved far away, a concave arrow, loops in either sense, loops with arc sides of either bulge sign (minor and major arcs, circles, a semicircle, a quarter disc) and regions with one or two islands, each giving the area, perimeter with arc lengths, centroid, second moments and product about the origin and about the centroid, radii of gyration, polar moment and the principal moments (their sum is the polar moment and they are ordered); no region for missing, coincident or collinear vertices, a non-finite coordinate or bulge, an island with no area or one as large as or larger than the outer loop, and a zero-length side with a bulge adds nothing.",
        "corpus": "sq28_splitcad_measure_tests.cpp with data/sq28_splitcad_data.h (gen_splitcad.py): 18 regions with every figure from exact rational vertex sums for polygons and a 4000-interval Simpson integration of Green's theorem for arc sides, itself checked in the generator against the circle, semicircle and triangle closed forms; 13 refusals",
        "tolerance": {"class": TOL, "threshold": "each of 17 figures within a relative 1e-9 (1e-10 for polygons) of the oracle value"},
        "remainder_text": "Everything in the statement of D8-AUTOCAD-SPLIT-0048 that its tests leave unpinned: the directions of the principal axes, volumes and mass properties of 3-D solids, regions made from splines or ellipses, the printed report and writing it to a file, and the table of quadrature nodes and weights behind the arc integrals (its construction is checked only through the figures it produces).",
        "note": "narrowed to planar loops and regions with the principal moments (RegionMassProperties); principal axes, solids, curved objects other than arc sides and the report are in D8-AUTOCAD-SPLITB-3605.",
    },
    {
        "id": "D8-AUTOCAD-SPLIT-0045", "remainder": "D8-AUTOCAD-SPLITB-3606",
        "test": "extra::Sq28SplitcadOffsetOfOpenPolylinesAndTheThroughPointDistance",
        "statement": "Offset of an open polyline in the kernel: every piece moves by the distance along its unit normal to the left or right of its direction; on the inside of a turn the offset pieces are cut at their crossing and the offset is refused when that crossing lies beyond an offset piece by more than 1e-9 (the distance is too large for the corner); on the outside the gap is closed by extending the pieces to their crossing, by an arc about the corner with bulge tan of a quarter of the turn (negative for a right turn), or by a chamfer; a bend under 1e-12 is straight; a reversal, a zero-length piece, fewer than two points, a negative distance, a side other than plus or minus one and an unknown gap type are refused leaving the result untouched; the distance and side of a through point come from the nearest piece (the first of equals), and the default distance is the offset-distance variable when it is zero or more, otherwise the through-point distance.",
        "corpus": "sq28_splitcad_offset_tests.cpp with data/sq28_splitcad_data.h (gen_splitcad.py): 32 offset cases (left and right turns, S shape, three gap types, the 1e-9 boundary, refusals), 10 nearest-piece cases and hand-worked offsets of an L",
        "tolerance": {"class": TOL, "threshold": "vertex coordinates and bulges within 1e-9 of the offset-line crossing solution; through-point distance within 1e-12"},
        "remainder_text": "Everything in the statement of D8-AUTOCAD-SPLIT-0045 that its tests leave unpinned: offsetting closed polylines, arcs, ellipses and splines, automatically trimming curves when the distance is too large for a corner (the open-polyline offset here is refused instead), the erase and layer options, picking the side and the through point on screen, the multiple option and the prompt flow.",
        "note": "narrowed to the open-polyline offset geometry and the through-point distance (OffsetOpenPolyline, NearestSegmentOffset, ResolveOffsetDistance); other curves and automatic trimming are in D8-AUTOCAD-SPLITB-3606.",
    },
    {
        "id": "D8-AUTOCAD-SPLIT-0003", "remainder": "D8-AUTOCAD-SPLITB-3607",
        "test": "extra::Sq28SplitcadSelectionFenceWindowPolygonCrossingPolygonAndLast",
        "statement": "The Fence, Window polygon, Crossing polygon and Last selection methods in the kernel: a Window polygon takes the objects wholly inside a closed polygon (the boundary counts as inside; a line when no part of it leaves the polygon, a circle when its whole disc fits, a point when inside), a Crossing polygon takes those inside or touching the polygon (a circle when its curve meets the polygon), a Fence takes the lines, points and circle curves met by an open polyline (its closing side is not part of it, a one-point fence takes a point at exactly that place), a polygon that crosses itself is taken by the even-odd rule, a polygon of fewer than three points selects nothing, Last adds the newest object alone and changes nothing when asked twice, and every method adds to the set, takes objects out in remove mode, ends a single-pick selection and can be undone.",
        "corpus": "sq28_splitcad_select_tests.cpp with data/sq28_splitcad_data.h (gen_splitcad.py): a fixed scene of 15 lines, circles and points with 20 hand-chosen and 60 seeded queries (convex and concave polygons, tangent and collinear contacts, fences), decided by exact rational geometry, plus hand-worked Last, remove, single and undo sequences",
        "tolerance": {"class": "EXACT", "threshold": "the selected object number lists equal the oracle lists exactly"},
        "remainder_text": "Everything in the statement of D8-AUTOCAD-SPLIT-0003 that its tests leave unpinned: the prompt option letters of each selection method, reusing a set through the Previous method after a Last, picking the first points of a polygon or fence on screen, and showing the rubber band of the method.",
        "note": "narrowed to Fence, Window polygon, Crossing polygon and Last (SelectionSession); the prompt letters, Previous reuse after Last and on-screen picking are in D8-AUTOCAD-SPLITB-3607.",
    },
    {
        "id": "D8-AUTOCAD-SPLIT-0023", "remainder": "D8-AUTOCAD-SPLITB-3608",
        "test": "extra::Sq28SplitcadLinetypeFactorMultipliesEveryPatternLength",
        "statement": "The linetype scale factor in the kernel layout of a pattern along a straight line: the factor multiplies every dash, space and dot spacing, a repeat is the factor times the sum of the absolute lengths, whole repeats are laid while a repeat and a closing dash still fit, the closing dash ends flush with the line, a leftover widens the last space, touching dashes join and dots stay single points, so a smaller factor gives more repeats per unit length and a larger one fewer (dash 4, space 2 on a line of 20 has 3, 7 and 13 dashes at factors 1, 0.5 and 0.25); a factor that is zero, negative or not finite, a length or pattern value that is not finite, a zero length, an empty pattern, a first element that is not a dash and a pattern with no space are refused with a message; the laying of the pattern along a polyline is not part of this statement.",
        "corpus": "sq28_splitcad_linetype_tests.cpp with data/sq28_splitcad_data.h (gen_splitcad.py): 21 layouts in exact rational arithmetic (factors 0.125 to 4, dots, joined dashes, short lines, refusals) (7 polyline layouts are kept as an unclaimed regression check)",
        "tolerance": {"class": TOL, "threshold": "dash and dot positions within 1e-12 of the exact rational layout"},
        "remainder_text": "Everything in the statement of D8-AUTOCAD-SPLIT-0023 that its tests leave unpinned: laying the pattern along a polyline (dashes running over corners, the corners each dash lists), the regeneration of the drawing after the factor changes, the default of 1 in a new drawing's header, and how the factor combines with the per-object factor and with paper-space viewports.",
        "note": "narrowed to the layout arithmetic of the factor (LayoutLinetype); polylines, regeneration, the header default and the per-object and viewport factors are in D8-AUTOCAD-SPLITB-3608.",
    },
]


def main():
    with open(FILE, encoding="utf-8") as f:
        lines = [l.rstrip("\n") for l in f]
    rows = [json.loads(l) if l.strip() else None for l in lines]
    by_id = {r["id"]: i for i, r in enumerate(rows) if r}
    dump = lambda d: json.dumps(d, ensure_ascii=False)
    changed = 0
    for spec in ROWS:
        i = by_id[spec["id"]]
        r = rows[i]
        r["statement"] = spec["statement"]
        r["acceptance"] = [{"test_id": spec["test"], "corpus": spec["corpus"], "tolerance": spec["tolerance"]}]
        note = r.get("notes", "")
        base_note = note.split(NOTE_DATE)[0].rstrip()
        r["notes"] = (base_note + " " if base_note else "") + NOTE_DATE + ": " + spec["note"]
        parent_stmt = lines[i]
        rem_id = spec["remainder"]
        rem = {
            "id": rem_id, "program": r["program"], "statement": spec["remainder_text"], "source": r["source"], "tier_now": r["tier_now"], "target": r["target"],
            "superiority": r["superiority"],
            "acceptance": [{"test_id": "T-" + rem_id, "corpus": "to be set by the squad from the parent row statement and notes",
                            "tolerance": {"class": "BEHAVIOURAL", "threshold": "every clause named in the statement gets a test that fails when that behaviour is removed"}}],
            "budget_ref": None, "factory": r["factory"], "domain": "SPLIT", "alias_of": None, "status": "open", "evidence": None,
            "notes": "SPLIT 2026-12-23 by P1 splitcad: parent " + spec["id"] + " is narrowed to the behaviour its test pins; the remainder named here is open.",
        }
        if rem_id in by_id:
            rows[by_id[rem_id]] = rem
        else:
            rows.append(rem)
            by_id[rem_id] = len(rows) - 1
            lines.append("")
        changed += 1
    out = [dump(r) if r else "" for r in rows]
    with open(FILE, "w", encoding="utf-8") as f:
        f.write("\n".join(out) + "\n")
    print("applied %d rows to %s" % (changed, FILE))


if __name__ == "__main__":
    main()
