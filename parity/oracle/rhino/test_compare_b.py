#!/usr/bin/env python3
"""Self-test of compare_b.py: tolerance classes accept what they must and reject what they must. No Rhino needed.
Run: python3 -I parity/oracle/rhino/test_compare_b.py"""
import json, os, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import compare_b as cb  # noqa: E402

fails = 0


def check(cond, what):
    global fails
    print(("ok: " if cond else "FAILED: ") + what)
    fails += 0 if cond else 1


T = 0.001
check(cb.cmp_value("exact", 3, 3, T, False) and not cb.cmp_value("exact", 3, 4, T, False), "exact")
check(cb.cmp_value("pure", 1.0, 1.0 + 5e-10, T, False) and not cb.cmp_value("pure", 1.0, 1.0 + 5e-9, T, False), "pure rel 1e-9")
check(cb.cmp_value("kernel", 100.0, 100.005, T, False) and not cb.cmp_value("kernel", 100.0, 100.02, T, False), "kernel rel 1e-4")
check(cb.cmp_value("kernel", 0.0, 0.0009, T, False) and not cb.cmp_value("kernel", 0.0, 0.002, T, False), "kernel abs = doc tolerance near zero")
check(cb.cmp_value("pos", [1, 2, 3], [1, 2, 3.0009], T, False) and not cb.cmp_value("pos", [1, 2, 3], [1, 2, 3.002], T, False), "pos bbox")
check(cb.cmp_value("pos", [[0, 0, 0], [1, 1, 1]], [[1, 1, 1], [0, 0, 0]], T, False), "unordered points are sorted")
check(not cb.cmp_value("pos", [[0, 0, 0], [1, 1, 1]], [[1, 1, 1], [0, 0, 0]], T, True), "ordered points keep order")
check(not cb.cmp_value("pos", [[0, 0, 0]], [[0, 0, 0], [1, 1, 1]], T, False), "different point counts differ")
check(cb.cmp_value("zero", 1e-15, 5e-10, T, False) and not cb.cmp_value("zero", 1e-15, 1e-6, T, False), "zero class: exact edit must stay exact")
check(cb.cmp_value("dev", 0.01, 0.0109, T, False) and not cb.cmp_value("dev", 0.01, 0.0121, T, False) and cb.cmp_value("dev", 0.01, 0.0, T, False),
      "dev class is one-sided")
check(cb.cmp_value("mesh", 100.0, 101.9, T, False) and not cb.cmp_value("mesh", 100.0, 102.5, T, False), "mesh rel 2e-2")
check(cb.cmp_value("unit3", 0.5, 0.5000009, T, False) and not cb.cmp_value("unit3", 0.5, 0.5001, T, False), "unit3")

case_pipe = {"id": "B-X-1", "op": "mesh_brep", "family": "mesh_from_brep"}
g = {"ok": True, "tolerance": T, "out": {"area": 100.0, "mesh_faces": 40, "closed": True}}
d = {"ok": True, "out": {"area": 101.0, "mesh_faces": 77, "closed": True}}
div, info = cb.compare_record(case_pipe, g, d)
check(not div and len(info) == 1, "mesh counts are informational, mesh area inside its window")
d["out"]["closed"] = False
div, info = cb.compare_record(case_pipe, g, d)
check(len(div) == 1, "flag differences are divergences")
check(cb.class_of({"op": "knot_remove", "family": "knot_edit"}, "maxdev") == "dev" and cb.class_of({"op": "knot_insert", "family": "knot_edit"}, "maxdev") == "zero",
      "op class overrides family class")

# the generated corpus: every op used has a record contract, ids unique, all measure keys are allowed output keys
cases = cb.load([os.path.join(HERE, "cases_b.jsonl")])
check(len(cases) >= 600, f"corpus has {len(cases)} cases (>= 600)")
allowed = cb.ALLOWED_OUT_KEYS
unknown = sorted({m for c in cases.values() for m in c["measure"]} - allowed)
check(not unknown, f"every measure key is an allowed out key {unknown}")
# a golden file with a runner defect or a vendor-shaped extra field is rejected
bad = cb.check_golden({"B-X": {"id": "B-X", "ok": False, "error": "RunnerApiError", "build": "b", "out": {}, "tolerance": T}}, {"B-X": {}})
check(len(bad) == 1, "RunnerApiError record is rejected")
bad = cb.check_golden({"B-X": {"id": "B-X", "ok": True, "build": "b", "out": {"mesh": 1}, "tolerance": T, "note": "x"}}, {"B-X": {}})
check(len(bad) == 2, "unknown out key and unexpected string field are rejected")
# generator is deterministic
with tempfile.TemporaryDirectory() as td:
    p = os.path.join(td, "x.jsonl")
    subprocess.run([sys.executable, "-I", os.path.join(HERE, "gen_cases_b.py"), "--out", p], check=True, capture_output=True)
    check(open(p, "rb").read() == open(os.path.join(HERE, "cases_b.jsonl"), "rb").read(), "gen_cases_b.py output equals the committed cases_b.jsonl")
sys.exit(1 if fails else 0)
