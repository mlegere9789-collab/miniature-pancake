#!/usr/bin/env python3
"""Join inventories.py with sweep and golden results into COVERAGE-<program>.md (one row per tool/command with a status and a reason).
Usage: python build_coverage.py <program> [--blocked "reason"] [--observed id1,id2] [--tools tools.jsonl] [--json json.jsonl]
"""
import argparse, json, sys
import inventories as I

ap = argparse.ArgumentParser()
ap.add_argument("program")
ap.add_argument("--blocked", default="")
ap.add_argument("--tools")
ap.add_argument("--json")
ap.add_argument("--out")
a = ap.parse_args()
lines = [f"# Coverage: {a.program} (generated {__import__('datetime').date.today()})", ""]
total = obs = 0
if a.program == "archicad":
    for label, path in (("Toolbox tools tried", a.tools), ("JSON commands called", a.json)):
        if not path:
            continue
        recs = [json.loads(l) for l in open(path, encoding="utf-8") if l.strip()]
        done = [r for r in recs if r["ok"]]
        lines += [f"## {label}: {len(done)} of {len(recs)} produced a result", "", "| id | status | detail |", "|---|---|---|"]
        for r in recs:
            st = "observed" if r["ok"] else f"not observed ({r.get('error','')}{' - ' + r['reason'] if r.get('reason') else ''})"
            det = ", ".join(f"{k}={v}" for k, v in list(r["out"].items())[:4])
            lines.append(f"| {r['id']} | {st} | {det} |")
        lines.append("")
        total += len(recs)
        obs += len(done)
else:
    inv = {"sketchup": I.SKETCHUP, "revit": I.REVIT, "autocad": I.AUTOCAD}[a.program]
    for grp, items in inv.items():
        lines += [f"## {grp} ({len(items)})", "", "| item | status |", "|---|---|"]
        for it in items:
            lines.append(f"| {it} | {a.blocked or 'not yet observed'} |")
        lines.append("")
        total += len(items)
lines.insert(2, f"**{obs} of {total} items observed.**" if a.program == "archicad" else f"**0 of {total} items observed. Blocker: {a.blocked or 'none recorded'}.**")
open(a.out or f"COVERAGE-{a.program}.md", "w", encoding="utf-8", newline="\n").write("\n".join(lines) + "\n")
print(a.program, obs, "of", total)
