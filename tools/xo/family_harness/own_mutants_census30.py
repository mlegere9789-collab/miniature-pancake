#!/usr/bin/env python3
"""Own mutants of the generated type table (datamodel_census30_table.h), whose literals the mutation tool does not touch (they are initialisers at namespace scope):
every mutant changes one literal of the table (a lower or upper bound, a default, a text length, an enum item, a base, a flag, a collection element) in a private copy of the headers, builds the
family test and runs it; the mutant is killed when the build or the test fails.  usage: own_mutants_census30.py <work dir> <count> <seed> <out json>.  Python 3.9, standard library only."""
import json
import os
import random
import re
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
K = os.path.join(ROOT, "dino8-kernel")
TABLE = "include/dino8/kernel/datamodel_census30_table.h"


def mutations(lines):
    out = []
    for i, ln in enumerate(lines):
        m = re.match(r'^(\s+\{)("(?:[^"\\]|\\.)*"), (Kind::\w+), ([-0-9.e+]+), ([-0-9.e+]+), ("(?:[^"\\]|\\.)*"), ("(?:[^"\\]|\\.)*"), (\d+)\},$', ln)
        if m:
            pre, name, kind, lo, hi, df, items, mx = m.groups()
            def rebuild(**kw):
                v = dict(name=name, kind=kind, lo=lo, hi=hi, df=df, items=items, mx=mx)
                v.update(kw)
                return "%s%s, %s, %s, %s, %s, %s, %s},\n" % (pre, v["name"], v["kind"], v["lo"], v["hi"], v["df"], v["items"], v["mx"])
            step = 0.0001 if kind == "Kind::Float" else 1.0
            if kind in ("Kind::Int", "Kind::Float"):
                out.append((i, "lower bound of %s" % name, rebuild(lo=repr(float(lo) + step))))
                out.append((i, "upper bound of %s" % name, rebuild(hi=repr(float(hi) - step))))
            if kind == "Kind::Text":
                out.append((i, "text length of %s" % name, rebuild(mx=str(int(mx) - 1))))
            if kind == "Kind::Enum":
                parts = items[1:-1].split(",")
                out.append((i, "enum items of %s (last item dropped)" % name, rebuild(items='"' + ",".join(parts[:-1]) + '"')))
                out.append((i, "enum items of %s (item renamed)" % name, rebuild(items='"' + ",".join(parts[:1] + ["x" + parts[0]] + parts[2:]) + '"')))
            if kind != "Kind::Bool":
                dtxt = df[1:-1]
                if kind == "Kind::Int":
                    nd = str(int(dtxt) + 1)
                elif kind == "Kind::Float":
                    nd = "%.4f" % (float(dtxt) + 0.0001)
                elif kind == "Kind::Enum":
                    nd = items[1:-1].split(",")[-1]
                    if nd == dtxt: nd = items[1:-1].split(",")[0]
                else:
                    nd = dtxt + "x"
                out.append((i, "default of %s" % name, rebuild(df='"' + nd + '"')))
            else:
                out.append((i, "default of %s" % name, rebuild(df='"false"' if df == '"true"' else '"true"')))
            continue
        m = re.match(r'^(\s+\{)("[^"]*"), ("[^"]*"), (true|false), (true|false), \{$', ln)
        if m:
            pre, name, base, isid, ab = m.groups()
            out.append((i, "is_id of type %s" % name, "%s%s, %s, %s, %s, {\n" % (pre, name, base, "false" if isid == "true" else "true", ab)))
            out.append((i, "abstract flag of type %s" % name, "%s%s, %s, %s, %s, {\n" % (pre, name, base, isid, "false" if ab == "true" else "true")))
            if base != '""':
                out.append((i, "base of type %s" % name, "%s%s, \"ID\", %s, %s, {\n" % (pre, name, isid, ab) if base != '"ID"' else "%s%s, \"\", %s, %s, {\n" % (pre, name, isid, ab)))
            continue
        m = re.match(r'^(\s+\{)("[^"]*"), ("[^"]*")\},$', ln)
        if m:
            pre, name, el = m.groups()
            out.append((i, "element of collection %s" % name, '%s%s, "Object"},\n' % (pre, name) if el != '"Object"' else '%s%s, "Camera"},\n' % (pre, name)))
    return out


def main():
    work, count, seed, out = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), sys.argv[4]
    os.makedirs(work, exist_ok=True)
    src = open(os.path.join(K, TABLE)).read().splitlines(True)
    muts = mutations(src)
    random.Random(seed).shuffle(muts)
    muts = muts[:count]
    inc = os.path.join(work, "inc0")
    if os.path.exists(inc): shutil.rmtree(inc)
    shutil.copytree(os.path.join(K, "include"), inc)
    base = ["g++", "-std=c++17", "-O0", "-I" + os.path.join(K, "include"), "-I" + os.path.join(K, "tests"), "-I" + os.path.join(K, "tests", "extra")]
    main_cpp = os.path.join(work, "main.cpp")
    open(main_cpp, "w").write('#include "test_registry.h"\nint main() { d8test::RunExtras(); return d8test::Failures() ? 1 : 0; }\n')
    reg = os.path.join(work, "reg.o")
    subprocess.check_call(base + ["-c", os.path.join(K, "tests", "test_registry.cpp"), "-o", reg])
    mo = os.path.join(work, "main.o")
    subprocess.check_call(base + ["-c", main_cpp, "-o", mo])
    results = []

    def run(idx_mut):
        idx, (line, desc, new) = idx_mut
        d = os.path.join(work, "m%d" % idx)
        shutil.rmtree(d, ignore_errors=True)
        shutil.copytree(os.path.join(inc), os.path.join(d, "include"))
        t = os.path.join(d, TABLE)
        lines = list(src)
        lines[line] = new
        open(t, "w").write("".join(lines))
        exe = os.path.join(d, "t")
        cmd = ["g++", "-std=c++17", "-O0", "-I" + os.path.join(d, "include"), "-I" + os.path.join(K, "tests"), "-I" + os.path.join(K, "tests", "extra"), os.path.join(K, "tests", "extra", "fam_datamodel_census30_tests.cpp"), reg, mo, "-o", exe]
        p = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        if p.returncode != 0:
            status = "compile_failed"
        else:
            env = dict(os.environ, DINO8_TEST_FILTER="DatamodelCensus30")
            r = subprocess.run([exe], stdout=subprocess.PIPE, stderr=subprocess.PIPE, env=env, timeout=300)
            status = "killed" if (r.returncode != 0 or b"FAILED" in r.stderr) else "survived"
        shutil.rmtree(d, ignore_errors=True)
        return {"line": line + 1, "desc": desc, "mutated": new.strip(), "status": status}

    with ThreadPoolExecutor(2) as ex:
        results = list(ex.map(run, list(enumerate(muts))))
    valid = [r for r in results if r["status"] != "compile_failed"]
    killed = [r for r in valid if r["status"] == "killed"]
    doc = {"file": TABLE, "seed": seed, "mutants": len(results), "valid": len(valid), "killed": len(killed), "survived": [r for r in valid if r["status"] == "survived"], "all": results}
    json.dump(doc, open(out, "w"), indent=1)
    print("own table mutants: valid %d killed %d" % (len(valid), len(killed)))
    for r in doc["survived"]:
        print("SURVIVED", r["line"], r["desc"], r["mutated"])


if __name__ == "__main__":
    main()
