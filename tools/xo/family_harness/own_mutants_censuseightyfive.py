#!/usr/bin/env python3
"""Hand-made mutants of the registry lines of vantage_option_settings.h (string and number arguments of the Mk builder calls), which the
generic operators of the mutation gate do not change. Each mutant is compiled with the family tests (no kernel library needed) in a scratch
overlay and run; a failed check or abort is a kill.

    own_mutants_censuseightyfive.py <worktree> <scratch dir> <out dir>

Writes <out dir>/own_mutants_<row suffix>.json per row. Python 3.9, standard library only."""
import json
import os
import re
import shutil
import subprocess
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen_censuseightyfive as gen
from concurrent.futures import ThreadPoolExecutor

HDR = "dino8-kernel/include/dino8/kernel/vantage_option_settings.h"


def run(cmd, **kw):
    return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True, **kw)


def bump(num):
    return repr(float(num) + 0.5) if ("." in num or "e" in num) else str(int(num) + 1)


def mutants(line):
    """list of (round, mutated line) for one registry line"""
    out = []
    m = re.match(r'(\s*ms::Mk(\w+)\()"([^"]+)"(.*)$', line)
    kind, key, rest = m.group(2), m.group(3), m.group(4)
    head = m.group(1)
    out.append(("key renamed", '%s"%sx"%s' % (head, key, rest)))
    out.append(("key shortened", '%s"%s"%s' % (head, key[1:], rest)))
    if kind == "Switch":
        out.append(("default flipped", line.replace("true)", "TMP").replace("false)", "true)").replace("TMP", "false)")))
    elif kind == "Choice":
        words = re.search(r"\{(.*?)\}", rest).group(1)
        ws = [w.strip() for w in words.split(",")]
        out.append(("word dropped", line.replace("{" + words + "}", "{" + ", ".join(ws[:-1]) + "}")))
        out.append(("word added", line.replace("{" + words + "}", "{" + words + ', "zz"}')))
        spec = [x for x in gen.SPEC if x[1] == key][0]
        for nb in gen.neighbour_words(spec):
            out.append(("neighbour word added: " + nb, line.replace("{" + words + "}", "{" + words + ', "%s"}' % nb)))
        out.append(("first word renamed", line.replace(ws[0], '"' + ws[0].strip('"') + 'x"', 1)))
        d = re.search(r'\}, ("[^"]*")\)', rest).group(1)
        other = ws[0] if ws[0] != d else ws[1]
        out.append(("default changed", line.replace("}, %s)" % d, "}, %s)" % other)))
    elif kind in ("Whole", "Real"):
        nums = re.search(r'", (.*)\),$', line).group(1).split(", ")
        for i, n in enumerate(nums):
            if n in ("true", "false"):
                v = "false" if n == "true" else "true"
            else:
                v = bump(n)
            ms = list(nums)
            ms[i] = v
            out.append(("argument %d changed" % (i + 1), '%s"%s", %s),' % (head, key, ", ".join(ms))))
    elif kind == "Colour":
        d = re.search(r'"(#[0-9A-F]{6})"', rest).group(1)
        out.append(("default changed", line.replace(d, "#" + ("%06X" % ((int(d[1:], 16) + 1) & 0xFFFFFF)))))
    elif kind == "Text":
        nums = re.search(r', (\d+), (true|false)\),$', line)
        out.append(("max length changed", line.replace(", %s, %s)," % nums.groups(), ", %d, %s)," % (int(nums.group(1)) - 1, nums.group(2)))))
        out.append(("empty rule flipped", line.replace(", %s)," % nums.group(2), ", %s)," % ("false" if nums.group(2) == "true" else "true"))))
        dm = re.match(r'(\s*ms::MkText\("[^"]+", ")([^"]*)(".*)$', line)
        out.append(("default changed", dm.group(1) + dm.group(2) + "x" + dm.group(3)))
    return out


EXTRA = [  # (file, original text, mutated text, round) - single-site edits of claimed lines outside the registry
    ("dino8-kernel/include/dino8/kernel/model_settings_table.h", "< 0x20 ||", "< 0x1f ||", "control limit 0x20 -> 0x1f"),
    ("dino8-kernel/include/dino8/kernel/model_settings_table.h", "< 0x20 ||", "< 0x21 ||", "control limit 0x20 -> 0x21"),
    ("dino8-kernel/include/dino8/kernel/model_settings_table.h", "|| c == 0x7f)", "|| c == 0x7f || c == 0x7e)", "extra refused character ~"),
    ("dino8-kernel/include/dino8/kernel/model_settings_table.h", "|| c == 0x7f)", "|| c == 0x7e)", "DEL accepted, ~ refused"),
    ("dino8-kernel/include/dino8/kernel/vantage_option_settings.h", "t.find('=')", "t.rfind('=')", "Load splits at the last equals sign"),
]


def main():
    wt, scratch, outd = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), os.path.abspath(sys.argv[3])
    os.makedirs(scratch, exist_ok=True)
    os.makedirs(outd, exist_ok=True)
    flags = ["-std=gnu++17", "-O0", "-DNDEBUG"]
    T = os.path.join(wt, "dino8-kernel", "tests")
    inc = os.path.join(wt, "dino8-kernel", "include")
    main_cpp = os.path.join(scratch, "own_main.cpp")
    open(main_cpp, "w").write('#include "test_registry.h"\nint main() { d8test::RunExtras(); return d8test::Failures() ? 1 : 0; }\n')
    # the test registry and the main function do not depend on the mutated header: compile them once
    reg_obj, main_obj = os.path.join(scratch, "reg.o"), os.path.join(scratch, "main.o")
    for srcf, obj in ((os.path.join(T, "test_registry.cpp"), reg_obj), (main_cpp, main_obj)):
        c = run(["g++"] + flags + ["-c", "-I" + inc, "-I" + T, "-I" + os.path.join(T, "extra"), srcf, "-o", obj])
        assert c.returncode == 0, c.stdout[-1500:]
    src = open(os.path.join(wt, HDR)).read().split("\n")
    rows = json.load(open(os.path.join(wt, "tools", "xo", "family_harness", "censuseightyfive_rows.json")))
    key_of = {r["id"]: re.search(r"option (\S+) as", r["op"]).group(1) for r in rows}
    jobs = []
    for r in rows:
        k = key_of[r["id"]]
        idx = [i for i, ln in enumerate(src) if ('("%s"' % k) in ln and "ms::Mk" in ln]
        assert len(idx) == 1, k
        for n, (rnd, mut) in enumerate(mutants(src[idx[0]])):
            if mut == src[idx[0]]:
                continue
            jobs.append((r["id"], idx[0] + 1, rnd, mut, n))

    srcs = {HDR: src}
    for f, _, _, _ in EXTRA:
        if f not in srcs:
            srcs[f] = open(os.path.join(wt, f)).read().split("\n")
    for n, (f, old, new_, rnd) in enumerate(EXTRA):
        idx = [i for i, ln in enumerate(srcs[f]) if old in ln]
        assert len(idx) == 1, (f, old)
        jobs.append(("EXTRA", idx[0] + 1, rnd, srcs[f][idx[0]].replace(old, new_), 900 + n, f))
    jobs = [j if len(j) == 6 else j + (HDR,) for j in jobs]

    def one(j):
        rid, line, rnd, mut, n, f = j
        d = os.path.join(scratch, "ovl_%s_%d" % (rid[-9:].replace("-", ""), n))
        shutil.rmtree(d, ignore_errors=True)
        dst = os.path.join(d, os.path.dirname(f).replace("dino8-kernel/include/", ""))
        os.makedirs(dst)
        lines = list(srcs[f])
        lines[line - 1] = mut
        open(os.path.join(dst, os.path.basename(f)), "w").write("\n".join(lines))
        exe = os.path.join(d, "t.bin")
        c = run(["g++"] + flags + ["-I" + d, "-I" + inc, "-I" + T, "-I" + os.path.join(T, "extra"), main_obj, reg_obj, os.path.join(T, "extra", "fam_censuseightyfive_tests.cpp"), "-o", exe, "-lpthread"])
        if c.returncode:
            status = "compile_failed"
        else:
            r = run([exe], env=dict(os.environ, DINO8_TEST_FILTER="FamCensusEightyFive"))
            status = "killed" if (r.returncode or "FAILED:" in r.stdout) else "survived"
        shutil.rmtree(d, ignore_errors=True)
        print(status, rid, rnd, flush=True)
        return {"file": f, "line": line, "original": srcs[f][line - 1].strip(), "mutated": mut.strip(), "status": status, "round": rnd, "_row": rid}
    with ThreadPoolExecutor(max_workers=2) as ex:
        res = list(ex.map(one, jobs))
    by = {}
    for r in res:
        rid = r.pop("_row")
        if rid == "EXTRA":
            for t in ("D8-ENSCAPE-ASSETS-0006",):
                by.setdefault(t, []).append(dict(r))
        else:
            by.setdefault(rid, []).append(r)
    for rid, recs in by.items():
        json.dump([x for x in recs if x["status"] != "compile_failed"], open(os.path.join(outd, "own_mutants_%s.json" % rid[3:]), "w"), indent=1)
    surv = [r for r in res if r["status"] == "survived"]
    print("mutants", len(res), "killed", sum(1 for r in res if r["status"] == "killed"), "survived", len(surv), "compile_failed", sum(1 for r in res if r["status"] == "compile_failed"))
    for s in surv:
        print("SURVIVOR", s["line"], s["round"], s["mutated"])


if __name__ == "__main__":
    main()
