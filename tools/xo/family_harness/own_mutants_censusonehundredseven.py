#!/usr/bin/env python3
"""Own mutants of the census107 header that the mutgate2 operator set cannot make: one operand of a compound condition dropped, a guard flag flipped,
and every constexpr limit of the header moved by one in both directions. Each mutant is applied to the header, built, run against the family tests
and restored. Usage: own_mutants_censusonehundredseven.py BUILD_SCRIPT BUILD_DIR OUT.json   (run from the repository root)"""
import json
import os
import subprocess
import sys

HDR = "dino8-kernel/include/dino8/kernel/stroke_layer_doc_census107.h"
M = [
    ("if (!l.lock && !l.hide && HasFrame(l, frame_)) targets.push_back(&l);", "if (!l.hide && HasFrame(l, frame_)) targets.push_back(&l);", "operand dropped: locked layers skipped by frame_duplicate all"),
    ("if (others && !o.layers[static_cast<size_t>(i - 1)].hide) {", "if (others) {", "operand dropped: layer_isolate with every layer hidden"),
    ("if (others && !o.hide[static_cast<size_t>(m)]) {", "if (others) {", "operand dropped: material_isolate with every slot hidden"),
    ("if (tf == nullptr && t.frames.size() >= kMaxFrames) Refuse(\"at most 8 frames\");", "if (t.frames.size() >= kMaxFrames) Refuse(\"at most 8 frames\");", "operand dropped: move_to_layer onto a layer with 8 frames that has the frame"),
    ("std::string MaterialSet(long long m) {\n    Ctx c = Strokes(false);", "std::string MaterialSet(long long m) {\n    Ctx c = Strokes(true);", "guard flag flipped: material_set and strokes on locked slots"),
]
for name, old in (("kLimit", "kLimit = 99999"), ("kMaxFrameNumber", "kMaxFrameNumber = 9999")):
    v = int(old.split("= ")[1])
    for d in (1, -1):
        M.append((old, "%s = %d" % (name, v + d), "constant %s moved by %+d" % (name, d)))
for name, v in (("kMaxObjects", 4), ("kMaxLayers", 8), ("kMaxFrames", 8), ("kMaxStrokes", 8), ("kMaxPoints", 16), ("kMaxMods", 6), ("kMaxMasks", 7)):
    for d in (1, -1):
        M.append(("%s = %d" % (name, v), "%s = %d" % (name, v + d), "constant %s moved by %+d" % (name, d)))


def main():
    build, bdir, out = sys.argv[1:4]
    src = open(HDR, encoding="utf-8").read()
    res = []
    try:
        for old, new, rnd in M:
            assert src.count(old) == 1, old
            open(HDR, "w", encoding="utf-8", newline="").write(src.replace(old, new))
            line = src[:src.index(old)].count("\n") + 1
            b = subprocess.run(["bash", build, ".", bdir, "dino8_kernel_tests"], capture_output=True, text=True)
            if b.returncode != 0:
                st = "compile_failed"
            else:
                env = dict(os.environ, DINO8_TEST_FILTER="FamCensusOneHundredSeven")
                t = subprocess.run([os.path.join(bdir, "tests", "dino8_kernel_tests")], capture_output=True, env=env)
                st = "survived" if t.returncode == 0 and b"FAILED:" not in t.stdout + t.stderr else "killed"
            res.append({"file": HDR, "line": line, "original": old, "mutated": new, "status": st, "round": rnd})
            print(st, rnd, flush=True)
    finally:
        open(HDR, "w", encoding="utf-8", newline="").write(src)
    json.dump(res, open(out, "w"), indent=0)


main()
