#!/usr/bin/env python3
"""Writes tools/xo/batch_cadnext.json (presubmit manifest) from the clause lists below and copies the final gate JSONs into parity/qc/w0_p2_cadnext_gate/.
usage: make_manifest_cadnext.py <gate dir holding <row id>.json files>"""
import json
import os
import shutil
import sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
TESTS = {
    "D8-AUTOCAD-SPLIT-0011": "Sq29CadnextPolarEntryAbsoluteRelativeAnglesAndBearings",
    "D8-AUTOCAD-SPLIT-0036": "Sq29CadnextRotateAboutAxisThroughPointWithReferenceAngle",
    "D8-AUTOCAD-SPLIT-0034": "Sq29CadnextChangePropertiesLinetypeLineweightThicknessTransparencyMaterial",
    "D8-AUTOCAD-SPLIT-0007": "Sq29CadnextEllipseSemiAxesAndEllipticalArcsOfScaledBlocks",
    "D8-REVIT-SPLIT-0016": "Sq29CadnextRepeatedStairRisersFollowTheLevelHeights",
    "D8-REVIT-SPLIT-0023": "Sq29CadnextRoomNumbersSkipHandTypedAndFormatWide",
}
SPLITB = {"D8-AUTOCAD-SPLIT-0011": "D8-AUTOCAD-SPLITB-4001", "D8-AUTOCAD-SPLIT-0036": "D8-AUTOCAD-SPLITB-4002", "D8-AUTOCAD-SPLIT-0034": "D8-AUTOCAD-SPLITB-4003",
          "D8-AUTOCAD-SPLIT-0007": "D8-AUTOCAD-SPLITB-4004", "D8-REVIT-SPLIT-0016": "D8-REVIT-SPLITB-4006", "D8-REVIT-SPLIT-0023": "D8-REVIT-SPLITB-4007"}
CLAUSES = {
    "D8-AUTOCAD-SPLIT-0011": ["absolute polar entry from the origin: sign, zero distance, blanks, independent of the last point",
                              "relative polar entry from the last point", "angle forms: unit-dependent bare numbers, suffixes d (minutes, seconds), g, r, bearings, negative degrees",
                              "base direction and clockwise sense", "refusals leave the output point untouched"],
    "D8-AUTOCAD-SPLIT-0036": ["rotation of a point about the X, Y, Z or any unit axis through a point follows the right-hand rule", "reference angle: the turn is the new angle less the reference angle"],
    "D8-AUTOCAD-SPLIT-0034": ["linetype: loaded names in any case, loaded spelling stored, others refused", "linetype scale: positive finite numbers only",
                              "lineweight: BYLAYER, BYBLOCK, DEFAULT or a standard width in hundredths of a millimetre", "thickness: any finite number", "transparency: BYLAYER, BYBLOCK or 0 to 90 whole percent",
                              "material and annotative values; unknown property or refused value changes nothing"],
    "D8-AUTOCAD-SPLIT-0007": ["semi-axes and major axis direction of an ellipse given by centre and the images of the unit vectors", "an arc or circle of a block with unequal scales explodes to an elliptical arc over the same sweep with the images of the start and end points", "equal scales keep an arc an arc and a circle a circle, with the image centre, the scaled radius and the image end angles"],
    "D8-REVIT-SPLIT-0016": ["base riser count kept while the riser is in range, recomputed to the smallest count otherwise, with the stated slacks, for positive level heights", "risers divide the level height and each level is decided on its own"],
    "D8-REVIT-SPLIT-0023": ["sequence from start by step with prefix, padded non-negative number of any digit count and suffix, repeatable", "numbers in use are skipped as whole texts, partitions start separately"],
}


# hand-written mutants (own_mutants_cadnext.py): the groups with fewer than 20 generated mutants, and extra ones for the polar angles and the lineweight table (no generated mutants in its initialiser)
OWN = {"D8-AUTOCAD-SPLIT-0036": (9, 9), "D8-REVIT-SPLIT-0016": (9, 9), "D8-REVIT-SPLIT-0023": (10, 10), "D8-AUTOCAD-SPLIT-0011": (10, 10), "D8-AUTOCAD-SPLIT-0034": (24, 24)}


def main():
    src = sys.argv[1]
    out_dir = os.path.join(ROOT, "parity", "qc", "w0_p2_cadnext_gate")
    os.makedirs(out_dir, exist_ok=True)
    rows = []
    for rid in sorted(TESTS):
        files = sorted(f for f in os.listdir(src) if f.startswith(rid + "__") and f.endswith(".json"))
        assert len(files) == 1, (rid, files)
        shutil.copyfile(os.path.join(src, files[0]), os.path.join(out_dir, rid + ".json"))  # byte-identical copy of the gate output
        gate = ["parity/qc/w0_p2_cadnext_gate/" + rid + ".json"]
        rows.append({"id": rid, "tests": ["extra::" + TESTS[rid]], "clauses": [{"id": str(i + 1), "text": c} for i, c in enumerate(CLAUSES[rid])], "gate_files": gate, "own_mutants": OWN.get(rid, (0, 0))[0], "own_killed": OWN.get(rid, (0, 0))[1]})
    man = {"batch_id": "p2-cadnext", "branch": "w0-p2-cadnext", "split_rows": sorted(SPLITB.values()), "legacy": False, "rows": rows}
    with open(os.path.join(ROOT, "tools", "xo", "batch_cadnext.json"), "w") as f:
        json.dump(man, f, indent=1)
        f.write("\n")
    print("wrote manifest with %d rows" % len(rows))


if __name__ == "__main__":
    main()
