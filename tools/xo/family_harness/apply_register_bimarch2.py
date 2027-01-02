#!/usr/bin/env python3
"""Applies the bimarch2 rows to the Register: narrowed statement, acceptance (registered test id, corpus, tolerance), one 'P2 bimarch2' notes line and one
open remainder row per narrowed row (D8-ARCHICAD-SPLITB-5901.., D8-REVIT-SPLITB-5901) appended to the SPLIT.jsonl of the program.  Idempotent.
Also writes tools/xo/family_harness/bimarch2_rows.json (consumed by make_manifest_bimarch2.py).  Then run normalize_register.py and
validate_register.py --strict."""
import glob
import json
import os

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
T = "tests/extra/fam_bimarch2_tests.cpp"
NOTE = "P2 bimarch2 2026-12-30: table-driven test (" + T + ", tables from tools/xo/family_harness/gen_bimarch2.py); statement narrowed to the model the table pins; "
COUNTS = json.load(open(os.path.join(ROOT, "tools", "xo", "family_harness", "bimarch2_counts.json")))
TOL = {"class": "NUMERIC", "threshold": "relative 1e-12 of the expected value with an absolute floor of 1e-12 on every value; flags and counts are compared as numbers at the same tolerance"}


def corpus(table, what):
    return "%d cases in data/fam_bimarch2_data.h (%s): %s" % (COUNTS[table], table, what)


A = "D8-ARCHICAD-"
ROWS = [
    {"id": A + "TOOLBOX-0100", "test": "extra::BimArch2WallLinks", "prog": "archicad",
     "statement": "A wall's bottom is the home story elevation plus a bottom offset; its top is either the elevation of a linked story plus a top offset or the bottom plus a fixed height, and the height is top minus bottom, so raising the linked story by d grows a story-linked wall by d and leaves a fixed-height wall unchanged; a top that is not above the bottom, or a fixed height that is not positive, is refused.",
     "corpus": corpus("WallLinkCases", "story-linked walls (including the next story raised by 0.5), fixed-height walls, bottom and top offsets, negative home elevation and the refusals: equal and lower top, zero and negative fixed height"),
     "notes": "which story a link names, relinking when stories are added or removed and the settings controls stay outside the claim.",
     "clauses": [("c1", "a story-linked wall runs from home elevation plus bottom offset to linked story elevation plus top offset"),
                 ("c2", "a fixed-height wall runs from its bottom to bottom plus the fixed height whatever the linked story"),
                 ("c3", "a top not above the bottom and a fixed height that is not positive are refused")],
     "rem": "choosing the linked story by its count from the home story, editing the story list and relinking when stories are inserted or deleted, and the wall tool settings controls"},
    {"id": A + "TOOLBOX-0054", "test": "extra::BimArch2OpeningPlacement", "prog": "archicad",
     "statement": "In a straight wall of given length, thickness and thickness of the skins outside its core, an opening has its vertical extent from a sill or a header height measured upwards from the wall base, downwards from the wall top or upwards from a story elevation (the opening height gives the other edge), its plan extent from a jamb anchor (left jamb, centre or right jamb) at a station along the wall, and its frame plane at the reveal depth from the outside face or from the outside face of the core; an opening whose sill is below the base, whose header is above the top, whose jambs leave the wall or whose reveal passes the wall thickness is refused, and values exactly on those limits are accepted.",
     "corpus": corpus("OpeningCases", "sill and header heights from base, top and a story (above and below the wall), the three jamb anchors, reveals from face and core, values exactly on and just beyond every limit, and non-positive sizes"),
     "notes": "the opening direction, anchoring on curved or slanted walls and library door and window parts stay outside the claim.",
     "clauses": [("c1", "sill or header height measured from the wall base gives the vertical extent"),
                 ("c2", "a height measured from the wall top runs downwards"),
                 ("c3", "a height measured from a story elevation is relative to that elevation"),
                 ("c4", "the jamb anchor gives the plan extent and the reveal depth the frame plane from the face or the core"),
                 ("c5", "sill below base, header above top, jambs outside the wall, reveal beyond the thickness and non-positive sizes are refused, values on the limit accepted")],
     "rem": "the opening direction and flipping, anchoring on curved and slanted walls, door and window library parts and their parameters, and the sill and header dialog"},
    {"id": A + "TOOLBOX-0015", "test": "extra::BimArch2ColumnVeneer", "prog": "archicad",
     "statement": "A rectangular column with a core and a uniform veneer has outer width and depth equal to the core size plus twice the veneer, the core, veneer and gross cross-section areas, and the core and veneer volumes for a height, so quantities split into core and veneer; the column centre follows from one of nine reference points on the outer rectangle (three columns by three rows) placed at a given position with the axes turned counter-clockwise by a rotation about that point; a core size or height that is not positive, a negative veneer and a reference point outside the three by three grid are refused.",
     "corpus": corpus("ColumnVeneerCases", "veneer sizes including none, rectangular cores and refusals") + "; " + corpus("ColumnCentreCases", "all nine reference points at 0, 30 and 90 degrees for each of two outer sizes (the full 9 x 3 x 2 grid of 54 cases), six points at -45 degrees for each size, and the out-of-range refusals"),
     "notes": "the veneer role (core, finish, other) as a classification, circular and complex-profile columns and veneer on selected sides stay outside the claim.",
     "clauses": [("c1", "outer size, areas and volumes split into core and veneer from core size, veneer and height"),
                 ("c2", "a core size or height that is not positive and a negative veneer are refused"),
                 ("c3", "the centre follows from the reference point, its position and the axis rotation"),
                 ("c4", "a reference point outside the three by three grid and a non-positive outer size are refused")],
     "rem": "the veneer role set to core, finish or other and its use in schedules, circular columns and complex profiles, veneer on only some sides, and the reference axis controls in the column settings"},
    {"id": A + "TOOLBOX-0012", "test": "extra::BimArch2WallReferenceLine", "prog": "archicad",
     "statement": "For a straight wall made of skins listed from the outside face with an optional core range of skins (a wall without core marks counts as all core), a reference line on the outside face, the centre, the inside face, the outside face of the core, the core centre or the inside face of the core with a signed offset along the normal towards the inside puts the outside face at the offset minus the line's distance from the outside face, the inside face one thickness further and the core faces at their depths below the outside face, so the body moves by the offset while the line stays; a core line without a core mark, a core range that is not ascending or leaves the skins and a skin that is not positive are refused.",
     "corpus": corpus("WallRefCases", "single-skin and composite walls with every reference position, positive and negative offsets, one and two skin cores, first and last skin as core and the refusals"),
     "notes": "curved walls, several cores, complex profiles and doors and windows following a moved body stay outside the claim.",
     "clauses": [("c1", "the outside, centre and inside lines place the faces by the line's distance from the outside face and the offset"),
                 ("c2", "the core lines place the faces from the depth of the core and the offset"),
                 ("c3", "a core line without a core, a bad core range and a skin that is not positive are refused")],
     "rem": "curved walls and walls with complex profiles, several cores, flipping the reference line in place, mirroring doors and windows, and the on-screen reference line display"},
    {"id": A + "TOOLBOX-0025", "test": "extra::BimArch2SlabStack", "prog": "archicad",
     "statement": "A slab of skins listed from the top with an optional core range of skins and a reference plane (top, bottom, core top or core bottom) at a given elevation has thickness equal to the sum of the skins, top and bottom elevations, core top and core bottom elevations, and the top and bottom elevation of every skin; a core plane without a core mark, a core range that is not ascending or leaves the skins and a skin that is not positive are refused.",
     "corpus": corpus("SlabStackCases", "basic slab by top and bottom plane, composite slabs by all four planes, one and two skin cores, first and last skin as core, a negative elevation and the refusals"),
     "notes": "area take-off per skin from a slab outline, building material attributes and the 48 skin limit stay outside the claim.",
     "clauses": [("c1", "a basic slab is placed by its top or bottom plane, with thickness the skin sum"),
                 ("c2", "a composite slab is placed by top, bottom, core top or core bottom and every skin has its top and bottom elevation"),
                 ("c3", "a core plane without a core, a bad core range and a skin that is not positive are refused")],
     "rem": "area and volume take-off per skin and per material from the slab outline, composite and building material attributes, the limit on the number of skins, and the slab settings controls"},
    {"id": A + "TOOLBOX-0133", "test": "extra::BimArch2SlabReferenceChange", "prog": "archicad",
     "statement": "Changing the reference plane of a slab from one of top, bottom, core top or core bottom to another gives in the moving way the slab body placed so that the new plane lies at the old reference elevation (that elevation is kept), and in the keeping way the same body with the elevation of the new plane read from it; with the same plane both ways agree; a target core plane without a core mark and invalid skins are refused.",
     "corpus": corpus("SlabChangeCases", "basic and composite slabs, every combination used of moving and keeping with top, bottom, core top and core bottom, the same plane and the refusals"),
     "notes": "keeping connected walls and slabs attached, the two commands in the interface and undo stay outside the claim.",
     "clauses": [("c1", "moving: the new plane takes the old reference elevation and the body moves with it"),
                 ("c2", "keeping: the body stays and the elevation of the new plane is reported"),
                 ("c3", "a target core plane without a core mark and invalid skins are refused")],
     "rem": "keeping connections to walls, beams and other slabs intact when the reference changes, the two commands in the interface, and undo"},
    {"id": A + "TOOLBOX-0007", "test": "extra::BimArch2SlantedWalls", "prog": "archicad",
     "statement": "A wall tilted from the vertical by an angle from 0 up to under 90 degrees with layer thicknesses measured at right angles to the face has a slant height of height over cosine, layer plan widths of thickness over cosine, layer volumes of face area times thickness and a top offset of height times tangent; a double-slanted wall with a plan thickness at the foot and independent tilts of the outside and inside faces (above -90 and below 90 degrees, positive towards the inside) has a top thickness of the foot plus the height times the difference of the tangents, a trapezoid section area, a volume of length times section area, the faces meeting at the foot divided by the tangent difference when the outside face tilts further than the inside one, and a foot thickness at right angles to the outside face of foot times cosine; a negative top thickness, tilts out of range and sizes that are not positive are refused; the case of a top thickness of exactly zero is not claimed (it depends on the last bit of a library tangent).",
     "corpus": corpus("SingleSlantCases", "single slants of 0 to 89 degrees with one to three layers and the refusals") + "; " + corpus("DoubleSlantCases", "parallel, converging, diverging, one-sided and steep tilts, faces 1e-6 degrees short of meeting at the top and 1e-6 degrees past it (expected values from a 60-digit series, not a library tangent), and the refusals"),
     "notes": "composite skins on double slants and the tilt about the reference line stay outside the claim.",
     "clauses": [("c1", "single slant: slant height, plan widths and volumes from the thicknesses at right angles to the face"),
                 ("c2", "single slant: angles outside 0 to under 90, layers or sizes that are not positive are refused"),
                 ("c3", "double slant: top thickness, section area, volume, meeting height and thickness at right angles to the outside face"),
                 ("c4", "double slant: faces crossing within the height, tilts out of range and sizes that are not positive are refused")],
     "rem": "the boundary of a double-slanted wall whose faces meet exactly at the top (a top thickness of exactly zero, which depends on the last bit of a library tangent), composite skins on a double-slanted wall, where the slant is applied about the reference line, junctions and openings of slanted walls, and curved slanted walls"},
    {"id": A + "TOOLBOX-0046", "test": "extra::BimArch2PatternDivision", "prog": "archicad",
     "statement": "A length divided in a pattern with an origin at a station gives the part before the origin as one cell and then, in fixed-size mode the whole modules that fit (a ratio within 1e-9 of a whole number counts as whole), in best-division mode the ratio rounded to the nearest whole number of at least one (halves up) of equal modules, in count mode a given whole number of equal modules; a leftover remainder is placed at the end, at the start or half on each side, a remainder below 1e-9 is dropped (so the cells then differ from the length by less than 1e-9, and otherwise they sum to the length), and a length or value that is not positive, an origin outside the length and a count more than 1e-9 from a whole number or below one are refused; results with more than about a million cells (or a ratio beyond the range of an int) are not claimed.",
     "corpus": corpus("DivideCases", "fixed size (6 m by 1.5 m gives four modules), remainders at the end, start and split, a ratio with floating-point noise, fixed-size ratios 5e-10 and 2e-9 below a whole number (with a module of 1 and 2, remainder at the end and at the start, and with an origin), best division rounding down, up and at the half, counts 5e-10 and 2e-9 either side of a whole number (and 1e-10, 5e-7), origins and refusals"),
     "notes": "two-direction scheme grids on curved surfaces and the kind of infill panel used for the leftover cell stay outside the claim.",
     "clauses": [("c1", "fixed size: whole modules that fit, remainder placed by the infill rule"),
                 ("c2", "best division: ratio rounded to the nearest whole number and equal modules"),
                 ("c3", "count: a given whole number of equal modules, origin cell kept"),
                 ("c4", "length or value not positive, origin outside the length and a count that is not whole are refused")],
     "rem": "divisions with more than about a million cells or a ratio beyond the range of an int, rows and columns together on planar and curved bases, a pattern origin picked on the model, what element fills the leftover cell, and the scheme settings dialog"},
    {"id": A + "TOOLBOX-0016", "test": "extra::BimArch2GridIntersections", "prog": "archicad",
     "statement": "A grid system with x spacings and y spacings from an origin and turned about it by an angle has grid lines at the cumulative stations and its intersection points listed row by row (y outer, x inner), (nx+1) times (ny+1) of them, each at origin plus the rotated station pair; a spacing that is not positive is refused and no spacings gives the origin alone.",
     "corpus": corpus("GridCases", "a 3 by 3 grid of 4 m, uneven spacings, rotations of 30, 90 and -20 degrees, one-direction and empty systems and the refusals"),
     "notes": "creating columns, beams, dimensions and library parts at the intersections, grid markers and story visibility stay outside the claim.",
     "clauses": [("c1", "the intersections are the rotated cumulative stations row by row"),
                 ("c2", "a spacing that is not positive is refused")],
     "rem": "generating columns, beams, dimensions and library parts at the intersections, grid markers with staggering, grid elements shown on several stories, and the grid system dialog"},
    {"id": A + "TOOLBOX-0060", "test": "extra::BimArch2ZoneFromWalls", "prog": "archicad",
     "statement": "A zone from a closed convex ring of wall reference lines (either orientation) has an area bounded either along the reference lines or at the inner faces of walls whose reference line is their centre, i.e. every edge moved inwards by half its wall thickness; the volume is area times zone height and the net area is area minus reductions; fewer than three vertices, a ring of no area, a negative wall thickness, a height that is not positive, negative reductions, reductions larger than the area and walls so thick that nothing is left are refused.",
     "corpus": corpus("ZoneCases", "5 by 4 rectangles in both orientations with equal and different wall thicknesses, a 3-4-5 triangle, regular 3, 5, 6 and 8-gons, reductions and the refusals"),
     "notes": "concave rings, walls not centred on their reference line, curved and curtain walls, finding the ring from a click and the zone stamp stay outside the claim.",
     "clauses": [("c1", "bounded along the reference lines the area is that of the ring"),
                 ("c2", "bounded at the inner faces each edge moves in by half its wall thickness, in either orientation"),
                 ("c3", "degenerate rings, bad thicknesses, heights and reductions and walls that leave nothing are refused")],
     "rem": "concave rings, walls whose reference line is not at the centre, curved walls and curtain walls, finding the ring from a click, cropping by roofs and slabs, and the zone stamp"},
    {"id": A + "TOOLBOX-0004", "test": "extra::BimArch2ArcThroughThreePoints", "prog": "archicad",
     "statement": "Three points taken in order on a circle give its centre and radius, the counter-clockwise flag of the turn, the arc that runs from the first point through the second to the third with its swept angle (above 0, up to 2 pi) and its length radius times sweep, and the length of concentric skins offset from the reference arc (positive away from the centre) as radius plus offset times sweep; collinear or repeated points and an offset that would leave no positive radius are refused.",
     "corpus": corpus("ArcCases", "points built from chosen circles for a quarter turn, three quarters of a turn, half turns (including nine rotated semicircles in both directions, built from a circle centre (2,1) and radius 5 with the diameter at nine angles, whose end points are antipodal to within one unit in the last place) and a large circle in both directions with skin offsets, and the refusals"),
     "notes": "the centre-and-radius method, the full circle from three tangents, drawing and the junctions of curved walls stay outside the claim.",
     "clauses": [("c1", "centre, radius, direction, sweep and arc length of the arc through three points taken in order, and concentric skin lengths"),
                 ("c2", "collinear points and skins reaching or passing the centre are refused")],
     "rem": "the centre-and-radius drawing method, the full circle from three tangent edges or points, junctions with other walls, and drawing the wall on screen"},
    {"id": A + "TOOLBOX-0019", "test": "extra::BimArch2BeamHoles", "prog": "archicad",
     "statement": "A beam of rectangular section with rectangular holes (length along the beam by height) and round holes (diameter) passing through its width, each placed by the station of its centre and the distance from the top surface to its top edge, has net volume equal to the gross volume minus the sum of hole areas times the width; a hole outside the beam length, above the top or below the bottom surface, a hole with a size that is not positive and holes that overlap along the beam are refused whatever their heights (touching along the beam is accepted, also at different heights).",
     "corpus": corpus("BeamHoleCases", "no holes, a round hole of 0.1 in a 0.3 beam, rectangular holes, two holes, touching and overlapping holes, holes exactly on and just beyond each limit, overlapping and touching holes at different heights, and invalid sizes"),
     "notes": "curved beams, the plan symbol, holes in sloped beams and complex profiles stay outside the claim.",
     "clauses": [("c1", "net volume is gross minus hole area times width for rectangular and round holes"),
                 ("c2", "holes outside the beam, overlapping holes and sizes that are not positive are refused, limits accepted")],
     "rem": "keeping hole positions on curved beams, the plan display as outline or axis, editing holes in the interface, and beams with complex profiles or sloped axes"},
    {"id": A + "TOOLBOX-0029", "test": "extra::BimArch2RoofProfile", "prog": "archicad",
     "statement": "A roof surface across its rising direction has its pivot line at the home story elevation plus a pivot offset; from there it rises at the first pitch until the elevation of the first roof level, then at that level's pitch, and so on, so the elevation at a horizontal distance from the pivot line is the piecewise sum of the rises, raising the pivot offset by d raises every point by d and a level changes the pitch exactly at its elevation; levels that do not rise in elevation above the pivot and pitches outside 0 to under 90 degrees are refused and a negative distance is not evaluated.",
     "corpus": corpus("RoofProfileCases", "single plane, pivot raised and lowered, flat roofs, mansard levels below, at and above the level, three levels, a flat level segment and the refusals"),
     "notes": "plan outlines, hips, overhangs and the Add Roof Level command stay outside the claim.",
     "clauses": [("c1", "a single plane rises at its pitch from the pivot elevation which is the home story plus the pivot offset"),
                 ("c2", "a roof level changes the pitch at its elevation"),
                 ("c3", "levels not rising, pitches out of range and a negative distance are refused or not evaluated")],
     "rem": "roof outlines and overhangs, hip and gable planes, multi-plane roofs with several pivot lines, the Add Roof Level command and the roof settings dialog"},
    {"id": A + "TOOLBOX-0136", "test": "extra::BimArch2RoofLevelLines", "prog": "archicad",
     "statement": "For a single-plane roof with a pivot elevation, a pitch above 0 and under 90 degrees, a thickness measured at right angles and a horizontal extent, the level line at elevation h lies on the top surface at the horizontal distance (h minus pivot) over tangent from the pivot line and on the bottom surface at (h minus pivot plus thickness over cosine) over tangent; with the omit option a line at a negative distance or beyond the extent does not exist, otherwise it is still reported; a pitch outside the range, a negative thickness and an extent that is not positive are refused.",
     "corpus": corpus("LevelLineCases", "30 degrees with the line at 4 m above a 3 m pivot, top and bottom surfaces, lines below the pivot and beyond the extent with the option on and off, extents 1e-9 (relative) above and below the line distance at 45 degrees (expected from a 60-digit series), and the refusals"),
     "notes": "multi-plane roofs, clipping the line to the roof polygon and placing level dimensions stay outside the claim.",
     "clauses": [("c1", "top surface: distance from the pivot line is the height difference over the tangent"),
                 ("c2", "bottom surface: the surface is lower by thickness over cosine"),
                 ("c3", "the omit option drops a line at a negative distance or beyond the extent"),
                 ("c4", "a flat or vertical pitch, a negative thickness and a zero extent are refused")],
     "rem": "multi-plane roofs, clipping level lines to the roof polygon, roofs with holes, the dimension annotation, and the command dialog"},
    {"id": A + "TOOLBOX-0134", "test": "extra::BimArch2AdjustToSlabs", "prog": "archicad",
     "statement": "Adjusting a wall, column or horizontal beam to slab planes sets its top to the elevation of the chosen plane of the slab above and its base to that of the slab below (each optional); an opening keeps its absolute sill and header, whose offsets above the new base and below the new top are recomputed; the opening is optional (a member without one is adjusted with zero opening offsets); a new top not above the new base is refused with or without an opening, and an opening that leaves the member or has no height is refused, and openings exactly on the new limits are accepted.",
     "corpus": corpus("AdjustCases", "top only, base only, both, neither, openings exactly on and just beyond the new limits, thirteen cases without an opening (members moved, a stray sill and header ignored, a new top equal to, just above, just below and well below the base, the base raised to or past the top), and the refusals"),
     "notes": "choosing core or outer planes from a slab structure, finding the slabs above and below and the command dialog stay outside the claim.",
     "clauses": [("c1", "top and base take the slab plane elevations and the opening offsets are recomputed from its absolute sill and header"),
                 ("c2", "a top not above the base (with or without an opening) and an opening outside or without height are refused"),
                 ("c3", "the opening is optional: without one the offsets are zero and the member is still adjusted")],
     "rem": "finding the slabs above and below a member, choosing among top, bottom and core planes of composite slabs, the adjust dialog and several members at once"},
    {"id": A + "EDIT-0008", "test": "extra::BimArch2DistributeBoxes", "prog": "archicad",
     "statement": "Boxes distributed along X, along Y or along the diagonal have their anchors (low corner, centre or high corner) spread evenly between the two outermost anchors; the two outermost stay, X and Y move only that coordinate, the diagonal orders the anchors by x and moves both coordinates onto the line between the outermost two, equal anchors keep their input order, two boxes stay where they are and fewer than two boxes are refused.",
     "corpus": corpus("DistributeCases", "five columns between 0 and 8 with gaps of 2, five columns along X by each anchor kind, a shuffled order, along Y, along the diagonal with reordering by x, two and three boxes, equal anchors (twenty equal anchors among 22 boxes along X by low corner and by centre, along Y and along the diagonal, thirty among 33, expected order from a stable sort), anchors near 1e5 along X, Y and the diagonal, and the refusals"),
     "notes": "the graphical Special Distribute, rotated boxes and element kinds other than their boxes stay outside the claim.",
     "clauses": [("c1", "along X the anchors are evenly spaced between the outermost two"),
                 ("c2", "along Y the anchors are evenly spaced between the outermost two"),
                 ("c3", "along the diagonal the anchors lie evenly on the line between the outermost two"),
                 ("c4", "fewer than two boxes are refused")],
     "rem": "Special Distribute with a user-picked anchor point on the screen (the model here has the three bounding-box anchors only), distributing rotated elements by their oriented boxes, a gap-based mode, and distributing groups"},
    {"id": A + "EDIT-0009", "test": "extra::BimArch2AlignBoxes", "prog": "archicad",
     "statement": "Boxes aligned to the left, right, bottom or top move to the extreme of the selection on that side and aligned to a centre line move so their centre lies on the middle of the overall extent on that axis, each along that axis only; fewer than two boxes are refused.",
     "corpus": corpus("AlignCases", "four boxes aligned on every side and both centre lines, two boxes and the refusals"),
     "notes": "Special Align to a drawn or existing line, arc or edge and alignment of rotated elements stay outside the claim.",
     "clauses": [("c1", "left, right, bottom and top move boxes to the extreme of the selection on that side"),
                 ("c2", "centre lines move the box centres to the middle of the overall extent"),
                 ("c3", "fewer than two boxes are refused")],
     "rem": "Special Align to a drawn line, arc or existing edge with a chosen anchor point, aligning rotated elements, and choosing the reference element"},
    {"id": "D8-REVIT-SYS-0060", "test": "extra::BimArch2FittingLoss", "prog": "revit",
     "statement": "The pressure loss of fittings by loss coefficient (K-factor method) has velocity equal to flow over area, dynamic pressure of density times velocity squared over two, the loss of each fitting equal to its coefficient times the dynamic pressure and the total as their sum; a density or area that is not positive, a negative flow and a negative coefficient are refused.",
     "corpus": corpus("FittingLossCases", "an elbow in air, two fittings, water in a pipe, no fittings, zero flow, a zero coefficient and the refusals"),
     "notes": "published coefficient tables, the table-based method, straight-run friction and report generation stay outside the claim.",
     "clauses": [("c1", "loss per fitting is coefficient times dynamic pressure and the total is the sum"),
                 ("c2", "a density or area that is not positive, a negative flow and a negative coefficient are refused")],
     "rem": "published loss coefficient tables with a citation per fitting, the table-based calculation method, friction losses of straight runs, and the use of the method in system reports"},
]


def main():
    regs = {}
    for f in glob.glob(os.path.join(ROOT, "parity", "register", "**", "*.jsonl"), recursive=True):
        regs[f] = open(f, encoding="utf-8", newline="").read().split("\n")
    where = {}
    for f, lines in regs.items():
        for i, ln in enumerate(lines):
            if ln.strip():
                where[json.loads(ln)["id"]] = (f, i)
    counter = {"archicad": 5900, "revit": 5900}
    out = []
    adds = {}
    for r in ROWS:
        f, i = where[r["id"]]
        d = json.loads(regs[f][i])
        prog = r["prog"]
        counter[prog] += 1
        code = "ARCHICAD" if prog == "archicad" else "REVIT"
        nid = "D8-%s-SPLITB-%d" % (code, counter[prog])
        d["statement"] = r["statement"]
        d["acceptance"] = [{"test_id": r["test"], "corpus": r["corpus"], "tolerance": TOL}]
        old = (d.get("notes") or "").strip()
        if "P2 bimarch2" in old:
            old = old[:old.index("P2 bimarch2")].strip()
        d["notes"] = (old + " " if old else "") + NOTE + r["notes"]
        regs[f][i] = json.dumps(d, ensure_ascii=False)
        r["remainder"] = nid
        adds.setdefault(prog, []).append((r, d, nid))
        out.append({"id": r["id"], "test": r["test"], "remainder": nid, "clauses": [{"id": c, "text": t} for c, t in r["clauses"]]})
    for prog, items in adds.items():
        sf = os.path.join(ROOT, "parity", "register", prog, "SPLIT.jsonl")
        lines = regs[sf]
        have = {json.loads(ln)["id"] for ln in lines if ln.strip()}
        while lines and not lines[-1].strip():
            lines.pop()
        for r, p, nid in items:
            if nid in have:
                continue
            lines.append(json.dumps({
                "id": nid, "program": p["program"],
                "statement": "Everything in the statement of %s that its test does not pin: %s." % (r["id"], r["rem"]),
                "source": p["source"], "tier_now": "None", "target": p["target"], "superiority": p.get("superiority", "Same."),
                "acceptance": [{"test_id": "T-" + nid, "corpus": "to be set by the squad from the parent row statement and notes",
                                "tolerance": {"class": "BEHAVIOURAL", "threshold": "every clause named in the statement gets a test that fails when that behaviour is removed"}}],
                "budget_ref": None, "factory": p["factory"], "domain": "SPLIT", "alias_of": None, "status": "open", "evidence": None,
                "notes": "SPLIT 2026-12-30 by P2 bimarch2: parent %s is narrowed to the behaviour its test pins; the remainder named here is open." % r["id"]}, ensure_ascii=False))
        lines.append("")
    for f, lines in regs.items():
        new = "\n".join(lines)
        old = open(f, encoding="utf-8", newline="").read()
        if new != old:
            open(f, "w", encoding="utf-8", newline="").write(new)
    json.dump(out, open(os.path.join(ROOT, "tools", "xo", "family_harness", "bimarch2_rows.json"), "w", encoding="utf-8"), indent=1)
    print("rows %d" % len(ROWS))


main()
