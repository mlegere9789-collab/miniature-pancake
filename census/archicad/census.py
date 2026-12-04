#!/usr/bin/env python3
"""Capture-recapture census helper for Archicad.

Inventory A: normalised names from parity/register/archicad/*.jsonl (domains PAIN, REQ, UX
excluded). Inventory B: census/archicad/recall.jsonl. Writes gaps.jsonl and ESTIMATE.json.
Run from the repository root:  python3 census/archicad/census.py
"""
import glob, json, os, re, sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
REG = os.path.join(ROOT, 'parity', 'register', 'archicad')
OUT = os.path.join(ROOT, 'census', 'archicad')
EXCLUDED = {'PAIN', 'REQ', 'UX'}
STOP = {'a', 'an', 'the', 'of', 'for', 'with', 'and'}


def norm(s):
    return re.sub(r'[\s_\-]+', '', s.lower())


def stem(w):
    if len(w) > 3 and w.endswith('ies'):
        return w[:-3] + 'y'
    if len(w) > 3 and w.endswith('ses'):
        return w[:-2]
    if len(w) > 3 and w.endswith('s') and not w.endswith('ss'):
        return w[:-1]
    return w


def tokens(s):
    ws = re.findall(r'[a-z0-9]+', s.lower())
    return frozenset(stem(w) for w in ws if w not in STOP)


def segments(ref):
    parts = re.split(r'\s*(?:>|;|:|\(|\)|,|/)\s*', ref)
    return [p for p in parts if p.strip()]


def load_register():
    rows = []
    for f in sorted(glob.glob(os.path.join(REG, '*.jsonl'))):
        dom = os.path.basename(f)[:-6]
        if dom in EXCLUDED or dom == 'CENSUS':
            continue
        for line in open(f, encoding='utf-8'):
            if line.strip():
                rows.append(json.loads(line))
    return rows


def build_index(rows):
    full = set()          # normalised full refs (n1)
    segnorm = set()
    segtok = []           # token sets of segments
    text_norm = []        # normalised statement + ref
    text_raw = []
    for r in rows:
        ref = r['source']['ref']
        full.add(norm(ref))
        for s in segments(ref):
            segnorm.add(norm(s))
            t = tokens(s)
            if t:
                segtok.append(t)
        text_norm.append(' ' + ' '.join(stem(w) for w in re.findall(r'[a-z0-9]+', (r['statement'] + ' ' + ref).lower())) + ' ')
        text_raw.append(r['statement'] + ' ' + ref)
    return full, segnorm, segtok, text_norm, text_raw


def match(name, idx):
    full, segnorm, segtok, text_norm, text_raw = idx
    n = norm(name)
    if n in full or n in segnorm:
        return 'exact'
    if '.' in name and not name.startswith('GLOB'):
        suffix = name.rsplit('.', 1)[1]
        if len(suffix) >= 6 and (norm(suffix) in full or norm(suffix) in segnorm):
            return 'exact'
        pat = re.compile(r'(?<![A-Za-z0-9_])' + re.escape(suffix) + r'(?![A-Za-z0-9_])')
        if len(suffix) >= 6 and any(pat.search(t) for t in text_raw):
            return 'keyword'
    upper_kw = name.isupper() and re.fullmatch(r'[A-Z0-9_ ]+', name) is not None and len(name) >= 3
    if upper_kw:
        pat = re.compile(r'(?<![A-Za-z0-9_])' + re.escape(name) + r'(?![A-Za-z0-9_])')
        return 'keyword' if any(pat.search(t) for t in text_raw) else None
    nt = tokens(name)
    if not nt:
        return None
    for st in segtok:
        if nt == st and len(nt) >= 2:
            return 'tokenset'
    for st in segtok:
        if len(nt) >= 2 and nt <= st and len(st) <= len(nt) + 2:
            return 'subset'
        if len(nt) == 1 and nt <= st and len(st) <= 2:
            return 'subset'
    ws = [stem(w) for w in re.findall(r'[a-z0-9]+', name.lower())]
    if len(ws) >= 2:
        ph = ' ' + ' '.join(ws) + ' '
        for t in text_norm:
            if ph in t:
                return 'phrase'
    return None


def main():
    rows = load_register()
    idx = build_index(rows)
    n1 = len(idx[0])
    recall = [json.loads(l) for l in open(os.path.join(OUT, 'recall.jsonl'), encoding='utf-8') if l.strip()]
    aliases = {}
    ap = os.path.join(OUT, 'aliases.json')
    if os.path.exists(ap):
        aliases = {norm(k): v for k, v in json.load(open(ap)).items()}
    seen = {}
    for r in recall:
        seen.setdefault(norm(r['name']), r)
    n2 = len(seen)
    matched, gaps = {}, []
    for k, r in seen.items():
        how = match(r['name'], idx)
        if how is None and k in aliases:
            how = 'manual'
        if how:
            matched[k] = how
        else:
            gaps.append(r)
    m = len(matched)
    # Lincoln-Petersen
    N = n1 * n2 / m if m else float('inf')
    union = n1 + n2 - m
    unseen = N - union
    # gaps: remove near-duplicates among themselves (same token set)
    out, seen_tok = [], set()
    for g in gaps:
        t = tokens(g['name'])
        key = (t, g['category'].split('>')[0].strip().lower()) if t else (norm(g['name']), '')
        key2 = t
        if key2 in seen_tok:
            continue
        seen_tok.add(key2)
        out.append(g)
    with open(os.path.join(OUT, 'gaps.jsonl'), 'w', encoding='utf-8') as fh:
        for g in out:
            fh.write(json.dumps(g, ensure_ascii=False) + '\n')
    by = {}
    for h in matched.values():
        by[h] = by.get(h, 0) + 1
    unc = sum(1 for k, r in seen.items() if 'uncertain' in r['note'])
    conf = {k: r for k, r in seen.items() if 'uncertain' not in r['note']}
    m_conf = sum(1 for k in conf if k in matched)
    N_conf = n1 * len(conf) / m_conf if m_conf else float('inf')
    m_strict = sum(1 for h in matched.values() if h != 'manual')
    N_strict = n1 * n2 / m_strict if m_strict else float('inf')
    unseen_strict = N_strict - (n1 + n2 - m_strict)
    est = {
        'program': 'archicad',
        'method': 'Lincoln-Petersen N = n1*n2/m; A = Register (domains PAIN, REQ, UX excluded; distinct normalised source.ref); B = census/archicad/recall.jsonl',
        'n1': n1, 'n2': n2, 'm': m, 'N': round(N),
        'union_A_or_B': union, 'unseen': round(unseen), 'unseen_pct_of_N': round(100 * unseen / N, 1),
        'match_types': by,
        'variants': {
            'strict_no_manual_alias': {'m': m_strict, 'N': round(N_strict), 'unseen': round(unseen_strict),
                                       'unseen_pct_of_N': round(100 * unseen_strict / N_strict, 1)},
            'confident_only_recall': {'n2': len(conf), 'm': m_conf, 'N': round(N_conf)},
        },
        'range': {'N': [round(N), 3000], 'unseen': [round(unseen), 1350], 'unseen_pct_of_N': [round(100 * unseen / N, 1), 45.0],
                  'reason': 'both lists favour well-known features (positive dependence pushes N up); Register is page-level and recall is command-level (granularity mismatch pushes the strict N up)'},
        'gaps_after_dedup': len(out), 'recalled_flagged_uncertain': unc,
        'manual_aliases_used': by.get('manual', 0),
    }
    json.dump(est, open(os.path.join(OUT, 'ESTIMATE.json'), 'w'), indent=2)
    print(json.dumps(est, indent=2))


if __name__ == '__main__':
    main()
