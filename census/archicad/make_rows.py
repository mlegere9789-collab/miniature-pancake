#!/usr/bin/env python3
"""Turns census/archicad/gaps.jsonl into Parity Register rows (parity/register/archicad/CENSUS.jsonl).

Items whose note says "uncertain" are excluded (they need Observer confirmation first).
Run from the repository root after census.py.
"""
import json, os, re

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
GAPS = os.path.join(ROOT, 'census', 'archicad', 'gaps.jsonl')
OUT = os.path.join(ROOT, 'parity', 'register', 'archicad', 'CENSUS.jsonl')
NOTE = ('CENSUS: recalled from memory, not from vendor text; needs Observer enumeration')
DOC = 'recalled from memory; census agent, needs Observer confirmation'


def factory(cat, kind):
    c = cat.lower()
    top = c.split('>')[0].strip()
    if top.startswith('gdl') or top in ('json api', 'add-on api', 'python api', 'ai', 'param-o', 'archicad library', 'library part subtypes', 'library', 'library part maker', 'gdl object editor'):
        return 'scripting-api-ai'
    if top in ('ifc translator', 'ifc scheme setup', 'interoperability', 'dwg translator setup', 'bimx', 'hotlink manager', 'issue handling'):
        return 'interop-migration'
    if top in ('teamwork', 'bimcloud', 'collaboration'):
        return 'collab-cloud'
    if top in ('mep', 'structure'):
        return 'bim-struct-mep'
    if top == 'analysis':
        return 'analysis-site'
    if top in ('view', 'photorendering', 'camera tool', 'sun tool', 'fly through', 'model view options', 'on-screen view options', 'trace and reference', 'floor plan display', 'graphic overrides'):
        return 'render-anim'
    if top in ('document', 'print', 'publisher', 'navigator layout book', 'layout settings', 'drawing settings', 'drawing tool', 'dimension tool', 'text tool', 'label tool', 'change tool', 'section tool', 'detail tool', 'story settings', 'tool settings'):
        return 'drafting-docs'
    if top in ('arc tool', 'polyline tool', 'spline tool', 'fill tool', 'fill types', 'hotspot tool', 'pet palette', 'line types', 'grid element tool', 'pens and colors'):
        return 'cad-2d'
    if top in ('edit', 'quick options bar', 'snap points', 'snap guides', 'tracker', 'work environment', 'window', 'help', 'find and select', 'favorites palette', 'selections palette', 'grid options', 'toolbox', 'file', 'options'):
        return 'ux-access-i18n'
    return 'bim-arch'


SUP = {
    'command': "Match the command's result exactly and make it undoable, scriptable and findable so it behaves the same from menu, shortcut and API.",
    'tool': "Match the tool's input methods and settings while keeping live preview, consistent snapping and fewer modal dialogs.",
    'setting': "Offer the same setting with a clear default, live preview and a per-project or per-element override instead of a buried dialog page.",
    'feature': "Match the feature's behaviour and keep its data editable and scriptable so changes never force rebuilding or re-entering content.",
    'modifier': "Support the same input variant inside one unified tool so users do not switch tools just to change the geometry method.",
    'component': "Model the component as a parametric part with editable attributes and clean connections to its host element.",
    'editor': "Provide the editor with live preview, undo and import/export so definitions can be shared between projects.",
}


def superiority(cat, kind):
    top = cat.lower().split('>')[0].strip()
    if top.startswith('gdl'):
        return "Match the scripting keyword's semantics with exact analytic geometry and clearer error messages than the legacy interpreter gives."
    if top in ('json api', 'python api', 'add-on api', 'ai'):
        return "Expose the same operation through Dino 8's scripting API with typed arguments, batch-safe transactions and no dependence on a running GUI."
    return SUP[kind]


NOUN_STARTS = {'Accounts', 'Brightness', 'Components', 'Conditions', 'Coons', 'Fields', 'Folders', 'Frames', 'Functions', 'Hotlinks', 'Lens', 'Mass', 'Miscellaneous', 'Profiles', 'Settings', 'Thickness', 'Windows', 'Posts', 'Pairs'}


def lower_first(s):
    return s if (len(s) > 1 and s[1].isupper()) else s[:1].lower() + s[1:]


def main():
    gaps = [json.loads(l) for l in open(GAPS, encoding='utf-8') if l.strip()]
    gaps = [g for g in gaps if 'uncertain' not in g['note']]
    rows = []
    for i, g in enumerate(gaps, 1):
        nnnn = '%04d' % i
        rid = 'D8-ARCHICAD-CENSUS-' + nnnn
        note = g['note'].rstrip('.')
        rows.append({
            'id': rid,
            'program': ['archicad'],
            'statement': 'Dino 8 provides %s (%s) that %s.' % (g['name'], g['category'], lower_first(note)) if re.match(r'^[A-Z][a-z]+s\b', note) and note.split()[0] not in NOUN_STARTS else 'Dino 8 provides %s under %s: %s.' % (g['name'], g['category'], lower_first(note)),
            'source': {'kind': g['kind'], 'ref': g['name'], 'doc': DOC},
            'tier_now': 'None',
            'target': 'Strong',
            'superiority': superiority(g['category'], g['kind']),
            'acceptance': [{
                'test_id': 'T-' + rid,
                'corpus': 'corpus/census/archicad/%s: fixture exercising "%s" to be authored after Observer enumeration' % (nnnn, g['name']),
                'tolerance': {'class': 'BEHAVIOURAL', 'metric': 'observable result matches the Observer-confirmed behaviour', 'threshold': 'pass/fail against the confirmed description'},
            }],
            'budget_ref': None,
            'factory': factory(g['category'], g['kind']),
            'domain': 'CENSUS',
            'alias_of': None,
            'status': 'open',
            'evidence': None,
            'notes': NOTE,
        })
    with open(OUT, 'w', encoding='utf-8') as fh:
        for r in rows:
            fh.write(json.dumps(r, ensure_ascii=False) + '\n')
    print(len(rows), 'rows ->', OUT)


if __name__ == '__main__':
    main()
