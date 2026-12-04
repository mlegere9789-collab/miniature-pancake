"""Census helper for Enscape: builds recall.jsonl, loads Register inventory A, matches, estimates."""
import json, glob, os, re, sys
ROOT = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(ROOT, '..', '..'))
SKIP = {'PAIN', 'REQ', 'UX'}
STOP = {'a','an','the','of','and','or','for','to','in','on','with','by','per','as','at','is','are','mode','setting','settings'}

def norm(s):
    return re.sub(r'[\s_\-]+', '', s.lower())

def stem(w):
    w = w.lower()
    for suf in ('ies','es','s'):
        if w.endswith(suf) and len(w) > len(suf) + 2:
            return w[:-len(suf)] + ('y' if suf == 'ies' else '')
    return w

def tokset(s):
    return frozenset(stem(w) for w in re.findall(r"[a-z0-9]+", s.lower()) if w not in STOP)

def load_register():
    rows = []
    for f in sorted(glob.glob(os.path.join(REPO, 'parity/register/enscape/*.jsonl'))):
        d = os.path.basename(f)[:-6]
        if d in SKIP or d == 'CENSUS':
            continue
        for l in open(f):
            if l.strip():
                r = json.loads(l)
                rows.append(r)
    return rows

def load_recall_src():
    items = []
    for p in sorted(glob.glob(os.path.join(ROOT, 'src', 'c*.txt'))):
        for l in open(p):
            f = l.rstrip('\n').split('|')
            if len(f) < 6:
                f += [''] * (6 - len(f))
            name, cat, kind, note, match, flag = [x.strip() for x in f[:6]]
            items.append(dict(name=name, category=cat, kind=kind, note=note, match=match, uncertain=(flag == 'U')))
    return items
