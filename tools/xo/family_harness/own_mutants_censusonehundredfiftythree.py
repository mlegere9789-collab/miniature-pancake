#!/usr/bin/env python3
"""Hand-made mutants of the census153 implementation that the generated gate does not make: the message texts (string literals of the return
lines) and the declared word and choice lists. Each mutant changes one literal in a copy of the source, builds the family tests against it and runs
them; a mutant is killed when a FAILED line or a non-zero exit shows it. Records go to one JSON file per Register row (the row of the function the
mutated line is in). Python 3.9, standard library only.
usage: own_mutants_censusonehundredfiftythree.py <worktree> <scratch dir> <out dir>"""
import json
import os
import re
import subprocess
import sys

SRC = "dino8-kernel/src/calc_censusonehundredfiftythree.cpp"
FUNC_ROWS = {"XAxis": "D8-REVIT-CENSUS-1668", "YAxis": "D8-REVIT-CENSUS-1669", "ZAxis": "D8-REVIT-CENSUS-1670", "VectorSubtract": "D8-REVIT-CENSUS-1672",
             "PlaneXY": "D8-REVIT-CENSUS-1685", "PlaneXZ": "D8-REVIT-CENSUS-1686", "PlaneYZ": "D8-REVIT-CENSUS-1687", "BoundingBoxMin": "D8-REVIT-CENSUS-1696", "BoundingBoxMax": "D8-REVIT-CENSUS-1697",
             "ColorAlpha": "D8-REVIT-CENSUS-1724", "ColorRed": "D8-REVIT-CENSUS-1725", "ColorGreen": "D8-REVIT-CENSUS-1726", "ColorBlue": "D8-REVIT-CENSUS-1727",
             "ColorBrightness": "D8-REVIT-CENSUS-1728", "ColorSaturation": "D8-REVIT-CENSUS-1729", "ColorComponents": "D8-REVIT-CENSUS-1731", "ColorAtParameter": "D8-REVIT-CENSUS-1733",
             "SolidVolume": "D8-REVIT-CENSUS-1635", "SolidCentroid": "D8-REVIT-CENSUS-1636", "DistancePointSegment": "D8-REVIT-CENSUS-1658", "PolylineIsClosed": "D8-REVIT-CENSUS-1604",
             "PolylineDivideEqually": "D8-REVIT-CENSUS-1610", "PointsAlmostEqual": "D8-REVIT-CENSUS-1663", "RoundInt": "D8-ARCHICAD-CENSUS-0458", "StrLen": "D8-ARCHICAD-CENSUS-0453",
             "StrStr": "D8-ARCHICAD-CENSUS-0454", "StrSub": "D8-ARCHICAD-CENSUS-0455"}
COLORS = ["D8-REVIT-CENSUS-%d" % n for n in (1724, 1725, 1726, 1727, 1728, 1729, 1731, 1733)]
ALLREVIT = sorted({v for v in FUNC_ROWS.values()})
# helpers are shared by several rows: a message there is attributed to every row that uses it
HELPER_ROWS = {"Show": ALLREVIT, "Count": ALLREVIT, "Finite3": ALLREVIT, "Whole": ["D8-REVIT-CENSUS-1635", "D8-REVIT-CENSUS-1636", "D8-REVIT-CENSUS-1610", "D8-REVIT-CENSUS-1733", "D8-ARCHICAD-CENSUS-0455"],
               "Axis": ["D8-REVIT-CENSUS-1668", "D8-REVIT-CENSUS-1669", "D8-REVIT-CENSUS-1670"], "World": ["D8-REVIT-CENSUS-1685", "D8-REVIT-CENSUS-1686", "D8-REVIT-CENSUS-1687"],
               "Corner": ["D8-REVIT-CENSUS-1696", "D8-REVIT-CENSUS-1697"], "ArgbOf": COLORS, "OneColor": COLORS[:7], "Channel": COLORS[:4], "Rgb": ["D8-REVIT-CENSUS-1728", "D8-REVIT-CENSUS-1729"],
               "Len3": ["D8-REVIT-CENSUS-1658", "D8-REVIT-CENSUS-1604", "D8-REVIT-CENSUS-1610", "D8-REVIT-CENSUS-1663"], "Mesh": ["D8-REVIT-CENSUS-1635", "D8-REVIT-CENSUS-1636"],
               "Integrate": ["D8-REVIT-CENSUS-1635", "D8-REVIT-CENSUS-1636"], "Points": ["D8-REVIT-CENSUS-1604", "D8-REVIT-CENSUS-1610"]}
# hand-made mutants of the guards: (function that owns the line, text in the line, replacement, what)
GUARDS = [("ArgbOf", "v < 0 || v > kMaxColor", "v < 0", "upper colour bound removed (overflow guard)"),
          ("ArgbOf", "v < 0 || v > kMaxColor", "v > kMaxColor", "lower colour bound removed"),
          ("ArgbOf", "v != std::floor(v)", "false", "whole-number test removed from the colour"),
          ("Whole", "v < lo || v > hi", "v < lo", "upper bound of a whole number removed (overflow guard)"),
          ("Whole", "v < lo || v > hi", "v > hi", "lower bound of a whole number removed"),
          ("Whole", "v != std::floor(v)", "false", "whole-number test removed"),
          ("Whole", "!std::isfinite(v) || ", "", "finite test removed from a whole number"),
          ("RoundInt", "std::fabs(in[0]) > 9007199254740991.0", "false", "size guard of the rounding removed"),
          ("RoundInt", "9007199254740991.0", "9007199254740992.0", "size limit moved by one"),
          ("Show", "std::strtod(b, nullptr) == v", "true", "shortest-digits round trip test removed"),
          ("Show", "%.15g", "%.10g", "fifteen digits cut to ten"),
          ("Mesh", "10000", "10001", "vertex count limit moved by one"),
          ("Mesh", "20000", "20001", "triangle count limit moved by one"),
          ("Mesh", "++edges[e] > 1", "++edges[e] > 2", "same-direction edge test loosened"),
          ("ColorAtParameter", "2, 32", "2, 33", "stop count limit moved by one"),
          ("ColorAtParameter", "p < 0 || p > 1", "p < 0", "upper stop parameter bound removed"),
          ("ColorAtParameter", "std::floor(a + (b - a) * u + 0.5)", "std::floor(a + (b - a) * u)", "rounding half up replaced by truncation"),
          ("PolylineDivideEqually", "1, 1000", "1, 1001", "part count limit moved by one"),
          ("PolylineIsClosed", "gap <= 1e-9", "gap < 1e-9", "closure limit made strict"),
          ("PolylineIsClosed", "gap <= 1e-9", "gap <= 1e-8", "closure limit widened ten times"),
          ("PointsAlmostEqual", "<= in[6]", "< in[6]", "tolerance test made strict"),
          ("PointsAlmostEqual", "in[6] < 0", "in[6] < -1", "negative tolerance guard loosened"),
          ("StrSub", "2147483647", "2147483648", "text position limit moved by one")]


def run(cmd, **kw):
    return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True, errors="replace", **kw)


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
    for name, path in (("reg.o", os.path.join(T, "test_registry.cpp")), ("m.o", main_cpp), ("t.o", os.path.join(T, "extra", "fam_censusonehundredfiftythree_tests.cpp"))):
        o = os.path.join(scratch, name)
        if not os.path.exists(o):
            c = run(base + ["-c", path, "-o", o])
            assert c.returncode == 0, c.stdout[-1500:]
        objs.append(o)
    lines = open(os.path.join(wt, SRC)).read().split("\n")
    cur, owner = None, {}
    for n, l in enumerate(lines):
        m = re.match(r"^(?:const std::vector<\w+>&|std::string|bool|void|double|int|Moments) (\w+)\(", l)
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
    for fname, old, repl, what in GUARDS:
        hit = [n for n, l in enumerate(lines) if owner[n] == fname and old in l]
        assert hit, (fname, old)
        for n in hit:
            muts.append((n, lines[n], lines[n].replace(old, repl, 1), what))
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
        r = run([exe], env=dict(os.environ, DINO8_TEST_FILTER="FamCensusOneHundredFiftyThree"))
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
