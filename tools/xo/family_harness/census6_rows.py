#!/usr/bin/env python3
"""The rows of the CENSUS6 batch: rewritten statements, acceptance corpus, clauses, remainder rows.  Shared by apply_register_census6.py and make_manifest_census6.py.
Python 3.9, standard library only."""

DATA = "fam_blender_census6_tests.cpp with data/fam_blender_census6_data.h (gen_blender_census6.py)"
T = "extra::BlenderCensus6"
P = "D8-BLENDER-CENSUS-"
S = "D8-BLENDER-SPLITB-"
REL = "relative 1e-12 (a 0.1 percent error is caught); refusals are exceptions"


def row(num, rem, tests, statement, corpus, clauses, remainder_text, note, tol_class="TOLERANCE", threshold=REL):
    tests = tests if isinstance(tests, (list, tuple)) else [tests]
    return {"id": P + num, "remainder": S + rem, "test": T + tests[0], "tests": [T + t for t in tests], "statement": statement, "corpus": DATA + ": " + corpus,
            "tolerance": {"class": tol_class, "threshold": threshold}, "clauses": clauses, "remainder_text": remainder_text, "note": note}


CHAN_CORPUS = ("24 keyframe channels (empty, one key, two keys in each mode, three to five keys with even and uneven spacing, mixed modes, negative times and values, a steep step, eighth-unit spacing, "
               "10 seeded channels) with queries at every key time, at 1/4, 1/2 and 3/4 of every segment, and before and after the keys, against exact rational arithmetic (cubic Hermite from end values and end slopes)")

ROWS = [
    row("1972", "5301", "KeyInterpModes",
        "The kernel gives the value of an animation channel between two neighbouring keys by the interpolation mode stored on the earlier key: constant holds the earlier value until the next key, linear is the straight line "
        "between the two keys, and smooth is the cubic that leaves and enters the keys with the slopes the channel gives them; at a key time the value is that key's value in every mode.",
        CHAN_CORPUS,
        ["a constant segment holds the left key's value and the next key's own value is reached at its time", "a linear segment is the straight line between the two keys",
         "a smooth segment is the cubic Hermite curve built from the two key values and two key slopes, checked at three interior points of every segment",
         "the mode of the left key picks the segment's rule, the mode of the last key has no effect, and different modes follow each other in one channel", "the value at a key time is exactly that key's value"],
        "The part of the statement of D8-BLENDER-CENSUS-1972 that the interpolation test leaves unpinned: the other interpolation modes of an animation curve (back, bounce, circular, elastic, exponential, "
        "quadratic and the easing direction choice), the way a mode is chosen in the editors, and Bezier handles.",
        "narrowed to constant, linear and smooth segment values (EvaluateChannel); the other modes and the editors are in D8-BLENDER-SPLITB-5301."),
    row("1993", "5302", "KeyHoldOutside",
        "The kernel holds an animation channel at its end values outside its keys: a time at or before the first key gives the first value, a time at or after the last key gives the last value, an empty channel gives 0, "
        "and the slope of the channel is 0 outside the range of its keys (and everywhere for a channel with fewer than two keys).",
        CHAN_CORPUS + " (the queries before the first and after the last key, one unit and one eighth away, and the key times themselves)",
        ["before the first key the first value is held and after the last key the last value is held, one eighth and one unit away", "an empty channel gives 0 and a one-key channel gives its value at every time",
         "the slope is 0 outside the key range and everywhere for fewer than two keys", "the first and the last key time give the end values whatever the mode of the end keys"],
        "The part of the statement of D8-BLENDER-CENSUS-1993 that the hold test leaves unpinned: linear extrapolation continuing the end slope, cyclic repetition of the key range, and the choice of the mode per curve.",
        "narrowed to holding the end values (EvaluateChannel, EvaluateChannelSlope); linear and cyclic extrapolation are in D8-BLENDER-SPLITB-5302."),
    row("1995", "5303", "KeySmoothSlopes",
        "The kernel gives every key of a channel the slope (next value - previous value) / (next time - previous time) of its two neighbouring keys, taken one-sided at the first and last key and 0 for a lone key, and a smooth "
        "segment is the cubic that has those slopes at its two keys; the slope of the channel inside a smooth segment is the derivative of that cubic, and inside a linear segment its constant quotient, and 0 inside a constant segment; at a key time the slope of the segment that starts there is meant (at the last key, the segment that ends there).",
        CHAN_CORPUS + "; the key slope is read for every key of every channel and the channel slope at every query time inside the key range",
        ["the slope at an inner key is the quotient over its two neighbours, also for uneven spacing and for a flat middle", "the slope at the first and the last key uses the one neighbour, and a lone key has slope 0",
         "inside a smooth segment the channel slope is the derivative of the cubic, at a key time the segment that starts there is used and at the last key the one that ends there",
         "the slope inside a linear segment is its quotient and inside a constant segment 0"],
        "The part of the statement of D8-BLENDER-CENSUS-1995 that the slope test leaves unpinned: the handle types of Bezier keys (auto clamped, vector, aligned, free), the handle lengths, the smoothing option and how handles are edited.",
        "narrowed to the key slope rule and the cubic it gives (KeyTangent, EvaluateChannelSlope); handle types and editing are in D8-BLENDER-SPLITB-5303."),
    row("1109", "5304", "KeyInsertDefault",
        "The kernel inserts a key into a channel with the linear mode when no mode is given and keeps a mode that is given; the keys stay in increasing time order, and inserting at a time that already holds a key replaces that key's "
        "value and mode instead of adding a second key.",
        "9 insertion sequences (a key without a mode, each given mode, out-of-order insertion, replacement of a middle, first and last key, replacement without a mode, and three pairs of times one floating-point step apart, inserted in ascending order and in descending order, at positive and negative times) against a dictionary model",
        ["a key inserted without a mode has the linear mode", "a mode that is given is stored", "keys end up in increasing time order whatever the insertion order",
         "a key at an existing time replaces value and mode and the key count stays the same", "a key one floating-point step from an existing time is a new key, whether it is inserted after or before that time"],
        "The part of the statement of D8-BLENDER-CENSUS-1109 that the insertion test leaves unpinned: the preference setting that chooses the default mode in the user preferences, its panel, and the other defaults of new curves "
        "(handle type, extrapolation).",
        "narrowed to the default mode of an inserted key (InsertKey); the preference setting and the other defaults are in D8-BLENDER-SPLITB-5304.", tol_class="EXACT", threshold="every key time, value and mode is equal exactly"),
    row("1866", "5305", "ShapeKeysAbsolute",
        "The kernel evaluates absolute shape keys (key i sits at evaluation time i) at a time: linear between the two neighbouring keys, a Catmull-Rom cubic that passes through every key with the slope (next - previous) / 2, or "
        "a uniform cubic B-spline that does not pass through the keys, with the first and last key repeated beyond the ends; the time is limited to 0 .. last key, and no keys, keys with different point counts or a time "
        "that is not finite are refused.",
        "59 cases (53 evaluations: five keys of three points each at ten times in each of the three modes, times below and above the range, two, three and one key, single-vertex keys; and 6 refusals), against exact rational arithmetic "
        "(Hermite form for Catmull-Rom, basis matrix form for the B-spline)",
        ["linear mode blends the two neighbouring keys by the fraction of the time", "Catmull-Rom mode passes through every key and uses the slope (next - previous) / 2 with repeated end keys",
         "B-spline mode weights four neighbouring keys by the uniform cubic basis and does not pass through them", "the time is limited to the range of the keys and a single key stays where it is",
         "no keys, keys with different point counts, and a time that is not a number or is infinite are refused"],
        "The part of the statement of D8-BLENDER-CENSUS-1866 that the evaluation test leaves unpinned: the evaluation-time curve being animated by an animation curve, the choice between relative and absolute keys on a datablock, "
        "and the interpolation types the application offers beyond these three.",
        "narrowed to the evaluation of absolute keys (EvaluateAbsoluteShapeKeys); animation of the evaluation time and the datablock choice are in D8-BLENDER-SPLITB-5305."),
    row("1868", "5306", "ShapeKeyWeights",
        "The kernel lets a per-vertex weight list (a vertex group) mask a relative shape key: the offset a key adds at a vertex is the slider value times the vertex weight times (key point - reference point); "
        "an empty weight list means weight 1 at every vertex, and a weight list of another length than the mesh is refused.",
        "37 relative shape key cases (25 evaluations with weights of 1, 0.5, 0.25, 0 and mixed, an empty list, weights together with slider limits and reference keys, a later key with weights, muted keys, one vertex and none; and 12 refusals, 4 of them for weight lists of the wrong length, two of those on a later key) against exact rational arithmetic",
        ["the offset at a vertex is slider x weight x (key - reference) with each vertex using its own weight", "an empty weight list means weight 1 at every vertex and weights of 0 leave the basis",
         "a weight list longer or shorter than the point count is refused, whichever key of the list holds it", "the slider value is limited to the key's range before it multiplies the weights and a muted key adds nothing"],
        "The part of the statement of D8-BLENDER-CENSUS-1868 that the weight test leaves unpinned: choosing the vertex group by name on a shape key, the inversion of the group, painting the weights, and what happens when the "
        "group is renamed or deleted.",
        "narrowed to the per-vertex weight rule (EvaluateRelativeShapeKeys); group selection and painting are in D8-BLENDER-SPLITB-5306."),
    row("1869", "5307", "ShapeKeyReference",
        "The kernel measures a relative shape key from a reference: the basis when its reference index is -1, or the points of another key of the list (also a later one, and a muted one) when the index names it; the reference's own "
        "slider does not move the reference, a key measured from itself adds nothing, and an index below -1 or past the last key is refused.",
        "37 relative shape key cases (25 evaluations with references to the basis, to an earlier, a later, a muted and the same key, with weights, with slider limits; and 12 refusals, among them reference indices -2 and the key count and a later bad key) "
        "against exact rational arithmetic",
        ["offsets are measured from the basis when the index is -1 and from the named key's points otherwise", "a reference key's own slider and mute state do not change what it is measured from",
         "a key measured from itself adds nothing", "an index below -1 or equal to the key count is refused and the index of the last key is accepted", "several keys add up, each against its own reference"],
        "The part of the statement of D8-BLENDER-CENSUS-1869 that the reference test leaves unpinned: choosing the reference key in the key list of the application, the default reference when keys are added, and what happens "
        "to dependents when the reference key is removed.",
        "narrowed to measuring offsets from a chosen reference (EvaluateRelativeShapeKeys); the key list handling is in D8-BLENDER-SPLITB-5307."),
    row("1872", "5308", "VertexGroupLock",
        "The kernel's normalise-all of vertex group weights keeps the weights of the locked groups and scales the other weights of each vertex so that all its weights add up to 1: locked weights adding up to 1 or more give the "
        "others 0, a vertex whose unlocked weights are all 0 stays as it is, a vertex in no group stays as it is, no weight is added or removed, and a locked group index outside the group list is refused.",
        "21 vertex sets (17 results: nothing locked with one, two and three groups, one and two locked groups, locked sums of exactly 1 and above 1, all-zero unlocked weights, vertices in no group, a locked group a vertex is not in, "
        "a group listed twice, the last group locked; and 4 refusals, two of them with the bad index after a good one in the list), against exact rational arithmetic rounded to float",
        ["locked weights keep their values and the unlocked weights of the vertex are scaled so that all weights add up to 1", "locked weights adding up to 1 or more give the unlocked weights 0",
         "a vertex with only locked weights, with all-zero unlocked weights, or in no group is unchanged, and membership never changes", "with nothing locked the weights of each vertex are scaled on their own to add up to 1",
         "a locked group index below 0 or equal to the group count is refused wherever it stands in the list, and the last group's index is accepted"],
        "The part of the statement of D8-BLENDER-CENSUS-1872 that the lock test leaves unpinned: the lock flag of a vertex group in the group list, which edit operators and brushes honour it, and the display of the lock state.",
        "narrowed to the locked groups in normalise-all (NormalizeAllGroups); the lock flag and other operators are in D8-BLENDER-SPLITB-5308."),
    row("0532", "5309", "InsetFace",
        "The kernel insets one triangle or quad face of a mesh: every edge moves the given distance toward the inside of the face parallel to itself, each new corner is where its two moved neighbours cross, the original face is replaced "
        "by one frame quad per edge plus one inner face, the original vertices keep their indices and positions while one new vertex per corner is appended, a depth moves the inner ring along the face's winding normal "
        "(0 by default), and the result carries no stored vertex or face normals; an index outside the face list, a distance that is not finite and above 0, a depth that is not finite, a distance that would turn an edge around "
        "(half the rectangle's width, the inradius of a triangle, the first collapsing edge of a trapezoid), a concave quad (also one that is only slightly concave) and a corner that folds back on itself (a very thin triangle) are refused.",
        "51 cases: 24 inset results (rectangles in three planes, away from the origin and with either winding, 3-4-5 and scalene triangles, a parallelogram, trapezoids, a quad with a straight corner, a quad whose reflex corner is far below the straightness limit, "
        "a thin triangle that is just thick enough, faces before and after, several depths) and 27 refusals (indices at both ends, distance 0, negative, not a number, infinite, depth not a number and infinite, distances at and beyond the collapse of a rectangle "
        "and a triangle, a trapezoid where only one edge turns around with that edge at each list position, concave quads with the reflex corner at each list position in both windings, a slightly reflex corner, a thin triangle whose sharp corner folds back), "
        "against 60-digit decimal line intersection in the face plane; every input mesh holds stored normals",
        ["the vertex count grows by the corner count, the old vertices are unchanged, the face list is the other faces in order followed by one frame quad per edge and the inner face",
         "the new corners are where the inward-moved neighbouring edges cross, for rectangles, triangles, a parallelogram, trapezoids and a straight corner, in every plane tested",
         "a depth lifts the inner ring along the winding normal (reversed for the opposite winding) and the default depth is 0", "an index outside the face list and a distance that is not finite or not above 0 are refused, and a depth that is not finite is refused",
         "a distance that makes an inset edge vanish is refused and one just below is accepted, for a rectangle, a triangle and a trapezoid whose collapsing edge sits at each list position",
         "a concave quad is refused whichever corner is reflex and whichever way it is listed, a slightly reflex corner (cross product 2.4e-7) is refused and one far below 1e-9 counts as straight",
         "a corner that folds back (a very thin triangle) is refused and one that is just thick enough is accepted", "the result holds no stored vertex or face normals"],
        "The part of the statement of D8-BLENDER-CENSUS-0532 that the inset test leaves unpinned: the interactive gizmo, numeric entry, snapping and live preview, insetting several faces at once (region or individual), faces with more than "
        "four corners, a face that is not planar or whose boundary crosses itself, a face with a zero-length edge, and the thickness and outset options.",
        "narrowed to the geometry of insetting one planar convex triangle or quad (Mesh::InsetFace); the gizmo, multi-face modes and the refusal of non-planar, self-crossing and zero-edge faces are in D8-BLENDER-SPLITB-5309.",
        threshold="vertices within 2e-6 of the exact value (float storage) and exact face indices; refusals are exceptions"),
    row("0462", "5310", "MixCompositor",
        "The kernel blends two colours channel by channel with a factor in the ten modes mix, darken, multiply, lighten, screen, overlay, add, subtract, difference and divide: with fac the factor and a, b the channels, "
        "mix = (1 - fac) a + fac b, darken = min(a, fac b), multiply = (1 - fac) a + fac a b, lighten = max(a, fac b), screen = 1 - (1 - fac + fac (1 - b)) (1 - a), overlay = a (1 - fac + 2 fac b) for a below 0.5 and "
        "1 - (1 - fac + 2 fac (1 - b)) (1 - a) otherwise, add = a + fac b, subtract = a - fac b, difference = (1 - fac) a + fac |a - b|, divide = (1 - fac) a + fac a / b (a unchanged for b = 0); channels are not limited unless the clamp option is on, "
        "which limits each result channel to 0 .. 1.",
        "189 cases (every mode at the factors 0, 0.25, 0.5 and 1 with four colour pairs including values below 0 and above 1, the clamp option on and off, divide by 0, overlay at exactly 0.5, just below it, just above it and at 0.45 to 0.4999 and 0.55 to 0.625) against exact rational arithmetic",
        ["each of the ten modes gives the formula of the statement at factors 0, 0.25, 0.5 and 1, with different values in the three channels", "overlay changes its formula at a = 0.5 (the two formulas agree at 0.5), checked on both sides: just below it, at 0.45 to 0.4999, just above it and at 0.55 to 0.625 (where the two formulas differ by more than 1e-8)",
         "divide by 0 leaves that channel of the first colour unchanged", "without the clamp option channels below 0 or above 1 are kept, with it they are limited to 0 .. 1 and values inside the range are unchanged"],
        "The part of the statement of D8-BLENDER-CENSUS-0462 that the blend test leaves unpinned: the other blend modes of the node (dodge, burn, soft light, linear light, hue, saturation, colour, value), the alpha channel, "
        "image inputs and the image size rule, and the node's panel.",
        "narrowed to ten blend formulas and the clamp option (MixChannel, MixColors); further modes, alpha and image handling are in D8-BLENDER-SPLITB-5310."),
    row("0484", "5311", "CheckerPattern",
        "The kernel's checker pattern takes two colours and a cell count in each direction (a count below 1 counts as 1): the cell with index (i, j) = (floor(u x count_u), floor(v x count_v)) has the first colour when i + j is even "
        "and the second when it is odd, a point on a cell edge belongs to the cell on its higher side, and the pattern continues for negative and large coordinates.",
        "33 points (cells of 1, 2, 3, 4 and 5 repeats, cell edges in u and v, the unit edge, negative coordinates, far points, counts of 0 and below) against exact floor arithmetic",
        ["the colour is the first when i + j is even and the second when it is odd for the cell the point falls in", "a point on a cell edge belongs to the cell above it, in u and in v",
         "negative coordinates and far points continue the same pattern", "a cell count below 1 counts as 1 in the direction it belongs to"],
        "The part of the statement of D8-BLENDER-CENSUS-0484 that the checker test leaves unpinned: the node's own sockets (vector input, scale), colour management of its output, and the colour and factor outputs of the node.",
        "narrowed to the choice of colour for a texture point (CheckerColour); the node sockets and outputs are in D8-BLENDER-SPLITB-5311.", tol_class="EXACT", threshold="the returned colour is exactly the first or the second colour"),
    row("0466", "5312", "XyzCombineSeparate",
        "The kernel makes a vector from three numbers by storing them as its x, y and z components unchanged, and splits a vector back into its three components unchanged, for any values including negatives, zero and very large numbers.",
        "10 vectors (zero, negative zero, mixed signs, small and large magnitudes up to 1e100) combined, then separated",
        ["combining three numbers gives a vector whose x, y and z are those numbers in that order"],
        "The part of the statement of D8-BLENDER-CENSUS-0466 that the combine test leaves unpinned: image inputs of the compositor node, the three separate image outputs and their resolution handling.",
        "narrowed to the component arithmetic (CombineXyz); image buffers and sockets are in D8-BLENDER-SPLITB-5312.", tol_class="EXACT", threshold="components are equal exactly"),
    row("0470", "5313", "XyzCombineSeparate",
        "The kernel splits a vector into its x, y and z components unchanged, and putting the three components back together gives the original vector, for any values including negatives, zero and very large numbers.",
        "10 vectors (zero, negative zero, mixed signs, small and large magnitudes up to 1e100) separated, then combined again",
        ["separating a vector gives its x, y and z in that order, and combining them again gives the same vector"],
        "The part of the statement of D8-BLENDER-CENSUS-0470 that the split test leaves unpinned: image inputs of the compositor node, the three image outputs and their resolution handling.",
        "narrowed to the component arithmetic (SeparateXyz); image buffers and sockets are in D8-BLENDER-SPLITB-5313.", tol_class="EXACT", threshold="components are equal exactly"),
    row("0497", "5314", "RgbaCombineSeparate",
        "The kernel makes a colour from red, green, blue and alpha numbers by storing them unchanged (alpha 1 when it is left out), without limiting them to 0 .. 1, including negatives and values above 1.",
        "6 colours (all zero, ordinary, values below 0 and above 1, tiny and huge values) combined, with and without alpha",
        ["combining red, green, blue and alpha stores the four numbers unchanged, and alpha is 1 when it is left out"],
        "The part of the statement of D8-BLENDER-CENSUS-0497 that the combine test leaves unpinned: the colour model choice (RGB, HSV, HSL, YUV), texture-node sockets and the colour space of the result.",
        "narrowed to storing four channels (CombineRgba); colour models and sockets are in D8-BLENDER-SPLITB-5314.", tol_class="EXACT", threshold="channels are equal exactly"),
    row("0500", "5315", "RgbaCombineSeparate",
        "The kernel splits a colour with an alpha channel into its red, green, blue and alpha numbers unchanged, without limiting them to 0 .. 1.",
        "6 colours (all zero, ordinary, values below 0 and above 1, tiny and huge values) separated",
        ["separating a colour gives its red, green, blue and alpha numbers unchanged"],
        "The part of the statement of D8-BLENDER-CENSUS-0500 that the split test leaves unpinned: the colour model choice (RGB, HSV, HSL, YUV), texture-node sockets and the colour space of the input.",
        "narrowed to reading four channels (SeparateRgba); colour models and sockets are in D8-BLENDER-SPLITB-5315.", tol_class="EXACT", threshold="channels are equal exactly"),
    row("0485", "5316", "TextureDistance",
        "The kernel gives the distance of a texture point from the origin as the square root of x squared plus y squared plus z squared, 0 at the origin, with the sign of the coordinates and the order of the components not mattering.",
        "10 points (the origin, 3-4-5 and 5-12-13 and 2-3-6 triples, mixed signs, small and large magnitudes up to 1e100) against 60-digit decimal square roots",
        ["the distance equals sqrt(x^2 + y^2 + z^2), also for negative components and for the origin"],
        "The part of the statement of D8-BLENDER-CENSUS-0485 that the distance test leaves unpinned: the node's sockets and the coordinate space it reads, scaling of the result and its use as a pattern.",
        "narrowed to the distance formula (Length); sockets and coordinate spaces are in D8-BLENDER-SPLITB-5316."),
    row("0482", "5317", ["RgbCurves", "CurveShape"],
        "The kernel adjusts the channels of a colour with piecewise-linear curves: every channel goes through the combined curve first and then through its own curve, the result is mixed with the input colour by a factor "
        "(0 gives the input, 1 the curved colour), a curve with no points is the identity, outside its end points a curve holds the end values, and curves whose x values do not strictly increase or hold values that are not finite are refused.",
        "12 colour adjustments (single curves, all curves together, the order of the two stages, factors 0, 0.25, 0.5, 1, channels outside the curve ends) and 9 curves queried at 18 positions each (three of the curves have neighbouring points one floating-point step apart and are queried at those x values), plus 7 refused curves, against exact rational arithmetic",
        ["a channel goes through the combined curve and then its own curve", "the result is the input mixed with the curved colour by the factor", "an empty curve is the identity and the end values are held outside the end points",
         "straight lines join neighbouring curve points, also for a steep step and for points one floating-point step apart", "curves with equal, decreasing or not finite coordinates are refused, while x values one floating-point step apart are accepted"],
        "The part of the statement of D8-BLENDER-CENSUS-0482 that the curve test leaves unpinned: smooth (Bezier) curve segments, handle types, the black and white levels, the alpha channel, and the curve editor.",
        "narrowed to piecewise-linear channel curves with a mixing factor (ApplyRgbCurves, CurveValue); smooth segments and the editor are in D8-BLENDER-SPLITB-5317."),
    row("0464", "5318", ["VectorCurves", "CurveShape"],
        "The kernel adjusts the components of a vector with piecewise-linear curves, one curve per component, and mixes the result with the input vector by a factor (0 gives the input, 1 the curved vector); a curve with no points is the "
        "identity, outside its end points a curve holds the end values, and curves whose x values do not strictly increase or hold values that are not finite are refused.",
        "8 vector adjustments (single curves, three different curves, factors 0, 0.25, 0.75 and 1, components outside the curve ends) and 9 curves queried at 18 positions each (three of the curves have neighbouring points one floating-point step apart and are queried at those x values), plus 7 refused curves, against exact rational arithmetic",
        ["each component goes through its own curve", "the result is the input mixed with the curved vector by the factor", "an empty curve is the identity and the end values are held outside the end points",
         "curves with equal, decreasing or not finite coordinates are refused, while x values one floating-point step apart are accepted"],
        "The part of the statement of D8-BLENDER-CENSUS-0464 that the curve test leaves unpinned: smooth (Bezier) curve segments, the component ranges of the editor, image inputs and the resolution rule, and the curve editor.",
        "narrowed to piecewise-linear component curves with a mixing factor (ApplyVectorCurves, CurveValue); smooth segments and the editor are in D8-BLENDER-SPLITB-5318."),
    row("0503", "5319", "CoordTranslate",
        "The kernel moves texture coordinates by an offset: the point a texture is read at is the original point plus the offset, component by component.",
        "12 cases (four points with three offsets each, including the zero offset and negative components)",
        ["the new point is the point plus the offset in each component"],
        "The part of the statement of D8-BLENDER-CENSUS-0503 that the offset test leaves unpinned: the coordinate input and output sockets of the texture node, the offset socket types and their defaults.",
        "narrowed to the coordinate arithmetic (TranslateCoords); the node sockets are in D8-BLENDER-SPLITB-5319."),
    row("0502", "5320", "CoordScale",
        "The kernel scales texture coordinates about the origin component by component: the point a texture is read at has x, y and z multiplied by the scale's own x, y and z, a scale of 1 keeps the point and negative and zero scales are allowed.",
        "16 cases (four points with four scales each: the identity, mixed scale, a zero component, all negative)",
        ["each component of the point is multiplied by the matching component of the scale"],
        "The part of the statement of D8-BLENDER-CENSUS-0502 that the scale test leaves unpinned: the coordinate sockets of the texture node, the scale socket defaults, and scaling about a point other than the origin.",
        "narrowed to the coordinate arithmetic (ScaleCoords); sockets and other pivots are in D8-BLENDER-SPLITB-5320."),
    row("0501", "5321", "CoordRotate",
        "The kernel turns texture coordinates about the Z axis by an angle in radians (counter-clockwise seen from +Z): x' = x cos a - y sin a, y' = x sin a + y cos a, and z unchanged.",
        "32 cases (four points at eight angles: 0, pi/6, pi/4, pi/2, pi, -pi/3, 2.5 and 2 pi) against 60-digit Taylor series values of cosine and sine",
        ["x and y turn by the angle in the counter-clockwise sense and z stays as it is, for angles in both directions and beyond a quarter turn"],
        "The part of the statement of D8-BLENDER-CENSUS-0501 that the rotation test leaves unpinned: rotation about the X and Y axes and about an arbitrary axis, Euler angle input, and the sockets of the texture node.",
        "narrowed to the turn about the Z axis (RotateCoordsZ); other axes and sockets are in D8-BLENDER-SPLITB-5321."),
    row("1793", "5322", "SnapMedian",
        "The kernel gives the median point of a set of points as their arithmetic mean on each axis, independent of the order of the points, and refuses an empty set.",
        "9 point sets (one point, two, three with a distant third, the corners of a box, negative coordinates, a cluster with one far point, two orders of the same four points) against exact rational means",
        ["the median point is the mean of the coordinates on each axis", "the order of the points does not change it", "an empty set is refused"],
        "The part of the statement of D8-BLENDER-CENSUS-1793 that the median test leaves unpinned: choosing the median as the snap source in the snapping menu, the search for the closest target, and which parts of the moving item count as points.",
        "narrowed to the median point of a point set (MedianCenter); the snap source option and target search are in D8-BLENDER-SPLITB-5322."),
    row("1792", "5323", "SnapCenter",
        "The kernel gives the centre of a set of points as the midpoint between the smallest and the largest coordinate on each axis (the middle of the bounding box), independent of the order of the points, and refuses an empty set.",
        "9 point sets (one point, two, three with a distant third, the corners of a box, negative coordinates, a cluster with one far point, two orders of the same four points) against exact rational arithmetic",
        ["the centre is the midpoint of the smallest and largest coordinate on each axis", "the order of the points does not change it", "an empty set is refused"],
        "The part of the statement of D8-BLENDER-CENSUS-1792 that the centre test leaves unpinned: choosing the centre as the snap source in the snapping menu, the search for the closest target, and which parts of the moving item count as points.",
        "narrowed to the bounding-box centre of a point set (BoundsCenter); the snap source option and target search are in D8-BLENDER-SPLITB-5323."),
    row("1853", "5324", "AlignObjects",
        "The kernel aligns objects along one axis: each object is the interval it covers, the side chosen (low ends, middles or high ends) of every object is moved to the same side of the whole selection, of the active object or to a cursor position, "
        "the result is the shift for every object, and an empty list, an interval with its low end above its high end or not finite, an active index past the end (when the active object is the target) and a cursor that is not finite (when the cursor is the target) are refused.",
        "33 cases (23 alignments: three sides against selection, active object (second and last) and cursor, one object, an object of zero length, an unused active index (past the end, just past the end, in range) with the cursor target and unused cursors (not a number, infinite, minus infinity) with the selection and the active target; and 10 refusals, three of them for a low end of minus infinity), against exact rational arithmetic",
        ["the chosen side of every object lands on the same side of the whole selection (lowest low end, middle of the whole extent, highest high end)", "with the active object as target the side of that object is the place and its own shift is 0",
         "with the cursor as target the side of every object lands on the cursor position", "the active index is not looked at for other targets and the cursor is not looked at for other targets",
         "an empty list, a bad interval, an active index past the end and a cursor that is not finite are refused"],
        "The part of the statement of D8-BLENDER-CENSUS-1853 that the alignment test leaves unpinned: the operator's choice of bounding boxes of rotated and parented objects, alignment along all three axes in one call, the relative-to options "
        "other than selection, active and cursor, and the display of the operation.",
        "narrowed to the one-axis alignment shifts (AlignShifts); rotated and parented objects and multi-axis alignment are in D8-BLENDER-SPLITB-5324."),
]
