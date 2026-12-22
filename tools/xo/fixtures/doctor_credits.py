#!/usr/bin/env python3
"""doctor_credits.py SRC_DIR OUT_DIR MODE POLICY.json PREV_credits.json
Copy a credit-pass output directory (credits.json + jobs.tsv) and break it in one way:
  lost    drop one row that PREV had credited (a credit lost)
  gained  add one credited row that is not in the clean set
  held    add one row of the hold set as credited
  job     turn one verification job into 'failure'
"""
import json
import os
import shutil
import sys

src, out, mode, pol, prev = sys.argv[1:6]
os.makedirs(out, exist_ok=True)
rows = [json.loads(l) for l in open(os.path.join(src, "credits.json")) if l.strip()]
jobs = open(os.path.join(src, "jobs.tsv")).read()
P = json.load(open(pol))
prev_ids = {json.loads(l)["id"] for l in open(prev) if l.strip()}
if mode == "lost":
    victim = sorted(prev_ids)[len(prev_ids) // 2]
    rows = [r for r in rows if r["id"] != victim]
elif mode == "gained":
    rows.append(dict(rows[0], id="D8-FIXTURE-EXTRA-0001"))
elif mode == "held":
    rows.append(dict(rows[0], id=P["hold"][0]))
elif mode == "job":
    jobs = jobs.replace("success", "failure", 1)
open(os.path.join(out, "credits.json"), "w").write("".join(json.dumps(r) + "\n" for r in rows))
open(os.path.join(out, "jobs.tsv"), "w").write(jobs)
