#!/usr/bin/env python3
"""Hand-made mutants of the census129 implementation that the generated gate does not make: the message texts (string literals of the return
lines) and the declared word and choice lists. Each mutant changes one literal in a copy of the source, builds the family tests against it and runs
them; a mutant is killed when a FAILED line or a non-zero exit shows it. Records go to one JSON file per Register row (the row of the function the
mutated line is in). Python 3.9, standard library only.
usage: own_mutants_censusonehundredtwentynine.py <worktree> <scratch dir> <out dir>"""
import json
import os
import re
import subprocess
import sys

SRC = "dino8-kernel/src/gh_censusonehundredtwentynine.cpp"
FUNC_ROWS = {"AnalysisPeriodSteps": "D8-GH-CENSUS-0184", "TimestepChoices": "D8-GH-CENSUS-0184", "JulianToGregorian": "D8-GH-CENSUS-0003", "ElasticConstants": "D8-GH-CENSUS-0163",
             "OpaqueLayer": "D8-GH-CENSUS-0205", "RoughnessWords": "D8-GH-CENSUS-0205", "RoughnessIndex": "D8-GH-CENSUS-0205", "OpaqueAssembly": "D8-GH-CENSUS-0203",
             "TemperatureLoad": "D8-GH-CENSUS-0169", "PointGrid": "D8-GH-CENSUS-0190", "LegendBreaks": "D8-GH-CENSUS-0185", "AverageBlocks": "D8-GH-CENSUS-0189",
             "SplitTriangle": "D8-GH-CENSUS-0232", "SplitQuad": "D8-GH-CENSUS-0231", "MidEdgeTriangle": "D8-GH-CENSUS-0233", "QuadPanels": "D8-GH-CENSUS-0216",
             "TrianglePanels": "D8-GH-CENSUS-0218", "DiamondPanels": "D8-GH-CENSUS-0217", "StaggeredPanels": "D8-GH-CENSUS-0223", "LengthGoal": "D8-GH-CENSUS-0133",
             "SpringFromLine": "D8-GH-CENSUS-0143", "UnaryForce": "D8-GH-CENSUS-0144"}
# helpers are shared by several rows: a message there is attributed to every row that uses it
HELPER_ROWS = {"CheckPolygon": ["D8-GH-CENSUS-0232", "D8-GH-CENSUS-0231", "D8-GH-CENSUS-0233"], "CheckRect": ["D8-GH-CENSUS-0216", "D8-GH-CENSUS-0217", "D8-GH-CENSUS-0218", "D8-GH-CENSUS-0223"],
               "CheckPoint": ["D8-GH-CENSUS-0133", "D8-GH-CENSUS-0143", "D8-GH-CENSUS-0144"]}


def run(cmd, **kw):
    return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True, **kw)


def main():
    wt, scratch, outdir = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), os.path.abspath(sys.argv[3])
    os.makedirs(scratch, exist_ok=True)
    os.makedirs(outdir, exist_ok=True)
    T = os.path.join(wt, "dino8-kernel", "tests")
    inc = ["-I" + os.path.join(wt, "dino8-kernel", "include"), "-I" + T, "-I" + os.path.join(T, "extra")]
    base = ["c++", "-std=gnu++17", "-O0"] + inc
    main_cpp = os.path.join(scratch, "m.cpp")
    open(main_cpp, "w").write('#include "test_registry.h"\nint main() { d8test::RunExtras(); return d8test::Failures() ? 1 : 0; }\n')
    objs = []
    for name, path in (("reg.o", os.path.join(T, "test_registry.cpp")), ("m.o", main_cpp), ("t.o", os.path.join(T, "extra", "fam_censusonehundredtwentynine_tests.cpp"))):
        o = os.path.join(scratch, name)
        if not os.path.exists(o):
            c = run(base + ["-c", path, "-o", o])
            assert c.returncode == 0, c.stdout[-1500:]
        objs.append(o)
    lines = open(os.path.join(wt, SRC)).read().split("\n")
    cur, owner = None, {}
    for n, l in enumerate(lines):
        m = re.match(r"^(?:const std::vector<\w+>&|std::string|bool|void|double|int) (\w+)\(", l)
        if m:
            cur = m.group(1)
        owner[n] = cur
    muts = []
    for n, l in enumerate(lines):
        for m in re.finditer(r'"([^"\\]*)"', l):
            if '#include' in l or len(m.group(1)) < 2:
                continue
            txt = m.group(1)
            if re.search(r'^\s*static const std::vector<(int|std::string)> v = ', l):
                # list literal: one mutant per element plus an added element
                pass
            new = l[:m.end() - 1] + "x" + l[m.end() - 1:]
            muts.append((n, l, new, "message or word text lengthened by one character"))
            if txt[0].isalpha():
                new2 = l[:m.start() + 1] + ("Z" if txt[0] != "Z" else "Y") + l[m.start() + 2:]
                muts.append((n, l, new2, "first character of the text changed"))
    for n, l in enumerate(lines):
        if "static const std::vector<std::string> v = {" in l:
            muts.append((n, l, l.replace('"smooth"}', '"smooth", "extra"}'), "undeclared extra word added to the list"))
            muts.append((n, l, l.replace('{"rough", "medium", "smooth"}', '{"rough", "medium"}'), "declared word removed from the list"))
            muts.append((n, l, l.replace('{"rough", "medium", "smooth"}', '{"medium", "rough", "smooth"}'), "two words swapped in the list"))
        if "static const std::vector<int> v = {" in l:
            muts.append((n, l, l.replace("60}", "60, 90}"), "undeclared extra choice added to the list"))
            muts.append((n, l, l.replace("{1, 2,", "{2,"), "declared choice removed from the list"))
            muts.append((n, l, l.replace("12, 15", "12, 16"), "declared choice changed in the list"))
    recs = {}
    for n, l, new, what in muts:
        mut = list(lines)
        assert mut[n] == l
        mut[n] = new
        msrc = os.path.join(scratch, "mut_src.cpp")
        open(msrc, "w").write("\n".join(mut))
        exe = os.path.join(scratch, "mut.bin")
        c = run(base + objs + [msrc, "-o", exe, "-lpthread"])
        if c.returncode != 0:
            print("compile failed", n + 1, new.strip()[:60])
            continue
        r = run([exe], env=dict(os.environ, DINO8_TEST_FILTER="FamCensusOneHundredTwentyNine"))
        failed = [x for x in r.stdout.split("\n") if x.startswith("FAILED:")]
        status = "killed" if (failed or r.returncode != 0) else "survived"
        owners = HELPER_ROWS.get(owner[n]) or ([FUNC_ROWS[owner[n]]] if owner[n] in FUNC_ROWS else [])
        assert owners, (n + 1, owner[n])
        for rid in owners:
            recs.setdefault(rid, []).append({"file": SRC, "line": n + 1, "original": l.strip(), "mutated": new.strip(), "status": status, "round": what})
        print(status, n + 1, what)
    for rid, rr in recs.items():
        json.dump(rr, open(os.path.join(outdir, "own_mutants_%s.json" % rid), "w"), indent=1)
    bad = [(rid, x["line"]) for rid, rr in recs.items() for x in rr if x["status"] != "killed"]
    print("own mutants: %d, survived: %s" % (sum(len(v) for v in recs.values()), bad))


if __name__ == "__main__":
    main()
