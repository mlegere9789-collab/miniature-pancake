#!/usr/bin/env python3
"""Runs the hand-made mutant 'overflow guard of the whole-number branch compared against lim * 1e12' under the family tests with
-fsanitize=address,undefined (signed-integer-overflow included, no recovery): a sanitizer abort or a failed check is a kill.

    ubsan_own_mutant_censusonehundredsixtyfive.py <worktree> <scratch dir> <out json>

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
    flags = ["-std=gnu++17", "-O1", "-g", "-fsanitize=address,undefined", "-fsanitize=signed-integer-overflow", "-fno-sanitize-recover=all", "-D_GLIBCXX_ASSERTIONS", "-fno-omit-frame-pointer"]
    T = os.path.join(wt, "dino8-kernel", "tests")
    inc = os.path.join(wt, "dino8-kernel", "include")
    path = "dino8-kernel/include/dino8/kernel/model_settings_table.h"
    main_cpp = os.path.join(scratch, "ub_main.cpp")
    open(main_cpp, "w").write('#include "test_registry.h"\nint main() { d8test::RunExtras(); return d8test::Failures() ? 1 : 0; }\n')
    lines = open(os.path.join(wt, path)).read().split("\n")
    hit = [n for n, l in enumerate(lines) if l.strip() == 'if (v > lim) { msg = sp.key + ": outside the allowed range"; return false; }']
    assert len(hit) == 1
    n = hit[0]
    orig = lines[n].strip()
    lines[n] = lines[n].replace("v > lim)", "v > lim * 1000000000000LL)")
    ovl = os.path.join(scratch, "ub_ovl")
    shutil.rmtree(ovl, ignore_errors=True)
    dst = os.path.join(ovl, os.path.relpath(path, "dino8-kernel/include"))
    os.makedirs(os.path.dirname(dst))
    open(dst, "w").write("\n".join(lines))
    exe = os.path.join(scratch, "ub.bin")
    c = run(["g++"] + flags + ["-I" + ovl, "-I" + inc, "-I" + T, "-I" + os.path.join(T, "extra"), main_cpp, os.path.join(T, "test_registry.cpp"),
                               os.path.join(T, "extra", "fam_censusonehundredsixtyfive_tests.cpp"), "-o", exe, "-lpthread"])
    assert c.returncode == 0, c.stdout[-1500:]
    r = run([exe], env=dict(os.environ, DINO8_TEST_FILTER="FamCensusOneHundredSixtyFive"))
    san = [ln for ln in r.stdout.split("\n") if "runtime error" in ln or "ERROR: AddressSanitizer" in ln]
    failed = [ln for ln in r.stdout.split("\n") if ln.startswith("FAILED:")]
    status = "killed (sanitizer abort: signed integer overflow)" if san else ("killed (test)" if failed or r.returncode else "survived")
    rec = {"file": path, "line": n + 1, "original": orig, "mutated": lines[n].strip(), "operator": "own mutant", "status": status,
           "sanitizer": "-fsanitize=address,undefined -fsanitize=signed-integer-overflow -fno-sanitize-recover=all"}
    if san:
        rec["abort"] = san[0].strip()[:300]
    json.dump([rec], open(out, "w"), indent=1)
    print(status, rec.get("abort", ""))


if __name__ == "__main__":
    main()
