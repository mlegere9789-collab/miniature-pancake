import json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from census_tools import *
items = load_recall_src()
seen = {}
out = []
for it in items:
    k = norm(it['name'])
    if k in seen:
        print('DUP', it['name']); continue
    seen[k] = 1
    note = it['note']
    if it['uncertain'] and 'uncertain' not in note.lower():
        note = 'uncertain: ' + note
    out.append(dict(name=it['name'], category=it['category'], kind=it['kind'], note=note))
with open(os.path.join(ROOT, 'recall.jsonl'), 'w') as fh:
    for o in out:
        fh.write(json.dumps(o, ensure_ascii=False) + '\n')
print(len(out), 'written')
