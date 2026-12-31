#!/usr/bin/env python3
"""Hand-made mutants of the census71 settings table (the Mk... lines of BuildRegistry, which the generated gate does not mutate: string and
builder-call initialisers). Each round changes one kind of fact for EVERY setting at once (default, key, bound, word list, length limit, empty-text
flag, exclusive-bound flag) in an overlay copy of the header, builds the family test against it and runs it; a mutant of a row is killed when its
row id appears in a FAILED line. Python 3.9, standard library only.
usage: own_mutants_censusseventyone.py <worktree> <scratch dir> <out dir>"""
import json
import os
import re
import shutil
import subprocess
import sys

H = "dino8-kernel/include/dino8/kernel/exchange_options.h"
H2 = "dino8-kernel/include/dino8/kernel/model_settings_table.h"


def run(cmd, **kw):
    return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, universal_newlines=True, encoding="utf-8", errors="replace", **kw)


def main():
    wt, scratch, outdir = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), os.path.abspath(sys.argv[3])
    os.makedirs(scratch, exist_ok=True)
    os.makedirs(outdir, exist_ok=True)
    rows = json.load(open(os.path.join(wt, "tools", "xo", "family_harness", "censusseventyone_rows.json"), encoding="utf-8"))
    key_rows = {}
    for r in rows:
        m = re.search(r"the model setting (\S+),", r["statement"])
        key_rows.setdefault(m.group(1), []).append(r["id"])
    base = ["c++", "-std=gnu++17", "-O1", "-I" + wt + "/dino8-kernel/tests", "-I" + wt + "/dino8-kernel/tests/extra"]
    reg, mini = os.path.join(scratch, "reg.o"), os.path.join(scratch, "m.o")
    if not os.path.exists(reg):
        assert run(base + ["-I" + wt + "/dino8-kernel/include", "-c", wt + "/dino8-kernel/tests/test_registry.cpp", "-o", reg]).returncode == 0
    if not os.path.exists(mini):
        open(os.path.join(scratch, "m.cpp"), "w").write('#include "test_registry.h"\nint main() { d8test::RunExtras(); return d8test::Failures() ? 1 : 0; }\n')
        assert run(base + ["-I" + wt + "/dino8-kernel/include", "-c", os.path.join(scratch, "m.cpp"), "-o", mini]).returncode == 0
    src = open(os.path.join(wt, H)).read()
    lines = src.replace("ms::Mk", "Mk").split("\n")  # the Mk builder calls are mutated without their qualifier; it is put back below
    src2 = open(os.path.join(wt, H2)).read()
    lines2 = src2.split("\n")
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
        rounds.append((name, new, meta, H))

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
    rnd("upper bound raised", upper_up)
    rnd("upper bound lowered", upper_down)
    rnd("exclusive bound flag flipped", excl_flipped)
    rnd("first word changed", word_changed)
    rnd("last word dropped", word_dropped)
    rnd("text length limit raised", maxlen_changed)
    rnd("text length limit lowered", maxlen_lowered)
    rnd("empty text flag flipped", empty_flipped)
    # Load applies the later of two lines for one key (clause c5): first-wins variants of the assignment in Load
    all_rows = [rid for ids in key_rows.values() for rid in ids]
    ld = [n for n, l in enumerate(lines) if l.strip() == "values_[sp->key] = canon;"]
    bd = [n for n, l in enumerate(lines) if l.strip() == "int bad = 0;"]
    assert len(ld) == 1 and bd, (ld, bd)
    for name, edits in (("Load first line of a key wins (seen list)", {bd[0]: lines[bd[0]] + " std::string seen;",
                                                                        ld[0]: '      if (seen.find("\\x01" + sp->key + "\\x01") == std::string::npos) { seen += "\\x01" + sp->key + "\\x01"; values_[sp->key] = canon; }'}),
                        ("Load later line equal to the default is ignored", {ld[0]: "      if (canon != sp->def) values_[sp->key] = canon;"}),
                        ("Load first non-default line of a key wins", {ld[0]: "      if (values_[sp->key] == sp->def) values_[sp->key] = canon;"})):
        new = list(lines)
        for n, t in edits.items():
            new[n] = t
        rounds.append((name, new, {rid: (ld[0] + 1, lines[ld[0]].strip(), new[ld[0]].strip()) for rid in all_rows}, H))
    # Set keeps the earlier journal entries (clause c6): the entry list is cut at the cursor, never emptied
    sj = [n for n, l in enumerate(lines) if l.strip() == "journal_.resize(cursor_);"]
    assert len(sj) == 1, sj
    # and cuts exactly at the cursor, whatever the cursor and the number of undone entries (a Set inside the journal with one, two and three entries pending)
    for name, body in (("Set clears the journal", "journal_.clear();"),
                       ("Set clears the journal when the cursor is inside it (not at its start)", "if (cursor_ > 0 && cursor_ < journal_.size()) journal_.clear(); else journal_.resize(cursor_);"),
                       ("Set clears the journal when entries are pending", "if (cursor_ < journal_.size()) journal_.clear();"),
                       ("Set clears the journal at cursor 1", "if (cursor_ == 1) journal_.clear(); else journal_.resize(cursor_);"),
                       ("Set clears the journal at cursor 2", "if (cursor_ == 2) journal_.clear(); else journal_.resize(cursor_);"),
                       ("Set erases the first entry when the cursor is inside the journal", "if (cursor_ > 0 && cursor_ < journal_.size()) journal_.erase(journal_.begin()); journal_.resize(cursor_);"),
                       ("Set erases the first entry and cuts one short when the cursor is inside the journal", "if (cursor_ > 0 && cursor_ < journal_.size()) { journal_.erase(journal_.begin()); journal_.resize(cursor_ - 1); } else journal_.resize(cursor_);"),
                       ("Set cuts one entry short above cursor 1", "journal_.resize(cursor_ > 1 ? cursor_ - 1 : cursor_);"),
                       ("Set keeps one stale entry when two or more are pending", "if (journal_.size() >= cursor_ + 2) journal_.resize(cursor_ + 1); else journal_.resize(cursor_);"),
                       ("Set drops only the last pending entry", "if (journal_.size() > cursor_) journal_.pop_back();"),
                       ("Set cuts at the cursor only when it is not the start", "if (cursor_ > 0) journal_.resize(cursor_);")):
        new = list(lines)
        new[sj[0]] = "    " + body
        rounds.append((name, new, {rid: (sj[0] + 1, lines[sj[0]].strip(), new[sj[0]].strip()) for rid in all_rows}, H))
    # Load counts every line it cannot apply (clause c5): the count is a sum over lines of any kind (no equals sign, unknown key, refused value) and is not capped
    eqn = [n for n, l in enumerate(lines) if l.strip() == "if (eq == std::string::npos) { ++bad; continue; }"]
    inv = [n for n, l in enumerate(lines) if l.strip() == "if (!sp || !ms::Canonical(*sp, t.substr(eq + 1), canon, msg)) { ++bad; continue; }"]
    rt = [n for n, l in enumerate(lines) if l.strip() == "return bad;"]
    assert len(eqn) == 1 and len(inv) == 1 and len(rt) == 1, (eqn, inv, rt)
    for name, n, body in (("Load flags a line without an equals sign instead of counting it", eqn[0], "if (eq == std::string::npos) { bad = 1; continue; }"),
                          ("Load flags a refused or unknown line instead of counting it", inv[0], "if (!sp || !ms::Canonical(*sp, t.substr(eq + 1), canon, msg)) { bad = 1; continue; }"),
                          ("Load returns only whether a line was bad", rt[0], "return bad ? 1 : 0;"),
                          ("Load caps the count at 2", rt[0], "return bad > 2 ? 2 : bad;"),
                          ("Load caps the count at 3", rt[0], "return bad > 3 ? 3 : bad;"),
                          ("Load caps the count at 4", rt[0], "return bad > 4 ? 4 : bad;")):
        new = list(lines)
        new[n] = "      " + body if n != rt[0] else "    " + body
        rounds.append((name, new, {rid: (n + 1, lines[n].strip(), new[n].strip()) for rid in all_rows}, H))
    # TrimBlanks (blank handling of every offered text and every Load line): a tab is a blank, a vertical tab is not
    tb = [n for n, l in enumerate(lines2) if l.strip().startswith("while (a < b && (s[a] ==")]
    te = [n for n, l in enumerate(lines2) if l.strip().startswith("while (b > a && (s[b - 1] ==")]
    assert len(tb) == 1 and len(te) == 1, (tb, te)
    extra = []
    for cname, cexp in (("carriage return", "'\\r'"), ("newline", "'\\n'"), ("form feed", "'\\f'"), ("NUL", "'\\0'"), ("0xA0 byte", "static_cast<char>(0xA0)")):
        extra.append(("TrimBlanks also trims a leading " + cname, tb[0], " || s[a] == '\\t'", " || s[a] == '\\t' || s[a] == " + cexp))
        extra.append(("TrimBlanks also trims a trailing " + cname, te[0], " || s[b - 1] == '\\t'", " || s[b - 1] == '\\t' || s[b - 1] == " + cexp))
    extra.append(("TrimBlanks trims every isspace character at the start", tb[0], " || s[a] == '\\t'", " || std::isspace(static_cast<unsigned char>(s[a]))"))
    extra.append(("TrimBlanks trims every isspace character at the end", te[0], " || s[b - 1] == '\\t'", " || std::isspace(static_cast<unsigned char>(s[b - 1]))"))
    for name, n, a_, b_ in extra + [("TrimBlanks does not trim a leading tab", tb[0], " || s[a] == '\\t'", ""),
                            ("TrimBlanks does not trim a trailing tab", te[0], " || s[b - 1] == '\\t'", ""),
                            ("TrimBlanks also trims a leading vertical tab", tb[0], " || s[a] == '\\t'", " || s[a] == '\\t' || s[a] == '\\v'"),
                            ("TrimBlanks also trims a trailing vertical tab", te[0], " || s[b - 1] == '\\t'", " || s[b - 1] == '\\t' || s[b - 1] == '\\v'")]:
        assert a_ in lines2[n], (name, lines2[n])
        new_lines = list(lines2)
        new_lines[n] = lines2[n].replace(a_, b_)
        rounds.append((name, new_lines, {rid: (n + 1, lines2[n].strip(), new_lines[n].strip()) for rid in all_rows}, H2))
    # the %.10g precision of RealText is a string literal that the generated gate does not mutate: claim of every row with a real setting
    real_rows = [rid for k, ids in key_rows.items() if re.search(r'^\s+MkReal\("%s",' % re.escape(k), lines[idx[k]]) for rid in ids]
    pn = [n for n, l in enumerate(lines2) if '"%.10g"' in l]
    assert len(pn) == 1 and real_rows, (pn, real_rows)
    for name, lit in (("real text precision raised", "%.11g"), ("real text precision lowered", "%.9g"), ("real text precision raised far", "%.17g")):
        new_lines = list(lines2)
        new_lines[pn[0]] = lines2[pn[0]].replace("%.10g", lit)
        rounds.append((name, new_lines, {rid: (pn[0] + 1, lines2[pn[0]].strip(), new_lines[pn[0]].strip()) for rid in real_rows}, H2))
    per_row = {r["id"]: [] for r in rows}
    ovl = os.path.join(scratch, "ovl")
    for name, new, meta, hfile in rounds:
        shutil.rmtree(ovl, ignore_errors=True)
        dst = os.path.join(ovl, os.path.relpath(hfile, "dino8-kernel/include"))
        os.makedirs(os.path.dirname(dst))
        body = "\n".join(new)
        if hfile == H:
            body = re.sub(r"\bMk(Switch|Choice|Whole|Real|Colour|Text)\(", r"ms::Mk\1(", body)
        open(dst, "w").write(body)
        exe = os.path.join(scratch, "mut.bin")
        c = run(base + ["-I" + ovl, "-I" + wt + "/dino8-kernel/include", wt + "/dino8-kernel/tests/extra/fam_censusseventyone_tests.cpp", reg, mini, "-o", exe, "-lpthread"])
        if c.returncode != 0:
            print("COMPILE-FAILED round %s\n%s" % (name, c.stderr[:600]))
            continue
        r = run([exe], env=dict(os.environ, DINO8_TEST_FILTER="FamCensusSeventyOne"), timeout=900)
        failed = r.stderr + r.stdout
        for rid, (ln, orig, mut) in meta.items():
            dead = ("FAILED: " + rid) in failed
            per_row[rid].append({"file": hfile, "line": ln, "original": orig, "mutated": mut, "status": "killed" if dead else "survived", "round": name})
            if not dead:
                print("SURVIVED %s %s: %s -> %s" % (name, rid, orig, mut))
        print("round %s: %d mutants, %d killed" % (name, len(meta), sum(1 for rid in meta if ("FAILED: " + rid) in failed)))
    for rid, recs in per_row.items():
        json.dump(recs, open(os.path.join(outdir, "own_mutants_%s.json" % rid.split("-")[-1]), "w"), indent=0)
    print("rows with records: %d, mutants %d, killed %d" % (sum(1 for v in per_row.values() if v), sum(len(v) for v in per_row.values()), sum(1 for v in per_row.values() for x in v if x["status"] == "killed")))


if __name__ == "__main__":
    main()
