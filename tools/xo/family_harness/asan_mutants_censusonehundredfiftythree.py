#!/usr/bin/env python3
"""Runs survivors of the gate that read or write outside an array (undefined behaviour) under the family tests built with the address and
undefined-behaviour sanitizers and the standard library assertions; an abort or a failed check is a kill.

    asan_mutants_censusonehundredfiftythree.py <worktree> <scratch dir> <out json> <gate json> LINE [LINE ...]

The mutated source line is taken verbatim from the gate file (the survivors on that line whose operator is not return-default). Python 3.9, standard library only."""
import json
import os
import shutil
import subprocess
import sys

SRC = "dino8-kernel/src/calc_censusonehundredfiftythree.cpp"


def run(cmd, **kw):
    return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True, errors="replace", **kw)


def main():
    wt, scratch, out, gate = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), os.path.abspath(sys.argv[3]), sys.argv[4]
    lines_wanted = [int(x) for x in sys.argv[5:]]
    os.makedirs(scratch, exist_ok=True)
    flags = ["-std=gnu++17", "-O1", "-g", "-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-D_GLIBCXX_ASSERTIONS", "-fno-omit-frame-pointer"]
    T = os.path.join(wt, "dino8-kernel", "tests")
    inc = os.path.join(wt, "dino8-kernel", "include")
    main_cpp = os.path.join(scratch, "san_main.cpp")
    open(main_cpp, "w").write('#include "test_registry.h"\nint main() { d8test::RunExtras(); return d8test::Failures() ? 1 : 0; }\n')
    g = json.load(open(gate))
    orig = open(os.path.join(wt, SRC)).read().split("\n")
    recs = []
    for s in g["survivors"]:
        if s["line"] not in lines_wanted or s["operator"] not in ("relational", "literal-int", "loop-bound", "unary-minus"):
            continue
        mut = list(orig)
        assert mut[s["line"] - 1].strip() == s["original"].strip(), (s["line"], s["original"])
        mut[s["line"] - 1] = s["mutated"]
        msrc = os.path.join(scratch, "mutated_src.cpp")
        open(msrc, "w").write("\n".join(mut))
        exe = os.path.join(scratch, "san.bin")
        c = run(["g++"] + flags + ["-I" + inc, "-I" + T, "-I" + os.path.join(T, "extra"), main_cpp, os.path.join(T, "test_registry.cpp"),
                                   os.path.join(T, "extra", "fam_censusonehundredfiftythree_tests.cpp"), msrc, "-o", exe, "-lpthread"])
        assert c.returncode == 0, c.stdout[-1500:]
        r = run([exe], env=dict(os.environ, DINO8_TEST_FILTER="FamCensusOneHundredFiftyThree"))
        txt = r.stdout
        san = [ln for ln in txt.split("\n") if "ERROR: AddressSanitizer" in ln or "runtime error" in ln or "Assertion" in ln]
        failed = [ln for ln in txt.split("\n") if ln.startswith("FAILED:")]
        status = "killed (sanitizer or library assertion abort)" if (san or r.returncode not in (0, 1)) else ("killed (test)" if failed or r.returncode else "survived")
        rec = {"file": SRC, "line": s["line"], "original": s["original"], "mutated": s["mutated"], "operator": s["operator"], "status": status}
        if san:
            rec["abort"] = san[0].strip()[:300]
        recs.append(rec)
        print(status, s["line"], s["operator"])
    json.dump(recs, open(out, "w"), indent=1)


if __name__ == "__main__":
    main()
