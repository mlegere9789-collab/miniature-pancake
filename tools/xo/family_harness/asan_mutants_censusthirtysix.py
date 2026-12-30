#!/usr/bin/env python3
"""Runs chosen survivors of the generated gates (reads past the end of a vector, a function left without its final statement: undefined behaviour) under the
family tests built with the standard library assertions and the address, undefined-behaviour and return-value sanitizers; an abort or a failed check is a kill.

    asan_mutants_censusthirtysix.py <worktree> <scratch dir> <out json> FILE:LINE:DESC:GATE_JSON [...]

FILE is a path inside the worktree, DESC the description text of the survivor (as in the gate file). The mutated line is taken verbatim from the gate file.
Python 3.9, standard library only."""
import json
import os
import shutil
import subprocess
import sys


def run(cmd, **kw):
    return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True, **kw)


def main():
    wt, scratch, out = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), os.path.abspath(sys.argv[3])
    os.makedirs(scratch, exist_ok=True)
    flags = ["-std=gnu++17", "-O1", "-g", "-fsanitize=address,undefined,return", "-fno-sanitize-recover=all", "-D_GLIBCXX_ASSERTIONS", "-fno-omit-frame-pointer",
             "-DDINO8_TEST_HAS_APP_DRAFTING=1"]
    T = os.path.join(wt, "dino8-kernel", "tests")
    inc = os.path.join(wt, "dino8-kernel", "include")
    main_cpp = os.path.join(scratch, "san_main.cpp")
    open(main_cpp, "w").write('#include "test_registry.h"\nint main() { d8test::RunExtras(); return d8test::Failures() ? 1 : 0; }\n')
    base = [os.path.join(T, "test_registry.cpp"), os.path.join(T, "extra", "fam_censusthirtysix_tests.cpp")]
    recs = []
    for spec in sys.argv[4:]:
        path, line, desc, gate = spec.split("|")
        line = int(line)
        g = json.load(open(gate))
        cands = [s for s in g["survivors"] if s["file"] == path and s["line"] == line and s["desc"] == desc]
        assert cands, spec
        s = cands[0]
        ovl = os.path.join(scratch, "san_ovl")
        shutil.rmtree(ovl, ignore_errors=True)
        os.makedirs(ovl)
        lines = open(os.path.join(wt, path)).read().split("\n")
        assert lines[line - 1].strip() == s["original"].strip()
        lines[line - 1] = s["mutated"]
        if path.endswith(".h"):
            dst = os.path.join(ovl, os.path.relpath(path, "dino8-kernel/include"))
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            open(dst, "w").write("\n".join(lines))
            srcs = base + [os.path.join(wt, "dino8-app", "src", "script", "Lisp.cpp")]
            ovl_inc = ["-I" + ovl]
        else:
            mut = os.path.join(ovl, "mutated.cpp")
            open(mut, "w").write("\n".join(lines))
            srcs = base + [mut]
            ovl_inc = []
        exe = os.path.join(scratch, "san.bin")
        c = run(["g++"] + flags + ovl_inc + ["-I" + os.path.join(wt, "dino8-app", "src"), "-I" + os.path.join(wt, "dino8-app", "src", "script"), "-I" + inc, "-I" + T, "-I" + os.path.join(T, "extra"),
                                   main_cpp] + srcs + ["-o", exe, "-lpthread"])
        assert c.returncode == 0, c.stdout[-1500:]
        r = run([exe], env=dict(os.environ, DINO8_TEST_FILTER="FamCensusThirtySix"))
        txt = r.stdout
        san = [ln for ln in txt.split("\n") if "ERROR: AddressSanitizer" in ln or "runtime error" in ln or "Assertion" in ln]
        failed = [ln for ln in txt.split("\n") if ln.startswith("FAILED:")]
        status = "killed (sanitizer or library assertion abort)" if (san or (r.returncode not in (0, 1))) else ("killed (test)" if failed or r.returncode else "survived")
        rec = {"file": path, "line": line, "original": s["original"], "mutated": s["mutated"], "operator": s["operator"], "desc": desc, "status": status}
        if san:
            rec["abort"] = san[0].strip()[:300]
        recs.append(rec)
        print(status, path, line, desc)
    json.dump(recs, open(out, "w"), indent=1)


if __name__ == "__main__":
    main()
