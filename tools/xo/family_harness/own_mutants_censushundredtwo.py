#!/usr/bin/env python3
"""Hand-made mutants of the census102 operation table: every operation-name string literal of the header (the table of names, the fixed-length table and the
dispatch in Run), which the generated gate does not mutate (string initialisers), changed one at a time (one letter replaced) in an overlay copy of the header;
the family test is built against the overlay and run; a mutant is killed when a FAILED line names a row of the family or the run aborts.
Python 3.9, standard library only.
usage: own_mutants_censushundredtwo.py <worktree> <scratch dir> <out json> [--jobs N]"""
import json
import os
import re
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

H = "dino8-kernel/include/dino8/kernel/layout_edit_ops_census102.h"
PAT = re.compile(r'"((?:arrange|stack|select|lock|snap|draw|colour|view|measure|section|texture)\.[a-z_]+)"')


def run(cmd, **kw):
    return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True, **kw)


def main():
    wt, scratch, out = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), os.path.abspath(sys.argv[3])
    jobs = int(sys.argv[sys.argv.index("--jobs") + 1]) if "--jobs" in sys.argv else 2
    os.makedirs(scratch, exist_ok=True)
    T = os.path.join(wt, "dino8-kernel", "tests")
    inc = os.path.join(wt, "dino8-kernel", "include")
    base = ["c++", "-std=gnu++17", "-O0", "-I" + inc, "-I" + T, "-I" + os.path.join(T, "extra")]
    reg, mini = os.path.join(scratch, "reg.o"), os.path.join(scratch, "m.o")
    if not os.path.exists(reg):
        assert run(base + ["-c", os.path.join(T, "test_registry.cpp"), "-o", reg]).returncode == 0
    if not os.path.exists(mini):
        open(os.path.join(scratch, "m.cpp"), "w").write('#include "test_registry.h"\nint main() { d8test::RunExtras(); return d8test::Failures() ? 1 : 0; }\n')
        assert run(base + ["-c", os.path.join(scratch, "m.cpp"), "-o", mini]).returncode == 0
    lines = open(os.path.join(wt, H)).read().split("\n")
    sites = []
    for n, l in enumerate(lines):
        for m in PAT.finditer(l):
            sites.append((n, m.start(1), m.group(1)))

    def one(i):
        n, col, name = sites[i]
        ovl = os.path.join(scratch, "ovl%d" % i)
        shutil.rmtree(ovl, ignore_errors=True)
        dst = os.path.join(ovl, os.path.relpath(H, "dino8-kernel/include"))
        os.makedirs(os.path.dirname(dst))
        new = list(lines)
        pos = col + len(name) - 1  # the last letter of the name
        ch = "x" if name[-1] != "x" else "y"
        new[n] = lines[n][:pos] + ch + lines[n][pos + 1:]
        open(dst, "w").write("\n".join(new))
        obj = os.path.join(scratch, "t%d.o" % i)
        exe = os.path.join(scratch, "e%d" % i)
        c = run(["c++", "-std=gnu++17", "-O0", "-I" + ovl, "-I" + inc, "-I" + T, "-I" + os.path.join(T, "extra"), "-c", os.path.join(T, "extra", "fam_censushundredtwo_tests.cpp"), "-o", obj])
        rec = {"file": H, "line": n + 1, "original": lines[n].strip(), "mutated": new[n].strip(), "operator": "operation-name", "name": name}
        if c.returncode != 0:
            rec["status"] = "compile_failed"
        else:
            run(["c++", mini, reg, obj, "-o", exe, "-lpthread"])
            r = run([exe], env=dict(os.environ, DINO8_TEST_FILTER="FamCensusHundredTwo"))
            failed = [x for x in r.stdout.split("\n") if x.startswith("FAILED:")]
            rec["status"] = "killed" if (failed or r.returncode != 0) else "survived"
            rec["failed_checks"] = len(failed)
        for f in (obj, exe):
            if os.path.exists(f):
                os.remove(f)
        shutil.rmtree(ovl, ignore_errors=True)
        print(rec["status"], n + 1, name, flush=True)
        return rec
    with ThreadPoolExecutor(jobs) as ex:
        recs = list(ex.map(one, range(len(sites))))
    json.dump(recs, open(out, "w"), indent=1)
    print("mutants %d killed %d survived %d" % (len(recs), sum(r["status"] == "killed" for r in recs), sum(r["status"] == "survived" for r in recs)))


if __name__ == "__main__":
    main()
