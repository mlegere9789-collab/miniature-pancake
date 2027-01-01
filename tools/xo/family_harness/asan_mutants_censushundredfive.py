#!/usr/bin/env python3
"""Runs the survivors of the generated gates that are out-of-range reads or writes of a fixed-size array (undefined behaviour) under the family tests with the
standard library assertions and the address and undefined-behaviour sanitizers; an abort or a failed check is a kill.

    asan_mutants_censushundredfive.py <worktree> <scratch dir> <out json> FILE:LINE:GATE_JSON [FILE:LINE:GATE_JSON ...]

The mutated line is taken verbatim from the gate file (the survivor with the relational operator on that line). ASAN_DESC (comma separated survivor descriptions) limits the run to those mutants. Python 3.9, standard library only."""
import json
import os
import shutil
import subprocess
import sys


def run(cmd, **kw):
    return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True, **kw)


def one(wt, scratch, T, inc, main_cpp, flags, path, line, s, recs):
    ovl = os.path.join(scratch, "san_ovl")
    shutil.rmtree(ovl, ignore_errors=True)
    dst = os.path.join(ovl, os.path.relpath(path, "dino8-kernel/include"))
    os.makedirs(os.path.dirname(dst))
    lines = open(os.path.join(wt, path)).read().split("\n")
    assert lines[line - 1].strip() == s["original"].strip()
    lines[line - 1] = s["mutated"]
    open(dst, "w").write("\n".join(lines))
    exe = os.path.join(scratch, "san.bin")
    c = run(["g++"] + flags + ["-I" + ovl, "-I" + inc, "-I" + T, "-I" + os.path.join(T, "extra"), main_cpp, os.path.join(T, "test_registry.cpp"),
                               os.path.join(T, "extra", "fam_censushundredfive_tests.cpp"), "-o", exe, "-lpthread"])
    assert c.returncode == 0, c.stdout[-1500:]
    r = run([exe], env=dict(os.environ, DINO8_TEST_FILTER="FamCensusHundredFive"))
    txt = r.stdout
    san = [ln for ln in txt.split("\n") if "ERROR: AddressSanitizer" in ln or "runtime error" in ln or "Assertion" in ln]
    failed = [ln for ln in txt.split("\n") if ln.startswith("FAILED:")]
    status = "killed (sanitizer or library assertion abort)" if (san or (r.returncode not in (0, 1))) else ("killed (test)" if failed or r.returncode else "survived")
    rec = {"file": path, "line": line, "original": s["original"], "mutated": s["mutated"], "operator": s["operator"], "status": status}
    if san:
        rec["abort"] = san[0].strip()[:300]
    recs.append(rec)
    print(status, path, line)



def main():
    wt, scratch, out = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), os.path.abspath(sys.argv[3])
    os.makedirs(scratch, exist_ok=True)
    flags = ["-std=gnu++17", "-O1", "-g", "-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-D_GLIBCXX_ASSERTIONS", "-fno-omit-frame-pointer"]
    T = os.path.join(wt, "dino8-kernel", "tests")
    inc = os.path.join(wt, "dino8-kernel", "include")
    main_cpp = os.path.join(scratch, "san_main.cpp")
    open(main_cpp, "w").write('#include "test_registry.h"\nint main() { d8test::RunExtras(); return d8test::Failures() ? 1 : 0; }\n')
    recs = []
    for spec in sys.argv[4:]:
        path, line, gate = spec.split(":")
        line = int(line)
        g = json.load(open(gate))
        cands = [s for s in g["survivors"] if s["file"] == path and s["line"] == line]
        assert cands, spec
        only = [x for x in os.environ.get("ASAN_DESC", "").split(",") if x]
        for s in cands:
            if only and s["desc"] not in only:
                continue
            one(wt, scratch, T, inc, main_cpp, flags, path, line, s, recs)
        continue
    json.dump(recs, open(out, "w"), indent=1)


if __name__ == "__main__":
    main()
