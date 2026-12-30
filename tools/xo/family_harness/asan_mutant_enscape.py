#!/usr/bin/env python3
"""Runs one hand-given mutant of a header under the enscape family tests with AddressSanitizer and appends a record to a JSON file.

    python3 tools/xo/family_harness/asan_mutant_enscape.py --file dino8-kernel/include/dino8/kernel/outscape_calc.h --line 365 \
        --from "nh - 1 && hAngles" --to "nh + 1 && hAngles" --out parity/qc/w0_p2_enscape_gate/asan_calc.json [--filter NAME] [--work DIR]

The test sources are the repository's (fam_enscape_tests.cpp and test_registry.cpp with a small main that runs the registered extra tests); the mutated header comes first on
the include path. Status: 'killed (asan)' when the sanitizer aborts, 'killed (test)' when a check fails, else 'survived'. Standard library only."""
import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
ap = argparse.ArgumentParser()
ap.add_argument("--file", required=True)
ap.add_argument("--line", type=int, required=True)
ap.add_argument("--from", dest="old", required=True)
ap.add_argument("--to", dest="new", required=True)
ap.add_argument("--out", required=True)
ap.add_argument("--filter", default="")
ap.add_argument("--work", default="")
ap.add_argument("--no-asan", action="store_true")
a = ap.parse_args()
work = a.work or tempfile.mkdtemp(prefix="enscape_asan_")
inc = os.path.join(work, "inc")
shutil.rmtree(inc, ignore_errors=True)
shutil.copytree(os.path.join(ROOT, "dino8-kernel", "include"), inc)
target = os.path.join(inc, os.path.relpath(os.path.join(ROOT, a.file), os.path.join(ROOT, "dino8-kernel", "include")))
lines = open(target, encoding="utf-8").read().split("\n")
orig = lines[a.line - 1]
if a.old not in orig:
    sys.exit("text %r not on line %d: %r" % (a.old, a.line, orig))
lines[a.line - 1] = orig.replace(a.old, a.new, 1)
open(target, "w", encoding="utf-8").write("\n".join(lines))
main = os.path.join(work, "main.cpp")
open(main, "w").write('#include "test_registry.h"\n#include <cstdio>\nint main() { d8test::RunExtras(); std::printf("failures %d\\n", d8test::Failures()); return d8test::Failures() ? 1 : 0; }\n')
T = os.path.join(ROOT, "dino8-kernel", "tests")
exe = os.path.join(work, "mut")
flags = [] if a.no_asan else ["-fsanitize=address", "-fno-omit-frame-pointer"]
cmd = ["g++", "-std=c++17", "-O1", "-g"] + flags + ["-I" + inc, "-I" + T, "-I" + os.path.join(T, "extra"), main, os.path.join(T, "test_registry.cpp"), os.path.join(T, "extra", "fam_enscape_tests.cpp"), "-o", exe]
r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True)
if r.returncode:
    sys.exit("compile failed:\n" + r.stdout[-2000:])
env = dict(os.environ)
if a.filter:
    env["DINO8_TEST_FILTER"] = a.filter
r = subprocess.run([exe], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True, env=env)
out = r.stdout
asan = [ln for ln in out.split("\n") if "ERROR: AddressSanitizer" in ln]
failed = [ln for ln in out.split("\n") if ln.startswith("FAILED:")]
status = "killed (asan)" if asan else ("killed (test)" if failed or r.returncode else "survived")
rec = {"file": a.file, "line": a.line, "original": orig, "mutated": lines[a.line - 1], "status": status}
if asan:
    rec["asan"] = asan[0].strip()
if failed:
    rec["first_failed_check"] = failed[0][:300]
print(json.dumps(rec, indent=1))
path = os.path.join(ROOT, a.out) if not os.path.isabs(a.out) else a.out
data = json.load(open(path)) if os.path.exists(path) else []
data = [d for d in data if not (d["file"] == rec["file"] and d["line"] == rec["line"] and d["mutated"] == rec["mutated"])]
data.append(rec)
json.dump(data, open(path, "w"), indent=1)
