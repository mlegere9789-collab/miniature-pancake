#!/usr/bin/env python3
"""Applies the CADNEXT batch to the Register: narrows four cad-2d and two Revit residual SPLIT rows to what the tests pin, sets their acceptance, adds one
notes line each and creates the open remainder rows (uncredited).  Idempotent: run it again and nothing changes.  Python 3.9, standard library only."""
import json
import os

ROOT = os.path.normpath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
NOTE_DATE = "P2 cadnext 2026-12-23"
CAD = os.path.join(ROOT, "parity", "register", "autocad", "SPLIT.jsonl")
REV = os.path.join(ROOT, "parity", "register", "revit", "SPLIT.jsonl")
TOL = "TOLERANCE"
DATA = "sq29_cadnext_tests.cpp with data/sq29_cadnext_data.h (gen_cadnext.py)"

ROWS = [
    {
        "file": CAD, "id": "D8-AUTOCAD-SPLIT-0011", "remainder": "D8-AUTOCAD-SPLITB-4001", "test": "extra::Sq29CadnextPolarEntryAbsoluteRelativeAnglesAndBearings",
        "statement": "The kernel parser of a typed polar point written distance, angle bracket, angle: without an at sign the point is at that distance in that direction from the origin whatever the last point is, with an at sign it is measured from the last point, a negative distance goes the opposite way, a distance of zero gives the base point and blanks round the parts do not matter; the angle is read as a prompt angle (a bare number in the angle unit of the drawing: degrees, grads or radians; the suffixes d with minutes and seconds, g and r; bearings N or S, 0 to 90 degrees, E or W, which no unit changes; a negative degree keeping its sign for minutes and seconds), measured from the base direction of the drawing and counter-clockwise or clockwise as set; anything that is not distance, one bracket and an angle, a distance that is not a finite number, a malformed degrees-minutes-seconds angle, an unknown suffix or a bearing outside 0 to 90 degrees or without east or west is refused and leaves the output point untouched.",
        "corpus": DATA + ": 242 accepted entries (absolute and relative, leading blanks, every angle form, bearings, the five angle units, base direction and clockwise sense, bearings and the d, g and r suffixes each combined with non-zero base directions, both senses and the angle units 0, 2 and 3) and 33 refusals",
        "tolerance": {"class": TOL, "threshold": "points within 1e-12 (relative to the coordinate, at least absolute) of the polar closed form; refusals leave the sentinel point exactly unchanged"},
        "remainder_text": "Everything in the statement of D8-AUTOCAD-SPLIT-0011 that its test leaves unpinned: spherical entry with a second angle, the asterisk prefix that makes an entry relative to the world coordinate system, entry relative to a user coordinate system, the dynamic input tooltips, absolute entry at prompts other than the first points of a line, angles that are not finite numbers (not specified here), and the entry of polar points by pointing.",
        "note": "narrowed to the kernel polar-point parser (ParsePolarEntry with ParseAngleInput); spherical entry, world-relative prefix, user systems and tooltips are in D8-AUTOCAD-SPLITB-4001.",
    },
    {
        "file": CAD, "id": "D8-AUTOCAD-SPLIT-0036", "remainder": "D8-AUTOCAD-SPLITB-4002", "test": "extra::Sq29CadnextRotateAboutAxisThroughPointWithReferenceAngle",
        "statement": "The turn of points about a 3-D axis in the kernel: a point turned by an angle about the X, Y or Z axis through any point, or about any axis through a point given by a unit direction (the form that two picked points, the view direction or the last axis reduce to), lands where the right-hand-rule rotation puts it (a point on the axis stays, a full turn comes back, the reversed axis turns the other way, negative angles and angles beyond a turn work); with a reference angle the turn is the new angle less the reference angle.",
        "corpus": DATA + ": 67 turns (axes through the origin and through points, 3-4-5 and cube-diagonal axes, view directions, reference angles, 40 seeded random axes, points and angles) against unit-quaternion rotation",
        "tolerance": {"class": TOL, "threshold": "rotated points and the reference turn within 1e-12 (relative to the coordinate, at least absolute) of the quaternion result"},
        "remainder_text": "Everything in the statement of D8-AUTOCAD-SPLIT-0036 that its test leaves unpinned: choosing the axis by picking an object, reusing the last axis, taking the view direction from the current view, picking the reference angle with points, the prompt flow, and turning real objects (curves, text, blocks) rather than bare points.",
        "note": "narrowed to the rotation of points about an axis through a point and the reference turn (RotateAbout, ReferenceRotation); axis picking, last axis, view direction from the view and real objects are in D8-AUTOCAD-SPLITB-4002.",
    },
    {
        "file": CAD, "id": "D8-AUTOCAD-SPLIT-0034", "remainder": "D8-AUTOCAD-SPLITB-4003", "test": "extra::Sq29CadnextChangePropertiesLinetypeLineweightThicknessTransparencyMaterial",
        "statement": "The properties option of the legacy change command in the kernel for linetype, linetype scale, lineweight, thickness, transparency, material and annotative state: a linetype or material that is loaded is taken in any case and stored with the loaded spelling, any other name is refused; a scale must be a positive finite number; a lineweight is BYLAYER, BYBLOCK, DEFAULT or one of the 24 standard widths from 0 to 2.11 millimetres (kept in hundredths of a millimetre); a thickness is any finite number; a transparency is BYLAYER, BYBLOCK or a whole percentage from 0 to 90; annotative takes yes, y, no or n in any case; the property names are not case sensitive, and an unknown property or a refused value changes nothing.",
        "corpus": DATA + ": 169 property changes against an object with every field set to a non-default value (accepted and refused values of each property, both sides of the limits 0 and 90 percent, all 24 standard widths each with its refused neighbours one hundredth above and below, the width 0.50 typed on an object that starts at 0.25, annotative yes and no typed on objects that start annotative and not annotative, with refused values on both)",
        "tolerance": {"class": "EXACT", "threshold": "every field of the changed object equals the oracle exactly (numbers parsed from the same decimal text)"},
        "remainder_text": "Everything in the statement of D8-AUTOCAD-SPLIT-0034 that its test leaves unpinned: lineweights typed between hundredths of a millimetre (rounding), the prompt flow of the command, material assignment from a library, annotative scale lists, the change point and text options, and the effect of the property changes on drawn objects.",
        "note": "narrowed to the properties option for linetype, scale, lineweight, thickness, transparency, material and annotative (ChangeProperty); rounding of typed widths, prompts and drawn effects are in D8-AUTOCAD-SPLITB-4003.",
    },
    {
        "file": CAD, "id": "D8-AUTOCAD-SPLIT-0007", "remainder": "D8-AUTOCAD-SPLITB-4004", "test": "extra::Sq29CadnextEllipseSemiAxesAndEllipticalArcsOfScaledBlocks",
        "statement": "The geometry of ellipses in the kernel: for an ellipse given by its centre and the images of the unit vectors, the major and minor semi-axes and the direction of the major axis (0 up to 180 degrees) for ellipses turned to any direction, started at any phase, drawn in either sense, flat or very elongated; and an arc or circle inside a block placed with unequal scales (also mirrored, turned and moved) becomes an elliptical arc over the same sweep whose start and end points are the images of the original ones, a circle or an arc of equal start and end angle giving a full turn, with the semi-axes the singular values of the placement map times the radius, while equal scales (to within 1e-12, mirrored or not) keep an arc an arc and a circle a circle, with the centre the image of the centre, the radius the radius times the scale size and the end angles of an arc those of the images of its end points (the old end point starting the new arc when mirrored).",
        "corpus": DATA + ": 26 ellipses (directions 0 to 200 and negative, near 0 and near 180, phases, mirrored sense, flat and elongated), 17 exploded arcs and circles (scales, mirror, turn, move, arcs through zero, full turns) and 140 blocks with equal scales (arcs through zero, turns, moves, mirrors, circles) checked for kind, centre, radius and arc angles",
        "tolerance": {"class": TOL, "threshold": "axes within 1e-12 relative (1e-9 for a minor axis, 1e-11 after an explode), directions within 1e-8 degrees and folded below 180, points within 1e-12 of the closed form; equal-scale centre and radius within 1e-9 relative, angles within 1e-9 degrees"},
        "remainder_text": "Everything in the statement of D8-AUTOCAD-SPLIT-0007 that its test leaves unpinned: creating an ellipse from axis end points plus a distance, the rotation option, the start and end parameter and included-angle modes, isometric circles, ellipses that are equal-scale images (circles), the other contents of blocks (lines, ellipses, inherited properties), and blocks with a zero scale or scales smaller than about 1e-154.",
        "note": "narrowed to the semi-axes of an ellipse and the elliptical arc a block with unequal scales explodes to (EllipseSemiAxes, ExplodeBlock); creation options, parameter modes and isometric circles are in D8-AUTOCAD-SPLITB-4004.",
    },
    {
        "file": REV, "id": "D8-REVIT-SPLIT-0016", "remainder": "D8-REVIT-SPLITB-4006", "test": "extra::Sq29CadnextRepeatedStairRisersFollowTheLevelHeights",
        "statement": "The riser counts of a stair repeated on several levels in the kernel follow the level heights: a level keeps the base riser count while its riser lies within the allowed range (both limits included, rounding slack 1e-12) and otherwise gets the smallest count whose riser does not exceed the largest riser (a quotient less than 1e-9 above a whole count rounds down), for positive level heights; the risers of every level divide its height equally, and each level is decided on its own, so evaluating the list again with one changed height changes that level's entry only.",
        "corpus": DATA + ": 27 height lists (three levels, both limits and their neighbours, slack boundaries 0.5e-12 and 2e-12 and the slack as a double, tiny risers, quotient boundaries 0.9e-9, 1.1e-9, 5e-10 and 2e-9, a changed level before and after, empty list) and three 401-height sweeps from 2.00 to 6.00 with exact rational counts",
        "tolerance": {"class": TOL, "threshold": "riser counts equal exactly; risers and their sum within 1e-12 of the exact rational values"},
        "remainder_text": "Everything in the statement of D8-REVIT-SPLIT-0016 that its test leaves unpinned: alignment of the repeated stairs by mid-landing or run start, grouping and level selection, the repeated stairs actually updating inside a model when a level height changes, and the allowed riser range being taken from the stair type, and level heights that are zero or negative.",
        "note": "narrowed to the per-level riser rule re-evaluated for changed level heights (MultistoryRisers); alignment, level selection and updating inside a model are in D8-REVIT-SPLITB-4006.",
    },
    {
        "file": REV, "id": "D8-REVIT-SPLIT-0023", "remainder": "D8-REVIT-SPLITB-4007", "test": "extra::Sq29CadnextRoomNumbersSkipHandTypedAndFormatWide",
        "statement": "Room number sequences in the kernel: a sequence starts at its start value and advances by its step (a step of zero or below advances by one), each non-negative number written as prefix, zero-padded number of at least the digit count (any digit count, 30, 31, 32 and 40 tested; never truncated, unpadded for zero digits) and suffix; numbers already in use, compared as whole texts with prefix and suffix, are skipped without counting among the rooms and a number of another spelling is not a clash; every partition starts from its own start value, and asking again with the same rule and the same numbers in use gives the same sequence, which is what renumbering after an edit relies on.",
        "corpus": DATA + ": 30 sequences (padding, wide numbers, paddings of 30, 31, 32 and 40 digits, steps, prefixes and suffixes, skipped numbers, partitions, a 120-room run with every seventh number taken) and 19 formatted numbers (digit counts 0 to 100, including 29 to 33, 40, 64 and 100)",
        "tolerance": {"class": "EXACT", "threshold": "number texts equal the oracle lists exactly"},
        "remainder_text": "Everything in the statement of D8-REVIT-SPLIT-0023 that its test leaves unpinned: the numbering dialog, assigning rooms to partitions by level or any parameter inside a model, renumbering real rooms after edits, the collision rules of the product, incrementing numbers that contain letters or hyphens, negative numbers (the sign counts in the width) and negative digit counts.",
        "note": "narrowed to the number sequence rule with skipped numbers, partitions as separate starts and repeatable renumbering (NumberRooms, FormatNumber); the dialog, model partitions and real renumbering are in D8-REVIT-SPLITB-4007.",
    },
]


def main():
    by_file = {}
    for spec in ROWS:
        by_file.setdefault(spec["file"], []).append(spec)
    total = 0
    for path, specs in by_file.items():
        with open(path, encoding="utf-8") as f:
            lines = [l.rstrip("\n") for l in f]
        rows = [json.loads(l) if l.strip() else None for l in lines]
        by_id = {r["id"]: i for i, r in enumerate(rows) if r}
        for spec in specs:
            r = rows[by_id[spec["id"]]]
            r["statement"] = spec["statement"]
            r["acceptance"] = [{"test_id": spec["test"], "corpus": spec["corpus"], "tolerance": spec["tolerance"]}]
            note = r.get("notes", "")
            base_note = note.split(NOTE_DATE)[0].rstrip()
            r["notes"] = (base_note + " " if base_note else "") + NOTE_DATE + ": " + spec["note"]
            rem_id = spec["remainder"]
            rem = {
                "id": rem_id, "program": r["program"], "statement": spec["remainder_text"], "source": r["source"], "tier_now": r["tier_now"], "target": r["target"],
                "superiority": r["superiority"],
                "acceptance": [{"test_id": "T-" + rem_id, "corpus": "to be set by the squad from the parent row statement and notes",
                                "tolerance": {"class": "BEHAVIOURAL", "threshold": "every clause named in the statement gets a test that fails when that behaviour is removed"}}],
                "budget_ref": None, "factory": r["factory"], "domain": "SPLIT", "alias_of": None, "status": "open", "evidence": None,
                "notes": "SPLIT 2026-12-23 by P2 cadnext: parent " + spec["id"] + " is narrowed to the behaviour its test pins; the remainder named here is open.",
            }
            if rem_id in by_id:
                rows[by_id[rem_id]] = rem
            else:
                rows.append(rem)
                by_id[rem_id] = len(rows) - 1
            total += 1
        with open(path, "w", encoding="utf-8") as f:
            f.write("\n".join(json.dumps(r, ensure_ascii=False) if r else "" for r in rows) + "\n")
    print("applied %d rows" % total)


if __name__ == "__main__":
    main()
