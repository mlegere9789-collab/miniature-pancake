#!/usr/bin/env python3
"""XO supervisor (zero model tokens). Loops every 5 min; writes HEALTH.md; EXITS (waking the XO) on: any RED, AMBER twice in a row,
disk < 6 GB, PR CI red (new), 90-min digest. Usage: python3 monitor.py [--digest-min 180] [--once]"""
import json,glob,os,subprocess,sys,time,shutil,datetime
S="/tmp/claude-0/s/182825443961/scratchpad"; R="mlegere9789-collab/miniature-pancake"
DIG=int(sys.argv[sys.argv.index("--digest-min")+1])*60 if "--digest-min" in sys.argv else 5400
ONCE="--once" in sys.argv
ST=S+"/mon_state.json"
def now(): return datetime.datetime.now(datetime.timezone.utc)
def sh(*a):
    try: return subprocess.run(a,capture_output=True,text=True,timeout=60).stdout
    except Exception: return ""
try: st=json.load(open(ST))
except Exception: st={}
st.setdefault("amber",{}); st.setdefault("ci_seen",[]); st.setdefault("last_digest",now().timestamp()); st.setdefault("last_ci",0)
def save(): json.dump(st,open(ST,"w"))
def age_min(iso): return (now()-datetime.datetime.strptime(iso,"%Y-%m-%dT%H:%M:%SZ").replace(tzinfo=datetime.timezone.utc)).total_seconds()/60
def activity_min(wt):
    """minutes since newest commit or tracked/untracked file change in the worktree"""
    if not wt or not os.path.isdir(wt): return 9999
    ct=sh("git","-C",wt,"log","-1","--format=%ct").strip(); best=9999
    if ct.isdigit(): best=(time.time()-int(ct))/60
    out=sh("bash","-c",f"cd '{wt}' && find dino8-kernel dino8-app parity docs tools kb -type f -mmin -45 2>/dev/null | head -1")
    if out.strip(): best=min(best,44)
    return best
while True:
    ev=[]; rows=[]
    for f in sorted(glob.glob(S+"/hb/*.json")):
        try: h=json.load(open(f))
        except Exception: continue
        if h.get("phase")=="done": continue
        a=age_min(h["utc"]); act=activity_min(h.get("worktree",""))
        if a>45 and act>=45: lvl="RED"
        elif a>25: lvl="AMBER"
        else: lvl="GREEN"
        n=h["name"]
        if lvl=="AMBER": st["amber"][n]=st["amber"].get(n,0)+1
        else: st["amber"][n]=0
        if lvl=="RED": ev.append(f"RED {n}: no heartbeat {a:.0f} min, no activity {act:.0f} min")
        elif st["amber"][n]==2: ev.append(f"AMBER x2 {n}: heartbeat {a:.0f} min old")
        rows.append(f"| {n} | {lvl} | {h['phase']} | {h['rows_done']}+{h['rows_in_progress']} | {h['tool_calls']} | {a:.0f} | {act:.0f} | {h['blockers'][:60]} |")
    free=shutil.disk_usage("/").free/2**30
    if free<6: ev.append(f"DISK low: {free:.1f} GB free")
    load=os.getloadavg()[0]
    if time.time()-st["last_ci"]>900:
        st["last_ci"]=time.time()
        head=sh("gh","api",f"repos/{R}/git/ref/heads/claude/pdf-audit-i2bvwm","--jq",".object.sha").strip()
        if head:
            runs=sh("gh","api",f"repos/{R}/commits/{head}/check-runs","--jq",".check_runs[]|[.name,.status,.conclusion]|join(\"|\")").splitlines()
            bad=[r for r in runs if r.split("|")[-1] in("failure","cancelled","timed_out")]
            pend=sum(1 for r in runs if r.split("|")[1]!="completed")
            st["ci_line"]=f"PR head {head[:8]}: {len(runs)} runs, {pend} pending, {len(bad)} bad"
            if bad and head not in st["ci_seen"]:
                st["ci_seen"].append(head); ev.append(f"PR CI RED on {head[:8]}: {'; '.join(bad)[:200]}")
    dig=time.time()-st["last_digest"]>=DIG
    if dig: ev.append("90-min digest"); st["last_digest"]=time.time()
    hdr=f"# HEALTH {now().strftime('%Y-%m-%d %H:%M:%SZ')}  load {load:.1f}  disk free {free:.1f} GB  {st.get('ci_line','')}\n\n| agent | level | phase | rows done+wip | tool calls | hb age min | activity min | blockers |\n|---|---|---|---|---|---|---|---|\n"
    open(S+"/HEALTH.md","w").write(hdr+"\n".join(rows)+"\n"+("\nEVENTS:\n"+"\n".join(ev) if ev else "")+"\n")
    save()
    if ev or ONCE:
        print(open(S+"/HEALTH.md").read()); sys.exit(0)
    time.sleep(300)
