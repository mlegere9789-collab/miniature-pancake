#!/usr/bin/env python3
"""Re-runs chosen survivors of a mutgate2 JSON of sq32_bimattribute.h under -fsanitize=address,undefined: the mutated header is put first on the include
path and the bimattribute test file is compiled with the sanitizers (the header is the only code under test, so no library is needed).
usage: asan_mut_bimattribute.py WORKTREE GATE.json OUT.json LINE:MUTATED_SUBSTRING [...]  (a survivor is selected by line number and a substring of its mutated text)"""
import json, os, shutil, subprocess, sys, tempfile
W = os.path.abspath(sys.argv[1])
gate = json.load(open(sys.argv[2]))
want = [(int(a.split(":", 1)[0]), a.split(":", 1)[1]) for a in sys.argv[4:]]
work = tempfile.mkdtemp(prefix="bimattribute_asan_", dir=os.environ.get("TMPDIR"))
main_cpp = os.path.join(work, "main.cpp")
open(main_cpp, "w").write('#include <cstdio>\n#include "test_registry.h"\nint main() { d8test::RunExtras(); std::printf("failures=%d\\n", d8test::Failures()); return d8test::Failures() ? 1 : 0; }\n')
results = []
for seq, (ln, sub) in enumerate(want):
    cands = [m for m in gate["survivors"] if m["line"] == ln and sub in m["mutated"]]
    if len(cands) != 1:
        print("no unique survivor for", ln, sub, len(cands)); results.append({"line": ln, "match": sub, "status": "not found"}); continue
    m = cands[0]
    src = os.path.join(W, m["file"])
    text = open(src, encoding="utf-8").read().split("\n")
    assert text[ln - 1].strip() == m["original"].strip(), (text[ln - 1], m["original"])
    text[ln - 1] = m["mutated"]
    inc = os.path.join(work, "inc_%d" % seq, "dino8", "kernel")
    os.makedirs(inc)
    srcs = [W + "/dino8-kernel/src/arch_calc.cpp", W + "/dino8-kernel/src/sq17_bim_arch.cpp"]
    if m["file"].endswith(".h"):
        open(os.path.join(inc, "sq32_bimattribute.h"), "w", encoding="utf-8").write("\n".join(text))
    else:  # a mutant in a source file replaces that file in the build
        mut = os.path.join(work, "mut_%d.cpp" % seq)
        open(mut, "w", encoding="utf-8").write("\n".join(text))
        srcs = [mut if s.endswith(os.path.basename(m["file"])) else s for s in srcs]
    exe = os.path.join(work, "t_%d" % seq)
    cmd = ["g++", "-std=gnu++17", "-O1", "-g", "-fsanitize=address,undefined,float-cast-overflow", "-fno-omit-frame-pointer", "-fno-sanitize-recover=undefined", "-D_GLIBCXX_ASSERTIONS",
           "-I" + os.path.join(work, "inc_%d" % seq), "-I" + W + "/dino8-kernel/include", "-I" + W + "/dino8-kernel/tests", "-I" + W + "/dino8-kernel/tests/extra",
           W + "/dino8-kernel/tests/test_registry.cpp", W + "/dino8-kernel/tests/extra/fam_bimattribute_tests.cpp"] + srcs + [main_cpp, "-o", exe]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0:
        print("compile failed", ln, r.stderr[-400:]); results.append({"line": ln, "mutated": m["mutated"], "status": "compile failed"}); continue
    run = subprocess.run([exe], capture_output=True, text=True, env=dict(os.environ, DINO8_TEST_FILTER="extra::BimAttr", ASAN_OPTIONS="detect_leaks=0"), timeout=900)
    out = run.stdout + run.stderr
    san = "AddressSanitizer" in out or "runtime error" in out
    failed = "FAILED:" in out or run.returncode != 0
    status = "killed (sanitizer)" if san else ("killed (test failed)" if failed else "survived (clean under address and undefined-behaviour sanitizers)")
    first = next((l for l in out.split("\n") if "ERROR: AddressSanitizer" in l or "runtime error" in l or l.startswith("FAILED:")), "")
    print(ln, m["mutated"].strip()[:80], "->", status, first[:120])
    results.append({"file": m["file"], "line": ln, "original": m["original"], "mutated": m["mutated"], "status": status, "detail": first[:160]})
json.dump(results, open(sys.argv[3], "w"), indent=1)
shutil.rmtree(work, ignore_errors=True)
