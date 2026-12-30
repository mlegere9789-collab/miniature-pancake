#!/usr/bin/env python3
"""Own mutants of the spec table blender_props29_spec.h, which mutgate2 can hardly reach (its table is one initialiser of constants).  A copy of the header is written to a scratch
include directory with every range limit of a whole-number, decimal, three-number and text property and every default wrapped so that one environment variable (C29_MUT=k)
selects one mutant: a limit moved up or down by one (whole numbers, text length) or by 0.1 percent (0.001 when it is 0) or a default with a letter appended.  One test binary is built once; each mutant is then run on the
test of the row of its property only and must fail it.  The unmutated run (C29_MUT=0) must pass.
usage: own_mutants_census29.py <worktree> <out.json>   (python 3.9, standard library only)"""
import json
import os
import re
import subprocess
import sys
import tempfile

W = os.path.abspath(sys.argv[1])
OUT = sys.argv[2]
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from census29_spec import SPEC  # noqa: E402

SPECH = os.path.join(W, "dino8-kernel", "include", "dino8", "kernel", "blender_props29_spec.h")
src = open(SPECH).read().split("\n")
LINE = re.compile(r'^(\s*\{"[^"]+", Kind::(\w+), )([^,]+), ([^,]+), (\{.*\}), ("(?:[^"\\]|\\.)*")\},$')
muts = []   # (id, row, property, what)
out_lines = []
j = 0
nid = 1
for ln in src:
    m = LINE.match(ln)
    if not m:
        out_lines.append(ln)
        continue
    kind = m.group(2)
    row, name = SPEC[j][0], SPEC[j][1]
    j += 1
    lo, hi, ch, de = m.group(3), m.group(4), m.group(5), m.group(6)
    if kind in ("Int", "Float", "Vec3"):
        lo = "%s(%d, %s)" % ("N" if kind == "Int" else "M", nid, lo); muts += [(nid, row, name, "lower limit up (one for whole numbers, 0.1 percent else)"), (nid + 1, row, name, "lower limit down (same step)")]; nid += 2
    if kind in ("Int", "Float", "Vec3", "Text"):
        hi = "%s(%d, %s)" % ("N" if kind in ("Int", "Text") else "M", nid, hi); muts += [(nid, row, name, "upper limit up (one for whole numbers and text, 0.1 percent else)"), (nid + 1, row, name, "upper limit down (same step)")]; nid += 2
    de = "S(%d, %s)" % (nid, de); muts.append((nid, row, name, "default with a letter appended")); nid += 1
    out_lines.append("%s%s, %s, %s, %s}," % (m.group(1), lo, hi, ch, de))
assert j == len(SPEC), (j, len(SPEC))
text = "\n".join(out_lines)
text = text.replace("enum class Kind", '''inline int c29_mut = 0;
inline double N(int k, double v) { return c29_mut == k ? v + 1.0 : (c29_mut == k + 1 ? v - 1.0 : v); }
inline double M(int k, double v) { return c29_mut == k ? v * 1.001 + (v == 0 ? 0.001 : 0.0) : (c29_mut == k + 1 ? v * 0.999 - (v == 0 ? 0.001 : 0.0) : v); }
inline std::string S(int k, const char* v) { return c29_mut == k ? std::string(v) + "x" : std::string(v); }
enum class Kind''', 1)
work = tempfile.mkdtemp(prefix="c29own_")
inc = os.path.join(work, "inc", "dino8", "kernel")
os.makedirs(inc)
open(os.path.join(inc, "blender_props29_spec.h"), "w").write(text)
main = os.path.join(work, "main.cpp")
open(main, "w").write('#include <cstdlib>\n#include "dino8/kernel/blender_props29.h"\n#include "test_registry.h"\nint main() { if (const char* e = std::getenv("C29_MUT")) dino8::kernel::blenderprops29::c29_mut = std::atoi(e); d8test::RunExtras(); return d8test::Failures() ? 1 : 0; }\n')
exe = os.path.join(work, "t")
T = os.path.join(W, "dino8-kernel", "tests")
cmd = ["g++", "-std=gnu++17", "-O1", "-I" + os.path.join(work, "inc"), "-I" + os.path.join(W, "dino8-kernel", "include"), "-I" + T, "-I" + os.path.join(T, "extra"), os.path.join(T, "test_registry.cpp"),
       os.path.join(T, "extra", "fam_census29_tests.cpp"), main, "-o", exe]
r = subprocess.run(cmd, capture_output=True, text=True)
if r.returncode:
    print(r.stderr[-2000:])
    sys.exit(1)


def run(k, row):
    e = dict(os.environ, C29_MUT=str(k), DINO8_TEST_FILTER="extra::Census29Row" + row)
    p = subprocess.run([exe], capture_output=True, text=True, env=e, timeout=300)
    return p.returncode != 0 or "FAILED:" in p.stdout


assert not run(0, ""), "the unmutated run must pass"
res, killed = [], 0
for k, row, name, what in muts:
    ok = run(k, row)
    killed += ok
    res.append({"id": k, "row": row, "property": name, "mutant": what, "killed": ok})
json.dump({"own_mutants": len(muts), "own_killed": killed, "mutants": res}, open(OUT, "w"), indent=1)
print("own mutants %d killed %d" % (len(muts), killed))
for x in res:
    if not x["killed"]:
        print("SURVIVED", x)
