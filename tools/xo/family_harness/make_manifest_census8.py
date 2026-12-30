#!/usr/bin/env python3
"""Writes the presubmit manifest and the QC mutants record of the census-modeling family from census_eight_rows.json and the mutation-gate JSONs.

    python3 tools/xo/family_harness/make_manifest_census_eight.py --gate normals=S/g/normals.json --gate rings=S/g/rings.json ...
        [--claims claims.json] [--justify TEXT ...] [--scope TEXT]

Every --gate is NAME=PATH of one mutgate2 output (one claim group). The gate JSONs are copied unchanged to
parity/qc/w0_p2_census8_gate/<NAME>.json. Outputs: tools/xo/batch_census8.json (manifest for tools/xo/presubmit.sh, with the claim
map and the remainder rows) and parity/qc/w0_p2_census8_mutants.jsonl (one line per row).
"""
import argparse
import json
import os
import shutil

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
ap = argparse.ArgumentParser()
ap.add_argument("--gate", action="append", required=True)
ap.add_argument("--branch", default="w0-p2-census8")
ap.add_argument("--batch-id", default="p2-census8")
ap.add_argument("--rows", default=os.path.join(ROOT, "tools", "xo", "family_harness", "census_eight_rows.json"))
ap.add_argument("--claims", default=os.path.join(ROOT, "tools", "xo", "family_harness", "census_eight_claims.json"))
ap.add_argument("--justify", action="append", default=[])
ap.add_argument("--scope", default="")
ap.add_argument("--asan-kills", action="append", default=[], help="GATE=PATH of the sanitizer runs of the survivors of that gate (JSON list of records with a status)")
a = ap.parse_args()
rows = json.load(open(a.rows, encoding="utf-8"))
claims = json.load(open(a.claims, encoding="utf-8")) if os.path.exists(a.claims) else {}
gates = []
os.makedirs(os.path.join(ROOT, "parity", "qc", "w0_p2_census8_gate"), exist_ok=True)
valid = killed = survived = 0
files = set()
for spec in a.gate:
    name, path = spec.split("=", 1)
    g = json.load(open(path, encoding="utf-8"))
    rel = "parity/qc/w0_p2_census8_gate/%s.json" % name
    shutil.copyfile(path, os.path.join(ROOT, rel))
    gates.append(rel)
    valid += g["mutants_tried"] - g.get("compile_failed", 0)
    killed += g["killed"]
    survived += g["survived"]
    files.update(g.get("files", []))
rate = killed / float(killed + survived)
gate_json = {}
for spec in a.gate:
    name, path = spec.split("=", 1)
    gate_json["parity/qc/w0_p2_census8_gate/%s.json" % name] = json.load(open(path, encoding="utf-8"))
asan_kills = {}
for spec in a.asan_kills:
    name, path = spec.split("=", 1)
    asan_kills.setdefault(name, []).extend(r for r in json.load(open(path, encoding="utf-8")) if r.get("status", "").startswith("killed"))


def own_stats(rid):
    """the mutants that lie in the code a row itself claims (claims.own[row]: gate, file, line ranges): valid, killed (sanitizer kills included),
    and killed first by the row's own test"""
    spec = claims.get("own", {}).get(rid)
    if not spec:
        return None
    valid = killed = by_own = 0
    own_test = [r for r in rows if r["id"] == rid][0]["test"]
    gates_used = []
    for item in spec:
        gpath = "parity/qc/w0_p2_census8_gate/%s.json" % item["gate"]
        gates_used.append(gpath)
        for m in gate_json[gpath]["all_mutants"]:
            if m["status"] == "compile_failed" or os.path.basename(m["file"]) != item["file"]:
                continue
            if not any(lo <= m["line"] <= hi for lo, hi in item["lines"]):
                continue
            valid += 1
            if m["status"] == "killed":
                killed += 1
                if m.get("killed_by") == "extra::" + own_test:
                    by_own += 1
            else:
                for r in asan_kills.get(item["gate"], []):
                    if os.path.basename(r["file"]) == os.path.basename(m["file"]) and r["line"] == m["line"] and r["mutated"].strip() == m["mutated"].strip():
                        killed += 1
                        break
    return valid, killed, by_own, sorted(set(gates_used))


manifest = {"batch_id": a.batch_id, "branch": a.branch,
            "scope_note": "These credits cover 17 census rows of the mesh-subd-sculpt and direct-modeling factories that the kernel covers with a small mesh function (add cube, cone, cylinder, UV sphere and ico sphere, extrude region and individual, spin and spin duplicates, smooth vertices, shrink/fatten, inflate, sculpt masks from cavity and boundary, face sets, sharp edges by angle), each rewritten into a measurable clause set and pinned by closed-form or constructive tables from an independent Python oracle; none claims equality with Blender output data.",
            "claim_map": claims, "rows": []}
lines = []
for r in rows:
    st = own_stats(r["id"])
    if st is None:
        raise SystemExit("no own-code claim for " + r["id"])
    ov, ok, by_own, mine = st
    rt = round(ok / float(ov), 4) if ov else None
    manifest["rows"].append({"id": r["id"], "tests": [r["test"]], "clauses": r["clauses"], "gate_files": mine,
                             "own_mutants": ov, "own_killed": ok, "own_kill_rate": rt, "split_rows": [r["split_id"]]})
    lines.append(json.dumps({"row": r["id"], "tests": [r["test"]], "files": sorted(files), "gate_files": mine,
                             "gate_kill_rate": rt, "gate_mutants": ov, "gate_group": "census_eight_family", "gate_scope": a.scope,
                             "family_gate_kill_rate": round(rate, 4), "family_gate_mutants": valid,
                             "survivors_justified": a.justify, "own_mutants": ov, "own_killed": ok, "own_killed_by_own_test": by_own}, sort_keys=False))
json.dump(manifest, open(os.path.join(ROOT, "tools", "xo", "batch_census8.json"), "w"), indent=1)
open(os.path.join(ROOT, "parity", "qc", "w0_p2_census8_mutants.jsonl"), "w").write("\n".join(lines) + "\n")
for ln in lines:
    d = json.loads(ln)
    print("%s own %d killed %d (by own test %d) rate %s" % (d["row"], d["own_mutants"], d["own_killed"], d["own_killed_by_own_test"], d["gate_kill_rate"]))
print("rows %d, gate files %d, valid %d, killed %d, survived %d, rate %.3f" % (len(rows), len(gates), valid, killed, survived, rate))
