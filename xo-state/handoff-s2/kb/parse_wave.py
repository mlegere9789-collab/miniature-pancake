#!/usr/bin/env python3
"""parse_wave.py <workflow task output json> <out prefix>: writes <prefix>_raw_sha.json + <prefix>_squads.txt (tips pinned, reviewer rejects flagged review_reject) and prints a summary."""
import json,re,subprocess,sys
d=json.load(open(sys.argv[1])); pre=sys.argv[2]
out=d['result'] if isinstance(d,dict) else d
R='/home/user/miniature-pancake'
subprocess.run(['git','-C',R,'fetch','-q','origin'])
res=[];sq=[]
for L in out:
    v=L.get('verdict2') or L.get('verdict1') or L.get('verdict'); f=L.get('fixed') or L['author']
    rows=f['rows_delivered']
    prefix=re.sub(r'\d{4}$','',rows[0]) if rows else ''
    rej=set()
    for x in (v['rows_reject'] if v else rows):
        m=re.search(r'(D8-[A-Z0-9]+-[A-Z0-9]+-\d{4})',x)
        if m: rej.add(m.group(1))
        else:
            m=re.match(r'\s*(\d{4})',x)
            if m: rej.add(prefix+m.group(1))
    full=subprocess.run(['git','-C',R,'rev-parse','origin/'+f['branch']],capture_output=True,text=True).stdout.strip()
    ready=[dict(id=i,tests=[],**({'review_reject':True} if i in rej else {})) for i in rows]
    res.append(dict(squad=full,branch=f['branch'],tip=full[:8],pushed=True,rows_ready=ready,rows_skipped=[],notes='')); sq.append(full)
    rep=(L['author'] or {}).get('report','')
    m=re.search(r'STEP 1[^\n]{0,400}',rep)
    print(L['lane'],f['branch'],full[:8],'claimed',len(rows),'pass',len(rows)-len(rej&set(rows)),'reject',len(rej&set(rows)),'stopped',L.get('stopped'))
    if v: print('   ',v['overall'][:160].replace('\n',' '))
    if m: print('    ',m.group(0)[:330].replace('\n',' '))
json.dump(res,open(pre+'_raw_sha.json','w')); open(pre+'_squads.txt','w').write(','.join(sq))
