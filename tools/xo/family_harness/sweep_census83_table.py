#!/usr/bin/env python3
"""Hand-built mutants of the string-literal tables of canvas_doc_censuseightythree.h (the mutation tool does not mutate string literals).

usage: sweep_census83_table.py <worktree> <build dir> <out json>

Each mutant is one textual change of the header (a word dropped from a word list, a preset limit or default changed by one step); the header is
rebuilt with ninja in the given build directory, the family tests are run, and the mutant counts as killed when a test fails. The header is restored
in a finally block. Standard library only."""
import json
import os
import re
import subprocess
import sys

wt, build, out = sys.argv[1], sys.argv[2], sys.argv[3]
hdr = os.path.join(wt, "dino8-kernel", "include", "dino8", "kernel", "canvas_doc_censuseightythree.h")
orig = open(hdr, encoding="utf-8").read()
muts = []


def add(desc, old, new, count=1):
    assert orig.count(old) >= 1, old
    muts.append((desc, old, new))


for name, words in (("kParamTypes", "generic|number|integer|text|point|curve|boolean"), ("kAccessWords", "item|list|tree"), ("kFormats", "text|compact"),
                    ("kKinds", "node|script|hops|vlist|cluster")):
    ws = words.split("|")
    for i, w in enumerate(ws):
        rest = "|".join(ws[:i] + ws[i + 1:])
        add("%s without %s" % (name, w), '"%s"' % words, '"%s"' % rest)
# the preset tables: change the last number or word of every definition line by one step
for m in re.finditer(r'"((?:number|integer|toggle|choice|colour) [A-Za-z0-9]+ [^"]*)"', orig):
    line = m.group(1)
    parts = line.split(" ")
    kind = parts[0]
    if kind in ("integer", "number"):
        for pos in (2, 3, 4):
            p2 = list(parts)
            v = float(p2[pos].lstrip("+"))
            p2[pos] = ("%d" % (v + 1)) if kind == "integer" else ("%.10g" % (v + max(abs(v), 0.001) * 0.5))
            add("%s: part %d of '%s'" % (kind, pos, line), '"%s"' % line, '"%s"' % " ".join(p2))
    elif kind == "toggle":
        p2 = list(parts)
        p2[2] = "off" if parts[2] == "on" else "on"
        add("toggle default flipped '%s'" % line, '"%s"' % line, '"%s"' % " ".join(p2))
    elif kind == "choice":
        words = parts[3].split("|")
        add("choice '%s': last word dropped" % line, '"%s"' % line, '"%s"' % " ".join(parts[:3] + ["|".join(words[:-1])]) if parts[2] not in words[-1:] else '"%s"' % line)
        other = [w for w in words if w != parts[2]][0]
        add("choice '%s': other default" % line, '"%s"' % line, '"%s"' % " ".join(parts[:2] + [other, parts[3]]))
    else:
        add("colour default changed '%s'" % line, '"%s"' % line, '"%s"' % " ".join(parts[:2] + ["#808081"]))
# the name rule words in the header comment-free code: option name length and first letters
add("option name limit 24 -> 23", "s.size() > 24 || s[0] < 'A'", "s.size() > 23 || s[0] < 'A'")
add("option name limit 24 -> 25", "s.size() > 24 || s[0] < 'A'", "s.size() > 25 || s[0] < 'A'")
res = []
tests = None
try:
    for desc, old, new in muts:
        text = orig.replace(old, new, 1)
        if text == orig:
            continue
        open(hdr, "w", encoding="utf-8").write(text)
        b = subprocess.run(["ninja", "-C", build, "dino8_kernel_tests"], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True)
        if b.returncode != 0:
            res.append({"desc": desc, "status": "compile_failed"})
            continue
        env = dict(os.environ, DINO8_TEST_FILTER="FamCensusEightyThree")
        r = subprocess.run([os.path.join(build, "tests", "dino8_kernel_tests")], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, env=env, universal_newlines=True)
        killed = r.returncode != 0 or "FAILED:" in r.stdout
        res.append({"desc": desc, "status": "killed" if killed else "survived"})
        print(res[-1]["status"], desc, flush=True)
finally:
    open(hdr, "w", encoding="utf-8").write(orig)
valid = [x for x in res if x["status"] != "compile_failed"]
rec = {"tool": "sweep_census83_table.py", "mutants": len(valid), "killed": sum(1 for x in valid if x["status"] == "killed"),
       "survived": sum(1 for x in valid if x["status"] == "survived"), "compile_failed": len(res) - len(valid), "records": res}
json.dump(rec, open(out, "w"), indent=1)
print("sweep: %d valid, %d killed, %d survived" % (rec["mutants"], rec["killed"], rec["survived"]))
