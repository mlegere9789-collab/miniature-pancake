#!/usr/bin/env python3
"""Runs survivors that read outside an array or string (undefined behaviour) under the family test with the standard library assertions and the address
and undefined-behaviour sanitizers; an abort or a failed check is a kill.

    asan_mutants_repairtwo.py <worktree> <scratch dir> <out json> <test cpp> <filter> FILE:LINE:GATE_JSON:DESC [...]

FILE is the repository path of the header, DESC the mutation text as the gate file prints it (for example "< -> <="). The mutated line is taken from the
gate file. Python 3.9, standard library only."""
import json
import os
import shutil
import subprocess
import sys


def run(cmd, **kw):
    return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True, **kw)


def main():
    wt, scratch, out, test_cpp, flt = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), os.path.abspath(sys.argv[3]), sys.argv[4], sys.argv[5]
    os.makedirs(scratch, exist_ok=True)
    flags = ["-std=gnu++17", "-O1", "-g", "-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-D_GLIBCXX_ASSERTIONS", "-fno-omit-frame-pointer"]
    T = os.path.join(wt, "dino8-kernel", "tests")
    inc = os.path.join(wt, "dino8-kernel", "include")
    main_cpp = os.path.join(scratch, "san_main.cpp")
    open(main_cpp, "w").write('#include "test_registry.h"\nint main() { d8test::RunExtras(); return d8test::Failures() ? 1 : 0; }\n')
    recs = []
    for spec in sys.argv[6:]:
        path, line, gate, desc = spec.split(":", 3)
        line = int(line)
        g = json.load(open(gate))
        cands = [s for s in g["survivors"] if s["file"] == path and s["line"] == line and s["desc"] == desc]
        assert cands, spec
        s = cands[0]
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
                                   os.path.join(wt, test_cpp), "-o", exe, "-lpthread"])
        assert c.returncode == 0, c.stdout[-1500:]
        r = run([exe], env=dict(os.environ, DINO8_TEST_FILTER=flt))
        txt = r.stdout
        san = [ln for ln in txt.split("\n") if "ERROR: AddressSanitizer" in ln or "runtime error" in ln or "Assertion" in ln]
        failed = [ln for ln in txt.split("\n") if ln.startswith("FAILED:")]
        status = "killed (sanitizer or library assertion abort)" if (san or (r.returncode not in (0, 1))) else ("killed (test)" if failed or r.returncode else "survived")
        rec = {"file": path, "line": line, "original": s["original"], "mutated": s["mutated"], "operator": s["operator"], "status": status}
        if san:
            rec["abort"] = san[0].strip()[:300]
        recs.append(rec)
        print(status, path, line)
    json.dump(recs, open(out, "w"), indent=1)


if __name__ == "__main__":
    main()
