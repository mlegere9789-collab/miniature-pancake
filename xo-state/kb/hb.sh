#!/bin/bash
# hb.sh <name> <phase> <rows_done> <rows_in_progress> <tool_calls> <blockers-or-none> <worktree-abs> [next_checkin_minutes]
# Writes /tmp/claude-0/s/182825443961/scratchpad/hb/<name>.json (phase "done" = finished). Cheap: no model tokens.
S=/tmp/claude-0/s/182825443961/scratchpad
python3 - "$@" <<'P'
import json,sys,subprocess,datetime
a=sys.argv[1:]
n,ph,rd,rp,tc,bl,wt=a[:7]; nxt=int(a[7]) if len(a)>7 else 20
sha=""
try: sha=subprocess.run(["git","-C",wt,"rev-parse","--short","HEAD"],capture_output=True,text=True).stdout.strip()
except Exception: pass
now=datetime.datetime.now(datetime.timezone.utc)
d=dict(name=n,phase=ph,rows_done=int(rd),rows_in_progress=int(rp),tool_calls=int(tc),blockers=bl,worktree=wt,last_commit=sha,utc=now.strftime("%Y-%m-%dT%H:%M:%SZ"),next_checkin_min=nxt)
open("/tmp/claude-0/s/182825443961/scratchpad/hb/%s.json"%n,"w").write(json.dumps(d))
P
