import json,re,sys,os
ROOT=sys.argv[1]
cmp=json.load(open(sys.argv[2]))
gaps=cmp['gaps']
# order: keep recall order
with open(f'{ROOT}/census/grasshopper/gaps.jsonl','w',encoding='utf-8') as fh:
    for g in gaps: fh.write(json.dumps(g,ensure_ascii=False)+'\n')
def factory(g):
    c=g['category']; n=g['name']
    if c.startswith('Plugin Kangaroo2') or c.startswith('Plugin Wasp') or c.startswith('Plugin Solvers') and 'Fologram' not in n and 'Firefly' not in n: return 'simulation'
    if c.startswith('Plugin Karamba3D'): return 'bim-struct-mep'
    if c.startswith('Plugin Ladybug') or c.startswith('Plugin Honeybee'): return 'analysis-site'
    if c.startswith('Plugin Weaverbird'): return 'mesh-subd-sculpt'
    if c.startswith('Plugin Anemone'): return 'flow'
    if c.startswith('Plugin LunchBox'): return 'kernel-geometry' if 'Excel' not in n else 'interop-migration'
    if c.startswith('Plugin Solvers'): return 'interop-migration'
    if c.startswith('Core > Hops') or c.startswith('Core > Scripting'): return 'scripting-api-ai'
    if c.startswith(('Menu','Preferences','Canvas','Special')): return 'ux-access-i18n'
    if c.startswith('Mesh') or c.startswith('Surface > SubD'): return 'mesh-subd-sculpt'
    return 'flow'
def plugin(c):
    m=re.match(r'Plugin (\S+)',c); return m.group(1) if m else None
def superiority(g):
    c=g['category']; n=g['name']; p=plugin(c)
    if p=='Kangaroo2': return 'Dino 8 should provide this goal inside a native physics solver that matches Kangaroo2 results and adds a convergence report and live undoable editing, fixing the stalls and manual stepping users report.'
    if p=='Karamba3D': return 'Dino 8 should provide this as a native structural node matching Karamba3D results while carrying units and element data as typed tables, fixing the separate licence and version lock-in users report.'
    if p in ('Ladybug','Honeybee'): return 'Dino 8 should provide this environmental-analysis node natively, matching Ladybug Tools results without an external Python install and showing progress, fixing the slow and fragile simulation chains users report.'
    if p=='Wasp': return 'Dino 8 should provide this aggregation node natively, matching Wasp behaviour with a visible rule graph and fast collision tests, fixing the slow growth on large parts users report.'
    if p=='LunchBox': return 'Dino 8 should provide this paneling or data node natively, matching LunchBox output while staying fast on large surfaces and keeping the data tree intact.'
    if p=='Weaverbird': return 'Dino 8 should provide this mesh operation natively, matching Weaverbird results and keeping it maintained across Rhino versions, fixing the abandoned-plug-in breakage users report.'
    if p=='Anemone': return 'Dino 8 should provide this loop node natively with early exit and per-iteration data views, fixing the opaque and slow looping users report with the add-on.'
    if p=='Solvers':
        return 'Dino 8 should provide this as a native node that matches the plug-in behaviour and runs without a separate install, fixing the version breakage users report with the add-on.'
    if c.startswith('Menu') or c.startswith('Preferences'): return 'Dino 8 should offer the same command or setting with matching behaviour, searchable from the command palette and undoable, fixing the hidden menus and lost settings users report.'
    if c.startswith(('Canvas','Special')): return 'Dino 8 should offer the same canvas behaviour with matching results, discoverable in place and undoable, fixing the friction on large graphs that users report.'
    if c.startswith('Core > Hops') or c.startswith('Core > Scripting'): return 'Dino 8 should offer the same scripting or remote-call feature with typed inputs and clear errors, fixing the slow and opaque remote calls users report.'
    if c.startswith('Core > Galapagos'): return 'Dino 8 should offer the same solver control with matching results, plus a visible run history and the ability to restart from any generation.'
    return 'Dino 8 should return the same result as the Grasshopper component, with clear failure messages and parallel evaluation instead of silent nulls and slow serial solves.'
def threshold(g):
    n=g['name']
    return f'Observer-confirmed reference cases for {n} give the same results as the baseline in structure and within model tolerance.'
rows=[]
for i,g in enumerate(gaps,1):
    num='%04d'%i
    rid=f'D8-GH-CENSUS-{num}'
    kw={'component':'component','command':'command','setting':'setting','feature':'feature','modifier':'modifier'}.get(g['kind'],g['kind'])
    note=g['note']
    stmt=f"Dino 8 provides {g['name']} ({g['category']}): {note}."
    p=plugin(g['category'])
    nt='CENSUS: recalled from memory, not from vendor text; needs Observer enumeration. category='+g['category']+'; kind='+g['kind']+'.'
    rows.append({"id":rid,"program":["grasshopper"],"statement":stmt,
      "source":{"kind":g['kind'],"ref":g['name'],"doc":"recalled from memory; census agent, needs Observer confirmation"},
      "tier_now":"None","target":"Strong","superiority":superiority(g),
      "acceptance":[{"test_id":f"T-GH-CENSUS-{num}","corpus":f"census/grasshopper/gaps.jsonl line {i}","tolerance":{"class":"BEHAVIOURAL","threshold":threshold(g)}}],
      "budget_ref":None,"factory":factory(g),"domain":"CENSUS","alias_of":None,"status":"open","evidence":None,"notes":nt})
with open(f'{ROOT}/parity/register/grasshopper/CENSUS.jsonl','w',encoding='utf-8') as fh:
    for r in rows: fh.write(json.dumps(r,ensure_ascii=False)+'\n')
print(len(rows))
