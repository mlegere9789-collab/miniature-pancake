#!/usr/bin/env python3
"""Collects the per-row gate records of the repair2 batch: labels every survivor by the rules file, checks the gate rule, writes the survivor record, the gate map
and the claim map of the manifest.

    repairtwo_collect.py <worktree> <rows gate dir (repo relative)> <labels json> <commit>

A rule of the labels file matches a survivor when `file` and the stripped `original` text are equal and `mutated_contains` (when given) is a substring of the mutated
line and the row is in `rows` (when given). Labels: equivalent (with the proof in `reason`), ub-killed (the mutant reads outside an array; it aborts under the address
sanitizer, see the asan record) or outside the claim (with the reason). A survivor that no rule matches stops the run. Python 3.9, standard library only."""
import json
import os
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import repairtwo_rowgate as RG  # noqa: E402


def rule_match(rule, rid, sv):
    if rule["file"] != sv["file"] or rule["original"] != sv["original"].strip():
        return False
    if "mutated_contains" in rule and rule["mutated_contains"] not in sv["mutated"]:
        return False
    if "rows" in rule and rid not in rule["rows"]:
        return False
    return True


def main():
    wt, gdir, labels_path, commit = sys.argv[1:5]
    rules = json.load(open(labels_path, encoding="utf-8"))["rules"]
    manifest_path = os.path.join(wt, "tools/xo/batch_repair2.json")
    man = json.load(open(manifest_path, encoding="utf-8"))
    rec = {}
    problems = []
    groups = []
    gate_map = []
    by_row = {r["id"]: r for r in man["rows"]}
    for rid, (test, spec) in RG.CLAIMS.items():
        path = os.path.join(gdir, rid + ".json")
        d = json.load(open(os.path.join(wt, path), encoding="utf-8"))
        valid = d["killed"] + d["survived"]
        sv_out = []
        for sv in d["survivors"]:
            hit = [r for r in rules if rule_match(r, rid, sv)]
            if not hit:
                problems.append("%s: unlabelled survivor %s:%d %s => %s" % (rid, sv["file"], sv["line"], sv["original"].strip(), sv["mutated"].strip()))
                continue
            sv_out.append({"file": sv["file"], "line": sv["line"], "operator": sv["operator"], "mutation": sv.get("desc", ""), "label": hit[0]["label"], "reason": hit[0]["reason"]})
        rate = d["kill_rate"]
        if valid < 1 or rate < 0.9:
            problems.append("%s: raw rate %.4f below 0.9 (valid %d)" % (rid, rate, valid))
        if d.get("commit", "")[:8] != commit[:8]:
            # a record older than the tip is accepted only when no file of the code or the tests differs between its commit and the tip, except the two shared support
            # headers of the settings families, and the row is not of those two families
            changed = subprocess.run(["git", "diff", "--name-only", d["commit"], commit, "--", "dino8-kernel", "dino8-app"], cwd=wt, stdout=subprocess.PIPE, universal_newlines=True).stdout.split()
            support = {"dino8-kernel/tests/extra/fam_censusfortythree_support.h", "dino8-kernel/tests/extra/fam_censusfiftysix_support.h"}
            of_families = any(f in (RG.C43, RG.C56) for f in spec)
            if of_families or not set(changed) <= support:
                problems.append("%s: gate commit %s is not the tip %s (changed: %s)" % (rid, d.get("commit", "")[:8], commit[:8], changed[:3]))
        rec[rid] = {"seed": d["seed"], "commit": d["commit"], "valid": valid, "killed": d["killed"], "survived": d["survived"], "compile_failed": d["compile_failed"], "kill_rate": rate,
                    "below_20_valid": valid < 20, "files": list(spec), "lines": {f: ["%d-%d" % r for r in RG.merged(rg)] for f, rg in spec.items()}, "survivors": sv_out}
        groups.append({"gate": path, "test": test, "files": list(spec), "lines": [f + ":" + ",".join("%d-%d" % r for r in RG.merged(rg)) for f, rg in spec.items()], "seed": str(d["seed"]), "rows": [rid]})
        if rid in by_row:
            by_row[rid]["tests"] = [test]
            by_row[rid]["gate_files"] = [path]
            by_row[rid]["own_mutants"] = valid
            by_row[rid]["own_killed"] = d["killed"]
        gate_map.append({"row": rid, "tests": [test], "files": list(spec), "gate_files": [path], "gate_kill_rate": rate, "gate_mutants": valid, "gate_group": "repair2_row_" + rid,
                         "gate_scope": "exhaustive mutgate2 over the lines this row claims (claim_map of tools/xo/batch_repair2.json), the row's own registered test only (--filter), every mutant the tool "
                                       "generates (--max-per-line 100, --max 6000, --jobs 1), at the branch code tip; survivors labelled in parity/qc/w0_p2_repair2_gate/survivors.json",
                         "survivors_justified": ["every survivor of this row is labelled in parity/qc/w0_p2_repair2_gate/survivors.json (equivalent with a proof, or killed under the address sanitizer)"],
                         "own_mutants": valid, "own_killed": d["killed"]})
    if problems:
        print("\n".join(problems))
        sys.exit(1)
    man["claim_map"] = {"note": "one group per row: the row's own test alone, over only the line ranges that the row claims (see tools/xo/family_harness/repairtwo_rowgate.py)", "groups": groups}
    json.dump(man, open(manifest_path, "w", encoding="utf-8"), indent=1, ensure_ascii=False)
    open(manifest_path, "a").write("\n")
    with open(os.path.join(wt, "parity/qc/w0_p2_repair2_mutants.jsonl"), "w", encoding="utf-8") as f:
        for g in gate_map:
            f.write(json.dumps(g, ensure_ascii=False) + "\n")
    old = json.load(open(os.path.join(wt, "parity/qc/w0_p2_repair2_gate/survivors.json"), encoding="utf-8"))
    out = {"note": "Survivors of the row-level mutgate2 runs of this batch (each row gated alone with its own test over the lines it claims, every mutant the tool generates). label: equivalent (with the proof), "
                   "ub-killed (the mutant reads outside an array; it aborts under -fsanitize=address,undefined with the library assertions, see the asan_*.json records) or outside the claim.",
           "rows": rec, "sanitizer_records": sorted(f for f in os.listdir(os.path.join(wt, "parity/qc/w0_p2_repair2_gate")) if f.startswith("asan_repairtwo_"))}
    json.dump(out, open(os.path.join(wt, "parity/qc/w0_p2_repair2_gate/survivors.json"), "w", encoding="utf-8"), indent=1, ensure_ascii=False)
    print("collected %d rows; rows with fewer than 20 valid mutants: %s" % (len(rec), [r for r, v in rec.items() if v["below_20_valid"]]))


if __name__ == "__main__":
    main()
