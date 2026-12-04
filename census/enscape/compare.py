import json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from census_tools import *
rows = load_register()
A = {}
for r in rows:
    A.setdefault(norm(r['source']['ref']), []).append(r['source']['ref'])
n1 = len(A)
A_tok = {tokset(ref): ref for refs in A.values() for ref in refs}
items = load_recall_src()
byname = {}
for it in items:
    byname.setdefault(norm(it['name']), it)
recall = list(byname.values())
conf = [i for i in recall if not i['uncertain']]
unc = [i for i in recall if i['uncertain']]

def strict(it):
    k = norm(it['name'])
    if k in A: return A[k][0]
    t = tokset(it['name'])
    if t in A_tok: return A_tok[t]
    return None

def classify(it):
    s = strict(it)
    if s: return ('strict', s)
    if it['match']:
        return ('semantic', it['match'])
    return (None, None)

res = []
for it in recall:
    kind, ref = classify(it)
    res.append((it, kind, ref))

def stats(sel):
    n2 = len(sel)
    m_b = sum(1 for it, k, r in res if it in sel and k)
    m_strict = sum(1 for it, k, r in res if it in sel and k == 'strict')
    refs = {r for it, k, r in res if it in sel and k}
    m_a = len(refs)
    return n2, m_b, m_strict, m_a

out = {}
for label, sel in (('confident', conf), ('all', recall)):
    n2, m_b, m_s, m_a = stats(sel)
    out[label] = dict(n2=n2, m_b=m_b, m_strict=m_s, m_a=m_a)
    print(label, out[label])
print('n1', n1, 'confident', len(conf), 'uncertain', len(unc))

# gaps
gaps = [(it, k, r) for it, k, r in res if not k]
print('gaps total', len(gaps), 'confident gaps', sum(1 for it, k, r in gaps if not it['uncertain']))
with open(os.path.join(ROOT, 'gaps.jsonl'), 'w') as fh:
    for it, k, r in gaps:
        d = dict(name=it['name'], category=it['category'], kind=it['kind'], note=it['note'] if not it['uncertain'] or 'uncertain' in it['note'].lower() else 'uncertain: ' + it['note'])
        if it['uncertain']:
            d['uncertain'] = True
            if not d['note'].lower().startswith('uncertain'):
                d['note'] = 'uncertain: ' + d['note']
        fh.write(json.dumps(d, ensure_ascii=False) + '\n')
with open(os.path.join(ROOT, 'matches.jsonl'), 'w') as fh:
    for it, k, r in res:
        fh.write(json.dumps(dict(name=it['name'], uncertain=it['uncertain'], match_kind=k, register_ref=r), ensure_ascii=False) + '\n')
json.dump(out | {'n1': n1}, open(os.path.join(ROOT, '_stats.json'), 'w'))
