#!/usr/bin/env python3
"""Runs hand-given mutants of dino8-kernel/src/interop_profile.cpp under the census40 family tests with AddressSanitizer and writes a JSON list of records.

    python3 tools/xo/family_harness/asan_mutant_censusfourty.py --out parity/qc/w0_p2_census40_gate/asan_survivors.json [--work DIR]

The mutants are the survivors of the final mutgate2 run (lines and replacement texts in MUTANTS below). Status: 'killed (asan)' when the sanitizer aborts,
'killed (test)' when a check fails, else 'survived'. Standard library only."""
import argparse
import json
import os
import subprocess
import sys
import tempfile

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
SRC = "dino8-kernel/src/interop_profile.cpp"
MUTANTS = [
    (16, "a < b && (s[a]", "a + 1 < b && (s[a]"),
    (16, "a < b && (s[a]", "a <= b && (s[a]"),
    (17, "b > a && (s[b - 1]", "b >= a && (s[b - 1]"),
    (53, "start <= text.size()", "start + 1 <= text.size()"),
    (53, "start <= text.size()", "start < text.size()"),
    (89, "          break;", "          continue;"),
    (99, "i < t.size() && (t[i]", "i <= t.size() && (t[i]"),
    (328, "return -1;", "return -2;"),
]
ap = argparse.ArgumentParser()
ap.add_argument("--out", required=True)
ap.add_argument("--work", default="")
a = ap.parse_args()
work = a.work or tempfile.mkdtemp(prefix="census40_asan_")
T = os.path.join(ROOT, "dino8-kernel", "tests")
inc = os.path.join(ROOT, "dino8-kernel", "include")
main = os.path.join(work, "main.cpp")
open(main, "w").write('#include "test_registry.h"\n#include <cstdio>\nint main() { d8test::RunExtras(); std::printf("failures %d\\n", d8test::Failures()); return d8test::Failures() ? 1 : 0; }\n')
orig_lines = open(os.path.join(ROOT, SRC), encoding="utf-8").read().split("\n")
records = []
for n, (line, old, new) in enumerate(MUTANTS):
    lines = list(orig_lines)
    cand = [i for i in range(max(0, line - 2), min(len(lines), line + 1)) if old in lines[i]]
    if not cand:
        sys.exit("text %r not near line %d" % (old, line))
    at = cand[0]
    lines[at] = lines[at].replace(old, new, 1)
    msrc = os.path.join(work, "mut_%d.cpp" % n)
    open(msrc, "w", encoding="utf-8").write("\n".join(lines))
    exe = os.path.join(work, "mut_%d" % n)
    cmd = ["g++", "-std=c++17", "-O1", "-g", "-fsanitize=address,undefined", "-fno-omit-frame-pointer", "-I" + inc, "-I" + T, "-I" + os.path.join(T, "extra"), main,
           os.path.join(T, "test_registry.cpp"), os.path.join(T, "extra", "fam_exchange_settings_tests.cpp"), msrc, "-o", exe]
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True)
    if r.returncode:
        sys.exit("compile failed:\n" + r.stdout[-2000:])
    env = dict(os.environ)
    env["DINO8_TEST_FILTER"] = "FamExchangeSettings"
    r = subprocess.run([exe], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True, env=env)
    out = r.stdout
    asan = [ln for ln in out.split("\n") if "ERROR: AddressSanitizer" in ln or "runtime error" in ln]
    failed = [ln for ln in out.split("\n") if ln.startswith("FAILED:")]
    status = "killed (asan)" if asan else ("killed (test)" if failed or r.returncode else "survived")
    rec = {"file": SRC, "line": line, "original": orig_lines[at].strip(), "mutated": lines[at].strip(), "status": status}
    if asan:
        rec["asan"] = asan[0].strip()[:200]
    if failed:
        rec["first_failed_check"] = failed[0][:200]
    records.append(rec)
    print(line, status)
with open(a.out, "w", encoding="utf-8", newline="\n") as f:
    json.dump(records, f, indent=1)
    f.write("\n")
