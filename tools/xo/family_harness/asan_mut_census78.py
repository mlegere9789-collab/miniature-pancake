#!/usr/bin/env python3
"""AddressSanitizer runs of the out-of-bounds survivors of the census78 settings gate (python 3.9, standard library only).

A mutation that changes a loop bound from i < kSpecCount to i <= kSpecCount reads one entry past the table; the plain test run does not fail, so the
mutant is run under AddressSanitizer: the family tests are compiled with the single mutated copy of the header and run; an abort counts as killed.
Usage: asan_mut_census78.py --worktree W --workdir DIR --out FILE [--gate GATE.json]
"""
import argparse
import json
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
HDR = "dino8-kernel/include/dino8/kernel/option_settings_census78.h"
RUNNER = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "sweep_census78_table.py"), encoding="utf-8").read().split("RUNNER = r'''")[1].split("'''")[0]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--worktree", required=True)
    ap.add_argument("--workdir", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--gate", required=True)
    a = ap.parse_args()
    wt = os.path.abspath(a.worktree)
    os.makedirs(a.workdir, exist_ok=True)
    src = open(os.path.join(wt, HDR), encoding="utf-8").read().split("\n")
    gate = json.load(open(a.gate, encoding="utf-8"))
    runner = os.path.join(a.workdir, "runner.cpp")
    open(runner, "w").write(RUNNER)
    t = os.path.join(wt, "dino8-kernel", "tests")
    lines = []
    bad = 0
    for s in gate["survivors"]:
        if "<= kSpecCount" not in s["mutated"] and "i = 1; i < kSpecCount" not in s["mutated"]:
            continue
        i = s["line"] - 1
        if "<= kSpecCount" not in s["mutated"]:
            continue
        mut = list(src)
        assert mut[i].strip() == s["original"].strip(), (mut[i], s["original"])
        mut[i] = s["mutated"]
        d = os.path.join(a.workdir, "m", "dino8", "kernel")
        os.makedirs(d, exist_ok=True)
        open(os.path.join(d, "option_settings_census78.h"), "w").write("\n".join(mut))
        exe = os.path.join(a.workdir, "asan.bin")
        cmd = ["g++", "-std=c++17", "-O0", "-g", "-fsanitize=address", "-fno-omit-frame-pointer", "-I", os.path.join(a.workdir, "m"), "-I", os.path.join(wt, "dino8-kernel", "include"),
               "-I", t, "-I", os.path.join(t, "extra"), runner, os.path.join(t, "extra", "fam_censusseventyeight_tests.cpp"), "-o", exe]
        c = subprocess.run(cmd, capture_output=True, text=True)
        assert c.returncode == 0, c.stderr[-500:]
        r = subprocess.run([exe], capture_output=True, text=True, timeout=900)
        err = [ln for ln in r.stderr.split("\n") if "ERROR: AddressSanitizer" in ln]
        killed = r.returncode != 0
        bad += 0 if killed else 1
        lines.append("line %d  (%s): %s -> %s" % (s["line"], s["function"].split("(")[0].split("::")[-1], s["desc"], ("%s -> aborts, counted as killed" % err[0].strip()) if killed else "NOT KILLED"))
    open(a.out, "w").write("AddressSanitizer runs of the out-of-bounds survivors of the census78 settings gate (g++ -std=c++17 -fsanitize=address, the family tests compiled with the single mutated copy of the header; the mutated header differs from the committed one in the single line named).\n" + "\n".join(lines) + "\n")
    print("\n".join(lines))
    sys.exit(1 if bad else 0)


main()
