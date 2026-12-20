#!/usr/bin/env python3
"""Own (clause-driven) mutants without touching the worktree: overlay a mutated header, compile one test TU, run its tests.
usage: own.py spec.json out.json  (spec: list of {row, tests:[names], tu:'sq11_drafting_geom.cpp', header:'cad2d_sq11_geom.h', old, new, note})"""
import json, os, subprocess, sys, shutil, tempfile
S='/tmp/claude-0/s/182825443961/scratchpad'
W=S+'/w/sq11-drafting/dino8-kernel'
M=S+'/mini11d'
spec=json.load(open(sys.argv[1]))
res=[]
def build(tu, overlay, exe):
    inc=['-I'+overlay,'-I'+W+'/tests','-I'+W+'/tests/extra','-I'+W+'/include']
    r=subprocess.run(['g++','-std=c++17','-O0']+inc+['-c',W+'/tests/extra/'+tu,'-o',exe+'.o'],capture_output=True,text=True)
    if r.returncode: return r.stderr[-400:]
    r=subprocess.run(['g++',exe+'.o',M+'/main.o',M+'/test_registry.o','-o',exe],capture_output=True,text=True)
    return None if r.returncode==0 else r.stderr[-400:]
for i,m in enumerate(spec):
    d=tempfile.mkdtemp(dir=M)
    ov=d+'/ov/dino8/kernel'; os.makedirs(ov)
    src=open(W+'/include/dino8/kernel/'+m['header']).read()
    if m.get('old') is not None:
        if src.count(m['old'])!=1:
            res.append(dict(m,status='BAD_PATTERN',count=src.count(m['old']))); shutil.rmtree(d); print(i,'BAD',m['old'][:50]); continue
        mut=src.replace(m['old'],m['new'])
    else: mut=src
    open(ov+'/'+m['header'],'w').write(mut)
    err=build(m['tu'],d+'/ov',d+'/t')
    if err: res.append(dict(m,status='COMPILE_FAIL',err=err)); shutil.rmtree(d); print(i,'compile fail'); continue
    killed=False; first=''
    for t in m['tests']:
        env=dict(os.environ,DINO8_TEST_FILTER=t)
        try:
            r=subprocess.run([d+'/t'],capture_output=True,text=True,env=env,timeout=20)
        except subprocess.TimeoutExpired:
            killed=True; first='timeout'; break
        if r.returncode!=0 or 'FAILED' in r.stderr:
            killed=True; first=[l for l in r.stderr.split('\n') if 'FAILED' in l][:1]; break
    res.append(dict(m,status='killed' if killed else 'SURVIVED',first=first))
    print(i,m['row'],res[-1]['status'],m.get('note',''),flush=True)
    shutil.rmtree(d)
json.dump(res,open(sys.argv[2],'w'),indent=1)
print('killed',sum(1 for r in res if r['status']=='killed'),'of',len(res))
