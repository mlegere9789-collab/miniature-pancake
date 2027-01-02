#!/usr/bin/env python3
"""Compare Inventory B (recall.jsonl) with Inventory A (the Register).

Writes nothing by itself; main() returns matched and gap lists. Matching is by
kind: operators with operators, nodes with nodes of the same tree, modifiers
and constraints with their own kind, editors with editors, bpy.types components
with the types the Register names. Exact on normalised names first, then a
conservative fuzzy match (same word set in another order, plural stripped),
then a small synonym table for names the Register spells differently from the
interface (renames between Blender versions).
"""
import json, os, re, sys, collections
sys.path.insert(0, os.path.dirname(__file__))
from inventory_a import build, norm, tokens

HERE = os.path.dirname(__file__)
SYN = {  # recalled spelling -> Register spelling (normalised)
    'vertexweightedit': 'weightvgedit', 'vertexweightmix': 'weightvgmix',
    'vertexweightproximity': 'weightvgproximity', 'multiresolution': 'multires',
    'geometrynodes': 'nodes', 'smoothcorrective': 'correctivesmooth',
    'meshcache': 'cache', 'meshsequencecache': 'cache',
    'gaussianblur': 'blur', 'wavedistortion': 'wavedeformation',
    'limitscale': 'limitsize', 'inversekinematics': 'kinematic',
    'facesetboundaries': 'facegroupboundaries', 'zcombine': 'depthcombine',
    'subdivisionsurface': 'subdivisionsurface', 'meshtovolume': 'meshtovolume',
    'volumetomesh': 'volumetomesh', 'meshdeform': 'meshdeform',
    'gpencilarray': 'array',
}
EDITOR_MAP = {  # interface editor name -> Space class (only the one-to-one ones)
    '3dviewport': 'spaceview3d', 'imageeditor': 'spaceimageeditor',
    'videosequencer': 'spacesequenceeditor', 'movieclipeditor': 'spaceclipeditor',
    'dopesheet': 'spacedopesheeteditor', 'grapheditor': 'spacegrapheditor',
    'nonlinearanimation': 'spacenla', 'texteditor': 'spacetexteditor',
    'pythonconsole': 'spaceconsole', 'info': 'spaceinfo', 'outliner': 'spaceoutliner',
    'propertieseditor': 'spaceproperties', 'filebrowser': 'spacefilebrowser',
    'spreadsheet': 'spacespreadsheet', 'preferences': 'spacepreferences',
}
DROP_TOK = {'modifier', 'constraint'}


def strip_types(n):
    n = n.replace('bpy.types.', '')
    for suf in ('modifier', 'constraint'):
        if n.endswith(suf) and n != suf:
            n = n[:-len(suf)]
    return n


def tok(s):
    return frozenset(t for t in tokens(s) if t not in DROP_TOK) or tokens(s)


def load_b():
    out = []
    for line in open(os.path.join(HERE, 'recall.jsonl'), encoding='utf-8'):
        if line.strip():
            out.append(json.loads(line))
    return out


def main():
    ents = build()
    exact = collections.defaultdict(dict)   # (kindkey) -> {norm: eid}
    fuzzy = collections.defaultdict(dict)   # (kindkey) -> {tokenset: eid}
    for eid, e in ents.items():
        k = e['kind']
        if k == 'node':
            kk = ('node', eid[1])
            names = {eid[2]} | e['aliases']
            toks = [tok(e['ref'].split('/', 1)[1])]
        elif k == 'operator':
            kk = ('operator',)
            names = {norm(e['ref'])}
            toks = [tok(e['ref'].replace('bpy.ops.', ''))]
        else:
            kk = (k,)
            names = {strip_types(a) for a in e['aliases']} | {strip_types(norm(e['ref']))}
            toks = [tok(e['ref'].replace('bpy.types.', ''))] + [tok(a) for a in e['aliases']]
            if k == 'feature' or k == 'modifier':
                kk = ('modifier',) if k == 'modifier' else ('feature',)
        for n in names:
            exact[kk][n] = eid
        for t in toks:
            fuzzy[kk][t] = eid
    matched, gaps, unc = [], [], []
    for b in load_b():
        if 'uncertain' in b['note']:
            unc.append(b); continue
        kind = b['kind']; hit = None
        n = norm(b['name']); sn = strip_types(n)
        if kind == 'operator':
            hit = exact[('operator',)].get(n) or fuzzy[('operator',)].get(tok(b['name'].replace('bpy.ops.', '')))
        elif kind == 'node':
            kk = ('node', b['category'].split('/')[0])
            hit = exact[kk].get(n) or fuzzy[kk].get(tok(b['name'])) or exact[kk].get(SYN.get(n, '\0'))
        elif kind in ('modifier', 'constraint'):
            kks = [(kind,)] + ([('feature',)] if kind == 'modifier' else [])
            for kk in kks:
                hit = (exact[kk].get(sn) or fuzzy[kk].get(tok(b['name']))
                       or exact[kk].get(SYN.get(sn, '\0')))
                if hit: break
        elif kind == 'editor':
            hit = exact[('editor',)].get(EDITOR_MAP.get(n, '\0'))
        elif kind == 'component':
            full = norm(b['name'].replace('bpy.types.', ''))
            for kk in (('modifier',), ('constraint',), ('editor',), ('feature',)):
                hit = hit or exact[kk].get(full) or exact[kk].get(strip_types(full))
        # tool, feature, setting: no Register rows of those kinds exist outside gp effects
        (matched if hit else gaps).append((b, hit))
    return ents, matched, gaps, unc


if __name__ == '__main__':
    ents, matched, gaps, unc = main()
    n1 = len(ents)
    n2 = len(matched) + len(gaps)
    m = len(matched)
    print('n1', n1, 'n2', n2, 'm(B items matched)', m, 'distinct A entities matched', len(set(h for _, h in matched)),
          'gaps', len(gaps), 'uncertain (excluded)', len(unc))
    byk = collections.Counter(); bym = collections.Counter()
    for b, h in matched: bym[b['kind']] += 1
    for b, h in gaps: byk[b['kind']] += 1
    print('matched by kind', dict(bym)); print('gaps by kind', dict(byk))
