#!/usr/bin/env python3
"""Write gaps.jsonl, ESTIMATE.json and parity/register/blender/CENSUS.jsonl."""
import json, os, re, sys, collections
sys.path.insert(0, os.path.dirname(__file__))
from inventory_a import build, norm, tokens
import compare

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..'))
REG = os.path.join(ROOT, 'parity/register/blender/CENSUS.jsonl')

MESHY = {'mesh', 'sculpt', 'paint', 'brush', 'uv', 'curves', 'sculpt_curves', 'pointcloud', 'lattice', 'mball',
         'paintcurve', 'palette'}
GEOM = {'curve', 'surface', 'font'}
RENDER = {'action', 'anim', 'armature', 'gpencil', 'graph', 'nla', 'marker', 'pose', 'poselib', 'sequencer', 'mask',
          'clip', 'image', 'render', 'scene', 'cycles', 'grease_pencil', 'sound', 'material', 'world', 'camera',
          'texture', 'constraint'}
UX = {'asset', 'buttons', 'ui', 'info', 'screen', 'view2d', 'gizmogroup', 'outliner', 'workspace', 'spreadsheet',
      'ed', 'collection', 'preferences', 'file', 'view3d'}
SCRIPT = {'console', 'script', 'text'}
SIM = {'rigidbody', 'fluid', 'particle', 'boid', 'dpaint', 'cloth', 'ptcache', 'softbody'}
INTEROP = {'extensions', 'cachefile', 'import_scene', 'export_scene', 'import_mesh', 'export_mesh', 'import_anim',
           'export_anim', 'import_curve', 'export_curve'}


def factory(b):
    kind, cat = b['kind'], b['category']
    if kind == 'operator':
        mod = b['name'].split('.')[2]
        if mod in MESHY: return 'mesh-subd-sculpt'
        if mod in GEOM: return 'kernel-geometry'
        if mod in RENDER: return 'render-anim'
        if mod in SCRIPT: return 'scripting-api-ai'
        if mod in SIM: return 'simulation'
        if mod in INTEROP: return 'interop-migration'
        if mod == 'wm':
            t = b['name'].split('.')[3]
            if re.search(r'(export|import|append|link|lib_|collada|alembic|usd|obj|ply|stl|app_template|theme_install)', t):
                return 'interop-migration'
            return 'ux-access-i18n'
        if mod in ('node', 'geometry'): return 'flow'
        if mod in UX: return 'ux-access-i18n'
        if mod == 'object': return 'direct-modeling'
        if mod == 'transform': return 'direct-modeling'
        return 'ux-access-i18n'
    if kind == 'node':
        return 'flow' if cat.startswith('geometry_nodes') else 'render-anim'
    if kind == 'modifier':
        return 'render-anim' if ('Grease' in cat or 'shader_effects' in cat) else 'mesh-subd-sculpt'
    if kind == 'constraint': return 'render-anim'
    if kind == 'editor': return 'ux-access-i18n'
    if kind == 'component': return 'scripting-api-ai'
    if kind == 'tool':
        return 'direct-modeling' if cat.startswith('toolbar/Object') or 'Edit Mesh' in cat else 'mesh-subd-sculpt'
    c = cat.lower()
    if c.startswith('physics'): return 'simulation'
    if any(x in c for x in ('preferences/system',)): return 'performance'
    if any(x in c for x in ('preferences', 'interaction modes', 'overlays', 'viewport shading', 'spreadsheet')):
        return 'ux-access-i18n'
    if 'snapping' in c: return 'direct-modeling'
    if 'mesh modeling' in c or 'geometry and data' in c: return 'mesh-subd-sculpt'
    if 'add-ons' in c or 'file formats' in c: return 'interop-migration'
    return 'render-anim'


KIND_PHRASE = {'operator': 'operator', 'node': 'node', 'modifier': 'modifier', 'constraint': 'constraint',
               'editor': 'editor', 'component': 'data-API type', 'tool': 'tool', 'feature': 'feature',
               'setting': 'setting'}
SUP = {
    'operator': 'Match the result of the Blender operator on the same input, then add exact-kernel precision, one undo step per call and a clear message when the input is invalid.',
    'node': 'Match the node outputs for the same inputs and keep the node and its settings intact on save and reload, then add typed unit-aware sockets and per-node timing that Blender lacks.',
    'modifier': 'Match the modifier result for the same settings, keep it non-destructive and re-evaluable in any stack order, and make its parameters scriptable and animatable.',
    'constraint': 'Match the constraint result for the same settings and add a visible, explainable evaluation order so stacked constraints stay predictable.',
    'editor': 'Provide an editor with the same job and layout options, and make its layout, tabs and settings saved with the workspace and reachable from search.',
    'component': 'Expose the same data structure and fields through a stable, typed scripting interface with versioned migration, so scripts survive version changes.',
    'tool': 'Match the behaviour of the tool on the same input and add numeric entry, snapping and a live preview that Blender tools only partly offer.',
    'feature': 'Match the capability and its options, and make it discoverable in the interface without an add-on and stable across file versions.',
    'setting': 'Offer the setting with the same range and meaning, store it with the document, and expose it to undo, presets and scripts.',
}
THRESH = {
    'operator': 'A scripted case runs the operator on a reference input and the result matches the recorded Blender result; the Observer supplies the reference once the item is confirmed.',
    'node': 'A reference graph evaluates the node on fixed inputs and the outputs match the recorded Blender values; the Observer supplies the graph once the item is confirmed.',
    'modifier': 'A reference object with the modifier at fixed settings evaluates to the recorded Blender result; the Observer supplies the case once the item is confirmed.',
    'constraint': 'A reference rig with the constraint at fixed settings evaluates to the recorded Blender transform; the Observer supplies the case once the item is confirmed.',
    'editor': 'The editor opens, shows the expected regions and keeps its layout after save and reload; the Observer supplies the checklist once the item is confirmed.',
    'component': 'A script reads and writes the documented fields of the type and the values survive save and reload; the Observer supplies the field list once the item is confirmed.',
    'tool': 'A scripted gesture sequence with the tool on a reference scene gives the recorded Blender result; the Observer supplies the sequence once the item is confirmed.',
    'feature': 'A scripted scenario that uses the feature reaches the recorded Blender outcome; the Observer supplies the scenario once the item is confirmed.',
    'setting': 'Changing the setting on a reference scene gives the recorded Blender behaviour and the value persists after save and reload; the Observer supplies the scene once the item is confirmed.',
}


def display(b):
    n = b['name']
    if b['kind'] == 'operator':
        return n.split('.', 3)[3].replace('_', ' ').title()
    return n.replace('bpy.types.', '')


def dedupe_gaps(gaps):
    seen, out = set(), []
    for b, _ in gaps:
        k = (b['kind'] if b['kind'] in ('operator', 'node', 'modifier', 'constraint', 'editor') else 'misc',
             b['category'].split('/')[0] if b['kind'] == 'node' else '', tokens(b['name'].replace('bpy.types.', '').replace('bpy.ops.', '')))
        if k in seen:
            continue
        seen.add(k); out.append(b)
    return out


def main():
    ents, matched, gaps, unc = compare.main()
    gl = dedupe_gaps(gaps)
    with open(os.path.join(HERE, 'gaps.jsonl'), 'w', encoding='utf-8') as fh:
        for b in gl:
            fh.write(json.dumps(b, ensure_ascii=False) + '\n')
    # ---------- estimate
    n1 = len(ents)
    n2 = len(matched) + len(gaps)
    m = len(matched)
    N = n1 * n2 / m
    union = n1 + n2 - m
    unseen = N - union
    kindsA = collections.Counter(e['kind'] for e in ents.values())
    strata = []
    def stratum(name, a, bset):
        nb = len(bset); mm = len([1 for b, h in matched if b in bset]) if False else None
    bykind = collections.Counter(); mkind = collections.Counter()
    for b, h in matched: bykind[b['kind']] += 1; mkind[b['kind']] += 1
    for b, h in gaps: bykind[b['kind']] += 1
    cov = []
    for name, akinds, bkinds in (('operators', ['operator'], ['operator']), ('nodes', ['node'], ['node']),
                                 ('modifiers_constraints_editors', ['modifier', 'constraint', 'editor', 'feature'],
                                  ['modifier', 'constraint', 'editor'])):
        a = sum(kindsA[k] for k in akinds)
        nb = sum(bykind[k] for k in bkinds)
        mm = sum(mkind[k] for k in bkinds)
        Ns = a * nb / mm if mm else None
        cov.append({'stratum': name, 'n1': a, 'n2': nb, 'm': mm, 'N_LP': round(Ns, 1) if Ns else None,
                    'unseen': round(Ns - (a + nb - mm), 1) if Ns else None})
    uncovered = {k: {'n2_recalled': bykind[k], 'in_register': kindsA[k], 'matched': mkind[k]}
                 for k in ('component', 'tool', 'feature', 'setting')}
    est = {
        'program': 'blender', 'method': 'Lincoln-Petersen N = n1*n2/m',
        'n1': n1, 'n2': n2, 'm': m, 'N': round(N, 1), 'union': union,
        'unseen': round(unseen), 'unseen_pct': round(100 * unseen / N, 1),
        'unseen_pct_range': [10, 40],
        'n1_register_distinct_refs_excluding_PAIN_REQ_UX': n1,
        'n2_recalled_distinct_names_excluding_uncertain': n2,
        'uncertain_items_excluded': len(unc),
        'range_reasoning': (
            'Lower end is the pooled estimate. The two lists are positively dependent (both lean on the public '
            'API surface; the object and mesh operator lists were seen in part before recall), which makes m too '
            'large and N too small. The Register holds no rows at all for data-API structs, settings, toolbar tools '
            'and brushes, so for those classes m is about zero, the estimator is undefined and the unseen part is '
            'the share of those classes this recall also missed; the recalled struct list (about 400 names) is well '
            'under the roughly 1,900 classes of the type system, which pushes the upper end up.'),
        'strata_with_register_coverage': cov,
        'classes_without_register_rows': uncovered,
    }
    json.dump(est, open(os.path.join(HERE, 'ESTIMATE.json'), 'w'), indent=2)
    # ---------- register rows
    rows = []
    for i, b in enumerate(gl, 1):
        rid = 'D8-BLENDER-CENSUS-%04d' % i
        disp = display(b)
        kp = KIND_PHRASE[b['kind']]
        stmt = 'Dino 8 provides the %s "%s" (%s) that lets a user do the following: %s.' % (
            kp, disp, b['name'] if b['kind'] in ('operator', 'component') else b['category'], b['note'].rstrip('.'))
        notes = ('CENSUS: recalled from memory, not from vendor text; needs Observer enumeration.')
        if 'legacy' in b['category']:
            notes += ' Legacy Blender 4.x item, superseded in later versions by the newer grease pencil module.'
        rows.append({
            'id': rid, 'program': ['blender'], 'statement': stmt,
            'source': {'kind': b['kind'], 'ref': b['name'],
                       'doc': 'recalled from memory; census agent, needs Observer confirmation'},
            'tier_now': 'None', 'target': 'Strong', 'superiority': SUP[b['kind']],
            'acceptance': [{'test_id': 'T-' + rid, 'corpus': 'census/blender/gaps.jsonl line %d' % i,
                            'tolerance': {'class': 'BEHAVIOURAL', 'threshold': THRESH[b['kind']]}}],
            'budget_ref': None, 'factory': factory(b), 'domain': 'CENSUS', 'alias_of': None,
            'status': 'open', 'evidence': None, 'notes': notes})
    with open(REG, 'w', encoding='utf-8') as fh:
        for r in rows:
            fh.write(json.dumps(r, ensure_ascii=False) + '\n')
    print('gaps.jsonl', len(gl), 'rows', len(rows))
    print(json.dumps(est, indent=1)[:2500])


if __name__ == '__main__':
    main()
