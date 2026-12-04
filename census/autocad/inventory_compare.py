import json,glob,re,sys,collections
import os
W=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..')+'/'
def norm(s): return re.sub(r'[\s_\-]+','',s.lower())
SKIP={'PAIN','REQ','UX','CENSUS'}
rows=[]
for f in sorted(glob.glob(W+'parity/register/autocad/*.jsonl')):
    for l in open(f):
        l=l.strip()
        if not l: continue
        r=json.loads(l)
        if r['domain'] in SKIP: continue
        rows.append(r)
# --- Inventory A
A=set()          # normalised names
A_ref=set()
text_blobs=[]
STOP={'command','commands','dialog','palette','tab','panel','system','variable','object','objects','web','express','tool','tools','autolisp','dxf','the','of','and','for','to','in','a','an','about','using','with','reference','overview','express'}
LISPLIKE=re.compile(r'^(vl|vla|vlax|vlr|acad|acet)[-_]|_|^(command-s|read-line|read-char|write-line|write-char|defun-q|vl-)',re.I)
def strip_paren(s): return re.sub(r'\s*\([^)]*\)\s*',' ',s).strip()
for r in rows:
    ref=r['source']['ref']
    A_ref.add(norm(ref)); A.add(norm(ref))
    b=strip_paren(ref)
    if b: A_ref.add(norm(b)); A.add(norm(b))
    for comp in re.split(r',| and | & |/| or ',b):
        comp=comp.strip()
        if comp: A_ref.add(norm(comp)); A.add(norm(comp))
    st=r['statement']+' '+ref
    text_blobs.append(st)
    # alias words in statement: caps tokens, hyphenated lisp-like tokens
    for t in re.findall(r'(?<![A-Za-z0-9_])-?[A-Z][A-Z0-9_]{2,}(?![a-z])',st):
        A.add(norm(t))
    for t in re.findall(r'[A-Za-z][A-Za-z0-9_]*(?:-[A-Za-z0-9_]+)+',st):
        if len(t)>=5 and LISPLIKE.match(t): A.add(norm(t))
    for t in re.findall(r'\(([a-z][\w\-\*]*)',st): A.add(norm(t))
n1=len(A)
big=' \n '.join(text_blobs)
# token sequences
def toks(s):
    out=[]
    for w in re.findall(r"[A-Za-z0-9]+",s.lower()):
        if len(w)>3 and w.endswith('s') and not w.endswith('ss'): w=w[:-1]
        out.append(w)
    return out
blob_toks=[toks(b) for b in text_blobs]
phr=set()
for tk in blob_toks:
    for n in (2,3,4):
        for i in range(len(tk)-n+1):
            phr.add(' '.join(tk[i:i+n]))
refsets=set()
for r in rows:
    ws=frozenset(w for w in toks(strip_paren(r['source']['ref'])) if w not in STOP)
    if ws: refsets.add(ws)
# case-sensitive caps tokens in raw text
raw_caps=set(re.findall(r'(?<![A-Za-z0-9_])-?[A-Z0-9][A-Z0-9_]{2,}(?![a-z])',big))
raw_caps_n={norm(t) for t in raw_caps}
raw_ci_ids=set(norm(t) for t in re.findall(r'[A-Za-z][A-Za-z0-9_]*(?:[-_][A-Za-z0-9_]+)+',big) if LISPLIKE.match(t))
def match(item):
    name=item['name']; n=norm(name)
    if n in A_ref: return 1
    if n in A: return 2
    # t2 code-like tokens in text
    if re.fullmatch(r'-?[A-Z0-9][A-Z0-9_]{2,}',name) and norm(name) in raw_caps_n: return 2
    if re.search(r'[-_]',name) and len(n)>=6 and n in raw_ci_ids: return 2
    # fuzzy tier 3
    words=[w for w in toks(name) if w not in STOP]
    if words and frozenset(words) in refsets: return 3
    tw=toks(name)
    if len(tw)>=2:
        variants=[tw]
        if len(tw)>=3: variants.append(tw[1:])
        if len(tw)>=4: variants.append(tw[2:])
        for v in variants:
            if len(v)>=2 and len(' '.join(v))>=9:
                # test as contiguous phrase of up to 4 words (use first 4 words)
                p=' '.join(v[:4]) if len(v)<=4 else None
                if p and p in phr: return 3
                if len(v)>4:
                    # check any 4-gram windows all present contiguous? require first and last 4-gram
                    if ' '.join(v[:4]) in phr and ' '.join(v[-4:]) in phr: return 3
    return 0

import math
row_tok=[frozenset(w for w in toks(st) if w not in STOP) for st in text_blobs]
df=collections.Counter()
for rt in row_tok:
    for w in rt: df[w]+=1
ref_rows=collections.defaultdict(set)
for i,r in enumerate(rows):
    ref_rows[norm(strip_paren(r['source']['ref']))].add(i)
    for comp in re.split(r',| and | & |/| or ',strip_paren(r['source']['ref'])):
        if comp.strip(): ref_rows[norm(comp)].add(i)
row_full=[frozenset(toks(st+' '+(r.get('notes') or ''))) for st,r in zip(text_blobs,rows)]
def match4(item):
    name=item['name']
    parts=name.split()
    if len(parts)>=2:
        base=norm(parts[0])
        rest=[w for w in toks(' '.join(parts[1:])) if w not in STOP]
        if base in ref_rows and rest:
            for i in ref_rows[base]:
                if all(w in row_full[i] for w in rest): return 4
    cw=[w for w in toks(name) if w not in STOP]
    if len(cw)>=2:
        rare=min(df.get(w,0) for w in cw)
        if rare<=40:
            for i,rt in enumerate(row_tok):
                if all(w in rt for w in cw): return 4
    return 0
rec=[json.loads(l) for l in open(W+'census/autocad/recall.jsonl')]
res=[]
for it in rec:
    t=match(it)
    if t==0: t=match4(it)
    res.append((it,t))
n2=len({norm(i['name']) for i in rec})
cnt=collections.Counter(t for _,t in res)
print('n1',n1,'n2',n2,'tiers',cnt)
m12=cnt[1]+cnt[2]; m123=m12+cnt[3]; m1234=m123+cnt[4]
print('m(tier1-4)',m1234)
print('m(tier1-2)',m12,'m(tier1-3)',m123)
for m in (m12,m123,m1234):
    N=n1*n2/m
    union=n1+n2-m
    print('m',m,'N',round(N),'union',union,'unseen',round(N-union),'pct',round(100*(N-union)/N,1))
gaps=[it for it,t in res if t==0]
byc=collections.Counter(g['category'] for g in gaps)
tot=collections.Counter(it['category'] for it in rec)
for c,k in tot.most_common(): print(f"{c:60s} recalled {k:4d} gaps {byc[c]:4d}")
