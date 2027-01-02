#!/usr/bin/env python3
"""Hand-made mutants of the census165 settings table (the Mk... lines of BuildRegistry, which the generated gate does not mutate: string and
builder-call initialisers). Each round changes one kind of fact for EVERY setting at once (default, key, bound, word list, length limit, empty-text
flag, exclusive-bound flag) in an overlay copy of the header, builds the family test against it and runs it; a mutant of a row is killed when its
row id appears in a FAILED line. Python 3.9, standard library only.
usage: own_mutants_censusonehundredsixtyfive.py <worktree> <scratch dir> <out dir>"""
import json
import os
import re
import shutil
import subprocess
import sys

H = "dino8-kernel/include/dino8/kernel/settings_reset_censusonehundredsixtyfive.h"


def run(cmd, **kw):
    return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, universal_newlines=True, **kw)


def main():
    wt, scratch, outdir = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), os.path.abspath(sys.argv[3])
    os.makedirs(scratch, exist_ok=True)
    os.makedirs(outdir, exist_ok=True)
    rows = json.load(open(os.path.join(wt, "tools", "xo", "family_harness", "censusonehundredsixtyfive_rows.json"), encoding="utf-8"))
    key_rows = {}
    for r in rows:
        m = re.search(r"of the setting (\S+) \(", r["statement"])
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
        i = [n for n, l in enumerate(lines) if re.search(r'^\s+(?:ms::)?Mk\w+\("%s",' % re.escape(k), l)]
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
        rounds.append((name, new, meta, H))

    def default_changed(l, k):
        m = re.match(r'(\s+)(?:ms::)?MkSwitch\("([^"]+)", (true|false)\)', l)
        if m:
            return l.replace(m.group(3), "false" if m.group(3) == "true" else "true", 1)
        m = re.match(r'(\s+)(?:ms::)?MkWhole\("([^"]+)", (-?\d+), (-?\d+), (-?\d+)\)', l)
        if m:
            return l.replace('", %s, %s, %s)' % m.group(3, 4, 5), '", %d, %s, %s)' % (int(m.group(3)) + 1, m.group(4), m.group(5)))
        m = re.match(r'(\s+)(?:ms::)?MkReal\("([^"]+)", (-?[\d.]+), ', l)
        if m:
            return l.replace('", %s, ' % m.group(3), '", %s, ' % repr(float(m.group(3)) + 0.5), 1)
        m = re.match(r'(\s+)(?:ms::)?MkColour\("([^"]+)", "#(\w)', l)
        if m:
            return l.replace('"#%s' % m.group(3), '"#%s' % ("0" if m.group(3) != "0" else "1"), 1)
        m = re.match(r'(\s+)(?:ms::)?MkText\("([^"]+)", "([^"]*)"', l)
        if m:
            return l.replace('"%s"' % m.group(3), '"%sX"' % m.group(3), 1) if False else re.sub(r'(MkText\("[^"]+", ")([^"]*)(")', r"\1\2X\3", l)
        m = re.match(r'(\s+)(?:ms::)?MkChoice\("([^"]+)", \{(.*)\}, "([^"]+)"\)', l)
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
        m = re.match(r'(\s+)(?:ms::)?MkChoice\("([^"]+)", \{"([^"]+)"', l)
        if m:
            return l.replace('{"%s"' % m.group(3), '{"%sz"' % m.group(3), 1)
        return None

    def word_dropped(l, k):
        m = re.match(r'(\s+)(?:ms::)?MkChoice\("([^"]+)", \{(.*)\}, "([^"]+)"\)', l)
        if m:
            words = re.findall(r'"([^"]+)"', m.group(3))
            keep = [w for w in words if w != words[-1] or words[-1] == m.group(4)] if words[-1] != m.group(4) else words[1:]
            return l.replace("{" + m.group(3) + "}", "{" + ", ".join('"%s"' % w for w in keep) + "}")
        return None

    def word_added(l, k):
        m = re.match(r'(\s+)(?:ms::)?MkChoice\("([^"]+)", \{(.*)\}, "([^"]+)"\)', l)
        if m:
            return l.replace("{" + m.group(3) + "}", "{" + m.group(3) + ', "zz"}')
        return None

    def maxlen_changed(l, k):
        m = re.match(r'(\s+)(?:ms::)?MkText\("([^"]+)", "([^"]*)", (\d+), (true|false)\)', l)
        if m:
            return l.replace(", %s, %s)" % (m.group(4), m.group(5)), ", %d, %s)" % (int(m.group(4)) + 1, m.group(5)))
        return None

    def maxlen_lowered(l, k):
        m = re.match(r'(\s+)(?:ms::)?MkText\("([^"]+)", "([^"]*)", (\d+), (true|false)\)', l)
        if m:
            return l.replace(", %s, %s)" % (m.group(4), m.group(5)), ", %d, %s)" % (int(m.group(4)) - 1, m.group(5)))
        return None

    def empty_flipped(l, k):
        m = re.match(r'(\s+)(?:ms::)?MkText\("([^"]+)", "([^"]*)", (\d+), (true|false)\)', l)
        if m:
            return l.replace(", %s, %s)" % (m.group(4), m.group(5)), ", %s, %s)" % (m.group(4), "false" if m.group(5) == "true" else "true"))
        return None
    rnd("default changed", default_changed)
    rnd("key renamed", key_changed)
    rnd("lower bound raised", lower_up)
    rnd("lower bound lowered", lower_down)
    rnd("upper bound raised", upper_up)
    rnd("upper bound lowered", upper_down)
    rnd("exclusive bound flag flipped", excl_flipped)
    rnd("first word changed", word_changed)
    rnd("last word dropped", word_dropped)
    rnd("word added", word_added)
    rnd("text length limit raised", maxlen_changed)
    rnd("text length limit lowered", maxlen_lowered)
    rnd("empty text flag flipped", empty_flipped)
    # the %.10g precision of RealText is a string literal that the generated gate does not mutate: claim of every row with a real setting
    real_rows = [rid for k, ids in key_rows.items() if re.search(r'^\s+(?:ms::)?MkReal\("%s",' % re.escape(k), lines[idx[k]]) for rid in ids]
    MH = "dino8-kernel/include/dino8/kernel/model_settings_table.h"
    mlines = open(os.path.join(wt, MH)).read().split("\n")
    pn = [n for n, l in enumerate(mlines) if '"%.10g"' in l]
    assert len(pn) == 1 and real_rows, (pn, real_rows)
    for name, lit in (("real text precision raised", "%.11g"), ("real text precision lowered", "%.9g"), ("real text precision raised far", "%.17g")):
        new_lines = list(mlines)
        new_lines[pn[0]] = mlines[pn[0]].replace("%.10g", lit)
        rounds.append((name, new_lines, {rid: (pn[0] + 1, mlines[pn[0]].strip(), new_lines[pn[0]].strip()) for rid in real_rows}, MH))
    # neighbouring-double mutants of the real bounds: the compare line of ParseReal and the registry bounds (a unit in the last place, a relative 1e-12)
    cmp_n = [n for n, l in enumerate(mlines) if l.strip().startswith("if (v < sp.lo || (sp.lo_excl && v == sp.lo) || v > sp.hi)")]
    assert len(cmp_n) == 1, cmp_n
    real_par = {}
    for k in key_rows:
        m = re.search(r'MkReal\("%s", ([-\d.e]+), ([-\d.e]+), ([-\d.e]+), (true|false)\)' % re.escape(k), lines[idx[k]])
        if m:
            real_par[k] = (float(m.group(2)), float(m.group(3)), m.group(4) == "true")
    rows_of = lambda pred: [rid for k, ids in key_rows.items() if k in real_par and pred(*real_par[k]) for rid in ids]
    orig_cmp = mlines[cmp_n[0]]
    for name, repl, pred in (
            ("real upper compare loosened by a relative 1e-12", ("v > sp.hi", "v > sp.hi * (1 + 1e-12)"), lambda lo, hi, ex: True),
            ("real lower compare loosened by a relative 1e-12", ("v < sp.lo ||", "v < sp.lo - 1e-12 * std::fabs(sp.lo) ||"), lambda lo, hi, ex: lo != 0),
            ("real exclusive lower bound also refuses up to lo + 1e-15", ("(sp.lo_excl && v == sp.lo)", "(sp.lo_excl && v <= sp.lo + 1e-15)"), lambda lo, hi, ex: ex),
            ("real exclusive lower bound also refuses up to lo + 1e-300", ("(sp.lo_excl && v == sp.lo)", "(sp.lo_excl && v <= sp.lo + 1e-300)"), lambda lo, hi, ex: ex and lo == 0),  # for a non-zero lo, lo + 1e-300 == lo in double precision: the mutant is the original,
            ("real upper compare tightened by a relative 1e-12", ("v > sp.hi", "v > sp.hi * (1 - 1e-12)"), lambda lo, hi, ex: True),
            ("real lower compare tightened by a relative 1e-12", ("v < sp.lo ||", "v < sp.lo + 1e-12 * std::fabs(sp.lo) ||"), lambda lo, hi, ex: lo != 0)):
        rr = rows_of(pred)
        new_lines = list(mlines)
        new_lines[cmp_n[0]] = orig_cmp.replace(repl[0], repl[1], 1)
        assert new_lines[cmp_n[0]] != orig_cmp
        rounds.append((name, new_lines, {rid: (cmp_n[0] + 1, orig_cmp.strip(), new_lines[cmp_n[0]].strip()) for rid in rr}, MH))
    import math as _m

    def bound_move(which, steps):
        def fn(l, k):
            m = re.search(r'(MkReal\("[^"]+", [-\d.e]+, )([-\d.e]+), ([-\d.e]+)(, (?:true|false)\))', l)
            if not m:
                return None
            lo, hi = float(m.group(2)), float(m.group(3))
            if which == "lo":
                lo = _m.nextafter(lo, _m.inf if steps > 0 else -_m.inf)
            else:
                hi = _m.nextafter(hi, _m.inf if steps > 0 else -_m.inf)
            return l[:m.start()] + m.group(1) + repr(lo) + ", " + repr(hi) + m.group(4) + l[m.end():]
        return fn
    rnd("registry lower bound one double up", bound_move("lo", 1))
    rnd("registry lower bound one double down", bound_move("lo", -1))
    rnd("registry upper bound one double up", bound_move("hi", 1))
    rnd("registry upper bound one double down", bound_move("hi", -1))

    def hi_rel(l, k):
        m = re.search(r'(MkReal\("[^"]+", [-\d.e]+, [-\d.e]+, )([-\d.e]+)(, (?:true|false)\))', l)
        return l[:m.start()] + m.group(1) + repr(float(m.group(2)) * (1 + 1e-12)) + m.group(3) + l[m.end():] if m else None
    rnd("registry upper bound raised by a relative 1e-12", hi_rel)
    # the overflow guard of the whole-number branch (mutgate2 makes no delete-if-guard mutants): neutralised, a digit string that wraps 64 bits is accepted
    whole_rows = [rid for k, ids in key_rows.items() if re.search(r'^\s+(?:ms::)?MkWhole\("%s",' % re.escape(k), lines[idx[k]]) for rid in ids]
    gn = [n for n, l in enumerate(mlines) if l.strip() == "if (v > lim) { msg = sp.key + \": outside the allowed range\"; return false; }"]
    assert len(gn) == 1 and whole_rows, (gn, whole_rows)
    for name, repl in (("overflow guard neutralised", "if (false) { msg = sp.key + \": outside the allowed range\"; return false; }"),):
        new_lines = list(mlines)
        new_lines[gn[0]] = mlines[gn[0]].replace(mlines[gn[0]].strip(), repl)
        rounds.append((name, new_lines, {rid: (gn[0] + 1, mlines[gn[0]].strip(), new_lines[gn[0]].strip()) for rid in whole_rows}, MH))
    # truncation of loops and caps in ResetAll and ChangedListing (the mutgate2 operator set makes no mutants of this kind): every row is claimed on them
    all_rows = [r["id"] for r in rows]
    for name, orig_frag, new_frag in (
            ("reset of all collects at most two changed settings", "if (cur != s.def) ch.push_back({s.key, cur, s.def});", "if (cur != s.def && ch.size() < 2) ch.push_back({s.key, cur, s.def});"),
            ("reset of all reports at most two changed settings", "const int n = static_cast<int>(ch.size());", "const int n = static_cast<int>(ch.size()) > 2 ? 2 : static_cast<int>(ch.size());"),
            ("reset of all restores at most two settings", "for (const Item& it : ch) values_[it.key] = it.after;", "for (size_t q = 0; q < ch.size() && q < 2; ++q) values_[ch[q].key] = ch[q].after;"),
            ("reset of all reports at most sixteen changed settings", "const int n = static_cast<int>(ch.size());", "const int n = static_cast<int>(ch.size()) > 16 ? 16 : static_cast<int>(ch.size());"),
            ("reset of all collects at most sixteen changed settings", "if (cur != s.def) ch.push_back({s.key, cur, s.def});", "if (cur != s.def && ch.size() < 16) ch.push_back({s.key, cur, s.def});"),
            ("changed listing stops after two lines", "if (kv.second != FindSpec(kv.first)->def) out += ListLine(kv.first);",
             "if (kv.second != FindSpec(kv.first)->def && (out.find('\\n') == std::string::npos || out.find('\\n', out.find('\\n') + 1) == std::string::npos)) out += ListLine(kv.first);")):
        hit = [n for n, l in enumerate(lines) if orig_frag in l]
        assert len(hit) == 1, (name, hit)
        new_lines = list(lines)
        new_lines[hit[0]] = lines[hit[0]].replace(orig_frag, new_frag)
        rounds.append((name, new_lines, {rid: (hit[0] + 1, lines[hit[0]].strip(), new_lines[hit[0]].strip()) for rid in all_rows}, H))
    per_row = {r["id"]: [] for r in rows}
    ovl = os.path.join(scratch, "ovl")
    for name, new, meta, hdr in rounds:
        shutil.rmtree(ovl, ignore_errors=True)
        dst = os.path.join(ovl, os.path.relpath(hdr, "dino8-kernel/include"))
        os.makedirs(os.path.dirname(dst))
        open(dst, "w").write("\n".join(new))
        exe = os.path.join(scratch, "mut.bin")
        c = run(base + ["-I" + ovl, "-I" + wt + "/dino8-kernel/include", wt + "/dino8-kernel/tests/extra/fam_censusonehundredsixtyfive_tests.cpp", reg, mini, "-o", exe, "-lpthread"])
        if c.returncode != 0:
            print("COMPILE-FAILED round %s\n%s" % (name, c.stderr[:600]))
            continue
        r = run([exe], env=dict(os.environ, DINO8_TEST_FILTER="FamCensusOneHundredSixtyFive"), timeout=900)
        failed = r.stderr + r.stdout
        for rid, (ln, orig, mut) in meta.items():
            dead = ("FAILED: " + rid) in failed
            per_row[rid].append({"file": hdr, "line": ln, "original": orig, "mutated": mut, "status": "killed" if dead else "survived", "round": name})
            if not dead:
                print("SURVIVED %s %s: %s -> %s" % (name, rid, orig, mut))
        print("round %s: %d mutants, %d killed" % (name, len(meta), sum(1 for rid in meta if ("FAILED: " + rid) in failed)))
    for rid, recs in per_row.items():
        json.dump(recs, open(os.path.join(outdir, "own_mutants_%s.json" % rid[3:]), "w"), indent=0)
    print("rows with records: %d, mutants %d, killed %d" % (sum(1 for v in per_row.values() if v), sum(len(v) for v in per_row.values()), sum(1 for v in per_row.values() for x in v if x["status"] == "killed")))


if __name__ == "__main__":
    main()
