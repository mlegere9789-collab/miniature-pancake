#!/usr/bin/env python3
"""Writes the presubmit manifest and the QC mutants record of the enscape family from enscape_rows.json and the gate JSONs.

    python3 tools/xo/family_harness/make_manifest_enscape.py --gatedir DIR --seed N [--survivors survivors.json]

DIR holds <tag>_<group>_<seed>.json for the groups sq29, sq21, calc, ies, post, small, out, cam, grade, rm, anim (see the claims table below).
Outputs: tools/xo/batch_enscape.json, parity/qc/w0_p2_enscape_gate/<group>.json (copies of the gate JSONs, byte for byte) and parity/qc/w0_p2_enscape_mutants.jsonl."""
import argparse
import json
import os
import shutil

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
ap = argparse.ArgumentParser()
ap.add_argument("--gatedir", required=True)
ap.add_argument("--tag", default="f")
ap.add_argument("--seed", required=True)
ap.add_argument("--survivors", default="")
ap.add_argument("--branch", default="w0-p2-enscape")
ap.add_argument("--batch-id", default="p2-enscape")
a = ap.parse_args()
K = "dino8-kernel/include/dino8/kernel/"
GROUPS = {
    "sq29": (K + "outscape_sq29.h", "all code of the header, lines 28 to the end"),
    "sq21": (K + "outscape_sq21.h", "DecalProject, DecalSizeFromImage, Clamp01OrZero, DecalComposite, CameraSpaceDepth, MetresPerUnit, LengthToMetres, PointToMetres, the Reinhard case of ApplyToneChoice, RunGrade, HenyeyGreenstein, LitThroughSlit, IesOpeningMetres, FoggedRadiance, ClearAirExtinction; the eight unit factors of MetresPerUnit (lines 118 to 128) give mutgate2 no mutants and are pinned by 8 hand-made mutants, one 0.1 percent change per factor, all killed by the 0603 and 0611 tests (parity/qc/w0_p2_enscape_gate/own_mutants.json)"),
    "calc": (K + "outscape_calc.h", "LogAverageLuminance, AutoExposureScale, LinearToSrgb8, ToneReinhard (lines 48-71)"),
    "ies": (K + "outscape_calc.h", "the table read of IesProfile::CandelaAt: the guards, the fold of the horizontal angle into one turn, the hold between the first and last angle, the search over the angles and the bilinear read (lines 339-342, 349-351, 362-376), and for type C tables the Layout() decision (lines 317-327) and the symmetric-layout folds (lines 352-361); the type A and B parts (lines 328-333 and the front-mirrored and front-signed reads of lines 343-348) are outside the claim and left to the remainder row of the opening row; exhaustive over lines 317-376"),
    "post": (K + "outscape_post.h", "WhiteBalanceGains, ApplyWhiteBalance, ArtisticVignetteGain, ApplyArtisticVignette, ApplyLensStage"),
    "small": (K + "outscape_sq24.h", "CosSinDeg, InverseTransformTexCoord, BumpNormalFromHeightMap, TwoSidedNormal"),
    "out": (K + "outscape_sq26_out.h", "SampleTextureBilinear"),
    "cam": (K + "outscape_sq26_cam.h", "ClipPlanesForBox"),
    "grade": (K + "outscape_grade.h", "AdjustSaturation"),
    "rm": (K + "render_math.h", "LinearToSrgb"),
    "anim": (K + "outscape_anim.h", "Pt3 operators, Dot, Cross, Norm, Unit"),
}
ROWGROUPS = {
    "0601": ["sq29", "sq21", "anim"], "0610": ["sq29", "sq21", "anim"], "0617": ["sq29", "sq21", "anim"], "0611": ["sq29", "sq21"], "0603": ["sq29", "sq21", "anim"],
    "0606": ["sq29", "sq21", "ies"], "0607": ["sq29", "ies", "small", "anim"], "0608": ["sq29", "sq21"], "0620": ["sq29", "sq21", "anim"],
    "1803": ["sq29", "sq21", "post", "calc", "grade", "rm"], "1804": ["sq29", "calc"], "1807": ["sq29", "small", "out"], "1808": ["sq29", "small"],
    "1809": ["sq29", "small", "sq21", "anim"], "2601": ["sq29", "cam"], "2603": ["sq29"],
}
rows = json.load(open(os.path.join(ROOT, "tools", "xo", "family_harness", "enscape_rows.json"), encoding="utf-8"))
own_path = os.path.join(ROOT, "parity", "qc", "w0_p2_enscape_gate", "own_mutants.json")
own = json.load(open(own_path, encoding="utf-8")) if os.path.exists(own_path) else []
OWN_ROWS = ("0603", "0611")  # the rows whose tests pin the unit factors
outdir = os.path.join(ROOT, "parity", "qc", "w0_p2_enscape_gate")
os.makedirs(outdir, exist_ok=True)
gate, rel = {}, {}
for g in GROUPS:
    src = os.path.join(a.gatedir, "%s_%s_%s.json" % (a.tag, g, a.seed))
    gate[g] = json.load(open(src, encoding="utf-8"))
    rel[g] = "parity/qc/w0_p2_enscape_gate/%s.json" % g
    shutil.copyfile(src, os.path.join(ROOT, rel[g]))
surv = json.load(open(a.survivors, encoding="utf-8")) if a.survivors else {}
manifest = {"batch_id": a.batch_id, "branch": a.branch,
            "scope_note": "These credits cover software reference models of Enscape/Outscape renderer stages (decal pass, unit names and lengths, photometric opening and lamp pose, per-pixel haze, ray-marched fog shafts, frame metering, texture sampling, height-texture normals, two-sided shading with shadow rays, clip planes and depth buffer, EXR and TGA colour tags, output path) pinned by an independent Python oracle; none claims what a graphics card or the reference application draws, which stays in the open remainder rows.",
            "rows": []}
lines = []
for r in rows:
    suf = r["id"].split("-")[-1]
    gs = ROWGROUPS[suf]
    valid = sum(gate[g]["mutants_tried"] - gate[g].get("compile_failed", 0) for g in gs)
    killed = sum(gate[g]["killed"] for g in gs)
    survived = sum(gate[g]["survived"] for g in gs)
    gfiles = [rel[g] for g in gs]
    manifest["rows"].append({"id": r["id"], "tests": [r["test"]], "clauses": r["clauses"], "gate_files": gfiles, "own_mutants": len(own) if suf in OWN_ROWS else 0, "own_killed": sum(1 for o in own if o["status"].startswith("killed")) if suf in OWN_ROWS else 0, "split_rows": [r["split_id"]],
                             "claim_map": {GROUPS[g][0]: GROUPS[g][1] for g in gs}})
    lines.append(json.dumps({"row": r["id"], "tests": [r["test"]], "files": [GROUPS[g][0] for g in gs], "gate_files": gfiles, "gate_kill_rate": round(killed / float(killed + survived), 4),
                             "gate_mutants": valid, "gate_group": "enscape_family", "gate_scope": "; ".join("%s: %s" % (GROUPS[g][0].split("/")[-1], GROUPS[g][1]) for g in gs) + "; every mutant of the ranges, seeds " + ", ".join("%s %s" % (g, gate[g]["seed"]) for g in gs) + ", run at the branch tip commit " + gate[gs[0]]["commit"][:12],
                             "survivors_justified": surv.get("justified", []), "own_mutants": len(own) if suf in OWN_ROWS else 0, "own_killed": sum(1 for o in own if o["status"].startswith("killed")) if suf in OWN_ROWS else 0}))
manifest["allow_test_edits"] = ["dino8-kernel/tests/extra/data/fam_bimarch3_data.h:generated table of the bimarch3 family regenerated with added cases on this branch; every pre-existing line is kept apart from the numbering of the arrays and the counts of the block row"]
json.dump(manifest, open(os.path.join(ROOT, "tools", "xo", "batch_enscape.json"), "w"), indent=1)
open(os.path.join(ROOT, "parity", "qc", "w0_p2_enscape_mutants.jsonl"), "w").write("\n".join(lines) + "\n")
tot = lambda k: sum(g[k] for g in gate.values())
print("rows %d; all groups: tried %d killed %d survived %d" % (len(rows), tot("mutants_tried"), tot("killed"), tot("survived")))
for g in GROUPS:
    print(g, gate[g]["mutants_tried"], gate[g]["killed"], gate[g]["survived"], gate[g]["compile_failed"], gate[g]["kill_rate"])
