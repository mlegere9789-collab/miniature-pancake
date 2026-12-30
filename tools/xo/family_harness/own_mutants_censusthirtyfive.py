#!/usr/bin/env python3
"""Hand-made mutants of the two census35 tables (the alias text and the variable definitions), which the generated gate does not mutate
(string initialisers and builder calls). Each round changes one kind of fact for EVERY row at once (every alias command, every alias name, every
default, every lower bound, every upper bound, every saved flag) in an overlay copy of the header, builds the family test against it and runs it;
a mutant of a row is killed when its row id appears in a FAILED line. Python 3.9, standard library only.
usage: own_mutants_censusthirtyfive.py <worktree> <scratch dir> <out dir>"""
import json
import os
import re
import shutil
import subprocess
import sys

K = "dino8-kernel/include/dino8/kernel/"


def run(cmd, **kw):
    return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, universal_newlines=True, **kw)


def main():
    wt, scratch, outdir = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), os.path.abspath(sys.argv[3])
    os.makedirs(scratch, exist_ok=True)
    os.makedirs(outdir, exist_ok=True)
    rows = json.load(open(os.path.join(wt, "tools", "xo", "family_harness", "censusthirtyfive_rows.json"), encoding="utf-8"))
    base = ["c++", "-std=gnu++17", "-O1", "-I" + wt + "/dino8-kernel/tests", "-I" + wt + "/dino8-kernel/tests/extra"]
    reg, mini = os.path.join(scratch, "reg.o"), os.path.join(scratch, "m.o")
    if not os.path.exists(reg):
        assert run(base + ["-I" + wt + "/dino8-kernel/include", "-c", wt + "/dino8-kernel/tests/test_registry.cpp", "-o", reg]).returncode == 0
    if not os.path.exists(mini):
        open(os.path.join(scratch, "m.cpp"), "w").write('#include "test_registry.h"\nint main() { d8test::RunExtras(); return d8test::Failures() ? 1 : 0; }\n')
        assert run(base + ["-I" + wt + "/dino8-kernel/include", "-c", os.path.join(scratch, "m.cpp"), "-o", mini]).returncode == 0
    alias_path = K + "cad2d_census35_alias.h"
    vars_path = K + "cad2d_census35_vars.h"
    asrc = open(os.path.join(wt, alias_path)).read()
    vsrc = open(os.path.join(wt, vars_path)).read()
    alines = asrc.split("\n")
    vlines = vsrc.split("\n")
    alias_rows = {}
    for r in rows:
        if r["statement"].startswith("Dino 8 ships the command alias"):
            a, c = r["statement"].split()[6], r["statement"].split("shortcut for ")[1].split(":")[0]
            alias_rows[a] = (r["id"], c)
    var_rows = {r["statement"].split()[4]: r["id"] for r in rows if " system variable as " in r["statement"]}

    def line_index(lines, pat):
        return [i for i, l in enumerate(lines) if re.search(pat, l)]
    rounds = []  # (name, path, new_lines, {row: (lineno, original, mutated)})

    def alias_round(name, fn):
        new, meta = list(alines), {}
        for a, (rid, c) in alias_rows.items():
            i = line_index(alines, r'"%s, \*%s\\n"' % (re.escape(a), re.escape(c)))
            assert len(i) == 1, (a, i)
            new[i[0]] = fn(alines[i[0]], a, c)
            meta[rid] = (i[0] + 1, alines[i[0]].strip(), new[i[0]].strip())
        rounds.append((name, alias_path, new, meta))
    alias_round("alias command lengthened", lambda l, a, c: l.replace("*%s\\n" % c, "*%sX\\n" % c))
    alias_round("alias command first letter changed", lambda l, a, c: l.replace("*%s\\n" % c, "*Q%s\\n" % c[1:]))
    alias_round("alias name last letter changed", lambda l, a, c: l.replace('"%s,' % a, '"%sQ,' % a[:-1]))
    alias_round("alias name lengthened", lambda l, a, c: l.replace('"%s,' % a, '"%sQ,' % a))
    alias_round("alias definition removed", lambda l, a, c: '         ""' + (";" if l.rstrip().endswith(";") else ""))

    def var_round(name, fn):
        new, meta = list(vlines), {}
        for v, rid in var_rows.items():
            i = line_index(vlines, r'Mk(Int|Real|Text)\("%s"' % v)
            assert len(i) == 1, (v, i)
            m = fn(vlines[i[0]], v)
            if m is None:
                continue
            new[i[0]] = m
            meta[rid] = (i[0] + 1, vlines[i[0]].strip(), m.strip())
        rounds.append((name, vars_path, new, meta))

    def bump_default(l, v):
        m = re.search(r'Mk(Int|Real)\("%s", ([-0-9.e]+)\)' % v, l)
        if m:
            return l.replace(m.group(0), 'Mk%s("%s", %s)' % (m.group(1), v, repr(float(m.group(2)) + 1) if m.group(1) == "Real" else str(int(m.group(2)) + 1)))
        return l.replace('"STANDARD"', '"STANDARDX"').replace('"Dino 8"', '"Dino 9"')

    def bump_min(l, v):
        m = re.search(r"\.Min\(([-0-9.e]+)\)", l)
        if m:
            return l.replace(m.group(0), ".Min(%s)" % repr(float(m.group(1)) + (1 if "MkInt" in l else 0.5)).replace("1.0)", "1)") if "MkReal" in l else ".Min(%d)" % (int(m.group(1)) + 1))
        m = re.search(r"\.MinExcl\(([-0-9.e]+)\)", l)
        if m:
            return l.replace(m.group(0), ".Min(%s)" % m.group(1))
        return l.replace(".TextRule(StyleName)", "") if "TextRule" in l else None

    def lower_min(l, v):
        m = re.search(r"\.Min\(([-0-9.e]+)\)", l)
        if m:
            return l.replace(m.group(0), ".Min(%s)" % (repr(float(m.group(1)) - 0.5) if "MkReal" in l else str(int(m.group(1)) - 1)))
        m = re.search(r"\.MinExcl\(([-0-9.e]+)\)", l)
        if m:
            return l.replace(m.group(0), ".MinExcl(%s)" % repr(float(m.group(1)) - 0.5))
        return None

    def raise_max(l, v):
        m = re.search(r"\.Max\(([-0-9.e]+)\)", l)
        if m:
            return l.replace(m.group(0), ".Max(%s)" % (repr(float(m.group(1)) + 0.5) if "MkReal" in l else str(int(m.group(1)) + 1)))
        return None

    def lower_max(l, v):
        m = re.search(r"\.Max\(([-0-9.e]+)\)", l)
        if m:
            return l.replace(m.group(0), ".Max(%s)" % (repr(float(m.group(1)) - 0.5) if "MkReal" in l else str(int(m.group(1)) - 1)))
        return None

    def flip_saved(l, v):
        if ".Saved()" in l:
            return l.replace(".Saved()", "")
        if "Ro()" in l:
            return l.replace(".Ro()", "")
        return l.replace("),", ").Saved(),") if l.rstrip().endswith("),") else None

    def drop_ro(l, v):
        return l.replace(".Ro()", "") if ".Ro()" in l else None
    var_round("variable default changed", bump_default)
    var_round("variable lower bound raised", bump_min)
    var_round("variable lower bound lowered", lower_min)
    var_round("variable upper bound raised", raise_max)
    var_round("variable upper bound lowered", lower_max)
    var_round("variable saved flag flipped", flip_saved)
    var_round("variable read-only flag removed", drop_ro)
    per_row = {r["id"]: [] for r in rows}
    ovl = os.path.join(scratch, "ovl")
    for name, path, new, meta in rounds:
        shutil.rmtree(ovl, ignore_errors=True)
        dst = os.path.join(ovl, os.path.relpath(path, "dino8-kernel/include"))
        os.makedirs(os.path.dirname(dst))
        open(dst, "w").write("\n".join(new))
        exe = os.path.join(scratch, "mut.bin")
        c = run(base + ["-I" + ovl, "-I" + wt + "/dino8-kernel/include", wt + "/dino8-kernel/tests/extra/fam_censusthirtyfive_tests.cpp", reg, mini, "-o", exe, "-lpthread"])
        if c.returncode != 0:
            print("COMPILE-FAILED round %s\n%s" % (name, c.stderr[:600]))
            continue
        r = run([exe], env=dict(os.environ, DINO8_TEST_FILTER="FamCensusThirtyFive"), timeout=900)
        failed = r.stderr
        for rid, (ln, orig, mut) in meta.items():
            dead = (rid in failed)
            per_row[rid].append({"file": path, "line": ln, "original": orig, "mutated": mut, "status": "killed" if dead else "survived", "round": name})
            if not dead:
                print("SURVIVED %s %s: %s -> %s" % (name, rid, orig, mut))
        print("round %s: %d mutants, %d killed" % (name, len(meta), sum(1 for rid in meta if rid in failed)))
    for rid, recs in per_row.items():
        json.dump(recs, open(os.path.join(outdir, "own_mutants_%s.json" % rid.split("-")[-1]), "w"), indent=0)
    print("rows with records: %d, mutants %d, killed %d" % (sum(1 for v in per_row.values() if v), sum(len(v) for v in per_row.values()), sum(1 for v in per_row.values() for x in v if x["status"] == "killed")))


if __name__ == "__main__":
    main()
