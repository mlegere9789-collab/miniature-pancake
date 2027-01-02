import json,glob,os,re,sys,collections
ROOT=sys.argv[1]
PROG='grasshopper'
SKIP={'PAIN','REQ','UX','CENSUS'}
def norm(s): return re.sub(r'[\s_\-]+','',s.lower())
def fuzzy(s):
    s=s.lower().replace('²','2').replace('colour','color').replace(' | ',' x ').replace('|',' x ')
    s=re.sub(r"weaverbird's",'weaverbird',s)
    toks=re.findall(r'[a-z0-9]+',s)
    toks=[t[:-1] if len(t)>3 and t.endswith('s') and not t.endswith('ss') else t for t in toks]
    return ''.join(sorted(toks))
def fz_plain(s): return re.sub(r'[^a-z0-9]','',s.lower().replace('²','2').replace('colour','color').replace('|','x'))
A_exact=set(); A_fuzzy=set(); A_plain=set(); stmts=[]
rowsA=[]
for f in sorted(glob.glob(f'{ROOT}/parity/register/{PROG}/*.jsonl')):
    d=os.path.basename(f)[:-6]
    if d in SKIP: continue
    for l in open(f):
        if not l.strip(): continue
        r=json.loads(l); ref=r['source']['ref']
        names={ref}
        names|={p.strip() for p in re.split(r',\s*|\s*;\s*',ref) if p.strip()}
        head=re.split(r' \(',r['statement'],1)[0]
        names.add(head); names|={p.strip() for p in head.split(', ') if p.strip()}
        for n in names:
            A_exact.add(norm(n)); A_fuzzy.add(fuzzy(n)); A_plain.add(fz_plain(n))
        stmts.append((r['id'],ref,r['statement'].lower()))
        rowsA.append(r)
n1=len({norm(r['source']['ref']) for r in rowsA})
aliasfile=os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))),'aliases.json')
ALIAS=json.load(open(aliasfile)) if os.path.exists(aliasfile) else {}
B=[json.loads(l) for l in open(f'{ROOT}/census/grasshopper/recall.jsonl')]
seen={}; 
for b in B:
    k=norm(b['name'])
    if k in seen: continue
    seen[k]=b
certain={k:b for k,b in seen.items() if 'uncertain' not in b['note'].lower()}
n2=len(certain)
matched={};gaps=[];weak=[]
for k,b in certain.items():
    nm=b['name']
    tier=None
    if k in A_exact: tier='exact'
    elif fuzzy(nm) in A_fuzzy: tier='fuzzy'
    elif fz_plain(nm) in A_plain: tier='fuzzy'
    elif nm in ALIAS: tier='alias'
    if tier: matched[k]=(b,tier)
    else:
        gaps.append(b)
        if len(k)>=7:
            pat=r'\b'+re.escape(nm.lower())+r'\b'
            hits=[i for i,ref,s in stmts if re.search(pat,s)]
            if hits: weak.append((nm,hits[:3]))
m=len(matched)
print('n1',n1,'n2',n2,'m',m,'gaps',len(gaps),'uncertain excluded',len(seen)-n2)
print(collections.Counter(t for _,t in matched.values()))
json.dump({'gaps':gaps,'weak':weak,'matched':{k:v[1] for k,v in matched.items()},'n1':n1,'n2':n2,'m':m},open(sys.argv[2],'w'),ensure_ascii=False)
