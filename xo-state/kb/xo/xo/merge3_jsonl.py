#!/usr/bin/env python3
"""Row-level 3-way merge of a conflicted JSONL register file (by id).
Usage: merge3_jsonl.py <path>   (run inside a repo with an unmerged <path>)
Rows changed on one side only take that side; changed identically on both -> that; changed
differently on both -> abort (exit 2) so a human/XO decides. Output order: ours order, then
rows only in theirs. Canonical json.dumps (default separators)."""
import subprocess, json, sys
p = sys.argv[1]
def stage(n):
    r = subprocess.run(['git','show',f':{n}:{p}'],capture_output=True,text=True)
    return r.stdout.splitlines() if r.returncode==0 else []
def rows(ls):
    d={}; order=[]
    for l in ls:
        if not l.strip(): continue
        j=json.loads(l); d[j['id']]=j; order.append(j['id'])
    return d,order
B,_=rows(stage(1)); O,oo=rows(stage(2)); T,to=rows(stage(3))
out=[]; bad=[]
ids=list(oo)+[i for i in to if i not in O]
for i in ids:
    o,t,b=O.get(i),T.get(i),B.get(i)
    if o==t: r=o
    elif b is None and o is None: r=t
    elif b is None and t is None: r=o
    elif b is None: bad.append((i,'added differently')); continue
    elif o==b: r=t
    elif t==b: r=o
    else:
        r=dict(o); ok=True
        for k in set(o)|set(t)|set(b):
            ov,tv,bv=o.get(k),t.get(k),b.get(k)
            if ov==tv or tv==bv: continue
            if ov==bv: r[k]=tv; continue
            if k=='notes' and isinstance(ov,str) and isinstance(tv,str) and isinstance(bv,str) and ov.startswith(bv) and tv.startswith(bv):
                r[k]=ov+tv[len(bv):]; continue   # both appended to notes
            ok=False; bad.append((i,'field '+k))
        if not ok: continue
    if r is not None: out.append(r)
for i in B:   # deleted on one side and untouched on the other
    pass
if bad:
    print('UNRESOLVED',bad); sys.exit(2)
open(p,'w').write(''.join(json.dumps(r)+'\n' for r in out))
print(p,'merged',len(out),'rows')
