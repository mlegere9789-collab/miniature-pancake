#!/usr/bin/env python3
"""Row-level exhaustive mutation gate of the repair2 batch.

    repairtwo_rowgate.py <scratch root S> <worktree> <mutgate build dir> <out dir> <seed base> [row id ...]

Every row is gated alone: mutgate2 is run with the filter set to that row's own registered test only and with --lines restricted to the functions (line ranges)
that the row claims, every mutant the tool generates (no sampling), so that the reported kill rate counts only kills by the row's own test over only the code the
row claims. The claimed ranges are written out in CLAIMS below (one entry per row: file -> inclusive line ranges); a range is a whole function or a whole switch case
or the table line of the row's own setting, never a hand-picked subset of a function's lines. Python 3.9, standard library only.
"""
import json
import os
import subprocess
import sys

H = "dino8-kernel/include/dino8/kernel/"
TS = H + "transform_stack.h"
C88 = H + "command_prompt_census88.h"
C39 = H + "census39_textures.h"
C43 = H + "option_settings_census43.h"
C56 = H + "option_settings_census56.h"
ACAD = H + "acad_settings_table.h"
MODEL = H + "model_settings_table.h"
PROF = "dino8-kernel/src/interop_profile.cpp"
LISP = "dino8-app/src/script/Lisp.cpp"

# ---- transformation stack: the parts every command shares, and the branch of each command
TS_COMMON = [(27, 40), (43, 51), (57, 68), (70, 76), (84, 84), (122, 124), (126, 135)]
TS_BRANCH = {"addx": (85, 87), "addy": (85, 87), "addz": (85, 87), "add2": (88, 91), "mulx": (92, 95), "muly": (92, 95), "mulz": (92, 95), "mul2": (96, 100),
             "rotx": (101, 111), "roty": (101, 111), "rotz": (101, 111), "rot2": (101, 111), "xform": (112, 117), "ntr": (77, 83)}

# ---- settings models (census43 and census56 share one layout up to the Validate function)
S_SPLIT, S_PARSEINT, S_PARSEREAL, S_INRANGE, S_REALTEXT, S_INTINRANGE, S_JOINED = (88, 101), (103, 113), (115, 126), (128, 132), (134, 139), (141, 147), (149, 161)
V_HEAD = (163, 166)
C56_TAIL, C56_CLASS = (196, 199), (201, 285)
C43_TAIL, C43_CLASS = (213, 216), (218, 302)
C56_REAL = [S_SPLIT, S_PARSEREAL, S_INRANGE, S_REALTEXT, V_HEAD, (174, 179), C56_TAIL, C56_CLASS]

CLAIMS = {}


def add(rid, test, spec):
    CLAIMS[rid] = (test, spec)


for n, cmd, test in [(400, "addx", "GdlAddX"), (401, "addy", "GdlAddY"), (402, "addz", "GdlAddZ"), (403, "add2", "GdlAdd2"), (404, "mulx", "GdlMulX"), (405, "muly", "GdlMulY"),
                     (406, "mulz", "GdlMulZ"), (407, "mul2", "GdlMul2"), (408, "rotx", "GdlRotX"), (409, "roty", "GdlRotY"), (410, "rotz", "GdlRotZ"), (411, "rot2", "GdlRot2"),
                     (412, "xform", "GdlXform"), (413, "ntr", "GdlNtr")]:
    rng = TS_COMMON + [TS_BRANCH[cmd]] + ([(69, 69), (121, 121)] if cmd == "ntr" else [])
    add("D8-ARCHICAD-CENSUS-%04d" % n, "extra::FamCensusFiftyFour" + test, {TS: rng})

add("D8-RHINO-CENSUS-0289", "extra::FamCensusEightyEightResultWords", {C88: [(20, 39)]})
add("D8-RHINO-CENSUS-0292", "extra::FamCensusEightyEightGetPoint",
    {C88: [(41, 61), (72, 107), (116, 139), (190, 258)]})

add("D8-RHINO-CENSUS-0512", "extra::FamCensusThirtyNineProceduralNoise", {C39: [(42, 69)]})
add("D8-RHINO-CENSUS-0517", "extra::FamCensusThirtyNineProceduralSimpleBitmap", {C39: [(59, 65), (233, 254)]})

add("D8-RHINO-CENSUS-0034", "extra::FamCensusFortyThreeDistanceDisplayMode",
    {C43: [(49, 50), S_SPLIT, S_PARSEINT, S_INTINRANGE, V_HEAD, (171, 173), (180, 185), C43_TAIL, C43_CLASS, (311, 339)]})
add("D8-RHINO-CENSUS-0550", "extra::FamCensusFortyThreeDistanceDecimal",
    {C43: [(49, 49), S_SPLIT, V_HEAD, (180, 185), C43_TAIL, C43_CLASS, (311, 318)]})

add("D8-RHINO-CENSUS-0423", "extra::FamCensusFiftySixViewportRotation", {C56: [(59, 59)] + C56_REAL})
add("D8-RHINO-CENSUS-0452", "extra::FamCensusFiftySixLoftRefitTolerance", {C56: [(62, 62)] + C56_REAL})
add("D8-RHINO-CENSUS-0467", "extra::FamCensusFiftySixExtrudeDirection",
    {C56: [(71, 71), S_SPLIT, S_PARSEREAL, S_INRANGE, S_REALTEXT, S_JOINED, V_HEAD, (193, 195), C56_TAIL, C56_CLASS]})
add("D8-RHINO-CENSUS-0495", "extra::FamCensusFiftySixMaterialMetallic", {C56: [(73, 73), (293, 293)] + C56_REAL})
add("D8-RHINO-CENSUS-0496", "extra::FamCensusFiftySixMaterialRoughness", {C56: [(74, 74), (296, 296)] + C56_REAL})
add("D8-RHINO-CENSUS-0497", "extra::FamCensusFiftySixMaterialOpacity", {C56: [(75, 75), (299, 299)] + C56_REAL})
add("D8-RHINO-CENSUS-0498", "extra::FamCensusFiftySixMaterialIndexOfRefraction", {C56: [(76, 76), (302, 304)] + C56_REAL})
add("D8-RHINO-CENSUS-0499", "extra::FamCensusFiftySixMaterialEmission", {C56: [(77, 77)] + C56_REAL})
add("D8-RHINO-CENSUS-0500", "extra::FamCensusFiftySixMaterialBumpDepth", {C56: [(78, 78)] + C56_REAL})

ACAD_COMMON = (94, 191)
MODEL_TEXT = [(36, 41), (100, 108), (173, 182), (192, 194), (257, 267)]
add("D8-AUTOCAD-CENSUS-0532", "extra::FamCensusFiftyThreeAcadShpname", {ACAD: [(89, 89), ACAD_COMMON], MODEL: MODEL_TEXT})
add("D8-AUTOCAD-CENSUS-0585", "extra::FamCensusFiftyThreeAcadUcsname", {ACAD: [(90, 90), ACAD_COMMON], MODEL: MODEL_TEXT})

# 2416 claims the setup list (find, modify, get, undo, redo) and the value check of one option; the inter-option rules (RulesHold and its use at line 157) and the
# profile's own history (lines 159, 160 and Undo and Redo of the profile, lines 165 to 179) are used by other rows, and no clause of this row claims them.
add("D8-REVIT-CENSUS-2416", "extra::FamExchangeSettingsRevit2416",
    {PROF: [(14, 25), (36, 39), (66, 120), (123, 135), (147, 156), (158, 158), (161, 163), (216, 218), (299, 322), (363, 378), (386, 402)]})

# Lisp rows: the directory helpers (MakeDirectory), the argument and string checks, the path resolution and the row's own function
LISP_HELP = [(115, 117), (126, 129), (1835, 1841)]
add("D8-AUTOCAD-LISP-0341", "extra::Sq14ScriptLisp0341VlMkdir", {LISP: LISP_HELP + [(1939, 1944), (3350, 3353)]})
add("D8-AUTOCAD-LISP-0519", "extra::Sq14ScriptLisp0519FileMkdir", {LISP: LISP_HELP + [(1939, 1944), (3355, 3358)]})
add("D8-AUTOCAD-LISP-0522", "extra::Sq14ScriptLisp0522FileRmdir", {LISP: LISP_HELP + [(3360, 3367)]})
add("D8-AUTOCAD-LISP-0136", "extra::Sq19ScriptLisp0136Command", {LISP: [(1947, 1953), (1955, 1981), (2530, 2534)]})
add("D8-AUTOCAD-LISP-0314", "extra::Sq19ScriptLisp0314VlCmdf", {LISP: [(1947, 1953), (1955, 1981), (2537, 2541)]})


def merged(ranges):
    out = []
    for a, b in sorted(set(ranges)):
        if out and a <= out[-1][1] + 1:
            out[-1] = (out[-1][0], max(out[-1][1], b))
        else:
            out.append((a, b))
    return out


def main():
    S, wt, build, outdir, seed0 = sys.argv[1:6]
    want = sys.argv[6:] or list(CLAIMS)
    os.makedirs(outdir, exist_ok=True)
    for idx, rid in enumerate(CLAIMS):
        if rid not in want:
            continue
        test, spec = CLAIMS[rid]
        out = os.path.join(outdir, rid + ".json")
        cmd = ["python3", os.path.join(S, "kb", "mutgate2.py"), "--worktree", wt, "--build", build, "--filter", test, "--files"] + list(spec)
        for f, rng in spec.items():
            cmd += ["--lines", f + ":" + ",".join("%d-%d" % r for r in merged(rng))]
        cmd += ["--max", "6000", "--max-per-line", "100", "--seed", str(int(seed0) + idx), "--jobs", "1", "--build-jobs", "2", "--out", out]
        print("ROW", rid, flush=True)
        r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True)
        open(out + ".log", "w").write(r.stdout)
        try:
            d = json.load(open(out))
            print("  %s tried %d killed %d survived %d compile_failed %d rate %s" % (rid, d["mutants_tried"], d["killed"], d["survived"], d["compile_failed"], d["kill_rate"]), flush=True)
        except Exception as e:  # noqa: BLE001
            print("  %s FAILED: %s" % (rid, e), flush=True)
            print(r.stdout[-600:], flush=True)


if __name__ == "__main__":
    main()
