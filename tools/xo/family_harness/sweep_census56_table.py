#!/usr/bin/env python3
"""Table sweep of the census56 family (python 3.9, standard library only).

The mutation tool mutates only executed code lines; the table kSpecs of option_settings_census56.h is data, so it gets no mutants there. This script
builds the mutants by hand: for every entry of the table it changes one field (low bound +1, high bound -1, either exclusive flag flipped, the default,
the last or the first word of a choice dropped, the first character of the first word changed), compiles the family tests against the single mutated
copy of the header (a standalone runner, no other source) and records whether any check failed. Usage:
    python3 sweep_census56_table.py --worktree W --workdir DIR --out RECORD.json [--jobs 2]
Exit code 1 when any mutant survives.
"""
import argparse
import json
import os
import re
import subprocess
import sys

HDR = "dino8-kernel/include/dino8/kernel/option_settings_census56.h"
RUNNER = r'''
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "test_registry.h"
namespace d8test {
static int g_fail = 0;
void Check(bool c, const char* what) { if (!c) { ++g_fail; std::fprintf(stderr, "FAILED: %s\n", what); } else { std::printf("ok: %s\n", what); } }
int& Failures() { return g_fail; }
bool ShouldRun(const char*) { return true; }
bool ListMode() { return false; }
static std::vector<std::pair<std::string, TestFn>>& Reg() { static std::vector<std::pair<std::string, TestFn>> v; return v; }
Registrar::Registrar(const char* n, TestFn f) { Reg().push_back({n, f}); }
void RunExtras() { for (auto& p : Reg()) p.second(); }
}
int main() { d8test::RunExtras(); std::printf("failures %d\n", d8test::g_fail); return d8test::g_fail ? 1 : 0; }
'''
LINE = re.compile(r'^(\s*\{)("[^"]*"), (Kind::\w+), (-?\d+), (-?\d+), (true|false), (true|false), ("[^"]*"), ("[^"]*")(\},\s*)$')


def mutants(lines):
    out = []
    for i, ln in enumerate(lines):
        m = LINE.match(ln)
        if not m:
            continue
        pre, key, kind, lo, hi, lx, hx, ch, df, post = m.groups()

        def mk(label, **kw):
            f = dict(lo=lo, hi=hi, lx=lx, hx=hx, ch=ch, df=df)
            f.update(kw)
            new = "%s%s, %s, %s, %s, %s, %s, %s, %s%s" % (pre, key, kind, f["lo"], f["hi"], f["lx"], f["hx"], f["ch"], f["df"], post)
            out.append((i, "%s %s" % (key, label), new))
        if kind != "Kind::Bool" and kind != "Kind::Choice":
            mk("low bound +1", lo=str(int(lo) + 1))
            mk("high bound -1", hi=str(int(hi) - 1))
            mk("low exclusive flipped", lx="false" if lx == "true" else "true")
            mk("high exclusive flipped", hx="false" if hx == "true" else "true")
        words = ch.strip('"').split("|") if ch != '""' else []
        if words:
            mk("last word dropped", ch='"' + "|".join(words[:-1]) + '"')
            mk("first word dropped", ch='"' + "|".join(words[1:]) + '"')
            mk("first word changed", ch='"' + "|".join(["x" + words[0][1:]] + words[1:]) + '"')
            other = words[1]
            mk("default changed", df='"' + other + '"')
        elif kind == "Kind::Bool":
            mk("default swapped", df='"off"' if df == '"on"' else '"on"')
        else:
            d = df.strip('"')
            mk("default changed", df='"' + (d + "1" if "," not in d else "1,1,1") + '"')
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--worktree", required=True)
    ap.add_argument("--workdir", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--cxx", default="g++")
    a = ap.parse_args()
    wt = os.path.abspath(a.worktree)
    os.makedirs(a.workdir, exist_ok=True)
    src = open(os.path.join(wt, HDR), encoding="utf-8").read().split("\n")
    runner = os.path.join(a.workdir, "runner.cpp")
    open(runner, "w").write(RUNNER)
    t = os.path.join(wt, "dino8-kernel", "tests")
    results = []
    jobs = [(-1, "unmutated control", None)] + mutants(src)
    for n, (i, label, new) in enumerate(jobs):
        d = os.path.join(a.workdir, "m", "dino8", "kernel")
        os.makedirs(d, exist_ok=True)
        lines = list(src)
        if new is not None:
            lines[i] = new
        open(os.path.join(d, "option_settings_census56.h"), "w").write("\n".join(lines))
        exe = os.path.join(a.workdir, "run.bin")
        cmd = [a.cxx, "-std=c++17", "-O0", "-I", os.path.join(a.workdir, "m"), "-I", os.path.join(wt, "dino8-kernel", "include"), "-I", t, "-I", os.path.join(t, "extra"),
               runner, os.path.join(t, "extra", "fam_censusfiftysix_tests.cpp"), "-o", exe]
        c = subprocess.run(cmd, capture_output=True, text=True)
        if c.returncode:
            results.append({"line": i + 1, "mutant": label, "status": "compile_failed"})
            continue
        r = subprocess.run([exe], capture_output=True, text=True, timeout=600)
        st = "survived" if r.returncode == 0 else "killed"
        if new is None:
            assert st == "survived", "control run fails"
            print("control passes")
            continue
        results.append({"line": i + 1, "mutant": label, "status": st, "failed_checks": r.stderr.count("FAILED:")})
        if st == "survived":
            print("SURVIVED", label)
    ok = [r for r in results if r["status"] != "compile_failed"]
    rec = {"tool": "sweep_census56_table.py", "file": HDR, "lines": "39-86", "valid": len(ok), "killed": sum(1 for r in ok if r["status"] == "killed"),
           "survived": sum(1 for r in ok if r["status"] == "survived"), "compile_failed": len(results) - len(ok), "mutants": results}
    json.dump(rec, open(a.out, "w"), indent=1)
    print("valid %d killed %d survived %d" % (rec["valid"], rec["killed"], rec["survived"]))
    sys.exit(1 if rec["survived"] else 0)


main()
