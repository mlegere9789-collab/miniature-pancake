#!/usr/bin/env python3
"""Write tools/xo/batch_census11.json, tools/xo/family_harness/census11_claims.json and parity/qc/w0_p2_census11_mutants.jsonl from census11_rows.json, the
three gate records under parity/qc/w0_p2_census11_gate/ and census11_survivor_labels.json. Run from the repository root after the final gate."""
import json
import os

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
rows = json.load(open(os.path.join(ROOT, "tools/xo/family_harness/census11_rows.json"), encoding="utf-8"))
labels = json.load(open(os.path.join(ROOT, "tools/xo/family_harness/census11_survivor_labels.json"), encoding="utf-8"))
G = "parity/qc/w0_p2_census11_gate/"
groups = [
    {"key": "wire", "gate": G + "wire.json", "file": "dino8-kernel/include/dino8/kernel/bim3_calc.h", "lines": "664-683",
     "what": "struct WireChoice and SizeWireByDrop (drop formula for one and three phases, the limit test with its 1e-12 slack, the first sufficient area, the refusal)",
     "rows": ["D8-REVIT-CENSUS-0273"]},
    {"key": "plumbing", "gate": G + "plumbing.json", "file": "dino8-kernel/src/sq15_bim_mep.cpp", "lines": "9,78-122,124-163",
     "what": "the constant kPi, MinimumDrainSlope, CheckDrainRun, DrainViolations, SlopeList (Add, Remove, IsSteep), FlowFromFixtureUnits and SelectPipeSizeForFlow",
     "excluded": "lines 76 (DefaultDrainSlopeRules, its values are a model-code table that no row here pins) and 10-75 and 164 on (insulation, bends, other functions); no row of this batch claims them",
     "rows": ["D8-REVIT-CENSUS-0249", "D8-REVIT-CENSUS-0235"]},
    {"key": "runs", "gate": G + "runs.json", "file": "dino8-kernel/include/dino8/kernel/sq28_revit_runs.h", "lines": "1-103",
     "what": "the whole new header: ElevationsFromReference, SlopeRun, ZShift, YShift, PlaceSection",
     "rows": ["D8-REVIT-CENSUS-0232", "D8-REVIT-CENSUS-0233", "D8-REVIT-CENSUS-0234", "D8-REVIT-CENSUS-0236", "D8-REVIT-CENSUS-0237", "D8-REVIT-CENSUS-0157", "D8-REVIT-CENSUS-0158", "D8-REVIT-CENSUS-0159"]},
]
by_row = {}
for g in groups:
    for r in g["rows"]:
        by_row[r] = g
gates = {g["key"]: json.load(open(os.path.join(ROOT, g["gate"]), encoding="utf-8")) for g in groups}
scope = "every mutant of the claimed ranges (see claim_map; --max 3000 and --max-per-line 30 are above the candidate counts, nothing is sampled out), seed 29, at the branch tip 52f1e94f1 (source and test files unchanged since); survivors labelled in tools/xo/family_harness/census11_survivor_labels.json (%s, all equivalent with a proof)"
claims = {"file": "three files, see the groups", "note": "Claimed code: the kernel functions named in each group, gated with every mutant the tool generates for the listed lines; lines left out are named under 'excluded'.",
          "tests_run": "all tests of the group against its ranges", "groups": [{k: v for k, v in g.items() if k != "key"} for g in groups]}
json.dump(claims, open(os.path.join(ROOT, "tools/xo/family_harness/census11_claims.json"), "w", encoding="utf-8"), indent=1)
batch_rows = []
mut = []
for r in sorted(rows, key=lambda x: x["split_id"]):
    g = by_row[r["id"]]
    d = gates[g["key"]]
    nsurv = len([s for s in labels if s["gate"] == g["key"]])
    batch_rows.append({"id": r["id"], "tests": [r["test"]], "clauses": r["clauses"], "gate_files": [g["gate"]], "own_mutants": 0, "own_killed": 0, "split_rows": [r["split_id"]]})
    mut.append({"row": r["id"], "tests": [r["test"]], "files": [g["file"]], "gate_files": [g["gate"]], "gate_kill_rate": d["kill_rate"], "gate_mutants": d["mutants_tried"],
                "gate_group": "census11_" + g["key"], "gate_scope": scope % ("%d survivors" % nsurv),
                "survivors_justified": ["%d survivors, all equivalent (proofs in census11_survivor_labels.json)" % nsurv], "own_mutants": 0, "own_killed": 0})
batch = {"batch_id": "p2-census11", "branch": "w0-p2-census11",
         "scope_note": "These credits cover 11 census rows of the bim-struct-mep factory whose feature the kernel has, or now has, as a small closed-form function (voltage drop of a circuit and its conductor choice, fixture units with pipe sizing, the slope check and selectable slopes of pipe runs, sloping a run up or down, duct bottom, middle and top elevation, beam y, z and yz justification), each rewritten into a measurable clause set and pinned by closed-form tables from an independent Python oracle; none claims equality with the reference application's output data.",
         "claim_map": claims, "rows": batch_rows}
json.dump(batch, open(os.path.join(ROOT, "tools/xo/batch_census11.json"), "w", encoding="utf-8"), indent=1)
with open(os.path.join(ROOT, "parity/qc/w0_p2_census11_mutants.jsonl"), "w", encoding="utf-8") as f:
    for m in mut:
        f.write(json.dumps(m, ensure_ascii=False) + "\n")
print("rows", len(batch_rows))
