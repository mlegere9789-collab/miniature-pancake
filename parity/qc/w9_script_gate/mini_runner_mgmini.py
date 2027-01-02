#!/usr/bin/env python3
"""mgmini.py: the XO's mutgate operators (kb/mutgate.py file_candidates + sample_mutants, imported unchanged) on the small test runner in
/tmp/.../mini9 instead of the full kernel test binary.  A mutant = one line of Lisp.cpp inside the given line ranges, compiled with -O0, linked with
the other test objects, run for the row's test only.  usage: mgmini.py <label> <test names,comma> <ranges A-B,C-D> <max> <seed> <jobs>"""
import sys, os, re, json, subprocess, time, importlib.util, concurrent.futures as cf, shutil
S='/tmp/claude-0/s/182825443961/scratchpad'
M=S+'/mini9'; W=S+'/w/sq9-script'
spec=importlib.util.spec_from_file_location('mutgate',S+'/kb/mutgate.py'); mg=importlib.util.module_from_spec(spec); spec.loader.exec_module(mg)
label,tests,ranges,mx,seed,jobs=sys.argv[1],sys.argv[2].split(','),sys.argv[3],int(sys.argv[4]),int(sys.argv[5]),int(sys.argv[6])
src_path=W+'/dino8-app/src/script/Lisp.cpp'
text=open(src_path).read()
lines_exec=set()
if ranges.startswith('cov'):
    out=subprocess.run(['flock',M+'/cov.lock','python3',M+'/cov.py',','.join(tests)],capture_output=True,text=True).stdout
    for t,ls_ in json.loads(out).items(): lines_exec.update(ls_)
    if ':' in ranges:
        keep=set()
        for rg in ranges.split(':')[1].split(','):
            a,b=rg.split('-'); keep.update(range(int(a),int(b)+1))
        lines_exec&=keep
else:
  for rg in ranges.split(','):
    a,b=rg.split('-'); lines_exec.update(range(int(a),int(b)+1))
cands,lines=mg.file_candidates(text,lines_exec)
# function names per line are unknown here: group by 10-line blocks so the sampler spreads over the ranges
line_func={('Lisp.cpp',ln):'blk%d'%(ln//12) for ln in cands}
order=mg.sample_mutants({'Lisp.cpp':cands},line_func,2,seed)
print(label,'candidates',sum(len(v) for v in cands.values()),'lines',len(cands),flush=True)
objs=[f for f in os.listdir(M) if f.endswith('.o') and f!='Lisp.o']
FL=['-O0','-std=gnu++17','-DDINO8_TEST_HAS_APP_DRAFTING=1','-I'+W+'/dino8-app/src']
def run_one(args):
    idx,m=args
    d='%s/mg_%s_%d'%(M,label,idx%jobs); os.makedirs(d,exist_ok=True)
    nl=m['new_line']; ls=list(lines); ls[m['line']-1]=nl
    open(d+'/L.cpp','w').write('\n'.join(ls)+('\n' if text.endswith('\n') else ''))
    c=subprocess.run(['nice','-n','2','g++']+FL+['-c',d+'/L.cpp','-o',d+'/L.o'],capture_output=True,text=True)
    if c.returncode: return dict(m,status='compile_failed')
    l=subprocess.run(['g++']+[M+'/'+o for o in objs]+[d+'/L.o','-o',d+'/bin'],capture_output=True,text=True)
    if l.returncode: return dict(m,status='compile_failed')
    killed=False; by=''
    for t in tests:
        try:
            r=subprocess.run([d+'/bin'],capture_output=True,text=True,env=dict(os.environ,DINO8_TEST_FILTER=t),timeout=60,cwd=d)
            if r.returncode!=0:
                killed=True; by=t; fl=re.findall(r'FAILED: ([^\n]*)',r.stderr)[:1]; break
        except subprocess.TimeoutExpired:
            killed=True; by=t+' (timeout)'; break
    return dict(m,status='killed' if killed else 'survived',killed_by=by)
res=[]; tried=0; killed=0; survived=0; cf_n=0; pos=0
t0=time.time()
with cf.ThreadPoolExecutor(jobs) as ex:
    while killed+survived<mx and pos<len(order):
        batch=order[pos:pos+max(jobs,mx-(killed+survived))]; pos+=len(batch)
        for r in ex.map(run_one,list(enumerate(batch,start=pos))):
            if killed+survived>=mx and r['status']!='compile_failed': continue
            res.append(r)
            if r['status']=='killed': killed+=1
            elif r['status']=='survived':
                survived+=1; print('SURVIVOR line %d: %s -> %s'%(r['line'],lines[r['line']-1].strip()[:110],r['new_line'].strip()[:110]),flush=True)
            else: cf_n+=1
print(label,'killed',killed,'survived',survived,'compile_failed',cf_n,'rate %.1f%%'%(100*killed/max(1,killed+survived)),'secs',int(time.time()-t0),flush=True)
json.dump({'label':label,'tests':tests,'ranges':ranges,'seed':seed,'killed':killed,'survived':survived,'compile_failed':cf_n,
           'survivors':[{k:v for k,v in r.items() if k in('line','new_line','operator','desc')}|{'original':lines[r['line']-1].strip()} for r in res if r['status']=='survived'],
           'kills':[{'line':r['line'],'operator':r['operator'],'killed_by':r['killed_by']} for r in res if r['status']=='killed']},
          open(M+'/mg_%s.json'%label,'w'),indent=1)
