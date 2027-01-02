#!/usr/bin/env python3
"""Repair round 3 (lane 4): survivor labels, gate map and manifest for eight held rows. Standard library only.
Usage: make_repairthree_records.py <repo root>. Fails when a survivor has no written label."""
import json, os, sys

ROOT = sys.argv[1] if len(sys.argv) > 1 else "."
GATE = "parity/qc/w0_p2_repair3_gate/"
SHAPE = "dino8-kernel/include/dino8/kernel/cad2d_sq23_shape.h"
BREP = "dino8-kernel/src/brep.cpp"

BLANK = ("Trim: the left loop can stop one character early (or one past the end) only when a single blank character is left; the right loop then removes "
         "that character (or s[size] is the terminating NUL, which is not a blank), so the result is the same string")
shape_rules = {
    73: BLANK,
    74: "Trim right loop, e >= b: defined results equal (an all-blank string ends up empty either way); the only difference is the read of one byte before the buffer "
        "for an empty string, inside the std::string object itself; a run under -fsanitize=address,undefined (parity/qc/w0_p2_repair3_gate/asan_repair3_shape.json) reports nothing",
    85: "ReadNum: a single character '0' read as hexadecimal or as decimal is the value 0 either way",
    93: "ReadNum: the branch is reachable only with a decimal digit (d <= 9) when hex is false, because the letter branches need hex, so d > 9 is never true there",
    148: "ParseShpSource: number and count are assigned by ReadNum before any read of them; the initial values are never read",
    157: "ParseShpSource: start_line is written and never read",
    169: "ParseShpSource: the extra pass at pos == size sees an empty item, which is skipped, then leaves the loop",
    173: "ParseShpSource: v is assigned by ReadNum before it is read; the initial value is never read",
    216: "Arc: cos is an even function, so cos(x / -180) equals cos(-x / 180) exactly in IEEE arithmetic",
    332: "octant arc: cos is an even function, so the sign of the divisor does not change the result",
    254: "Run: b is a uint8_t, so b != -14 is always true, and the skip flag is then reset for every byte including 14, whose own case sets it again",
    255: "Run: a byte of 15 is a vector of length 0 (no move) and, sent to the switch instead, has no case: the same effect",
    528: "MakeShapeFromStrokes: starting the loop at 0 adds go(true, first point), a move of zero length that adds no step",
    500: "MakeShapeFromStrokes: a first of 256 is then refused by the later 'too many sub-shapes' check, but with a different message",
}
for ln in (267, 270, 275, 279, 286, 293, 297, 301, 308, 318, 325, 334, 344, 356, 360):
    shape_rules[ln] = "Run: the switch is the last statement of the loop body, so a continue behaves as the break it replaces"
clamp = ("MakeShapeFromStrokes: clamping a step: for every integer dx the mutated comparison gives the same value (dx itself inside, 127 or -127 at and beyond the bounds), "
         "so the step sequence is identical")
for ln in (507, 508):
    shape_rules[ln] = clamp

def label(path, survivors, rules, fname, extra=None):
    out, missing = [], []
    for s in survivors:
        ln = s["line"]
        txt = rules.get(ln)
        if extra and (ln, s.get("operator")) in extra:
            txt = extra[(ln, s.get("operator"))]
        if not txt:
            missing.append((ln, s.get("operator"), s.get("mutated", "").strip()[:80]))
            continue
        out.append("equivalent: %s line %d, %s to %s: %s" % (fname, ln, s["original"].strip()[:60], s["mutated"].strip()[:60], txt))
    return out, missing

def load(p):
    with open(os.path.join(ROOT, p)) as f:
        return json.load(f)

gs = load(GATE + "repair3_shape_header.json")
gb = load(GATE + "repair3_brep_transform.json")
brep_rules = {1120: "Brep::Transform: a determinant of exactly 0 is refused before this line (|det| > 1e-9 x product of the column lengths is required), so 'det < 0' and 'det <= 0' are the same test here"}
ls, ms = label(GATE, gs["survivors"], shape_rules, "cad2d_sq23_shape.h")
lb, mb = label(GATE, gb["survivors"], brep_rules, "brep.cpp")
if ms or mb:
    print("UNLABELLED", ms, mb)
    sys.exit(1)
with open(os.path.join(ROOT, GATE + "survivors_repair3_lane4.json"), "w") as f:
    json.dump(ls + lb, f, indent=1)

def rate(g):
    valid = g["mutants_tried"] - g["compile_failed"]
    return valid, g["killed"], round(g["killed"] / valid, 4)

rows = {
    "D8-SKETCHUP-EDIT-0009": (["extra::SuRotateTransformsABoxByTheClosedFormRotationAboutAVerticalAxis", "extra::SuTransformRefusesNanAndCollapsedMapsAndKeepsTinyScales"], BREP, "repair3_brep_transform", gb, lb),
    "D8-SKETCHUP-EDIT-0013": (["extra::SuScaleTransformsABoxUniformlyThenAlongOneAxisByTheClosedForm", "extra::SuTransformRefusesNanAndCollapsedMapsAndKeepsTinyScales"], BREP, "repair3_brep_transform", gb, lb),
    "D8-SKETCHUP-EDIT-0017": (["extra::SuFlipMirrorsABoxAboutAPlaneWithADeterminantOfMinusOneAndAnOutwardShell", "extra::SuTransformRefusesNanAndCollapsedMapsAndKeepsTinyScales"], BREP, "repair3_brep_transform", gb, lb),
    "D8-SKETCHUP-EDIT-0018": (["extra::SuFlipAlongEachAxisNegatesExactlyThatAxis", "extra::SuTransformRefusesNanAndCollapsedMapsAndKeepsTinyScales"], BREP, "repair3_brep_transform", gb, lb),
    "D8-AUTOCAD-TEXT-0049": (["extra::Sq23ShpCodesMovesPenScaleEnd", "extra::Sq23ShpCodesStackSubshapeFlag", "extra::Sq23ShpCodesArcs", "extra::Sq23Repair3ShpEveryCodeAtTheEndOfItsBytes", "extra::Sq23Repair3ShpFlagScaleAndNesting"], SHAPE, "repair3_shape_header", gs, ls),
    "D8-AUTOCAD-TEXT-0050": (["extra::Sq23ShpFontReadsShapeZeroAndCharacterShapes", "extra::Sq23ShpFontLineFeedSetsLineSpacing", "extra::Sq23Repair3ShpNumbersHeadersAndErrors", "extra::Sq23Repair3ShpFontLayoutGuards"], SHAPE, "repair3_shape_header", gs, ls),
    "D8-AUTOCAD-TEXT-0057": (["extra::Sq23ShpPenShiftAndScaleMakeSuperscripts", "extra::Sq23Repair3ShpFontLayoutGuards"], SHAPE, "repair3_shape_header", gs, ls),
    "D8-AUTOCAD-EXPRESS-0038": (["extra::Sq23ShpMakeShapeBytesAndIgnoredGeometry", "extra::Sq23ShpMakeShapeSplitsAtTheSizeLimit", "extra::Sq23Repair3ShpMakeShapePackingAndLimits"], SHAPE, "repair3_shape_header", gs, ls),
}
scope = {
    "repair3_brep_transform": "exhaustive over every valid mutant of dino8-kernel/src/brep.cpp lines 1086-1143 (Brep::Transform: the NaN and singular refusals, the call into the openNURBS transform and the orientation fix-up for a reflection; the side-table re-expression after line 1143 is not claimed by the rows); max-per-line 99, seed 5151, at the branch code tip",
    "repair3_shape_header": "exhaustive over every valid mutant of dino8-kernel/include/dino8/kernel/cad2d_sq23_shape.h lines 1-576 (the whole header: number syntax, parser, interpreter, font loading, layout and shape making); max-per-line 99, seed 5252, at the branch code tip",
}
lines, manifest_rows = [], []
for rid, (tests, f, gname, g, lab) in rows.items():
    valid, killed, r = rate(g)
    lines.append(json.dumps({"row": rid, "tests": tests, "files": [f], "gate_files": [GATE + gname + ".json"], "gate_kill_rate": r, "gate_mutants": valid,
                             "gate_group": gname, "gate_scope": scope[gname], "survivors_justified": lab, "own_mutants": 0, "own_killed": 0}))
mp = os.path.join(ROOT, "parity/qc/w0_p2_repair3_mutants.jsonl")
with open(mp) as fh:
    keep = [l for l in fh.read().split("\n") if l.strip() and json.loads(l)["row"] not in rows]
with open(mp, "w") as fh:
    fh.write("\n".join(keep + lines) + "\n")
clauses = {
    "D8-SKETCHUP-EDIT-0009": ["the rotation matrix and the eight corners equal the closed form, volume and outward shell are kept", "Brep::Transform refuses a NaN coefficient and a collapsed or nearly collapsed map by the relative determinant test and accepts genuine small scales"],
    "D8-SKETCHUP-EDIT-0013": ["the scale matrix, the corners and the volumes equal the closed form", "Brep::Transform refuses a NaN coefficient and a collapsed or nearly collapsed map by the relative determinant test and accepts genuine small scales"],
    "D8-SKETCHUP-EDIT-0017": ["the mirror matrix, the corners, the positive volume and the outward shell equal the closed form", "Brep::Transform refuses a NaN coefficient and a collapsed or nearly collapsed map by the relative determinant test and accepts genuine small scales"],
    "D8-SKETCHUP-EDIT-0018": ["the flip matrices and corners negate exactly the named axis", "Brep::Transform refuses a NaN coefficient and a collapsed or nearly collapsed map by the relative determinant test and accepts genuine small scales"],
    "D8-AUTOCAD-TEXT-0049": ["the special codes 0 to 10 and 12 to 14 move the pen as stated and give the stack messages", "each code at the end of its bytes and one byte short, the flag before each command, the scale on every component, bulge arc centres and the nesting limit"],
    "D8-AUTOCAD-TEXT-0050": ["a font reads shape 0 and the character shapes; the line feed shape sets the line spacing", "the number syntax, header faults and error messages of the shape text", "the layout scales to the text height, lists missing characters and reports shape errors"],
    "D8-AUTOCAD-TEXT-0057": ["pen shift and scale shapes make superscripts and subscripts", "the layout scales shapes by the text height and reports shape errors"],
    "D8-AUTOCAD-EXPRESS-0038": ["a shape is made from lines and polylines, ignoring points and zero-length segments, split at the size limit", "packing tables at small limits and the default limit, step clamping, units and sub-shape numbers"],
}
for rid, (tests, f, gname, g, lab) in rows.items():
    manifest_rows.append({"id": rid, "tests": tests, "clauses": [{"id": str(i + 1), "text": t} for i, t in enumerate(clauses[rid])],
                          "gate_files": [GATE + gname + ".json"], "own_mutants": 0, "own_killed": 0})
with open(os.path.join(ROOT, "tools/xo/batch_repair3.json"), "w") as fh:
    json.dump({"batch_id": "repair3-lane4", "branch": "w0-p2-repair3", "legacy": False,
               "allow_test_edits": ["dino8-kernel/tests/extra/sudraw_transform_tests.cpp:clause tag comments only",
                                    "dino8-kernel/tests/extra/sq23_drafting_shape_codes_tests.cpp:clause tag comments only",
                                    "dino8-kernel/tests/extra/sq23_drafting_shape_font_tests.cpp:clause tag comments only"],
               "rows": manifest_rows}, fh, indent=1)
print("records written; shape", rate(gs), "transform", rate(gb))
