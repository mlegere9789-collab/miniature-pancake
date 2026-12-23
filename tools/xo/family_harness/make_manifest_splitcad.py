#!/usr/bin/env python3
"""Writes tools/xo/batch_splitcad.json (presubmit manifest) from the clause lists below and copies the final gate JSONs
into parity/qc/w0_p1_splitcad_gate/.  usage: make_manifest_splitcad.py <gate dir holding sel_f3.json rect_f3.json ...>"""
import json
import os
import shutil
import sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
GATE_SRC = {"D8-AUTOCAD-SPLIT-0003": "sel_f5", "D8-AUTOCAD-SPLIT-0026": "rect_f3", "D8-AUTOCAD-SPLIT-0027": "path_f3", "D8-AUTOCAD-SPLIT-0039": "polar_f3",
            "D8-AUTOCAD-SPLIT-0047": "area_f3", "D8-AUTOCAD-SPLIT-0048": "massfull_f3", "D8-AUTOCAD-SPLIT-0045": "offset_f5", "D8-AUTOCAD-SPLIT-0023": "lt_f4"}
TESTS = {"D8-AUTOCAD-SPLIT-0003": "Sq28SplitcadSelectionFenceWindowPolygonCrossingPolygonAndLast", "D8-AUTOCAD-SPLIT-0026": "Sq28SplitcadRectArrayGridBaseSpacingAxisAndEdits",
         "D8-AUTOCAD-SPLIT-0027": "Sq28SplitcadPathArrayStationsOnPolylinesArcsAndCircles", "D8-AUTOCAD-SPLIT-0039": "Sq28SplitcadPolarArrayItemsAngleAndCentre",
         "D8-AUTOCAD-SPLIT-0047": "Sq28SplitcadAreaFiguresOfPolygonsCirclesRegionsAndTotals", "D8-AUTOCAD-SPLIT-0048": "Sq28SplitcadMassPropertiesOfGeneralRegionsAndPrincipalMoments",
         "D8-AUTOCAD-SPLIT-0045": "Sq28SplitcadOffsetOfOpenPolylinesAndTheThroughPointDistance", "D8-AUTOCAD-SPLIT-0023": "Sq28SplitcadLinetypeFactorMultipliesEveryPatternLength"}
SPLITB = {"D8-AUTOCAD-SPLIT-0026": "3601", "D8-AUTOCAD-SPLIT-0027": "3602", "D8-AUTOCAD-SPLIT-0039": "3603", "D8-AUTOCAD-SPLIT-0047": "3604", "D8-AUTOCAD-SPLIT-0048": "3605",
          "D8-AUTOCAD-SPLIT-0045": "3606", "D8-AUTOCAD-SPLIT-0003": "3607", "D8-AUTOCAD-SPLIT-0023": "3608"}
CLAUSES = {
    "D8-AUTOCAD-SPLIT-0026": ["item positions of the grid: any base point, independent signed spacings, any axis angle, no turning of items, no items for fewer than one row or column",
                              "the array object moves each source object to its item without turning it, for an axis at any angle",
                              "associative edits of rows and columns, spacing and base point re-evaluate every item; a request that leaves no items is refused and changes nothing",
                              "an independent array (detached or made with the associativity variable at 0) refuses every edit and keeps its items",
                              "the 3-D array steps levels along the UCS Z axis after rows and columns, ignores the UCS origin and refuses counts below one or an empty selection"],
    "D8-AUTOCAD-SPLIT-0027": ["items at evenly divided stations of polylines, arcs and circles: open spacing length/(count-1), closed length/count, alignment turn, one item, empty requests",
                              "the path curve: lengths, open/closed rules, the point and direction at a distance, clamping beyond the end, refusals",
                              "an associative path array re-evaluates on count and path edits, refuses an edit that leaves no items, and an independent array refuses every edit"],
    "D8-AUTOCAD-SPLIT-0039": ["2-D polar items: step rule with the 1e-9 full-turn tolerance, sense, one item, rotation or translation only, no items for count below one",
                              "the polar array object moves each source object to its item (turned or not), edits the count and refuses edits when independent or empty",
                              "3-D polar array about a vertical or two-point axis: fill angle or angle between items, rows outward, levels along the axis, refusals with a message"],
    "D8-AUTOCAD-SPLIT-0047": ["polygon area, perimeter and centroid in either sense, with the refusals and the 1e-14 doubled-area threshold, leaving the result untouched",
                              "circle area, perimeter and centroid", "region with islands: area less islands, every boundary in the perimeter, weighted centroid, refusals",
                              "running total with add and subtract, negative totals"],
    "D8-AUTOCAD-SPLIT-0048": ["all 17 figures of general planar regions: polygons, arc sides of either sign, circles, islands, either sense, moved and turned",
                              "principal moments: ordered, sum to the polar moment, product Ixc Iyc - Ixyc^2, unchanged by turning", "refusals leave a result that is not ok"],
    "D8-AUTOCAD-SPLIT-0045": ["offset of an open polyline: normal shift, inside trimming with the 1e-9 refusal boundary, outside gap types, straight bends, refusals leaving the result untouched",
                              "distance and side of a through point from the nearest piece, first of equals", "OFFSETDIST default distance versus the through-point distance"],
    "D8-AUTOCAD-SPLIT-0003": ["Window polygon: wholly inside, boundary inclusive, line/circle/point rules, fewer than three points", "Crossing polygon: inside or touching, circle curve rule",
                              "Fence: open polyline contact with lines, points and circle curves, tolerances at the boundary, one-point fence", "Last: newest object, repeat changes nothing, numbering, remove mode, undo",
                              "methods add, remove, end a single-pick selection and undo"],
    "D8-AUTOCAD-SPLIT-0023": ["factor multiplies every pattern length: repeats, closing dash, leftover, joined dashes, dots, tolerance boundaries, refusals",
                              "along a polyline the pattern runs over corners; dashes list ends and corners strictly between; refusals draw nothing"],
}


def main():
    src = sys.argv[1]
    out_dir = os.path.join(ROOT, "parity", "qc", "w0_p1_splitcad_gate")
    os.makedirs(out_dir, exist_ok=True)
    rows = []
    for rid in sorted(GATE_SRC):
        shutil.copyfile(os.path.join(src, GATE_SRC[rid] + ".json"), os.path.join(out_dir, rid + ".json"))
        rows.append({"id": rid, "tests": ["extra::" + TESTS[rid]], "clauses": [{"id": str(i + 1), "text": c} for i, c in enumerate(CLAUSES[rid])],
                     "gate_files": ["parity/qc/w0_p1_splitcad_gate/" + rid + ".json"], "own_mutants": 0, "own_killed": 0, "split_rows": ["D8-AUTOCAD-SPLITB-" + SPLITB[rid]]})
    man = {"batch_id": "p1-splitcad", "branch": "w0-p1-splitcad", "split_rows": ["D8-AUTOCAD-SPLITB-" + v for v in sorted(SPLITB.values())], "legacy": False, "rows": rows}
    with open(os.path.join(ROOT, "tools", "xo", "batch_splitcad.json"), "w") as f:
        json.dump(man, f, indent=1)
        f.write("\n")
    print("wrote manifest with %d rows" % len(rows))


if __name__ == "__main__":
    main()
