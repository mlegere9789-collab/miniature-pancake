#!/usr/bin/env python3
"""Own hand-written mutants for the CENSUS4 batch: the namespace-scope constants that mutgate2 does not mutate, the limits that the generated mutants only touch coarsely and a few
clause-driven mutants of the maths helpers (negative divisors, empty wrap ranges, logarithm bases).  Each mutant changes one expression in render_census4.h or render_math.h; the named tests must fail (a FAILED line or a non-zero exit) for the mutant to count as killed.
usage (inside a shell that has the build environment, see kb/env.sh):
    census4_own_mutants.py <worktree> <build dir> <out.json>
The header is restored after every mutant and at exit.  Python 3.9, standard library only."""
import json
import os
import shutil
import subprocess
import sys

HEADER = "dino8-kernel/include/dino8/kernel/render_census4.h"
MATH = "dino8-kernel/include/dino8/kernel/render_math.h"
T = "extra::BlenderCensus4"
SIZE = [T + "ResolutionScale"]
FRAMES = [T + "FrameRangeStepping"]
RATE = [T + "FrameRateTime"]
ASPECT = [T + "PixelAspect"]
SHUTTER = [T + "ShutterLength", T + "ShutterPlacement", T + "ShutterSteps"]
MIST = [T + "MistPassLinear", T + "MistWorldFalloff"]

MUTANTS = [
    # (file, old text, new text, tests, rows, why)
    (HEADER, "constexpr int kMaxAxisPixels = 65536;", "constexpr int kMaxAxisPixels = 65537;", SIZE, "0828 0829 0830", "largest accepted base one pixel too high"),
    (HEADER, "constexpr int kMaxAxisPixels = 65536;", "constexpr int kMaxAxisPixels = 65535;", SIZE, "0828 0829 0830", "largest accepted base one pixel too low"),
    (HEADER, "constexpr double kMaxPercent = 10000.0;", "constexpr double kMaxPercent = 10005.0;", SIZE, "0828 0829 0830", "top percentage raised"),
    (HEADER, "constexpr double kMaxPercent = 10000.0;", "constexpr double kMaxPercent = 9999.0;", SIZE, "0828 0829 0830", "top percentage lowered"),
    (HEADER, "constexpr int kMaxFrame = 1000000;", "constexpr int kMaxFrame = 1000001;", FRAMES + RATE, "0835 0836 0838", "frame limit raised by one"),
    (HEADER, "constexpr int kMaxFrame = 1000000;", "constexpr int kMaxFrame = 999999;", FRAMES + RATE, "0835 0836 0838", "frame limit lowered by one"),
    (HEADER, "constexpr double kFrameSnap = 1e-9;", "constexpr double kFrameSnap = 1.5e-9;", RATE, "0838", "snap distance raised to 1.5 nanoframes"),
    (HEADER, "constexpr double kFrameSnap = 1e-9;", "constexpr double kFrameSnap = 0.6e-9;", RATE, "0838", "snap distance lowered to 0.6 nanoframe"),
    (HEADER, "constexpr double kFrameSnap = 1e-9;", "constexpr double kFrameSnap = 1.1e-9;", RATE, "0838", "snap distance raised by a tenth"),
    (HEADER, "constexpr double kFrameSnap = 1e-9;", "constexpr double kFrameSnap = 0.9e-9;", RATE, "0838", "snap distance lowered by a tenth"),
    (HEADER, "a >= 1.0 && a <= 200.0", "a >= 1.0 && a <= 200.03", ASPECT, "0831 0832", "upper aspect limit raised slightly"),
    (HEADER, "a >= 1.0 && a <= 200.0", "a >= 0.97 && a <= 200.0", ASPECT, "0831 0832", "lower aspect limit lowered slightly"),
    (HEADER, "fps >= 1.0 && fps <= 1000.0", "fps >= 1.0 && fps <= 1000.03", RATE, "0838", "upper rate limit raised slightly"),
    (HEADER, "fps >= 1.0 && fps <= 1000.0", "fps >= 0.97 && fps <= 1000.0", RATE, "0838", "lower rate limit lowered slightly"),
    (HEADER, "base >= 0.01 && base <= 120.0", "base >= 0.01 && base <= 120.01", RATE, "0838", "upper base limit raised slightly"),
    (HEADER, "base >= 0.01 && base <= 120.0", "base >= 0.00999 && base <= 120.0", RATE, "0838", "lower base limit lowered slightly"),
    (HEADER, "shutter < 0.0 || shutter > 10.0", "shutter < -0.0001 || shutter > 10.0", SHUTTER, "0720 0721 0725", "lower shutter limit moved slightly"),
    (HEADER, "shutter < 0.0 || shutter > 10.0", "shutter < 0.0 || shutter > 10.03", SHUTTER, "0720 0721 0725", "upper shutter limit raised slightly"),
    (HEADER, "start >= 0.0 && depth > 0.0", "start >= -0.0001 && depth > 0.0", MIST, "0891 0948", "mist start limit moved slightly"),
    # render_math.h
    (MATH, "case MathOp::Divide: return b != 0.0 ? a / b : 0.0;", "case MathOp::Divide: return b > 0.0 ? a / b : 0.0;", [T + "MathArithmetic"], "0469", "math divide refuses negative divisors"),
    (MATH, "case MixBlend::Divide: return b != 0.0 ?", "case MixBlend::Divide: return b > 0.0 ?", [T + "MixColours"], "0481", "mix divide treats negative second colours like zero"),
    (MATH, "return range != 0.0 ? a - range * std::floor((a - c) / range) : c;", "return range != 0.0 ? a - range * std::floor((a - c) / range) : a;", [T + "MathRounding"], "0498", "wrap of an empty range returns the value"),
    (MATH, "case MathOp::Logarithm: return (a > 0.0 && b > 0.0) ?", "case MathOp::Logarithm: return (a > 0.0 && b >= 0.0) ?", [T + "MathArithmetic"], "0469", "logarithm accepts a base of 0"),
    (MATH, "case MathOp::Logarithm: return (a > 0.0 && b > 0.0) ?", "case MathOp::Logarithm: return (a >= 0.0 && b > 0.0) ?", [T + "MathArithmetic"], "0469", "logarithm accepts a value of 0"),
]


def run_tests(binary, tests, cwd):
    for t in tests:
        env = dict(os.environ)
        env["DINO8_TEST_FILTER"] = t
        try:
            r = subprocess.run([binary], capture_output=True, text=True, errors="replace", env=env, cwd=cwd, timeout=300)
        except subprocess.TimeoutExpired:
            return True, t + " timeout"
        out = r.stdout + r.stderr
        if r.returncode != 0 or "FAILED:" in out:
            return True, t + ": " + next((l for l in out.splitlines() if "FAILED" in l), "exit %d" % r.returncode)[:160]
    return False, ""


def build(build_dir):
    r = subprocess.run(["nice", "cmake", "--build", build_dir, "--target", "dino8_kernel_tests", "-j2"], capture_output=True, text=True, errors="replace")
    return r.returncode == 0, (r.stdout + r.stderr)[-300:]


def main():
    wt, bd, out = sys.argv[1:4]
    binary = os.path.join(bd, "tests", "dino8_kernel_tests")
    cwd = os.path.join(bd, "tests")
    originals = {}
    for rel in (HEADER, MATH):
        originals[rel] = open(os.path.join(wt, rel)).read()
    res = []
    try:
        ok, msg = build(bd)
        assert ok, msg
        for rel, old, new, tests, rows, why in MUTANTS:
            original = originals[rel]
            assert original.count(old) == 1, old
            path = os.path.join(wt, rel)
            open(path, "w").write(original.replace(old, new))
            ok, msg = build(bd)
            open(path, "w").write(original)
            if not ok:
                res.append({"file": rel, "old": old, "new": new, "rows": rows, "why": why, "result": "compile_failed"})
                continue
            killed, by = run_tests(binary, tests, cwd)
            res.append({"file": rel, "old": old, "new": new, "rows": rows, "why": why, "result": "killed" if killed else "SURVIVED", "by": by})
            print(("killed  " if killed else "SURVIVED"), new, flush=True)
    finally:
        for rel, text in originals.items():
            open(os.path.join(wt, rel), "w").write(text)
        build(bd)
    valid = [r for r in res if r["result"] != "compile_failed"]
    summary = {"tool": "census4_own_mutants.py", "mutants": len(valid), "killed": sum(r["result"] == "killed" for r in valid), "details": res}
    with open(out, "w") as f:
        json.dump(summary, f, indent=1)
        f.write("\n")
    print("own mutants: %d valid, %d killed" % (summary["mutants"], summary["killed"]))


if __name__ == "__main__":
    main()
