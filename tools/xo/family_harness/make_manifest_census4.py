#!/usr/bin/env python3
"""Writes tools/xo/batch_census4.json (presubmit manifest) from census4_rows.py and copies the final gate JSONs (byte-identical) into parity/qc/w0_p2_census4_gate/.
usage: make_manifest_census4.py <dir holding <group>_<seed>.json gate outputs> <seed> <own mutant results json from census4_own_mutants.py>"""
import json
import os
import shutil
import sys

sys.path.insert(0, os.path.dirname(__file__))
from census4_rows import ROWS  # noqa: E402

ROOT = os.path.normpath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
GROUPS = {
    "g1own": "render_census4.h ScaledSize, ValidAspect, PixelAspectRatio, DisplayAspect, ValidFrameRange, FrameCount, FrameList, ValidFrameRate, FrameSeconds, FrameAtSeconds, DisplayGamma, MapValue, "
             "ValidMist, MistValue, ShutterInterval, ShutterSamples, ClampSample, ClampedLight and the constants kMaxAxisPixels, kMaxPercent, kMaxFrame, kFrameSnap (lines 19-151; the constants are also covered by own mutants, see own_mutants.json)",
    "g2col": "render_math.h Clamp, Lerp, Exposure, RgbToBw, InvertColor, Gamma, RgbToHsv, HsvToRgb, HueSaturationValue, MixChannel (without the darken and lighten lines 107 and 109 and the "
             "unreachable fall-through 118) and MixColors (lines 22-24, 34-37, 40, 43-45, 48-51, 61-99, 103-106, 108, 110-117, 120-124)",
    "g3math": "render_math.h Clamp, MapRange and MathNode (lines 22, 128-208)",
    "g4ramp": "render_math.h Clamp, Lerp, Dot, Length, ColorRamp and GradientTexture (lines 22-24, 214-215, 327-360)",
}
G1 = ["g1own"]
ROWGROUPS = {}
for n in ("0828", "0829", "0830", "0831", "0832", "0835", "0836", "0837", "0838", "0468", "0721", "0720", "0725", "0696", "0697"):
    ROWGROUPS["D8-BLENDER-CENSUS-" + n] = ["g1own"]
for n in ("0760", "0891", "0948"):
    ROWGROUPS["D8-BLENDER-CENSUS-" + n] = ["g1own", "g2col"]
for n in ("0759", "0461", "0480", "0499", "0481", "0479"):
    ROWGROUPS["D8-BLENDER-CENSUS-" + n] = ["g2col"]
for n in ("0467", "0469", "0498"):
    ROWGROUPS["D8-BLENDER-CENSUS-" + n] = ["g3math"]
for n in ("0465", "0496", "0486"):
    ROWGROUPS["D8-BLENDER-CENSUS-" + n] = ["g4ramp"]


def main():
    src, seed, own_path = sys.argv[1], sys.argv[2], sys.argv[3]
    own = json.load(open(own_path))
    own_count, own_killed = {}, {}
    for m in own["details"]:
        if m["result"] == "compile_failed":
            continue
        for rid in m["rows"].split():
            key = "D8-BLENDER-CENSUS-" + rid
            own_count[key] = own_count.get(key, 0) + 1
            own_killed[key] = own_killed.get(key, 0) + (m["result"] == "killed")
    out_dir = os.path.join(ROOT, "parity", "qc", "w0_p2_census4_gate")
    os.makedirs(out_dir, exist_ok=True)
    shutil.copyfile(own_path, os.path.join(out_dir, "own_mutants.json"))
    for g in GROUPS:
        shutil.copyfile(os.path.join(src, "%s_%s.json" % (g, seed)), os.path.join(out_dir, "%s.json" % g))
    rows = []
    for spec in ROWS:
        rid = spec["id"]
        rows.append({"id": rid, "tests": spec["tests"], "clauses": [{"id": str(i + 1), "text": c} for i, c in enumerate(spec["clauses"])],
                     "gate_files": ["parity/qc/w0_p2_census4_gate/%s.json" % g for g in ROWGROUPS[rid]], "own_mutants": own_count.get(rid, 0), "own_killed": own_killed.get(rid, 0)})
    man = {"batch_id": "p2-census4", "branch": "w0-p2-census4", "split_rows": sorted(s["remainder"] for s in ROWS), "legacy": False, "claim_map": GROUPS, "rows": rows}
    with open(os.path.join(ROOT, "tools", "xo", "batch_census4.json"), "w") as f:
        json.dump(man, f, indent=1)
        f.write("\n")
    print("wrote manifest with %d rows" % len(rows))


if __name__ == "__main__":
    main()
