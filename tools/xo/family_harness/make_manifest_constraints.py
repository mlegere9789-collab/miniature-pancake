#!/usr/bin/env python3
"""Writes the presubmit manifest and the QC mutants record of the constraints family from constraints_rows.json and one exhaustive gate JSON.

    python3 tools/xo/family_harness/make_manifest_constraints.py --gate S/h_cons_g4.json --justify-file tools/xo/family_harness/constraints_survivors.json

Outputs: tools/xo/batch_constraints.json (manifest for tools/xo/presubmit.sh, with a claim map: function -> file and line range),
parity/qc/w0_p2_constraints_gate/constraints_family.json (byte copy of the gate JSON) and parity/qc/w0_p2_constraints_mutants.jsonl
(one line per row, same keys as the earlier waves' *_mutants.jsonl).  Standard library only, python 3.9."""
import argparse
import json
import os
import re
import shutil

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
SRC = "dino8-kernel/src/constraints_sq29.cpp"
ap = argparse.ArgumentParser()
ap.add_argument("--gate", required=True)
ap.add_argument("--branch", default="w0-p2-constraints")
ap.add_argument("--batch-id", default="p2-constraints")
ap.add_argument("--family", default="constraints_family")
ap.add_argument("--rows", default=os.path.join(ROOT, "tools", "xo", "family_harness", "constraints_rows.json"))
ap.add_argument("--justify-file", default=os.path.join(ROOT, "tools", "xo", "family_harness", "constraints_survivors.json"))
a = ap.parse_args()
rows = json.load(open(a.rows, encoding="utf-8"))
g = json.load(open(a.gate, encoding="utf-8"))
just = json.load(open(a.justify_file, encoding="utf-8"))

# claim map: every top-level function definition of the implementation file, with its line range at this tip
lines = open(os.path.join(ROOT, SRC), encoding="utf-8").read().split("\n")
funcs = {}
i = 0
start_re = re.compile(r"^(?:[A-Za-z_][\w:<>,&\* ]*?)\s+\**&?(\w+)\(.*\)\s*(?:const\s*)?\{(.*)$")
while i < len(lines):
    m = start_re.match(lines[i])
    if m and not lines[i].startswith(("namespace", "  ", "}", "#", "//", "constexpr")):
        name = m.group(1)
        if m.group(2).strip().endswith("}"):
            end = i
        else:
            end = i
            while end < len(lines) and lines[end] != "}":
                end += 1
        key = name
        n = 2
        while key in funcs:
            key = "%s#%d" % (name, n)
            n += 1
        funcs[key] = {"file": SRC, "lines": "%d-%d" % (i + 1, end + 1)}
        i = end + 1
    else:
        i += 1
claim_functions = funcs

rel = "parity/qc/w0_p2_constraints_gate/%s.json" % a.family
os.makedirs(os.path.join(ROOT, "parity", "qc", "w0_p2_constraints_gate"), exist_ok=True)
shutil.copyfile(a.gate, os.path.join(ROOT, rel))
valid = g["mutants_tried"] - g.get("compile_failed", 0)
rate = g["killed"] / float(g["killed"] + g["survived"])
first, last = min(int(v["lines"].split("-")[0]) for v in funcs.values()), max(int(v["lines"].split("-")[1]) for v in funcs.values())
scope = "exhaustive: every mutant of %s lines %d-%d (all %d top-level functions: the constraint functions and the helpers they rely on: blend, rotation algebra, frames, limits, checks); %d valid mutants, seed %s" % (SRC, first, last, len(funcs), valid, g.get("seed", "?"))
manifest = {"batch_id": a.batch_id, "branch": a.branch,
            "scope_note": "These 17 credits cover closed-form object constraints in the kernel's own world-pose model (Copy Location, Rotation, Scale and Transforms, Limit Location, Rotation, Size and Distance, Track To, Damped Track, Locked Track, Floor, Stretch To, Maintain Volume, Child Of, Transformation, Clamp To) pinned by Python-oracle tables; none claims equality with the reference application's resulting transform (that is in the open remainder rows D8-BLENDER-SPLITB-4101 to 4117).",
            "claim_map": {"source": SRC, "functions": claim_functions, "test_file": "dino8-kernel/tests/extra/fam_constraints_tests.cpp", "gate": rel, "gate_range": "%d-%d" % (first, last)},
            "split_rows": [r["split_id"] for r in rows], "rows": []}
out = []
for r in rows:
    manifest["rows"].append({"id": r["id"], "tests": [r["test"]], "clauses": r["clauses"], "gate_files": [rel], "own_mutants": 0, "own_killed": 0, "split_rows": [r["split_id"]]})
    out.append(json.dumps({"row": r["id"], "tests": [r["test"]], "files": g.get("files", []), "gate_files": [rel], "gate_kill_rate": round(rate, 4), "gate_mutants": valid,
                           "gate_group": a.family, "gate_scope": scope, "survivors_justified": just, "own_mutants": 0, "own_killed": 0}, sort_keys=False))
json.dump(manifest, open(os.path.join(ROOT, "tools", "xo", "batch_constraints.json"), "w"), indent=1)
open(os.path.join(ROOT, "parity", "qc", "w0_p2_constraints_mutants.jsonl"), "w").write("\n".join(out) + "\n")
print("rows %d, gate valid %d, killed %d, survived %d, rate %.4f; claim map %d functions %d-%d" % (len(rows), valid, g["killed"], g["survived"], rate, len(funcs), first, last))
