#!/usr/bin/env python3
"""wave_rows.py <workflow output> <prefix>: parse_wave, then rebuild rows_ready from each branch's gate map; reject ids taken from final verdict (ids only)."""
import json,subprocess,sys,re
R='/home/user/miniature-pancake'; src,pre=sys.argv[1],sys.argv[2]
subprocess.run(['python3','/tmp/claude-0/s/776610869302/scratchpad/kb/parse_wave.py',src,pre],check=False,stdout=subprocess.DEVNULL)
res=json.load(open(src)); res=res['result'] if isinstance(res,dict) else res
d=json.load(open(pre+'_raw_sha.json'))
byb={}; tips={}
for l in res:
    f=l.get('fixed') or l.get('author') or {}
    v=l.get('verdict2') or l.get('verdict1') or {}
    tips[f.get('branch')]=f.get('tip')
    byb[f.get('branch') or (l.get('author') or {}).get('branch')]=(set(re.findall(r'D8-[A-Z0-9]+-[A-Z0-9]+-\d+',' '.join(v.get('rows_reject',[])))),l.get('stopped'))
for x in d:
    if tips.get(x['branch']): x['squad']=tips[x['branch']]
    nm=x['branch'].replace('w0-p2-','')
    try: t=subprocess.check_output(['git','-C',R,'show',f"{x['squad']}:parity/qc/w0_p2_{nm}_mutants.jsonl"],text=True,stderr=subprocess.DEVNULL)
    except Exception: print(nm,'NO GATE MAP'); continue
    ids=[(lambda j:j.get('row') or j.get('id'))(json.loads(l)) for l in t.splitlines() if l.strip()]
    rej=byb.get(x['branch'],(set(),None))[0]
    x['rows_ready']=[dict({'id':i,'tests':[]},**({'review_reject':True} if i in rej else {})) for i in ids]
    print(nm,len(ids),'reject',sorted(rej),'stopped',byb.get(x['branch'],(0,None))[1])
json.dump(d,open(pre+'_raw_sha.json','w'),indent=1)
