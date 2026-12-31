#!/usr/bin/env python3
"""Hand-made mutants of the census62 scene model for what the generated gate does not mutate: string and character literals (the operator, kind and
modifier tables, the messages, the save-text words and separators). Each mutant changes ONE literal of blenderscene_ops.h in an overlay copy, builds the
family test against it and runs it; it is killed when any check fails (a FAILED line or a non-zero exit). Python 3.9, standard library only.
usage: own_mutants_censussixtytwo.py <worktree> <scratch dir> <out dir>"""
import json
import os
import re
import shutil
import subprocess
import sys

H = "dino8-kernel/include/dino8/kernel/blenderscene_ops.h"


def run(cmd, **kw):
    return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, universal_newlines=True, **kw)


LIT = re.compile(r'"(?:[^"\\]|\\.)*"|\'(?:[^\'\\]|\\.)\'')


def mutate_literal(tok):
    if tok[0] == "'":
        c = tok[1:-1]
        return "'%s'" % ("Z" if c != "Z" else "Y")
    body = tok[1:-1]
    return '"' + body + '~' + '"'


def main():
    wt, scratch, outdir = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), os.path.abspath(sys.argv[3])
    os.makedirs(scratch, exist_ok=True)
    os.makedirs(outdir, exist_ok=True)
    rows = json.load(open(os.path.join(wt, "tools", "xo", "family_harness", "censussixtytwo_rows.json"), encoding="utf-8"))
    base = ["c++", "-std=gnu++17", "-O1", "-I" + wt + "/dino8-kernel/tests", "-I" + wt + "/dino8-kernel/tests/extra"]
    reg, mini = os.path.join(scratch, "reg.o"), os.path.join(scratch, "m.o")
    if not os.path.exists(reg):
        assert run(base + ["-I" + wt + "/dino8-kernel/include", "-c", wt + "/dino8-kernel/tests/test_registry.cpp", "-o", reg]).returncode == 0
    if not os.path.exists(mini):
        open(os.path.join(scratch, "m.cpp"), "w").write('#include "test_registry.h"\nint main() { d8test::RunExtras(); return d8test::Failures() ? 1 : 0; }\n')
        assert run(base + ["-I" + wt + "/dino8-kernel/include", "-c", os.path.join(scratch, "m.cpp"), "-o", mini]).returncode == 0
    lines = open(os.path.join(wt, H)).read().split("\n")
    mutants = []
    for n, l in enumerate(lines):
        code = l.split("//")[0] if "//" in l and '"' not in l.split("//")[0][-1:] else l
        if l.lstrip().startswith("//") or l.lstrip().startswith("#"):
            continue
        for m in LIT.finditer(l):
            tok = m.group(0)
            if l[:m.start()].count("//") and l[:m.start()].find("//") < m.start():
                continue
            mutants.append((n, m.start(), m.end(), tok))
    print("literals: %d" % len(mutants))
    per_row = {r["id"]: [] for r in rows}
    shared = []
    ovl = os.path.join(scratch, "ovl")
    for n, a, b, tok in mutants:
        new = list(lines)
        new[n] = lines[n][:a] + mutate_literal(tok) + lines[n][b:]
        shutil.rmtree(ovl, ignore_errors=True)
        dst = os.path.join(ovl, os.path.relpath(H, "dino8-kernel/include"))
        os.makedirs(os.path.dirname(dst))
        open(dst, "w").write("\n".join(new))
        exe = os.path.join(scratch, "mut.bin")
        c = run(base + ["-I" + ovl, "-I" + wt + "/dino8-kernel/include", wt + "/dino8-kernel/tests/extra/fam_censussixtytwo_tests.cpp", reg, mini, "-o", exe, "-lpthread"])
        if c.returncode != 0:
            print("COMPILE-FAILED line %d %s" % (n + 1, tok))
            continue
        r = run([exe], env=dict(os.environ, DINO8_TEST_FILTER="FamCensusSixtyTwo"), timeout=900)
        failed = r.stderr + r.stdout
        dead = "FAILED:" in failed or r.returncode != 0
        rec = {"file": H, "line": n + 1, "original": lines[n].strip(), "mutated": new[n].strip(), "status": "killed" if dead else "survived", "literal": tok}
        shared.append(rec)
        if not dead:
            print("SURVIVED line %d %s" % (n + 1, tok))
        # a table entry mutant belongs to the row of that entry as well
        for r_ in rows:
            key = r_["op"].split(" ")[-1]
            if ('"%s"' % key) in lines[n] and ("{" in lines[n]) and lines[n].strip().startswith("{"):
                per_row[r_["id"]].append(rec)
    json.dump(shared, open(os.path.join(outdir, "own_mutants_all_literals.json"), "w"), indent=0)
    for rid, recs in per_row.items():
        json.dump(recs, open(os.path.join(outdir, "own_mutants_%s.json" % rid.replace("D8-BLENDER-", "")), "w"), indent=0)
    print("literal mutants %d, killed %d" % (len(shared), sum(1 for x in shared if x["status"] == "killed")))


if __name__ == "__main__":
    main()
