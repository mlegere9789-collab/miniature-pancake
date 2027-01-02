#!/usr/bin/env python3
"""The rows of the CENSUS2 batch: rewritten statements, acceptance corpus, clauses, remainder rows.  Shared by apply_register_census2.py and make_manifest_census2.py.
Python 3.9, standard library only."""

DATA = "fam_census2_tests.cpp with data/fam_census2_data.h (gen_census2.py)"
T = "extra::Census2"
PLN = "{n} cases"


def row(rid, remainder, test, statement, corpus, threshold, clauses, remainder_text, note, tol_class="TOLERANCE", extra_tests=()):
    return {"id": rid, "remainder": remainder, "test": T + test, "tests": [T + test] + [T + t for t in extra_tests], "statement": statement, "corpus": DATA + ": " + corpus,
            "tolerance": {"class": tol_class, "threshold": threshold}, "clauses": clauses, "remainder_text": remainder_text, "note": note}


ROWS = [
    row("D8-AUTOCAD-CENSUS-0004", "D8-AUTOCAD-SPLITB-4801", "ArcThroughThreePointsCentreSweepAndBulge",
        "The kernel computes the arc that starts at a first point, passes through a second point and ends at a third: the centre and radius of the circle through the three points, the directions of "
        "the first and last point seen from the centre (0 up to 360 degrees), the sweep over 0 and under 360 degrees and its sense (counter-clockwise when the three points turn left), the arc "
        "length and the bulge tan(sweep/4) carrying the sign of the sense; three points on one straight line, a repeated point, or a point with an infinite or not-a-number coordinate give no arc.",
        "52 point triples (44 arcs: half and quarter turns, major arcs in both senses, arcs starting or ending at, just above and just below zero degrees, shifted circles, 29 seeded lattice triples, "
        "smallest lattice turn with a huge radius; 8 refusals: collinear, collinear on an axis, three repeated-point forms, one seeded lattice triple that happens to be collinear, an infinite and a "
        "not-a-number coordinate) against exact rational circumcentres from the two perpendicular-bisector equations",
        "centre, radius, angles, sweep, length and bulge within 1e-9 relative (angles within 1e-7 degrees); refusals have no arc",
        ["centre and radius of the circle through the three points", "start and end direction, sweep, sense, length and bulge of the arc through the middle point",
         "collinear, repeated or non-finite points give no arc"],
        "Everything in the statement of D8-AUTOCAD-CENSUS-0004 that its test leaves unpinned: the prompts of the three-point arc command (first, second and end point entry), the preview while "
        "picking, snapping of the picked points and the arc options that start from a centre, an angle, a length or a direction.",
        "narrowed to the three-point arc geometry (ArcThroughThreePoints); prompts, previews and the other arc options are in D8-AUTOCAD-SPLITB-4801."),
    row("D8-AUTOCAD-CENSUS-0002", "D8-AUTOCAD-SPLITB-4802", "CircleCentresTwoObjectsRadius",
        "The kernel finds every circle of a given radius that touches two objects, each an unbounded line or a circle (touching a circle from outside or inside): the distinct centres, four for two "
        "lines that cross, up to eight for two circles or a line and a circle, none for two parallel or equal lines, concentric circles, a radius that is not a positive number or an object "
        "without extent; the tolerance is 1e-9: two lines whose directions have a sine below it count as parallel, two circle centres closer than it as concentric, a circle whose radius differs "
        "from the given radius by less than it has no inner contact (the coincident circle is no solution), and a contact that is a double root within 1e-9 (of the larger of 1 and the squared "
        "radius) gives one centre while a gap beyond it gives none.",
        "89 cases (perpendicular and oblique line pairs, parallel and equal lines, two parallel pairs whose unit normals differ by float noise, seven line pairs at a sine of 1e-10 up to 1e-8 on both sides of "
        "1e-9, line and circle with two, one and no contacts, near-contact offsets of 1e-10 and 1e-8, circle pairs apart, overlapping, touching, nested, concentric and equal, four pairs of equal circles with "
        "centres 1e-10 up to 1e-8 apart, radius equal to one of the circles, five circles of radius 1 + 0 up to 1e-8 against a line at the given radius, invalid, infinite and not-a-number radius, degenerate objects, "
        "30 seeded cases) against exact rational offset-curve intersections (80-digit decimals for the line pairs whose lengths are not whole numbers); every returned centre is also checked to lie at "
        "the stated distance from both objects; the tolerance rule itself is tested on 14 numbers around 1e-9 and 66 contact-count cases at exactly, one step either side of and well beyond the tolerance for six scales",
        "centres within 1e-8 (relative) of the exact intersections, counts equal; tangency distances within 2e-8",
        ["lines that cross give four centres, parallel or equal lines none", "line and circle or two circles: outside and inside contacts, double contact gives one centre, every centre touches both objects",
         "invalid radius, objects without extent and concentric circles give none",
         "tolerance 1e-9 on both sides: near-contact offsets, line pairs at a sine of 1e-10 and 1e-8 (float-noise parallels included), circle centres 1e-10 and 1e-8 apart, radius differing from the given radius by 1e-10 and 1e-8"],
        "Everything in the statement of D8-AUTOCAD-CENSUS-0002 that its test leaves unpinned: choosing the object by picking near the contact point, picking among the up to eight solutions the one "
        "nearest the picks, prompts for the radius, bounded segments and arcs as objects, and the drawn circle.",
        "narrowed to the centre set of circles of a given radius touching two unbounded lines or circles (CircleCentresTwoObjectsRadius); picking, solution choice and prompts are in D8-AUTOCAD-SPLITB-4802.", extra_tests=("ContactToleranceEdges",)),
    row("D8-AUTOCAD-CENSUS-0003", "D8-AUTOCAD-SPLITB-4803", "CirclesTangentToThreeLines",
        "The kernel finds the circles that touch three unbounded lines: four (the inscribed circle and the three outer circles of the triangle they form) for three lines in general position, "
        "two for two parallel lines and a crossing line (radius half the distance of the parallels), none for three parallel lines, three lines through one point or a line without length; "
        "a circle is not returned when the determinant of its system (twice the area of the triangle of its three unit normals, each pointing from its line to the circle's centre) or its radius is "
        "below 1e-9, so a triangle with an angle whose sine is about 1e-10 gives two circles instead of four and a triangle with legs of 1e-9 or less gives fewer than four.",
        "36 cases (six triangles including thin and far ones, 12 seeded lattice triangles, three parallel-pair cases, five empty cases, five right triangles with legs 1e-10 up to 1e-8, five thin "
        "triangles whose far vertex is 1e8 up to 1e10 away) against the incentre and excentre formulas (sides weighted by length), exact rational midline intersections and, for the tiny and thin "
        "triangles, 80-digit decimals with the stated rule applied; every circle is also checked at its radius from all three lines",
        "centres and radii within 1e-8 (relative; for the tiny triangles relative to the value itself) of the closed forms; counts equal",
        ["three lines in general position: incircle and three excircles", "two parallels and a crossing line: two circles of half the distance",
         "three parallel lines, concurrent lines and degenerate lines: none",
         "a determinant or radius below 1e-9 drops the circle: thin triangles at 1e-10 up to 1e-8 and tiny triangles with legs of 1e-10 up to 1e-8, on both sides of the tolerance; the tolerance helper at its edges"],
        "Everything in the statement of D8-AUTOCAD-CENSUS-0003 that its test leaves unpinned: three arbitrary objects (circles and arcs, the Apollonius cases), choosing the solution by the "
        "picks, bounded segments, prompts and the drawn circle.",
        "narrowed to circles touching three unbounded lines (CirclesTangentToThreeLines); circles or arcs among the objects, picking and prompts are in D8-AUTOCAD-SPLITB-4803.", extra_tests=("ContactToleranceEdges",)),
    row("D8-AUTOCAD-CENSUS-0006", "D8-AUTOCAD-SPLITB-4804", "PolylineTaperWidthsAlongLength",
        "The kernel tapers a polyline: the width grows in a straight line along the polyline's length (arc segments counted by their arc length, a closed polyline including its closing "
        "segment) from a start width at the first vertex to an end width at the end, and every segment gets the widths at its own two ends; negative widths, fewer than two vertices and "
        "no length are refused and change nothing.",
        "20 polylines (straight 3-4-5 pieces, semicircles, clockwise and three-quarter arcs, closed squares and closed with an arc side, equal and zero widths, a polyline of total length 0.5, "
        "refusals: negative and non-finite widths, empty, one vertex open and closed, no length) against the arc-length closed form chord x (1+b^2) atan(b) / b and exact interpolation",
        "widths within 1e-9 relative; refusals leave the polyline exactly as it was",
        ["width follows the cumulative length along straight segments", "arc segments count by arc length", "a closed polyline includes the closing segment",
         "negative width, fewer than two vertices or no length are refused and change nothing"],
        "Everything in the statement of D8-AUTOCAD-CENSUS-0006 that its test leaves unpinned: the polyline-edit prompt flow for the vertex width option, picking the polyline and the drawing "
        "of the tapered result.",
        "narrowed to the width interpolation along the polyline (TaperWidths); prompts and drawing are in D8-AUTOCAD-SPLITB-4804."),
    row("D8-AUTOCAD-CENSUS-0007", "D8-AUTOCAD-SPLITB-4805", "PolylineBreakBetweenVertices",
        "The kernel breaks a polyline between two of its vertices: the segments and vertices between them go; an open polyline keeps the part from its start to the first vertex and the part "
        "from the second vertex to its end (each only when it keeps two vertices or more), a closed polyline opens into one polyline that runs from the second vertex round to the first; "
        "the last vertex of the part before the first vertex and of the closed polyline's result has bulge and widths 0, while the part after the second vertex keeps its vertices, its last one "
        "included, exactly as they were; a first index not below the second or a vertex that does not exist is refused.",
        "22 breaks (open five-vertex polyline with eleven index pairs, closed four-vertex polyline with six pairs, single vertex open and closed, empty, two vertices) against list slicing of vertices "
        "carrying distinct bulges and widths",
        "vertices equal the oracle lists exactly (within 1e-12)",
        ["open polyline: the parts before the first and after the second vertex", "closed polyline: one open polyline from the second vertex round to the first",
         "indices not in order or out of range are refused; the last vertex of the part before the first vertex and of the closed result carries bulge and widths 0, the part after the second vertex keeps its own"],
        "Everything in the statement of D8-AUTOCAD-CENSUS-0007 that its test leaves unpinned: choosing the two vertices on screen with the next and previous options, the prompts, and the "
        "result for polylines with fit or spline curves.",
        "narrowed to breaking between two vertices (BreakBetweenVertices); on-screen vertex choice and curve-fit polylines are in D8-AUTOCAD-SPLITB-4805."),
    row("D8-AUTOCAD-CENSUS-0008", "D8-AUTOCAD-SPLITB-4806", "PolylineMoveVertex",
        "The kernel moves one vertex of a polyline to a new place: only that vertex's position changes (every bulge and width stays), so an arc segment keeps its sweep and follows its new "
        "chord with the arc length of the closed form; a vertex that does not exist or a place that is not finite is refused and changes nothing.",
        "12 moves (middle, first and last vertex, closing segment of a closed polyline, onto the same place, a missing vertex, an empty polyline, three non-finite targets, arcs whose chord doubles or becomes 3-4-5) against the "
        "closed-form segment length chord x (1+b^2) atan(b) / b",
        "vertices exactly as expected, segment lengths within 1e-9 relative",
        ["only the moved vertex's position changes", "arc segments keep their bulge and their length follows the new chord", "missing vertex is refused and changes nothing"],
        "Everything in the statement of D8-AUTOCAD-CENSUS-0008 that its test leaves unpinned: picking the vertex with the next and previous options, dragging with a preview, snaps while "
        "dragging and the grips of the polyline.",
        "narrowed to the vertex position edit (MoveVertex); picking, dragging and snaps are in D8-AUTOCAD-SPLITB-4806."),
    row("D8-AUTOCAD-CENSUS-0009", "D8-AUTOCAD-SPLITB-4807", "PolylineStraightenBetweenVertices",
        "The kernel straightens a polyline between two vertices: the vertices between them go and the segment that leaves the first becomes one straight segment (bulge 0) to the second, "
        "starting with the width that segment already had and ending with the width of the segment that reached the second vertex; a first index not below the second or a vertex that does "
        "not exist is refused and changes nothing.",
        "11 operations (open five-vertex polyline with eight index pairs, closed four-vertex polyline with two pairs, an empty polyline) against list slicing of vertices carrying distinct bulges and widths",
        "vertices exactly as expected",
        ["vertices between the two are removed and the leaving segment becomes straight with the stated widths", "indices not in order or out of range are refused and change nothing"],
        "Everything in the statement of D8-AUTOCAD-CENSUS-0009 that its test leaves unpinned: choosing the two vertices on screen, ranges that wrap past the end of a closed polyline and the prompts.",
        "narrowed to straightening between two vertex indices that do not wrap (StraightenBetween); on-screen choice and wrapping ranges are in D8-AUTOCAD-SPLITB-4807."),
    row("D8-AUTOCAD-CENSUS-0010", "D8-AUTOCAD-SPLITB-4808", "PolylineSegmentTangentSetsBulge",
        "The kernel sets the direction in which a polyline segment leaves its first vertex: the segment becomes the arc that starts in that direction and ends at the next vertex, that is the "
        "bulge tan(delta/2) where delta is the angle from the given direction to the chord, folded into -180 to 180 degrees; a direction along the chord gives a straight segment, a direction "
        "that points straight back (within 1e-9 degrees) or a segment without length is refused and changes nothing; only that segment's bulge changes.",
        "50 cases (24 seeded arcs of both senses built forward from a centre, radius and sweep up to 340 degrees with the direction given modulo 360, along-the-chord and half-circle "
        "directions, straight back in both spellings and 1e-10 and 1e-6 degrees off, zero length, last vertex of an open polyline, closing segment of three and of two vertices, a second segment, directions many turns off, 179 degrees either side, 1e-8 off, non-finite angles, empty and one-vertex polylines)",
        "bulges within 1e-9 relative (1e-6 relative for the two cases 1e-6 degrees off straight back, where tan is steep)",
        ["the bulge follows from the direction and the chord for arcs of both senses", "a direction along the chord gives bulge 0",
         "straight back (with the 1e-9 degree margin), zero length, a missing segment and a non-finite angle are refused", "closing segment and later segments are indexed like the others; other segments stay"],
        "Everything in the statement of D8-AUTOCAD-CENSUS-0010 that its test leaves unpinned: choosing the direction by pointing on screen, the tangent direction of the last vertex "
        "(entering direction) and the prompts of the vertex-edit option.",
        "narrowed to the leaving direction of a segment (SetSegmentTangent); on-screen direction, the arrival direction and prompts are in D8-AUTOCAD-SPLITB-4808."),
    row("D8-AUTOCAD-CENSUS-1360", "D8-AUTOCAD-SPLITB-4809", "GripConvertSegmentToArc",
        "The kernel converts a straight polyline segment dragged to a point into the arc through the segment's two ends and that point: its bulge is tan(sweep/4) with the sign of the sense "
        "(positive when the arc runs counter-clockwise from the first to the second end), every other segment stays; a missing segment (also the last vertex of an open polyline) or a point "
        "in line with the ends is refused and changes nothing.",
        "14 conversions (above and below the segment, a segment of an arc, semicircle through the middle, a far major arc, the closing segment of a closed polyline, collinear point, "
        "the start point, missing segments with a point not in line, an open polyline one past its segments, a single vertex open and closed, an empty polyline) against the inscribed-angle theorem; the arc built from the resulting bulge is also checked to pass through the dragged point",
        "bulge within 1e-9 relative; the resulting arc passes through the dragged point within 1e-9",
        ["the segment becomes the arc through its ends and the dragged point, other segments stay", "collinear or missing segment is refused and changes nothing"],
        "Everything in the statement of D8-AUTOCAD-CENSUS-1360 that its test leaves unpinned: hovering a segment grip, the menu that offers the conversion, the live preview while dragging and the "
        "undo step.",
        "narrowed to the bulge computed for a segment dragged to a point (ConvertSegmentToArc); grip menus, preview and undo are in D8-AUTOCAD-SPLITB-4809."),
    row("D8-AUTOCAD-CENSUS-1361", "D8-AUTOCAD-SPLITB-4810", "GripConvertSegmentToLine",
        "The kernel converts a polyline segment to a straight segment: its bulge becomes 0 and no vertex position or other bulge changes; a missing segment (also the last vertex of an open "
        "polyline) is refused and changes nothing.",
        "9 conversions (an arc segment, a straight one, the closing segment of a closed polyline, the last vertex of an open polyline, one past it, an index beyond a closed polyline, a single vertex open and closed, an empty polyline) "
        "checked vertex by vertex",
        "bulges and positions exactly as expected",
        ["the chosen segment's bulge becomes 0 and nothing else changes", "a missing segment is refused and changes nothing"],
        "Everything in the statement of D8-AUTOCAD-CENSUS-1361 that its test leaves unpinned: hovering the segment grip, the grip menu entry, the preview and the undo step.",
        "narrowed to zeroing the segment bulge (ConvertSegmentToLine); grip menu, preview and undo are in D8-AUTOCAD-SPLITB-4810.", "EXACT"),
    row("D8-AUTOCAD-CENSUS-1364", "D8-AUTOCAD-SPLITB-4811", "GripRadiusFromDraggedPoint",
        "The kernel changes the radius of a circle or arc by its radius grip: the new radius is the distance from the centre to the dragged point and the centre and the arc's start and end "
        "angles stay; a line, a dragged point on the centre or a point with an infinite or not-a-number coordinate is refused and changes nothing.",
        "11 drags (circle to the right, inside, onto the centre, arc keeping its angles, arc onto the centre, a line, a radius of one millionth, an infinite x, a not-a-number y, minus infinity on an arc, "
        "both coordinates not finite)",
        "radius within 1e-12 relative of the distance; centre and angles exactly unchanged",
        ["new radius equals the distance from the centre to the dragged point, centre and angles stay", "a line, a point on the centre or a non-finite point is refused and changes nothing"],
        "Everything in the statement of D8-AUTOCAD-CENSUS-1364 that its test leaves unpinned: hovering the grip, typing a radius, the preview and the undo step.",
        "narrowed to the radius from a dragged point (SetRadiusFromGrip); hover, typed values, preview and undo are in D8-AUTOCAD-SPLITB-4811."),
    row("D8-AUTOCAD-CENSUS-1365", "D8-AUTOCAD-SPLITB-4812", "GripCentreMovesCentre",
        "The kernel moves the centre of a circle or arc by its centre grip: the centre becomes the dragged point and the radius and the arc's start and end angles stay; a line or a point "
        "that is not finite is refused and changes nothing.",
        "6 drags (circle, arc, onto itself, a line, an infinite and a not-a-number target)",
        "centre exactly at the target, radius and angles exactly unchanged",
        ["the centre becomes the dragged point, radius and angles stay", "a line or a non-finite point is refused and changes nothing"],
        "Everything in the statement of D8-AUTOCAD-CENSUS-1365 that its test leaves unpinned: hovering the grip, snaps while dragging, typed coordinates, the preview and the undo step.",
        "narrowed to the centre move (MoveCentreFromGrip); hover, snaps, typed values, preview and undo are in D8-AUTOCAD-SPLITB-4812.", "EXACT"),
    row("D8-AUTOCAD-CENSUS-1325", "D8-AUTOCAD-SPLITB-4813", "FromPointReferencePlusOffset",
        "The kernel turns a reference point and an offset entered from it into the point reference + offset (each coordinate added), whatever the signs.",
        "20 pairs (16 seeded multiples of 1/8 including negative values, the same point twice, opposite points, horizontal and vertical offsets) against exact rational sums",
        "sums exactly equal (all inputs are exact binary fractions)",
        ["the entered point is the reference point plus the offset in each coordinate"],
        "Everything in the statement of D8-AUTOCAD-CENSUS-1325 that its test leaves unpinned: the prompt for the base point and the offset, polar and relative-entry forms of the offset, "
        "and the cursor feedback.",
        "narrowed to the sum of reference point and offset (FromPoint); prompts, offset entry forms and feedback are in D8-AUTOCAD-SPLITB-4813.", "EXACT"),
    row("D8-AUTOCAD-CENSUS-1328", "D8-AUTOCAD-SPLITB-4814", "MidBetweenTwoPoints",
        "The kernel turns two picked points into the point halfway between them, the same in either order.",
        "20 pairs (16 seeded multiples of 1/8 including negative values, the same point, opposite points, horizontal and vertical pairs) against exact rational means",
        "means exactly equal (all inputs are exact binary fractions)",
        ["the result is halfway between the two points in each coordinate, in either order"],
        "Everything in the statement of D8-AUTOCAD-CENSUS-1328 that its test leaves unpinned: the prompts for the first and second point and the cursor feedback.",
        "narrowed to the midpoint of two points (MidBetween); prompts and feedback are in D8-AUTOCAD-SPLITB-4814.", "EXACT"),
    row("D8-AUTOCAD-CENSUS-0984", "D8-AUTOCAD-SPLITB-4815", "GridLinesFromBaseWithMajorFrequency",
        "The kernel places the grid lines of one direction at the base point plus whole multiples of the spacing, every line inside the window including those on its two edges and those up to "
        "1e-9 of a spacing outside an edge (a line within a few units of floating-point rounding of exactly that distance is not pinned), in increasing order; a spacing of 0 or below or a window "
        "whose top is below its bottom gives no lines.",
        "48 windows (base shifted by fractions and by whole numbers of spacings, negative bases, bases far outside the window, windows on lines, between lines, inside one cell, single-point "
        "windows, empty and invalid windows, edge offsets of 1e-10, 0.95e-9, 1.05e-9 and 1e-8 of a spacing on both ends, 18 seeded lattices) against exact rational lattices",
        "positions within 1e-12 relative of base + k x spacing; counts equal",
        ["lines at base plus whole multiples of the spacing inside the window, edges included, and lines up to 1e-9 of a spacing outside an edge (offsets 1e-10 and 0.95e-9 inside, 1.05e-9 and 1e-8 outside, on both ends), increasing order", "invalid spacing or window gives no lines"],
        "Everything in the statement of D8-AUTOCAD-CENSUS-0984 that its test leaves unpinned: the dialog field, the second direction's separate base, rotated grids and the drawn display.",
        "narrowed to the lattice of grid lines from a base point (GridLines); the settings dialog, the other direction and rotation are in D8-AUTOCAD-SPLITB-4815."),
    row("D8-AUTOCAD-CENSUS-0986", "D8-AUTOCAD-SPLITB-4816", "GridLinesFromBaseWithMajorFrequency",
        "The kernel marks every n-th grid line as a major line, counting whole spacings from the base point (the line at the base itself, and every line a multiple of n spacings from it in "
        "either direction, are major; n = 1 makes every line major); n below 1 gives no lines.",
        "the same 48 windows as the lattice row, with major frequencies 1, 2, 3, 4, 5, 7 and 50 and the invalid values 0 and -3, against k mod n == 0 on the exact lattice index",
        "major flags exactly equal to the oracle",
        ["every n-th line counted from the base is major, in both directions", "n = 1 makes every line major, n below 1 gives no lines"],
        "Everything in the statement of D8-AUTOCAD-CENSUS-0986 that its test leaves unpinned: the dialog field, the colour or weight with which major lines are drawn and the relation to the "
        "adaptive display.",
        "narrowed to the major flag of grid lines (GridLines); the settings dialog and the drawing style are in D8-AUTOCAD-SPLITB-4816."),
    row("D8-AUTOCAD-CENSUS-0987", "D8-AUTOCAD-SPLITB-4817", "GridDisplayedSpacingSubdivision",
        "The kernel chooses the spacing the grid is drawn with from the grid spacing, the major frequency m (at least 2), the zoom (pixels per unit) and the adaptive and subdivision settings: "
        "with adaptive on, the smallest spacing x m^k whose lines are at least 8 pixels apart, where k may be negative (finer lines appear when zoomed in) only when subdivision is on and "
        "never below 0 without it; with adaptive off, a major frequency below 2, a spacing of 0 or below or a zoom of 0 or below the spacing is kept.",
        "28 cases (fits, exactly 8 and just under 8 pixels, widened once and twice, zoomed in by one and two levels, major 2 5 and 10, subdivision off, adaptive off, major 1 0 and -5, spacing "
        "and zoom zero and negative, fractional spacing) against the exact smallest-k rule over rationals",
        "spacings within 1e-12 relative of the exact rational result",
        ["adaptive display widens a grid whose lines are closer than 8 pixels by powers of the major frequency", "with subdivision on, a zoomed-in grid is shown with finer lines (negative powers), without it never finer",
         "adaptive off, a major frequency below 2, or a non-positive spacing or zoom keeps the spacing"],
        "Everything in the statement of D8-AUTOCAD-CENSUS-0987 that its test leaves unpinned: the drawn density change itself, the 8 pixel threshold being a user setting, and the "
        "dialog switch.",
        "narrowed to the displayed spacing rule (DisplayedGridSpacing); drawing, a user-set threshold and the switch in the dialog are in D8-AUTOCAD-SPLITB-4817."),
    row("D8-AUTOCAD-CENSUS-0990", "D8-AUTOCAD-SPLITB-4818", "Osnap3dModeWords",
        "The kernel reads the list of 3D object snap modes (vertex, midpoint on edge, center of face, knot, perpendicular, nearest to face) as words ZVERTEX, ZMIDPOINT, ZCENTER, ZKNOT, ZPERPENDICULAR, "
        "ZNEAREST separated by commas, in any letter case, each in full or cut to at least its first three letters, blanks around them ignored, into the set of modes switched on: the list sets exactly the modes it names and every other mode is off afterwards; NONE "
        "(at least NON) alone clears the set; an unknown or ambiguous word, an empty item, an empty list or NONE next to other items is refused and leaves the set as it was.",
        "65 texts (the six words in full, in mixed case, and cut to three or more letters, comma lists, duplicates, blanks and tabs, NONE spelled NON and in any case, words read from non-empty starting sets, 26 refusals with a non-empty "
        "starting set: two-letter cuts, empty items, trailing and leading commas, unknown words, NONE with others, near-miss spellings)",
        "bit sets equal the hand-written expectations exactly (bits in the order vertex 1, midpoint 2, center 4, knot 8, perpendicular 16, nearest 32); refusals leave the starting set",
        ["each of the six words, in any letter case and cut to three letters or more, switches on exactly its mode, whatever modes were on before", "comma lists combine modes, blanks around words are ignored",
         "NONE clears; unknown, ambiguous, empty or mixed-with-NONE entries are refused and leave the set unchanged"],
        "Everything in the statement of D8-AUTOCAD-CENSUS-0990 that its test leaves unpinned: the dialog check boxes, the effect of the modes while picking on 3D objects, and the 3D object "
        "snap toggle on the status bar.",
        "narrowed to the mode-word list of the 3D snap setting (ParseOsnap3d); dialog, the snapping itself and the status-bar toggle are in D8-AUTOCAD-SPLITB-4818."),
    row("D8-AUTOCAD-CENSUS-1346", "D8-AUTOCAD-SPLITB-4819", "Osnap3dModeWords",
        "The kernel switches on the midpoint-on-edge 3D snap mode for the word ZMIDPOINT (any letter case, or cut to ZMI or more), alone or in a comma list; a word list sets exactly the modes it names and switches every other mode off, whatever was on before.",
        "the 65 texts of the 3D snap word table, of which the ZMIDPOINT cases (full, mixed case, ZMID cut, lists, combination with other modes, and reads from the non-empty starting sets 5 and 61) pin this mode, and the refusals leave the starting set unchanged",
        "bit sets exactly equal (midpoint is bit value 2)",
        ["ZMIDPOINT in any case or cut to three letters or more gives exactly the midpoint mode: modes that were on before and are not named go off"],
        "Everything in the statement of D8-AUTOCAD-CENSUS-1346 that its test leaves unpinned: the snapping to the middle of a 3D solid edge itself and its marker.",
        "narrowed to the mode word (ParseOsnap3d); the snap computation on 3D edges and its marker are in D8-AUTOCAD-SPLITB-4819.", "EXACT"),
    row("D8-AUTOCAD-CENSUS-1347", "D8-AUTOCAD-SPLITB-4820", "Osnap3dModeWords",
        "The kernel switches on the center-of-face 3D snap mode for the word ZCENTER (any letter case, or cut to ZCE or more), alone or in a comma list; a word list sets exactly the modes it names and switches every other mode off, whatever was on before.",
        "the 65 texts of the 3D snap word table, of which the ZCENTER cases (including reads from the non-empty starting sets 3 and 42) pin this mode",
        "bit sets exactly equal (center is bit value 4)",
        ["ZCENTER in any case or cut to three letters or more gives exactly the center-of-face mode: modes that were on before and are not named go off"],
        "Everything in the statement of D8-AUTOCAD-CENSUS-1347 that its test leaves unpinned: the snapping to the centroid of a 3D face itself and its marker.",
        "narrowed to the mode word (ParseOsnap3d); the snap computation on faces and its marker are in D8-AUTOCAD-SPLITB-4820.", "EXACT"),
    row("D8-AUTOCAD-CENSUS-1348", "D8-AUTOCAD-SPLITB-4821", "Osnap3dModeWords",
        "The kernel switches on the nearest-to-face 3D snap mode for the word ZNEAREST (any letter case, or cut to ZNE or more), alone or in a comma list; a word list sets exactly the modes it names and switches every other mode off, whatever was on before.",
        "the 65 texts of the 3D snap word table, of which the ZNEAREST cases (including reads from the non-empty starting sets 63 and 31) pin this mode",
        "bit sets exactly equal (nearest is bit value 32)",
        ["ZNEAREST in any case or cut to three letters or more gives exactly the nearest-to-face mode: modes that were on before and are not named go off"],
        "Everything in the statement of D8-AUTOCAD-CENSUS-1348 that its test leaves unpinned: the snapping to the closest point on a 3D face itself and its marker.",
        "narrowed to the mode word (ParseOsnap3d); the snap computation on faces and its marker are in D8-AUTOCAD-SPLITB-4821.", "EXACT"),
]

SEL_CORPUS = ("49 pick sequences on a scene of three points (two at one place), four lines (one without length), two circles: picks at exactly the aperture and just beyond, nearest over "
              "farther, the newest of equals, picks on a circle's curve and not its inside, Last, add and remove modes, shift toggles, single-pick mode, undo through changes and refused operations, an empty scene, 24 seeded "
              "sequences) against a set model written from the stated rules")
ROWS += [
    row("D8-AUTOCAD-CENSUS-1351", "D8-AUTOCAD-SPLITB-4822", "SelectionPickLastAddRemoveUndo",
        "The kernel's Last selection picks the newest object created: it is added to the selection set (or taken out of it in remove mode); with no object, or when the set would not change "
        "because the object is already in it (or, in remove mode, is not in it), nothing happens and there is no undo step.",
        SEL_CORPUS, "selected sets and return values exactly equal the model after every step",
        ["Last adds the newest object (removes it in remove mode)", "no object or no change: nothing happens and no undo step is left"],
        "Everything in the statement of D8-AUTOCAD-CENSUS-1351 that its test leaves unpinned: the prompt flow of the selection command, the highlight and the count shown after the pick.",
        "narrowed to the Last method of a selection set (SelectionSession::Last); prompts, highlight and counts are in D8-AUTOCAD-SPLITB-4822.", "EXACT"),
    row("D8-AUTOCAD-CENSUS-1353", "D8-AUTOCAD-SPLITB-4823", "SelectionPickLastAddRemoveUndo",
        "The kernel's Add mode (the default, and the mode returned to from Remove) adds the object a pick hits to the selection set: the nearest object whose distance from the pick is within "
        "the aperture (aperture included; a circle is hit on its curve, a point at its place), the newest of equally near ones; an object already in the set stays and the pick changes "
        "nothing; a pick that hits nothing changes nothing.",
        SEL_CORPUS, "selected sets and return values exactly equal the model after every step",
        ["a pick adds the nearest object within the aperture, aperture inclusive, the newest of equals", "a pick of an object already selected, or of nothing, changes nothing and leaves no undo step"],
        "Everything in the statement of D8-AUTOCAD-CENSUS-1353 that its test leaves unpinned: the keyboard or modifier that switches to Add mode, the status text, and picking in 3D.",
        "narrowed to picks in the default mode of a selection set (SelectionSession::Pick); switching by key or modifier and 3D picks are in D8-AUTOCAD-SPLITB-4823.", "EXACT"),
    row("D8-AUTOCAD-CENSUS-1354", "D8-AUTOCAD-SPLITB-4824", "SelectionPickLastAddRemoveUndo",
        "The kernel's Remove mode takes the object a pick (or Last) hits out of the selection set instead of adding it; an object that is not in the set, or an empty set, is left alone and "
        "nothing happens; switching back to Add mode makes picks add again; Shift toggles the picked object whatever the mode.",
        SEL_CORPUS, "selected sets and return values exactly equal the model after every step",
        ["in Remove mode a pick or Last takes the hit object out; nothing to remove changes nothing", "Add mode again adds; Shift toggles in either mode"],
        "Everything in the statement of D8-AUTOCAD-CENSUS-1354 that its test leaves unpinned: the keyboard or modifier that switches to Remove mode, the status text, and the other selection methods (window, fence) in this mode.",
        "narrowed to Remove mode for picks and Last (SelectionSession::SetRemoveMode, Pick, Last); switching by key or modifier and area methods are in D8-AUTOCAD-SPLITB-4824.", "EXACT"),
    row("D8-AUTOCAD-CENSUS-1356", "D8-AUTOCAD-SPLITB-4825", "SelectionPickLastAddRemoveUndo",
        "The kernel's selection Undo takes the selection set back to what it was before the last operation that changed it, and again for the one before, until none is left (then it does "
        "nothing and says so); an operation that changed nothing left no step to undo.",
        SEL_CORPUS, "selected sets and return values exactly equal the model after every step",
        ["Undo restores the set before the last changing operation, repeatedly, and reports false when none is left", "operations that changed nothing add no undo step",
         "single-pick mode: the first changing operation finishes the selection, an operation that changes nothing does not, and Undo reopens it"],
        "Everything in the statement of D8-AUTOCAD-CENSUS-1356 that its test leaves unpinned: the keyboard shortcut, redo, and undo across the finished command.",
        "narrowed to the undo history of a selection set (SelectionSession::Undo); the shortcut, redo and undo across commands are in D8-AUTOCAD-SPLITB-4825.", "EXACT"),
]
