#!/usr/bin/env python3
"""Census compare script for Autodesk Forma (capture-recapture, second enumeration).

Inventory A: every parity/register/forma/*.jsonl row except domains PAIN, REQ, UX
(voice-of-customer rows), names = normalised source.ref, its segments, and alias
phrases from the statement. Inventory B: census/forma/recall.jsonl (recalled from
memory). Items whose note says "uncertain" are listed but never counted and never
become Register rows.

    python3 census/forma/compare.py            # prints counts, writes overlap/gaps/ESTIMATE helpers
"""
import glob, json, re, sys, os
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
SKIP = {'PAIN', 'REQ', 'UX'}

def norm(s):
    return re.sub(r'[^a-z0-9]', '', s.lower())

def words(s):
    return [w for w in re.findall(r'[a-z0-9]+', s.lower())]

def stem(w):
    for suf in ('ies', 'es', 's'):
        if w.endswith(suf) and len(w) > len(suf) + 2:
            return w[:-len(suf)] + ('y' if suf == 'ies' else '')
    return w

def wordset(s):
    return frozenset(stem(w) for w in words(s))

def load_rows():
    rows = []
    for f in sorted(glob.glob(os.path.join(ROOT, 'parity/register/forma/*.jsonl'))):
        for line in open(f):
            line = line.strip()
            if not line:
                continue
            r = json.loads(line)
            if r['domain'].upper() in SKIP or r['domain'].upper() == 'CENSUS':
                continue
            rows.append(r)
    return rows

TERM = re.compile(r"\b(?:[A-Z][A-Za-z0-9]+(?:\s+[A-Z0-9][A-Za-z0-9]*){0,3})\b")

def a_names(r):
    """Return list of (name, how) for one row."""
    ref = r['source']['ref']
    out = [(ref, 'ref')]
    if ':' in ref:
        out.append((ref.split(':')[-1].strip(), 'refseg'))
    for m in re.findall(r'\(([^)]*)\)', ref):
        for p in re.split(r',|\band\b', m):
            p = p.strip()
            if p:
                out.append((p, 'refparen'))
    st = r['statement']
    # alias phrases: parenthetical lists in the statement, capitalised terms not at sentence start
    for m in re.findall(r'\(([^)]*)\)', st):
        m = re.sub(r'^(for example|such as|e\.g\.)\s+', '', m)
        for p in re.split(r',|\band\b|\bor\b', m):
            p = p.strip()
            if 1 <= len(p.split()) <= 4:
                out.append((p, 'stparen'))
    body = st[1:] if st else st
    for m in TERM.findall(' ' + body):
        m = m.strip()
        if len(m) >= 3 and m.lower() not in ('dino', 'the', 'and'):
            out.append((m, 'stterm'))
    return out

def build_A(rows):
    names = {}
    for r in rows:
        for n, how in a_names(r):
            k = norm(n)
            if len(k) < 3:
                continue
            names.setdefault(k, []).append((r['id'], how, n))
    return names

def load_B():
    B = []
    for line in open(os.path.join(ROOT, 'census/forma/recall.jsonl')):
        line = line.strip()
        if line:
            B.append(json.loads(line))
    return B

def main():
    rows = load_rows()
    A = build_A(rows)
    stm = [(r['id'], norm(r['statement'] + ' ' + r['source']['ref']), wordset(r['statement'] + ' ' + r['source']['ref']), r['statement'].lower()) for r in rows]
    # fuzzy keys: wordset of every A name
    a_ws = {}
    for k, v in A.items():
        a_ws.setdefault(wordset(v[0][2]), []).append(k)
    B = load_B()
    seenB, Bu, unc = set(), [], []
    for b in B:
        k = norm(b['name'])
        if k in seenB:
            continue
        seenB.add(k)
        (unc if 'uncertain' in b['note'].lower() else Bu).append(b)
    found, notfound = [], []
    for b in Bu:
        k = norm(b['name'])
        ws = wordset(b['name'])
        how = None
        if k in A:
            how = ('name', A[k][0][0])
        elif ws in a_ws and len(ws) >= 2:
            how = ('fuzzy-words', A[a_ws[ws][0]][0][0])
        elif ks := [kk for kk in A if kk.startswith(k) and len(k) >= 6] :
            how = ('prefix', A[ks[0]][0][0])
        else:
            # phrase contained in a row statement/ref (>= 2 words, plural-insensitive on last word)
            if len(ws) >= 2 and len(k) >= 8:
                for rid, ntext, wset_, low in stm:
                    if k in ntext or (k.endswith('s') and k[:-1] in ntext):
                        how = ('phrase-in-statement', rid)
                        break
        (found if how else notfound).append((b, how))
    return rows, A, Bu, unc, found, notfound

def finalize(write=True):
    rows, A, Bu, unc, found, notfound = main()
    man = json.load(open(os.path.join(ROOT, 'census/forma/overlap_manual.json')))
    rej = set(man.get('rejected_auto', []))
    ids = {r['id'] for r in rows}
    def full(short):
        d, n = short.rsplit('-', 1)
        rid = 'D8-FORMA-%s-%s' % (d, n)
        assert rid in ids, rid
        return rid
    covered = {}
    for b, how in found:
        if b['name'] in rej:
            continue
        covered[b['name']] = ('auto-' + how[0], how[1])
    gaps = []
    merge = man.get('merge_near_duplicates', {})
    for b, how in notfound + [(b, h) for b, h in found if b['name'] in rej]:
        nm = b['name']
        if nm in man['matches']:
            covered[nm] = ('manual', full(man['matches'][nm]))
        elif nm in merge:
            pass
        else:
            gaps.append(b)
    for nm in man['matches']:
        assert nm in {b['name'] for b in Bu}, 'manual match names unknown item ' + nm
    n1, n2, m = len(A), len(Bu), len(covered)
    union = n1 + n2 - m
    N = n1 * n2 / m
    rows_hit = {v[1] for v in covered.values()}
    n1r = len(rows); n2r = len(rows_hit) + len(gaps); mr = len(rows_hit)
    Nr = n1r * n2r / mr
    res = dict(n1=n1, n2=n2, m=m, N=round(N, 1), union=union, unseen=round(N - union, 1),
               unseen_pct=round(100 * (N - union) / N, 1), gaps=len(gaps), uncertain=len(unc),
               rows=n1r, rows_hit=mr, N_rows=round(Nr, 1), union_rows=n1r + len(gaps),
               unseen_rows=round(Nr - (n1r + len(gaps)), 1),
               unseen_rows_pct=round(100 * (Nr - (n1r + len(gaps))) / Nr, 1),
               auto_found=len([1 for k, v in covered.items() if v[0].startswith('auto')]),
               manual_found=len([1 for k, v in covered.items() if v[0] == 'manual']))
    if write:
        with open(os.path.join(ROOT, 'census/forma/gaps.jsonl'), 'w') as f:
            for b in gaps:
                f.write(json.dumps(b, ensure_ascii=False) + '\n')
        with open(os.path.join(ROOT, 'census/forma/overlap.jsonl'), 'w') as f:
            for b in Bu:
                if b['name'] in covered:
                    f.write(json.dumps({'name': b['name'], 'how': covered[b['name']][0], 'row': covered[b['name']][1]}, ensure_ascii=False) + '\n')
    # sensitivity: strict name matching only (no manual semantic matches)
    ms = res['auto_found']
    Ns = n1 * n2 / ms
    us = Ns - (n1 + n2 - ms)
    res.update(m_strict=ms, N_strict=round(Ns, 1), unseen_strict=round(us, 1), unseen_strict_pct=round(100 * us / Ns, 1))
    if write:
        est = {
            "program": "Autodesk Forma (formerly Spacemaker) and extensions", "key": "forma",
            "method": "Lincoln-Petersen N = n1 * n2 / m; unseen = N - |A union B| = N - (n1 + n2 - m)",
            "n1_register_names": n1, "n2_recalled_names": n2, "m_overlap": m, "N_estimate": res['N'],
            "union_A_B": union, "unseen_number": res['unseen'], "unseen_pct_of_N": res['unseen_pct'],
            "definitions": {
                "A": "distinct normalised names (lower case, only letters and digits) of source.ref, its segments and parenthetical lists, plus alias phrases from the statement, over all parity/register/forma rows except domains PAIN, REQ, UX (and CENSUS)",
                "B": "census/forma/recall.jsonl names, distinct after normalisation, excluding %d items marked uncertain" % len(unc),
                "m": "recalled items found in the Register: %d by normalised name, same words in another order, prefix or phrase inside a row statement (script), plus %d by manual semantic coverage (same capability stated in an existing row, list in census/forma/overlap_manual.json); 2 script hits were rejected as false positives" % (res['auto_found'], res['manual_found'])},
            "row_level_cross_check": {
                "note": "units collapsed to Register-row granularity: A = %d rows, B = rows hit by a recalled item plus one new row per gap" % n1r,
                "n1": n1r, "n2": n2r, "m": mr, "N": res['N_rows'], "union": res['union_rows'],
                "unseen": res['unseen_rows'], "unseen_pct": res['unseen_rows_pct']},
            "strict_name_only_sensitivity": {
                "note": "if only script name matches count and no semantic coverage is accepted",
                "m": ms, "N": res['N_strict'], "unseen": res['unseen_strict'], "unseen_pct": res['unseen_strict_pct']},
            "range_unseen_pct": "3 to 50",
            "best_guess_unseen_pct": "about 30",
            "gaps_found": len(gaps), "uncertain_items_not_counted": len(unc),
            "caveats": [
                "The recall list was written after reading the whole Register, so it is anchored on it: the two lists are strongly positively dependent and the plain Lincoln-Petersen figure (about 2 to 3 percent unseen) is a lower bound, not an estimate.",
                "Register rows are coarser than recalled items (about two recalled items per row), so name level matching under-counts overlap and the semantic pass over-counts it; the two bounds are the range.",
                "Both lists come from public documentation level knowledge; shared blind spots (SDK functions one by one, per analysis parameters, admin pages, shortcuts, 2025 to 2026 releases, third-party extensions) are invisible to the estimate and are the reason for the best guess near 30 percent."]}
        json.dump(est, open(os.path.join(ROOT, 'census/forma/ESTIMATE.json'), 'w'), indent=2, ensure_ascii=False)
    return res, gaps, covered

if __name__ == '__main__':
    if '--write' in sys.argv:
        res, gaps, covered = finalize(True)
        print(json.dumps(res, indent=1))
        sys.exit(0)
    rows, A, Bu, unc, found, notfound = main()
    print('rows in A:', len(rows), 'n1 (distinct normalised A names):', len(A))
    print('n2 (distinct certain B names):', len(Bu), ' uncertain (excluded):', len(unc))
    print('auto found:', len(found), ' not found:', len(notfound))
    if '-v' in sys.argv:
        for b, h in found:
            print('FOUND ', b['name'], '=>', h)
        for b, h in notfound:
            print('MISS  ', b['name'])
