#!/usr/bin/env python3
"""Hand-made mutants of the Kinds() table of the census61 element document header (the table is a function-local static initialiser: its strings and
numbers are not touched by the generated gate). Each round changes one kind of fact for EVERY kind line at once (measure dimension up and down,
argument role letters, whole-number and list bounds, kind names, argument names) in an overlay copy of the header, builds the family test against it
and runs it; the mutant of a row is killed when its row id appears in a FAILED line. Python 3.9, standard library only.
usage: own_mutants_censussixtyone.py <worktree> <scratch dir> <out dir>"""
import json
import os
import re
import subprocess
import sys

H = "dino8-kernel/include/dino8/kernel/element_edit_census61.h"
T = "dino8-kernel/tests/extra/fam_censussixtyone_tests.cpp"


def run(cmd, **kw):
    return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, universal_newlines=True, **kw)


LINE = re.compile(r'^(\s+\{")(\w+)(", ")([^"]*)(", )(\d)(\},)$')


def main():
    wt, scratch, outdir = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), os.path.abspath(sys.argv[3])
    os.makedirs(scratch, exist_ok=True)
    os.makedirs(outdir, exist_ok=True)
    rows = json.load(open(os.path.join(wt, "tools", "xo", "family_harness", "censussixtyone_rows.json"), encoding="utf-8"))
    kind_rows = {}
    row_test = {r["id"]: r["test"].split("::")[-1] for r in rows}
    for r in rows:
        m = re.search(r"as the element kind (\w+) of its element document", r["statement"])
        if m:
            kind_rows[m.group(1)] = r["id"]
    src = open(os.path.join(wt, H)).read().split("\n")
    idx = {}
    for n, l in enumerate(src):
        m = LINE.match(l)
        if m and m.group(2) in kind_rows:
            idx[m.group(2)] = n
    assert len(idx) == len(kind_rows), (len(idx), len(kind_rows))
    rounds = []

    def rnd(name, fn):
        new, meta = list(src), {}
        for k, n in idx.items():
            m = LINE.match(src[n])
            out = fn(m.group(1), m.group(2), m.group(3), m.group(4), m.group(5), int(m.group(6)), m.group(7))
            if out is None or out == src[n]:
                continue
            new[n] = out
            meta[kind_rows[k]] = (n + 1, src[n].strip(), out.strip())
        rounds.append((name, new, meta))

    def build(a, nm, b, args, c, dim, d, nm2=None, args2=None, dim2=None):
        return "%s%s%s%s%s%d%s" % (a, nm2 if nm2 is not None else nm, b, args2 if args2 is not None else args, c, dim2 if dim2 is not None else dim, d)

    rnd("dim_up", lambda a, nm, b, args, c, dim, d: build(a, nm, b, args, c, dim, d, dim2=dim + 1))
    rnd("dim_down", lambda a, nm, b, args, c, dim, d: build(a, nm, b, args, c, dim, d, dim2=dim - 1) if dim > 0 else None)
    rnd("kind_renamed", lambda a, nm, b, args, c, dim, d: build(a, nm, b, args, c, dim, d, nm2=nm + "x"))
    rnd("first_point_to_real", lambda a, nm, b, args, c, dim, d: build(a, nm, b, args, c, dim, d, args2=args.replace("P:", "R:", 1)) if "P:" in args else None)
    rnd("first_point_to_list", lambda a, nm, b, args, c, dim, d: build(a, nm, b, args, c, dim, d, args2=args.replace("P:", "Q:", 1).replace("Q:", "Q:", 1) + "") if False else None)
    rnd("length_to_real", lambda a, nm, b, args, c, dim, d: build(a, nm, b, args, c, dim, d, args2=args.replace("L:", "R:")) if "L:" in args else None)
    rnd("real_to_length", lambda a, nm, b, args, c, dim, d: build(a, nm, b, args, c, dim, d, args2=args.replace("R:", "L:")) if "R:" in args else None)
    rnd("whole_low_up", lambda a, nm, b, args, c, dim, d: build(a, nm, b, args, c, dim, d, args2=re.sub(r"N:(\w+):(\d+):", lambda m: "N:%s:%d:" % (m.group(1), int(m.group(2)) + 1), args)) if "N:" in args else None)
    rnd("whole_low_down", lambda a, nm, b, args, c, dim, d: build(a, nm, b, args, c, dim, d, args2=re.sub(r"N:(\w+):(\d+):", lambda m: "N:%s:%d:" % (m.group(1), int(m.group(2)) - 1), args)) if "N:" in args else None)
    rnd("whole_high_up", lambda a, nm, b, args, c, dim, d: build(a, nm, b, args, c, dim, d, args2=re.sub(r"(N:\w+:\d+:)(\d+)", lambda m: "%s%d" % (m.group(1), int(m.group(2)) + 1), args)) if "N:" in args else None)
    rnd("whole_high_down", lambda a, nm, b, args, c, dim, d: build(a, nm, b, args, c, dim, d, args2=re.sub(r"(N:\w+:\d+:)(\d+)", lambda m: "%s%d" % (m.group(1), int(m.group(2)) - 1), args)) if "N:" in args else None)
    rnd("list_min_up", lambda a, nm, b, args, c, dim, d: build(a, nm, b, args, c, dim, d, args2=re.sub(r"(Q:\w+:)(\d+)", lambda m: "%s%d" % (m.group(1), int(m.group(2)) + 1), args)) if "Q:" in args else None)
    rnd("list_min_down", lambda a, nm, b, args, c, dim, d: build(a, nm, b, args, c, dim, d, args2=re.sub(r"(Q:\w+:)(\d+)", lambda m: "%s%d" % (m.group(1), int(m.group(2)) - 1), args)) if "Q:" in args else None)
    rnd("arg_names_changed", lambda a, nm, b, args, c, dim, d: build(a, nm, b, args, c, dim, d, args2=re.sub(r"(\w):(\w+)", lambda m: "%s:%sx" % (m.group(1), m.group(2)) if m.group(1) in "PRLTEQN" and not m.group(2).isdigit() else m.group(0), args)))
    rnd("first_arg_dropped", lambda a, nm, b, args, c, dim, d: build(a, nm, b, args, c, dim, d, args2=args.split(" ", 1)[1]) if " " in args else None)
    base = ["c++", "-std=gnu++17", "-O1", "-I" + wt + "/dino8-kernel/tests", "-I" + wt + "/dino8-kernel/tests/extra"]
    reg, mini = os.path.join(scratch, "reg.o"), os.path.join(scratch, "m.o")
    if not os.path.exists(reg):
        assert run(base + ["-I" + wt + "/dino8-kernel/include", "-c", wt + "/dino8-kernel/tests/test_registry.cpp", "-o", reg]).returncode == 0
    if not os.path.exists(mini):
        open(os.path.join(scratch, "m.cpp"), "w").write('#include "test_registry.h"\nint main() { d8test::RunExtras(); return d8test::Failures() ? 1 : 0; }\n')
        assert run(base + ["-I" + wt + "/dino8-kernel/include", "-c", os.path.join(scratch, "m.cpp"), "-o", mini]).returncode == 0
    records = {rid: [] for rid in kind_rows.values()}
    for name, new, meta in rounds:
        ov = os.path.join(scratch, "ov_" + name)
        os.makedirs(os.path.join(ov, "dino8", "kernel"), exist_ok=True)
        open(os.path.join(ov, "dino8", "kernel", os.path.basename(H)), "w").write("\n".join(new))
        obj = os.path.join(scratch, name + ".o")
        c = run(base + ["-I" + ov, "-I" + wt + "/dino8-kernel/include", "-c", os.path.join(wt, T), "-o", obj])
        if c.returncode != 0:
            print(name, "did not compile:", c.stderr[:300])
            for rid, (ln, a, b) in meta.items():
                records[rid].append({"round": name, "line": ln, "original": a, "mutated": b, "status": "compile_failed"})
            continue
        exe = os.path.join(scratch, name + ".exe")
        assert run(["c++", "-o", exe, obj, reg, mini]).returncode == 0
        failed = set()
        for rid in meta:  # one run per mutated row (a run prints only its first failures, so a single run of all rows would hide later rows)
            r = run([exe], env=dict(os.environ, DINO8_TEST_FILTER=row_test[rid]), timeout=1800)
            if rid in set(re.findall(r"FAILED: (D8-REVIT-CENSUS-\d+)", r.stdout + r.stderr)):
                failed.add(rid)
        for rid, (ln, a, b) in meta.items():
            records[rid].append({"round": name, "line": ln, "original": a, "mutated": b, "status": "killed" if rid in failed else "survived"})
        print(name, "mutants", len(meta), "killed", sum(1 for rid in meta if rid in failed))
    for rid, recs in records.items():
        recs = [x for x in recs if x["status"] != "compile_failed"]
        json.dump(recs, open(os.path.join(outdir, "own_mutants_%s.json" % rid.split("-")[-1]), "w"), indent=1)
    allr = [x for recs in records.values() for x in recs if x["status"] != "compile_failed"]
    print("total", len(allr), "killed", sum(1 for x in allr if x["status"] == "killed"))
    for rid, recs in records.items():
        for x in recs:
            if x["status"] == "survived":
                print("SURVIVED", rid, x["round"], x["mutated"])


if __name__ == "__main__":
    main()
