#!/usr/bin/env python3
"""Own clause-driven mutants for squad r1. usage: mut.py <mutants.json> <out.json> [--only ids]
mutants.json: list of {id,row,tests:[test name substr],file,old,new,why}; old must occur exactly once in file (or 'nth' given)."""
import json, os, subprocess, sys, time, shutil, hashlib
S='/tmp/claude-0/s/182825443961/scratchpad'
W=os.environ.get('MINI_W',f'{S}/w/sq18-r1')
M=os.environ.get('MINI_DIR',f'{S}/r1/mini')
os.makedirs(M,exist_ok=True)
SRCS=os.environ.get('MINI_SRCS','tests/test_registry.cpp tests/extra/sq8_outscape_view_tests.cpp tests/extra/sq8_outscape_grade_tests.cpp tests/extra/sq8_outscape_shade_tests.cpp tests/extra/sq8_outscape_material_tests.cpp tests/extra/sq8_outscape_brdf_tests.cpp').split()
INC=f'-I{W}/dino8-kernel/include -I{W}/dino8-kernel/tests'
CXX='g++ -std=c++17 -O2 -DNDEBUG '+INC
open(f'{M}/main.cpp','w').write('#include "test_registry.h"\nint main(){ d8test::RunExtras(); return d8test::Failures()?1:0; }\n')
DEPS={}
def build(tag,mfile=None):
    od=f'{M}/{tag}'; os.makedirs(od,exist_ok=True)
    cmds=[]
    objs=[]
    for s in SRCS+[f'{M}/main.cpp']:
        src=s if s.startswith('/') else f'{W}/dino8-kernel/{s}'
        o=f'{od}/{os.path.basename(s)}.o'; objs.append(o)
        if tag!='base' and mfile is not None:
            if os.path.abspath(f'{W}/{mfile}') not in DEPS.get(src,set()):
                shutil.copy(f'{M}/base/{os.path.basename(s)}.o',o); continue
        cmds.append(f'{CXX} -c {src} -o {o}')
        if tag=='base':
            r=subprocess.run(f'{CXX} -MM {src}',shell=True,capture_output=True,text=True)
            toks=r.stdout.replace('\\\n',' ').split()[1:]
            DEPS[src]={os.path.abspath(t) for t in toks}
    open(f'{od}/cmds','w').write('\n'.join(cmds))
    r=subprocess.run(f'nice xargs -P4 -d "\\n" -I{{}} sh -c "{{}}" < {od}/cmds',shell=True,capture_output=True,text=True) if cmds else subprocess.CompletedProcess('',0,'','')
    if r.returncode!=0: return None,r.stderr[-1500:]
    r=subprocess.run(f'g++ {" ".join(objs)} -o {od}/t',shell=True,capture_output=True,text=True)
    if r.returncode!=0: return None,r.stderr[-1500:]
    return f'{od}/t',''
def run(binp,test):
    env=dict(os.environ,DINO8_TEST_FILTER=test)
    r=subprocess.run([binp],capture_output=True,text=True,env=env,timeout=120,cwd=M)
    ran=sum(1 for l in r.stdout.splitlines() if l.startswith('ok:'))+sum(1 for l in r.stderr.splitlines() if l.startswith('FAILED:'))
    fails=[l for l in r.stderr.splitlines() if l.startswith('FAILED:')]
    return r.returncode,ran,fails
def main():
    muts=json.load(open(sys.argv[1])); out=sys.argv[2]
    only=None
    if '--only' in sys.argv: only=set(sys.argv[sys.argv.index('--only')+1].split(','))
    res=json.load(open(out)) if os.path.exists(out) else {}
    # baseline
    b,err=build('base')
    if not b: print('BASELINE BUILD FAIL',err); sys.exit(2)
    tests=sorted({t for m in muts for t in m['tests']})
    for t in tests:
        rc,ran,f=run(b,t)
        if rc!=0 or ran==0: print('BASELINE FAIL',t,rc,ran,f[:2]); sys.exit(2)
    print('baseline ok',len(tests),'tests',flush=True)
    for m in muts:
        if only and m['id'] not in only: continue
        if m['id'] in res and res[m['id']].get('old')==m['old'] and res[m['id']].get('new')==m['new']: continue
        path=f'{W}/{m["file"]}'
        src=open(path).read()
        n=src.count(m['old'])
        if n!=1 and not m.get('nth'):
            res[m['id']]={'status':'BAD_OLD','count':n,'old':m['old'],'new':m['new']}; print(m['id'],'BAD_OLD count',n,flush=True); continue
        if m.get('nth'):
            idx=-1
            for _ in range(m['nth']): idx=src.index(m['old'],idx+1)
            new=src[:idx]+m['new']+src[idx+len(m['old']):]
        else: new=src.replace(m['old'],m['new'])
        try:
            open(path,'w').write(new)
            t0=time.time()
            bp,err=build('mut',m['file'])
            if not bp:
                res[m['id']]={'status':'compile_failed','err':err[:300],'old':m['old'],'new':m['new']}; print(m['id'],'compile_failed',flush=True); continue
            kills={}
            for t in m['tests']:
                try: rc,ran,f=run(bp,t)
                except subprocess.TimeoutExpired: rc,ran,f=-9,1,['timeout']
                kills[t]=(rc!=0, f[:1])
            killed=any(v[0] for v in kills.values())
            res[m['id']]={'status':'killed' if killed else 'SURVIVED','row':m['row'],'kills':{k:[v[0],v[1]] for k,v in kills.items()},'old':m['old'],'new':m['new'],'why':m.get('why',''),'sec':round(time.time()-t0,1)}
            print(m['id'],m['row'],res[m['id']]['status'],res[m['id']]['sec'],flush=True)
        finally:
            subprocess.run(['git','-C',W,'checkout','--',m['file']])
        json.dump(res,open(out,'w'),indent=1)
    json.dump(res,open(out,'w'),indent=1)
main()
