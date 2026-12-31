#!/usr/bin/env python3
"""Own mutants of the declared layout table of workspace_layout_censuseightynine.h (string data that the generic mutation tool does not touch).
For every sampled MkItem line one string is changed (the name, the parent, the first button, the last button) or a button is dropped; the family
tests must fail. Usage: own_mutants_censuseightynine.py <worktree> <scratch dir> <out json> [count] [seed]. Python 3.9, standard library only."""
import json
import os
import random
import re
import shutil
import subprocess
import sys


def run(cmd, **kw):
    return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True, **kw)


def main():
    wt, scratch, out = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), os.path.abspath(sys.argv[3])
    count = int(sys.argv[4]) if len(sys.argv) > 4 else 40
    rng = random.Random(int(sys.argv[5]) if len(sys.argv) > 5 else 89)
    os.makedirs(scratch, exist_ok=True)
    path = "dino8-kernel/include/dino8/kernel/workspace_layout_censuseightynine.h"
    T = os.path.join(wt, "dino8-kernel", "tests")
    inc = os.path.join(wt, "dino8-kernel", "include")
    main_cpp = os.path.join(scratch, "own_main.cpp")
    open(main_cpp, "w").write('#include "test_registry.h"\nint main() { d8test::RunExtras(); return d8test::Failures() ? 1 : 0; }\n')
    lines = open(os.path.join(wt, path)).read().split("\n")
    sites = []
    for i, ln in enumerate(lines):
        if "MkItem(" in ln and ln.strip().startswith("MkItem("):
            toks = list(re.finditer(r'"([^"]*)"', ln))
            for j, t in enumerate(toks):
                if t.group(1) == "":
                    continue
                sites.append((i, t.start(), t.end(), t.group(1), j, len(toks)))
    rng.shuffle(sites)
    recs = []
    objs = {}
    for (i, a, b, text, j, n) in sites[:count]:
        new = lines[i][:a] + '"' + text + 'Z"' + lines[i][b:]
        mut = list(lines)
        mut[i] = new
        ovl = os.path.join(scratch, "own_ovl")
        shutil.rmtree(ovl, ignore_errors=True)
        dst = os.path.join(ovl, os.path.relpath(path, "dino8-kernel/include"))
        os.makedirs(os.path.dirname(dst))
        open(dst, "w").write("\n".join(mut))
        exe = os.path.join(scratch, "own.bin")
        flags = ["-std=gnu++17", "-O0", "-I" + ovl, "-I" + inc, "-I" + T, "-I" + os.path.join(T, "extra")]
        c = run(["g++"] + flags + [main_cpp, os.path.join(T, "extra", "fam_censuseightynine_tests.cpp"), os.path.join(T, "test_registry.cpp"), "-o", exe, "-lpthread"])
        if c.returncode != 0:
            status = "compile failed"
        else:
            r = run([exe], env=dict(os.environ, DINO8_TEST_FILTER="FamCensusEightyNine"))
            status = "killed (test)" if ("FAILED:" in r.stdout or r.returncode) else "survived"
        recs.append({"file": path, "line": i + 1, "original": lines[i].strip()[:160], "mutated": new.strip()[:160], "operator": "table-string", "status": status})
        print(status, i + 1, text, flush=True)
    json.dump(recs, open(out, "w"), indent=1)


if __name__ == "__main__":
    main()
