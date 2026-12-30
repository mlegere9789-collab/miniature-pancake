#!/usr/bin/env python3
"""recon.py RUNID SHA OUTDIR kernel=<cleanlog> app=<cleanlog>: rebuild the evidence directory percent.py reads from the
'evidence test|section NAME RESULT checks=N failed=M ms=T' lines the patched kverify jobs print into their logs."""
import sys, re, os, json
run, sha, out = sys.argv[1:4]
d = os.path.join(out, run); os.makedirs(d, exist_ok=True)
pat = re.compile(r'^evidence (test|section) (\S+) (ok|fail|throw|mixed\([^)]*\)) checks=(\d+) failed=(\d+) ms=(\d+)')
tot = {}
for a in sys.argv[4:]:
    suite, path = a.split('=', 1)
    seen = {}
    for line in open(path, encoding='utf-8', errors='replace'):
        m = pat.match(line)
        if not m: continue
        kind, name, res, checks, failed, ms = m.groups()
        r = {"kind": "test", "suite": suite, "pid": 1, "test": name, "name": name, "result": res, "checks": int(checks), "failed": int(failed), "ms": int(ms)}
        if name in seen and seen[name]["result"] != res: r["result"] = "mixed"
        seen[name] = r
    with open(os.path.join(d, suite + '.jsonl'), 'w', encoding='utf-8') as f:
        f.write(json.dumps({"kind": "run", "suite": suite, "pid": 1, "sha": sha}) + '\n')
        for r in seen.values(): f.write(json.dumps(r) + '\n')
    tot[suite] = len(seen)
json.dump({"run_id": run, "sha": sha, "kind": "full"}, open(os.path.join(d, 'run.json'), 'w'))
print("recon:", tot)
