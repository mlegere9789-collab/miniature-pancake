#!/usr/bin/env python3
"""Hand-made mutants of the census126 settings table (the Mk... lines of BuildRegistry, which the generated gate does not mutate: string and
builder-call initialisers). Each round changes one kind of fact for EVERY setting at once (default, key, bound, word list, length limit, empty-text
flag, exclusive-bound flag) in an overlay copy of the header, builds the family test against it and runs it; a mutant of a row is killed when its
row id appears in a FAILED line. Python 3.9, standard library only.
usage: own_mutants_censusonehundredtwentysix.py <worktree> <scratch dir> <out dir>"""
import json
import os
import re
import shutil
import subprocess
import sys

H = "dino8-kernel/include/dino8/kernel/render_review_option_settings_census126.h"
H38 = "dino8-kernel/include/dino8/kernel/model_settings_table.h"


def run(cmd, **kw):
    return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, universal_newlines=True, **kw)


def main():
    wt, scratch, outdir = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), os.path.abspath(sys.argv[3])
    os.makedirs(scratch, exist_ok=True)
    os.makedirs(outdir, exist_ok=True)
    rows = json.load(open(os.path.join(wt, "tools", "xo", "family_harness", "censusonehundredtwentysix_rows.json"), encoding="utf-8"))
    key_rows = {}
    for r in rows:
        m = re.search(r"as the render and review setting (\S+),", r["statement"])
        key_rows.setdefault(m.group(1), []).append(r["id"])
    base = ["c++", "-std=gnu++17", "-O1", "-I" + wt + "/dino8-kernel/tests", "-I" + wt + "/dino8-kernel/tests/extra"]
    reg, mini = os.path.join(scratch, "reg.o"), os.path.join(scratch, "m.o")
    if not os.path.exists(reg):
        assert run(base + ["-I" + wt + "/dino8-kernel/include", "-c", wt + "/dino8-kernel/tests/test_registry.cpp", "-o", reg]).returncode == 0
    if not os.path.exists(mini):
        open(os.path.join(scratch, "m.cpp"), "w").write('#include "test_registry.h"\nint main() { d8test::RunExtras(); return d8test::Failures() ? 1 : 0; }\n')
        assert run(base + ["-I" + wt + "/dino8-kernel/include", "-c", os.path.join(scratch, "m.cpp"), "-o", mini]).returncode == 0
    src = open(os.path.join(wt, H)).read()
    lines = src.split("\n")
    idx = {}
    for k in key_rows:
        i = [n for n, l in enumerate(lines) if re.search(r'^\s+Mk\w+\("%s",' % re.escape(k), l)]
        assert len(i) == 1, (k, i)
        idx[k] = i[0]
    rounds = []

    def rnd(name, fn):
        new, meta = list(lines), {}
        for k, n in idx.items():
            m = fn(lines[n], k)
            if m is None or m == lines[n]:
                continue
            new[n] = m
            for rid in key_rows[k]:
                meta[rid] = (n + 1, lines[n].strip(), m.strip())
        rounds.append((name, new, meta))

    def default_changed(l, k):
        m = re.match(r'(\s+)MkSwitch\("([^"]+)", (true|false)\)', l)
        if m:
            return l.replace(m.group(3), "false" if m.group(3) == "true" else "true", 1)
        m = re.match(r'(\s+)MkWhole\("([^"]+)", (-?\d+), (-?\d+), (-?\d+)\)', l)
        if m:
            return l.replace('", %s, %s, %s)' % m.group(3, 4, 5), '", %d, %s, %s)' % (int(m.group(3)) + 1, m.group(4), m.group(5)))
        m = re.match(r'(\s+)MkReal\("([^"]+)", (-?[\d.]+), ', l)
        if m:
            return l.replace('", %s, ' % m.group(3), '", %s, ' % repr(float(m.group(3)) + 0.5), 1)
        m = re.match(r'(\s+)MkColour\("([^"]+)", "#(\w)', l)
        if m:
            return l.replace('"#%s' % m.group(3), '"#%s' % ("0" if m.group(3) != "0" else "1"), 1)
        m = re.match(r'(\s+)MkText\("([^"]+)", "([^"]*)"', l)
        if m:
            return l.replace('"%s"' % m.group(3), '"%sX"' % m.group(3), 1) if False else re.sub(r'(MkText\("[^"]+", ")([^"]*)(")', r"\1\2X\3", l)
        m = re.match(r'(\s+)MkChoice\("([^"]+)", \{(.*)\}, "([^"]+)"\)', l)
        if m:
            words = re.findall(r'"([^"]+)"', m.group(3))
            other = [w for w in words if w != m.group(4)][0]
            return l.replace(', "%s")' % m.group(4), ', "%s")' % other)
        return None

    def key_changed(l, k):
        return l.replace('"%s",' % k, '"%sx",' % k, 1)

    def lower_up(l, k):
        m = re.search(r'MkWhole\("[^"]+", -?\d+, (-?\d+), (-?\d+)\)', l)
        if m:
            return l.replace(", %s, %s)" % m.groups(), ", %d, %s)" % (int(m.group(1)) + 1, m.group(2)))
        m = re.search(r'MkReal\("[^"]+", [-\d.e]+, (-?[\d.e]+), ', l)
        if m:
            return re.sub(r"(MkReal\(\"[^\"]+\", [-\d.e]+, )(-?[\d.e]+)", lambda x: x.group(1) + repr(float(x.group(2)) + (0.001 if abs(float(x.group(2))) < 2 else 0.5)), l, 1)
        return None

    def lower_down(l, k):
        m = re.search(r'MkWhole\("[^"]+", -?\d+, (-?\d+), (-?\d+)\)', l)
        if m:
            return l.replace(", %s, %s)" % m.groups(), ", %d, %s)" % (int(m.group(1)) - 1, m.group(2)))
        m = re.search(r'MkReal\("[^"]+", [-\d.e]+, (-?[\d.e]+), ', l)
        if m:
            return re.sub(r"(MkReal\(\"[^\"]+\", [-\d.e]+, )(-?[\d.e]+)", lambda x: x.group(1) + repr(float(x.group(2)) - (0.001 if abs(float(x.group(2))) < 2 else 0.5)), l, 1)
        return None

    def lower_nudge_up(l, k):
        # a small move of the lower bound of a real setting, towards the inside (0.0001 to 0.0005; 0 to 0.0004)
        m = re.search(r'(MkReal\("[^"]+", [-\d.e]+, )(-?[\d.e]+)(, )', l)
        if not m:
            return None
        return l.replace(m.group(0), m.group(1) + repr(round(float(m.group(2)) + 0.0004, 10)) + m.group(3), 1)

    def lower_nudge_down(l, k):
        # a small move of the lower bound of a real setting, towards the outside (0 to -0.0004; 0.0001 to -0.0003)
        m = re.search(r'(MkReal\("[^"]+", [-\d.e]+, )(-?[\d.e]+)(, )', l)
        if not m:
            return None
        return l.replace(m.group(0), m.group(1) + repr(round(float(m.group(2)) - 0.0004, 10)) + m.group(3), 1)

    def upper_up(l, k):
        m = re.search(r'MkWhole\("[^"]+", -?\d+, (-?\d+), (-?\d+)\)', l)
        if m:
            return l.replace(", %s, %s)" % m.groups(), ", %s, %d)" % (m.group(1), int(m.group(2)) + 1))
        m = re.search(r'MkReal\("[^"]+", [-\d.e]+, (-?[\d.e]+), (-?[\d.e]+), (true|false)\)', l)
        if m:
            hi = float(m.group(2))
            return l.replace(", %s, %s)" % (m.group(2), m.group(3)), ", %s, %s)" % (repr(hi + (0.001 * max(abs(hi), 1))), m.group(3)))
        return None

    def upper_down(l, k):
        m = re.search(r'MkWhole\("[^"]+", -?\d+, (-?\d+), (-?\d+)\)', l)
        if m:
            return l.replace(", %s, %s)" % m.groups(), ", %s, %d)" % (m.group(1), int(m.group(2)) - 1))
        m = re.search(r'MkReal\("[^"]+", [-\d.e]+, (-?[\d.e]+), (-?[\d.e]+), (true|false)\)', l)
        if m:
            hi = float(m.group(2))
            return l.replace(", %s, %s)" % (m.group(2), m.group(3)), ", %s, %s)" % (repr(hi - 0.001 * max(abs(hi), 1)), m.group(3)))
        return None

    def excl_flipped(l, k):
        if "MkReal(" in l:
            return l.replace(", true)", ", FALSE_)").replace(", false)", ", true)").replace(", FALSE_)", ", false)")
        return None

    def word_changed(l, k):
        m = re.match(r'(\s+)MkChoice\("([^"]+)", \{"([^"]+)"', l)
        if m:
            return l.replace('{"%s"' % m.group(3), '{"%sz"' % m.group(3), 1)
        return None

    def word_dropped(l, k):
        m = re.match(r'(\s+)MkChoice\("([^"]+)", \{(.*)\}, "([^"]+)"\)', l)
        if m:
            words = re.findall(r'"([^"]+)"', m.group(3))
            keep = [w for w in words if w != words[-1] or words[-1] == m.group(4)] if words[-1] != m.group(4) else words[1:]
            return l.replace("{" + m.group(3) + "}", "{" + ", ".join('"%s"' % w for w in keep) + "}")
        return None

    def word_appended(l, k):
        m = re.match(r'(\s+)MkChoice\("([^"]+)", \{(.*)\}, "([^"]+)"\)', l)
        if m:
            return l.replace("{" + m.group(3) + "}", "{" + m.group(3) + ', "auto"}', 1)
        return None

    def word_prepended(l, k):
        m = re.match(r'(\s+)MkChoice\("([^"]+)", \{(.*)\}, "([^"]+)"\)', l)
        if m:
            return l.replace("{" + m.group(3) + "}", '{"none", ' + m.group(3) + "}", 1)
        return None

    def words_swapped(l, k):
        m = re.match(r'(\s+)MkChoice\("([^"]+)", \{(.*)\}, "([^"]+)"\)', l)
        if m:
            w = re.findall(r'"([^"]+)"', m.group(3))
            w[0], w[-1] = w[-1], w[0]
            return l.replace("{" + m.group(3) + "}", "{" + ", ".join('"%s"' % x for x in w) + "}", 1)
        return None

    def maxlen_changed(l, k):
        m = re.match(r'(\s+)MkText\("([^"]+)", "([^"]*)", (\d+), (true|false)\)', l)
        if m:
            return l.replace(", %s, %s)" % (m.group(4), m.group(5)), ", %d, %s)" % (int(m.group(4)) + 1, m.group(5)))
        return None

    def maxlen_lowered(l, k):
        m = re.match(r'(\s+)MkText\("([^"]+)", "([^"]*)", (\d+), (true|false)\)', l)
        if m:
            return l.replace(", %s, %s)" % (m.group(4), m.group(5)), ", %d, %s)" % (int(m.group(4)) - 1, m.group(5)))
        return None

    def empty_flipped(l, k):
        m = re.match(r'(\s+)MkText\("([^"]+)", "([^"]*)", (\d+), (true|false)\)', l)
        if m:
            return l.replace(", %s, %s)" % (m.group(4), m.group(5)), ", %s, %s)" % (m.group(4), "false" if m.group(5) == "true" else "true"))
        return None
    rnd("default changed", default_changed)
    rnd("key renamed", key_changed)
    rnd("lower bound raised", lower_up)
    rnd("lower bound lowered", lower_down)
    rnd("lower bound of a real nudged inwards", lower_nudge_up)
    rnd("lower bound of a real nudged outwards", lower_nudge_down)
    rnd("upper bound raised", upper_up)
    rnd("upper bound lowered", upper_down)
    rnd("exclusive bound flag flipped", excl_flipped)
    rnd("first word changed", word_changed)
    rnd("last word dropped", word_dropped)
    rnd("extra word appended", word_appended)
    rnd("extra word prepended", word_prepended)
    rnd("first and last word swapped", words_swapped)
    rnd("text length limit raised", maxlen_changed)
    rnd("text length limit lowered", maxlen_lowered)
    rnd("empty text flag flipped", empty_flipped)
    # the %.10g precision of RealText is a string literal that the generated gate does not mutate: claim of every row with a real setting
    real_rows = [rid for k, ids in key_rows.items() if re.search(r'^\s+MkReal\("%s",' % re.escape(k), lines[idx[k]]) for rid in ids]
    lines38 = open(os.path.join(wt, H38)).read().split("\n")
    pn = [n for n, l in enumerate(lines38) if '"%.10g"' in l]
    assert len(pn) == 1 and real_rows, (pn, real_rows)
    for name, lit in (("real text precision raised", "%.11g"), ("real text precision lowered", "%.9g"), ("real text precision raised far", "%.17g")):
        new_lines = list(lines38)
        new_lines[pn[0]] = lines38[pn[0]].replace("%.10g", lit)
        rounds.append((name, new_lines, {rid: (pn[0] + 1, lines38[pn[0]].strip(), new_lines[pn[0]].strip()) for rid in real_rows}))
    # the control character test of the text kind: lower boundary 0x20 (0x1f refused, a blank kept), the delete character 0x7f, and the length limit comparison
    text_rows = [rid for k, ids in key_rows.items() if re.search(r'^\s+MkText\("%s",' % re.escape(k), lines[idx[k]]) for rid in ids]
    cn = [n for n, l in enumerate(lines38) if "< 0x20 || c == 0x7f" in l]
    assert len(cn) == 1 and text_rows, (cn, text_rows)
    for name, a, b in (("table text lower control bound lowered", "< 0x20 ||", "< 0x1f ||"), ("table text lower control bound raised", "< 0x20 ||", "<= 0x20 ||"),
                       ("table text delete character moved", "c == 0x7f", "c == 0x7e"), ("table text delete character dropped", " || c == 0x7f", "")):
        new_lines = list(lines38)
        new_lines[cn[0]] = lines38[cn[0]].replace(a, b)
        assert new_lines[cn[0]] != lines38[cn[0]]
        rounds.append((name, new_lines, {rid: (cn[0] + 1, lines38[cn[0]].strip(), new_lines[cn[0]].strip()) for rid in text_rows}))
    per_row = {r["id"]: [] for r in rows}
    ovl = os.path.join(scratch, "ovl")
    for name, new, meta in rounds:
        shutil.rmtree(ovl, ignore_errors=True)
        target = H38 if name.startswith(("real text precision", "table text")) else H
        dst = os.path.join(ovl, os.path.relpath(target, "dino8-kernel/include"))
        os.makedirs(os.path.dirname(dst))
        open(dst, "w").write("\n".join(new))
        exe = os.path.join(scratch, "mut.bin")
        c = run(base + ["-I" + ovl, "-I" + wt + "/dino8-kernel/include", wt + "/dino8-kernel/tests/extra/fam_censusonehundredtwentysix_tests.cpp", reg, mini, "-o", exe, "-lpthread"])
        if c.returncode != 0:
            print("COMPILE-FAILED round %s\n%s" % (name, c.stderr[:600]))
            continue
        r = run([exe], env=dict(os.environ, DINO8_TEST_FILTER="FamCensusOneHundredTwentySix"), timeout=900)
        failed = r.stderr + r.stdout
        for rid, (ln, orig, mut) in meta.items():
            dead = ("FAILED: " + rid) in failed
            per_row[rid].append({"file": (H38 if name.startswith(("real text precision", "table text")) else H), "line": ln, "original": orig, "mutated": mut, "status": "killed" if dead else "survived", "round": name})
            if not dead:
                print("SURVIVED %s %s: %s -> %s" % (name, rid, orig, mut))
        print("round %s: %d mutants, %d killed" % (name, len(meta), sum(1 for rid in meta if ("FAILED: " + rid) in failed)))
    for rid, recs in per_row.items():
        json.dump(recs, open(os.path.join(outdir, "own_mutants_%s.json" % rid.split("-")[-1]), "w"), indent=0)
    print("rows with records: %d, mutants %d, killed %d" % (sum(1 for v in per_row.values() if v), sum(len(v) for v in per_row.values()), sum(1 for v in per_row.values() for x in v if x["status"] == "killed")))


if __name__ == "__main__":
    main()
