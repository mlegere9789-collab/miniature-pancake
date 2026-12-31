#!/usr/bin/env python3
"""Hand-made mutants of the census59 settings table (the Mk... lines of BuildRegistry, which the generated gate does not mutate: string and
builder-call initialisers). Each round changes one kind of fact for EVERY setting at once (default, key, bound, word list, length limit, empty-text
flag, exclusive-bound flag) in an overlay copy of the header, builds the family test against it and runs it; a mutant of a row is killed when its
row id appears in a FAILED line. Python 3.9, standard library only.
usage: own_mutants_censusfiftynine.py <worktree> <scratch dir> <out dir>"""
import json
import os
import re
import shutil
import subprocess
import sys

H = "dino8-kernel/include/dino8/kernel/render_collab_settings.h"
H2 = "dino8-kernel/include/dino8/kernel/model_settings_table.h"


def run(cmd, **kw):
    return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, universal_newlines=True, **kw)


def main():
    wt, scratch, outdir = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), os.path.abspath(sys.argv[3])
    os.makedirs(scratch, exist_ok=True)
    os.makedirs(outdir, exist_ok=True)
    rows = json.load(open(os.path.join(wt, "tools", "xo", "family_harness", "censusfiftynine_rows.json"), encoding="utf-8"))
    key_rows = {}
    special = []
    for r in rows:
        m = re.search(r"collaboration setting (\S+),", r["statement"])
        if m:
            key_rows.setdefault(m.group(1), []).append(r["id"])
        else:
            special.append(r["id"])  # the preset, reset and group rows: no key of their own; they are covered by the gate and the table rows' rounds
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
        i = [n for n, l in enumerate(lines) if re.search(r'^\s+ms::Mk\w+\("%s",' % re.escape(k), l)]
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
        m = re.match(r'(\s+)ms::MkSwitch\("([^"]+)", (true|false)\)', l)
        if m:
            return l.replace(m.group(3), "false" if m.group(3) == "true" else "true", 1)
        m = re.match(r'(\s+)ms::MkWhole\("([^"]+)", (-?\d+), (-?\d+), (-?\d+)\)', l)
        if m:
            return l.replace('", %s, %s, %s)' % m.group(3, 4, 5), '", %d, %s, %s)' % (int(m.group(3)) + 1, m.group(4), m.group(5)))
        m = re.match(r'(\s+)ms::MkReal\("([^"]+)", (-?[\d.]+), ', l)
        if m:
            return l.replace('", %s, ' % m.group(3), '", %s, ' % repr(float(m.group(3)) + 0.5), 1)
        m = re.match(r'(\s+)ms::MkColour\("([^"]+)", "#(\w)', l)
        if m:
            return l.replace('"#%s' % m.group(3), '"#%s' % ("0" if m.group(3) != "0" else "1"), 1)
        m = re.match(r'(\s+)ms::MkText\("([^"]+)", "([^"]*)"', l)
        if m:
            return l.replace('"%s"' % m.group(3), '"%sX"' % m.group(3), 1) if False else re.sub(r'(ms::MkText\("[^"]+", ")([^"]*)(")', r"\1\2X\3", l)
        m = re.match(r'(\s+)ms::MkChoice\("([^"]+)", \{(.*)\}, "([^"]+)"\)', l)
        if m:
            words = re.findall(r'"([^"]+)"', m.group(3))
            other = [w for w in words if w != m.group(4)][0]
            return l.replace(', "%s")' % m.group(4), ', "%s")' % other)
        return None

    def key_changed(l, k):
        return l.replace('"%s",' % k, '"%sx",' % k, 1)

    def lower_up(l, k):
        m = re.search(r'ms::MkWhole\("[^"]+", -?\d+, (-?\d+), (-?\d+)\)', l)
        if m:
            return l.replace(", %s, %s)" % m.groups(), ", %d, %s)" % (int(m.group(1)) + 1, m.group(2)))
        m = re.search(r'ms::MkReal\("[^"]+", [-\d.e]+, (-?[\d.e]+), ', l)
        if m:
            return re.sub(r"(ms::MkReal\(\"[^\"]+\", [-\d.e]+, )(-?[\d.e]+)", lambda x: x.group(1) + repr(float(x.group(2)) + (0.001 if abs(float(x.group(2))) < 2 else 0.5)), l, 1)
        return None

    def lower_down(l, k):
        m = re.search(r'ms::MkWhole\("[^"]+", -?\d+, (-?\d+), (-?\d+)\)', l)
        if m:
            return l.replace(", %s, %s)" % m.groups(), ", %d, %s)" % (int(m.group(1)) - 1, m.group(2)))
        m = re.search(r'ms::MkReal\("[^"]+", [-\d.e]+, (-?[\d.e]+), ', l)
        if m:
            return re.sub(r"(ms::MkReal\(\"[^\"]+\", [-\d.e]+, )(-?[\d.e]+)", lambda x: x.group(1) + repr(float(x.group(2)) - (0.001 if abs(float(x.group(2))) < 2 else 0.5)), l, 1)
        return None

    def upper_up(l, k):
        m = re.search(r'ms::MkWhole\("[^"]+", -?\d+, (-?\d+), (-?\d+)\)', l)
        if m:
            return l.replace(", %s, %s)" % m.groups(), ", %s, %d)" % (m.group(1), int(m.group(2)) + 1))
        m = re.search(r'ms::MkReal\("[^"]+", [-\d.e]+, (-?[\d.e]+), (-?[\d.e]+), (true|false)\)', l)
        if m:
            hi = float(m.group(2))
            return l.replace(", %s, %s)" % (m.group(2), m.group(3)), ", %s, %s)" % (repr(hi + (0.001 * max(abs(hi), 1))), m.group(3)))
        return None

    def upper_down(l, k):
        m = re.search(r'ms::MkWhole\("[^"]+", -?\d+, (-?\d+), (-?\d+)\)', l)
        if m:
            return l.replace(", %s, %s)" % m.groups(), ", %s, %d)" % (m.group(1), int(m.group(2)) - 1))
        m = re.search(r'ms::MkReal\("[^"]+", [-\d.e]+, (-?[\d.e]+), (-?[\d.e]+), (true|false)\)', l)
        if m:
            hi = float(m.group(2))
            return l.replace(", %s, %s)" % (m.group(2), m.group(3)), ", %s, %s)" % (repr(hi - 0.001 * max(abs(hi), 1)), m.group(3)))
        return None

    def excl_flipped(l, k):
        if "MkReal(" in l:
            return l.replace(", true)", ", FALSE_)").replace(", false)", ", true)").replace(", FALSE_)", ", false)")
        return None

    def word_changed(l, k):
        m = re.match(r'(\s+)ms::MkChoice\("([^"]+)", \{"([^"]+)"', l)
        if m:
            return l.replace('{"%s"' % m.group(3), '{"%sz"' % m.group(3), 1)
        return None

    def word_dropped(l, k):
        m = re.match(r'(\s+)ms::MkChoice\("([^"]+)", \{(.*)\}, "([^"]+)"\)', l)
        if m:
            words = re.findall(r'"([^"]+)"', m.group(3))
            keep = [w for w in words if w != words[-1] or words[-1] == m.group(4)] if words[-1] != m.group(4) else words[1:]
            return l.replace("{" + m.group(3) + "}", "{" + ", ".join('"%s"' % w for w in keep) + "}")
        return None

    def maxlen_changed(l, k):
        m = re.match(r'(\s+)ms::MkText\("([^"]+)", "([^"]*)", (\d+), (true|false)\)', l)
        if m:
            return l.replace(", %s, %s)" % (m.group(4), m.group(5)), ", %d, %s)" % (int(m.group(4)) + 1, m.group(5)))
        return None

    def maxlen_lowered(l, k):
        m = re.match(r'(\s+)ms::MkText\("([^"]+)", "([^"]*)", (\d+), (true|false)\)', l)
        if m:
            return l.replace(", %s, %s)" % (m.group(4), m.group(5)), ", %d, %s)" % (int(m.group(4)) - 1, m.group(5)))
        return None

    def empty_flipped(l, k):
        m = re.match(r'(\s+)ms::MkText\("([^"]+)", "([^"]*)", (\d+), (true|false)\)', l)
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
    # the %.10g precision of RealText is a string literal that the generated gate does not mutate: claim of every row with a real setting
    real_rows = [rid for k, ids in key_rows.items() if re.search(r'^\s+ms::MkReal\("%s",' % re.escape(k), lines[idx[k]]) for rid in ids]
    tlines = open(os.path.join(wt, H2)).read().split("\n")
    pn = [n for n, l in enumerate(tlines) if '"%.10g"' in l]
    assert len(pn) == 1 and real_rows, (pn, real_rows)
    for name, lit in (("real text precision raised", "%.11g"), ("real text precision lowered", "%.9g"), ("real text precision raised far", "%.17g")):
        new_lines = list(tlines)
        new_lines[pn[0]] = tlines[pn[0]].replace("%.10g", lit)
        rounds.append((name, new_lines, {rid: (pn[0] + 1, tlines[pn[0]].strip(), new_lines[pn[0]].strip()) for rid in real_rows}, H2))
    # preset, reset and group rows: one mutant per round, a text edit of the named snippet (each snippet must occur exactly once)
    full = "\n".join(lines)
    P, Rr, G = "D8-ENSCAPE-CENSUS-0001", "D8-ENSCAPE-CENSUS-0002", "D8-ENSCAPE-CENSUS-0003"
    snippet_rounds = [
        ("preset name: control bound 0x20 -> 0x1f", [P], "static_cast<unsigned char>(c) < 0x20 || c == 0x7f || c == '='", "static_cast<unsigned char>(c) < 0x1f || c == 0x7f || c == '='"),
        ("preset name: control bound 0x20 -> 0x21", [P], "static_cast<unsigned char>(c) < 0x20 || c == 0x7f || c == '='", "static_cast<unsigned char>(c) < 0x21 || c == 0x7f || c == '='"),
        ("preset name: delete refusal dropped", [P], "< 0x20 || c == 0x7f || c == '='", "< 0x20 || c == '='"),
        ("preset name: equals sign allowed", [P], "< 0x20 || c == 0x7f || c == '='", "< 0x20 || c == 0x7f"),
        ("preset name: empty allowed", [P], "if (name.empty() || name.size() > 32) return false;", "if (name.size() > 32) return false;"),
        ("preset name: limit 32 -> 33", [P], "name.size() > 32) return false;", "name.size() > 33) return false;"),
        ("preset name: limit 32 -> 31", [P], "name.size() > 32) return false;", "name.size() > 31) return false;"),
        ("preset save: duplicate name overwrites", [P], 'if (presets_.count(name)) { msg = name + ": a preset with this name exists"; return false; }\n    presets_[name] = values_;', "presets_[name] = values_;"),
        ("preset save: name not trimmed", [P], "const std::string name = ms::TrimBlanks(raw);\n    if (!PresetNameOk(name))", "const std::string name = raw;\n    if (!PresetNameOk(name))"),
        ("preset load: unknown name accepted silently", [P], 'if (it == presets_.end()) { msg = name + ": no such preset"; return false; }\n    std::vector<Change> step;', "if (it == presets_.end()) return true;\n    std::vector<Change> step;"),
        ("preset load: not one undo step when unchanged", [P], "for (const auto& kv : it->second) {\n      std::string& cur = values_[kv.first];\n      if (cur != kv.second) { step.push_back({kv.first, cur, kv.second}); cur = kv.second; }\n    }\n    if (!step.empty()) Push(step);\n    return true;\n  }\n  bool RenamePreset", "for (const auto& kv : it->second) {\n      std::string& cur = values_[kv.first];\n      if (cur != kv.second) { step.push_back({kv.first, cur, kv.second}); cur = kv.second; }\n    }\n    Push(step);\n    return true;\n  }\n  bool RenamePreset"),
        ("preset rename: old name kept", [P], "presets_.erase(from);", ""),
        ("preset rename: target not checked for existing", [P], 'if (presets_.count(to)) { msg = to + ": a preset with this name exists"; return false; }\n    presets_[to]', "presets_[to]"),
        ("preset rename: target name not validated", [P], 'if (!PresetNameOk(to)) { msg = "preset name: 1 to 32 characters without control characters or \'=\'"; return false; }\n    if (presets_.count(to))', "if (presets_.count(to))"),
        ("preset rename: source not trimmed", [P], "from = ms::TrimBlanks(from_raw), to", "from = from_raw, to"),
        ("preset delete: unknown name accepted", [P], 'if (presets_.erase(name) == 0) { msg = name + ": no such preset"; return false; }', "presets_.erase(name);"),
        ("preset delete: name not trimmed", [P], "const std::string name = ms::TrimBlanks(raw);\n    if (presets_.erase(name)", "const std::string name = raw;\n    if (presets_.erase(name)"),
        ("preset names listed in reverse", [P], "for (const auto& kv : presets_) out.push_back(kv.first);", "for (const auto& kv : presets_) out.insert(out.begin(), kv.first);"),
        ("reset group: other groups reset instead", [Rr], "if (GroupOf(s.key) != group) continue;\n      std::string& cur", "if (GroupOf(s.key) == group) continue;\n      std::string& cur"),
        ("reset group: unknown group accepted", [Rr], 'if (!known) { msg = group + ": no such group"; return false; }', "if (!known) return true;"),
        ("reset group: empty step still pushed", [Rr], "      if (cur != s.def) { step.push_back({s.key, cur, s.def}); cur = s.def; }\n    }\n    if (!step.empty()) Push(step);\n    return true;", "      if (cur != s.def) { step.push_back({s.key, cur, s.def}); cur = s.def; }\n    }\n    Push(step);\n    return true;"),
        ("reset group: one undo step per key", [Rr], "      if (cur != s.def) { step.push_back({s.key, cur, s.def}); cur = s.def; }\n    }\n    if (!step.empty()) Push(step);\n    return true;", "      if (cur != s.def) { Push({{s.key, cur, s.def}}); cur = s.def; }\n    }\n    return true;"),
        ("reset group: group match by prefix only", [Rr], "known = known || GroupOf(s.key) == group;", "known = known || s.key.compare(0, group.size(), group) == 0;"),
        ("reset all: empty step still pushed", [Rr], "      if (cur != s.def) { step.push_back({s.key, cur, s.def}); cur = s.def; }\n    }\n    if (!step.empty()) Push(step);\n  }", "      if (cur != s.def) { step.push_back({s.key, cur, s.def}); cur = s.def; }\n    }\n    Push(step);\n  }"),
        ("reset all: values equal to default recorded", [Rr], "      if (cur != s.def) { step.push_back({s.key, cur, s.def}); cur = s.def; }\n    }\n    if (!step.empty()) Push(step);\n  }", "      step.push_back({s.key, cur, s.def}); cur = s.def;\n    }\n    if (!step.empty()) Push(step);\n  }"),
        ("group name: split at last dot", [G], "key.substr(0, key.find('.'))", "key.substr(0, key.rfind('.'))"),
        ("group list: duplicates kept", [G], "      if (!seen) out.push_back(g);", "      out.push_back(g);"),
        ("group list: sorted instead of declaration order", [G], "    return out;\n  }\n\n  // Returns every setting of one group", "    std::sort(out.begin(), out.end());\n    return out;\n  }\n\n  // Returns every setting of one group"),
    ]
    for name, rids, old, new in snippet_rounds:
        assert full.count(old) == 1, (name, full.count(old))
        ln = full[:full.index(old)].count("\n") + 1
        rounds.append((name, (full.replace(old, new)).split("\n"), {rid: (ln, old.split("\n")[0].strip(), new.split("\n")[0].strip()) for rid in rids}, H))
    per_row = {r["id"]: [] for r in rows}
    ovl = os.path.join(scratch, "ovl")
    for name, new, meta, hfile in rounds:
        shutil.rmtree(ovl, ignore_errors=True)
        dst = os.path.join(ovl, os.path.relpath(hfile, "dino8-kernel/include"))
        os.makedirs(os.path.dirname(dst))
        open(dst, "w").write("\n".join(new))
        exe = os.path.join(scratch, "mut.bin")
        c = run(base + ["-I" + ovl, "-I" + wt + "/dino8-kernel/include", wt + "/dino8-kernel/tests/extra/fam_censusfiftynine_tests.cpp", reg, mini, "-o", exe, "-lpthread"])
        if c.returncode != 0:
            print("COMPILE-FAILED round %s\n%s" % (name, c.stderr[:600]))
            continue
        r = run([exe], env=dict(os.environ, DINO8_TEST_FILTER="FamCensusFiftyNine"), timeout=900)
        failed = r.stderr + r.stdout
        for rid, (ln, orig, mut) in meta.items():
            dead = ("FAILED: " + rid) in failed
            per_row[rid].append({"file": hfile, "line": ln, "original": orig, "mutated": mut, "status": "killed" if dead else "survived", "round": name})
            if not dead:
                print("SURVIVED %s %s: %s -> %s" % (name, rid, orig, mut))
        print("round %s: %d mutants, %d killed" % (name, len(meta), sum(1 for rid in meta if ("FAILED: " + rid) in failed)))
    for rid, recs in per_row.items():
        json.dump(recs, open(os.path.join(outdir, "own_mutants_%s.json" % rid[3:]), "w"), indent=0)
    print("rows with records: %d, mutants %d, killed %d" % (sum(1 for v in per_row.values() if v), sum(len(v) for v in per_row.values()), sum(1 for v in per_row.values() for x in v if x["status"] == "killed")))


if __name__ == "__main__":
    main()
