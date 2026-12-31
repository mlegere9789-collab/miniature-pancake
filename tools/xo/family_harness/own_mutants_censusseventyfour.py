#!/usr/bin/env python3
"""Hand-made mutants of the BuildRegistry lines of sim_perf_settings_census74.h (the declared keys, defaults, words, bounds and limits),
which the generic mutation gate leaves alone because they are call arguments. Each mutant changes one argument of one line; the family tests
are built against the mutated header and a failed check, a non-zero exit or a crash is a kill.

    own_mutants_censusseventyfour.py <worktree> <scratch dir> <out json> [--jobs N]

Python 3.9, standard library only."""
import json
import os
import re
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

HDR = "dino8-kernel/include/dino8/kernel/sim_perf_settings_census74.h"


def run(cmd, **kw):
    return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True, **kw)


LOAD_LINE = "      values_[sp->key] = canon;"


def mutations(line):
    """(round, mutated line) list for one Mk line, or for the line of Load that applies a value to its key"""
    if line == LOAD_LINE:
        return [("load: first valid line wins", "      if (values_[sp->key] == sp->def) values_[sp->key] = canon;"),
                ("load: a later line equal to the default is ignored", "      if (canon != sp->def) values_[sp->key] = canon;")]
    m = re.match(r'(\s*)(Mk\w+)\("([^"]+)", (.*)\),\s*$', line)
    if not m:
        return []
    ind, fn, key, rest = m.groups()
    out = []

    def mk(args):
        return '%s%s("%s", %s),' % (ind, fn, key, args)
    out.append(("key renamed", '%s%s("%sx", %s),' % (ind, fn, key, rest)))
    if fn == "MkSwitch":
        out.append(("default flipped", mk("false" if rest == "true" else "true")))
    elif fn == "MkChoice":
        mw = re.match(r'\{(.*)\}, "([^"]*)"$', rest)
        words = re.findall(r'"([^"]*)"', mw.group(1))
        d = mw.group(2)
        for i, w in enumerate(words):
            others = words[:i] + words[i + 1:]
            out.append(("word %s removed" % w, mk("{%s}, \"%s\"" % (", ".join('"%s"' % x for x in others), d if d != w else others[0]))))
            ren = words[:i] + [w + "x"] + words[i + 1:]
            out.append(("word %s renamed" % w, mk("{%s}, \"%s\"" % (", ".join('"%s"' % x for x in ren), d if d != w else w + "x"))))
        alt = [w for w in words if w != d][0]
        out.append(("default changed", mk("{%s}, \"%s\"" % (mw.group(1), alt))))
    elif fn in ("MkReal", "MkWhole"):
        parts = [x.strip() for x in rest.split(",")]
        isreal = fn == "MkReal"
        step = ("0.5" if isreal else "1")

        def num(i, delta):
            v = float(parts[i]) + delta
            return ("%.10g" % v) if isreal else str(int(v))
        for i, name in ((0, "default"), (1, "lower bound"), (2, "upper bound")):
            for delta, tag in ((float(step), "raised"), (-float(step), "lowered")):
                if i == 0 and (float(parts[0]) + delta < float(parts[1]) or float(parts[0]) + delta > float(parts[2])):
                    continue
                p = list(parts)
                p[i] = num(i, delta)
                out.append(("%s %s" % (name, tag), mk(", ".join(p))))
        if isreal:
            p = list(parts)
            p[3] = "true" if parts[3] == "false" else "false"
            out.append(("lower bound exclusion flipped", mk(", ".join(p))))
    elif fn == "MkText":
        parts = re.match(r'"([^"]*)", (\d+), (true|false)$', rest).groups()
        out.append(("default changed", mk('"%sx", %s, %s' % (parts[0], parts[1], parts[2]))))
        out.append(("limit raised", mk('"%s", %d, %s' % (parts[0], int(parts[1]) + 1, parts[2]))))
        out.append(("limit lowered", mk('"%s", %d, %s' % (parts[0], int(parts[1]) - 1, parts[2]))))
        out.append(("empty flipped", mk('"%s", %s, %s' % (parts[0], parts[1], "false" if parts[2] == "true" else "true"))))
    return out


def main():
    wt, scratch, out = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), os.path.abspath(sys.argv[3])
    jobs = int(sys.argv[sys.argv.index("--jobs") + 1]) if "--jobs" in sys.argv else 2
    os.makedirs(scratch, exist_ok=True)
    T = os.path.join(wt, "dino8-kernel", "tests")
    inc = os.path.join(wt, "dino8-kernel", "include")
    flags = ["-std=gnu++17", "-O0"]
    main_cpp = os.path.join(scratch, "own_main.cpp")
    open(main_cpp, "w").write('#include "test_registry.h"\nint main() { d8test::RunExtras(); return d8test::Failures() ? 1 : 0; }\n')
    base_o = [os.path.join(scratch, "own_main.o"), os.path.join(scratch, "own_reg.o")]
    incs = ["-I" + inc, "-I" + T, "-I" + os.path.join(T, "extra")]
    assert run(["g++"] + flags + incs + ["-c", main_cpp, "-o", base_o[0]]).returncode == 0
    assert run(["g++"] + flags + incs + ["-c", os.path.join(T, "test_registry.cpp"), "-o", base_o[1]]).returncode == 0
    lines = open(os.path.join(wt, HDR)).read().split("\n")
    jobs_list = []
    only = [int(x) for x in sys.argv[sys.argv.index("--only-line") + 1].split(",")] if "--only-line" in sys.argv else None
    for n, ln in enumerate(lines, 1):
        if only and n not in only:
            continue
        for rnd, mut in mutations(ln):
            jobs_list.append((n, ln, rnd, mut))

    def one(job):
        idx, (n, ln, rnd, mut) = job
        ovl = os.path.join(scratch, "ovl%d" % (idx % jobs))
        dst = os.path.join(ovl, "dino8", "kernel", os.path.basename(HDR))
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        # the overlay holds a mutated copy of the header; the shared table header is found through the real include dir
        mutated = list(lines)
        mutated[n - 1] = mut
        open(dst, "w").write("\n".join(mutated))
        exe = os.path.join(scratch, "own_%d.bin" % idx)
        c = run(["g++"] + flags + ["-I" + ovl] + incs + [os.path.join(T, "extra", "fam_censusseventyfour_tests.cpp"), base_o[0], base_o[1], "-o", exe, "-lpthread"])
        if c.returncode != 0:
            return {"file": HDR, "line": n, "original": ln.strip(), "mutated": mut.strip(), "status": "compile_failed", "round": rnd}
        r = run([exe], env=dict(os.environ, DINO8_TEST_FILTER="FamCensusSeventyFour"), timeout=300)
        os.remove(exe)
        killed = r.returncode != 0 or "FAILED:" in r.stdout
        return {"file": HDR, "line": n, "original": ln.strip(), "mutated": mut.strip(), "status": "killed" if killed else "survived", "round": rnd}

    with ThreadPoolExecutor(max_workers=jobs) as ex:
        recs = list(ex.map(one, list(enumerate(jobs_list))))
    json.dump(recs, open(out, "w"), indent=1)
    if "--split-dir" in sys.argv:
        # one file per row: the mutants of the row's own BuildRegistry line plus the two Load mutants that apply to every row
        sd = sys.argv[sys.argv.index("--split-dir") + 1]
        rows = json.load(open(os.path.join(wt, "tools", "xo", "family_harness", "censusseventyfour_rows.json"), encoding="utf-8"))
        os.makedirs(sd, exist_ok=True)
        for r in rows:
            key = r["op"].split()[3]
            mine = [x for x in recs if ('"%s"' % key) in x["original"] or x["original"] == LOAD_LINE.strip()]
            json.dump(mine, open(os.path.join(sd, "own_mutants_%s.json" % r["id"].split("-")[-1]), "w"), indent=1)
    print("mutants %d, killed %d, survived %d, compile_failed %d" % (len(recs), sum(r["status"] == "killed" for r in recs), sum(r["status"] == "survived" for r in recs), sum(r["status"] == "compile_failed" for r in recs)))
    for r in recs:
        if r["status"] == "survived":
            print("SURVIVED", r["line"], r["round"], r["mutated"][:100])


if __name__ == "__main__":
    main()
