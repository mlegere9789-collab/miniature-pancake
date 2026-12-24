#!/usr/bin/env python3
"""Inventory A: names already present in the Parity Register for Blender.

Loads parity/register/blender/*.jsonl except the voice-of-customer domains
(PAIN, REQ, UX) and returns, per distinct entity, its normalised id plus alias
keys (ref tail and quoted labels from the statement).
"""
import glob, json, os, re

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
SKIP = {'PAIN', 'REQ', 'UX', 'CENSUS'}  # CENSUS rows are derived from the recall itself


def norm(s):
    return re.sub(r'[\s_\-]+', '', s.lower())


def tokens(s):
    s = re.sub(r'([a-z0-9])([A-Z])', r'\1 \2', s)
    out = []
    for t in re.split(r'[^A-Za-z0-9]+', s):
        t = t.lower()
        if not t:
            continue
        if len(t) > 3 and t.endswith('s') and not t.endswith('ss'):
            t = t[:-1]
        out.append(t)
    return frozenset(out)


def load_rows():
    rows = []
    for f in sorted(glob.glob(os.path.join(ROOT, 'parity/register/blender/*.jsonl'))):
        for line in open(f, encoding='utf-8'):
            line = line.strip()
            if not line:
                continue
            r = json.loads(line)
            if r.get('domain') in SKIP:
                continue
            rows.append(r)
    return rows


def entity_id(r):
    ref = r['source']['ref']
    kind = r['source']['kind']
    if kind == 'node' and '/' in ref:
        tree, name = ref.split('/', 1)
        return ('node', tree, norm(name))
    return (kind, norm(ref))


def build():
    ents = {}
    for r in load_rows():
        eid = entity_id(r)
        e = ents.setdefault(eid, {'ref': r['source']['ref'], 'kind': r['source']['kind'],
                                  'domain': r['domain'], 'aliases': set(), 'ids': []})
        e['ids'].append(r['id'])
        ref = r['source']['ref']
        tail = re.split(r'[./]', ref)[-1]
        e['aliases'].add(norm(tail))
        for q in re.findall(r'"([^"]+)"', r['statement']):
            e['aliases'].add(norm(q))
    return ents


if __name__ == '__main__':
    ents = build()
    print('n1 (distinct normalised refs, excluding PAIN/REQ/UX):', len(ents))
