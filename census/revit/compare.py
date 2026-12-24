#!/usr/bin/env python3
"""Compare recall (B) with the Register inventory (A): tiered conservative matching."""
import json, os, re, sys, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import census_lib as L

HERE = os.path.dirname(os.path.abspath(__file__))
GENERIC_LEAD = re.compile(r"^(place|create|add|about|use|using|work with|specify|video:|example:|draw|insert|apply|edit|modify|set|define|enter|change|control|manage|run|generate|show|override)\s+(a |an |the )?", re.I)


def alias_forms(ref):
    forms = {ref}
    r = ref
    for _ in range(2):
        r2 = GENERIC_LEAD.sub("", r).strip()
        if r2 != r:
            forms.add(r2)
            r = r2
    r = re.sub(r"\s*\([^)]*\)", "", ref).strip()
    if r:
        forms.add(r)
    m = re.match(r"^(video|example|about|tip|note)\s*:\s*(.+)$", ref, re.I)
    if m:
        forms.add(m.group(2).strip())
        forms.add(GENERIC_LEAD.sub("", m.group(2).strip()).strip())
    return {f for f in forms if f}


def build_index(rows):
    idx_norm, idx_toks = {}, []
    stmt = []
    for r in rows:
        ref = r["source"]["ref"]
        for f in alias_forms(ref):
            idx_norm.setdefault(L.norm(f), ref)
            t = tuple(sorted(set(L.toks(f))))
            if t:
                idx_toks.append((t, ref))
        stmt.append((" ".join(L.toks(r["statement"])), ref))
    return idx_norm, idx_toks, stmt


def own_forms(name):
    f = {name}
    f.add(re.sub(r"\s*\([^)]*\)", "", name).strip())
    f.add(GENERIC_LEAD.sub("", name).strip())
    return {x for x in f if x}


def match(name, idx_norm, idx_toks, stmt):
    forms = own_forms(name)
    for f in forms:
        if L.norm(f) in idx_norm:
            return ("T1-exact" if f == name else "T1-alias"), idx_norm[L.norm(f)]
    for f in forms:
        t = set(L.toks(f))
        if not t:
            continue
        for rt, ref in idx_toks:
            if set(rt) == t:
                return "T2-tokenset", ref
    return None, None


def hint(name, idx_toks, stmt):
    """Looser candidates for MANUAL review only (not counted as matches)."""
    t = set(L.toks(name))
    best = []
    if len(t) >= 2:
        for rt, ref in idx_toks:
            rs = set(rt)
            if (t <= rs and len(rs) <= len(t) + 2) or (rs <= t and len(rs) >= 2 and len(t) <= len(rs) + 2):
                best.append(("T3", ref))
        phrase = " ".join(L.toks(name))
        for s_, ref in stmt:
            if re.search(r"(^| )" + re.escape(phrase) + r"( |$)", s_):
                best.append(("T4", ref))
    return best[:2]


def main():
    rows, names = L.inventory_a()
    items = L.parse_chunks(os.path.join(HERE, "src"))
    seen, uniq = set(), []
    for i in items:
        k = L.norm(i["name"])
        if k not in seen:
            seen.add(k)
            uniq.append(i)
    idx_norm, idx_toks, stmt = build_index(rows)
    res = []
    for i in uniq:
        tier, ref = match(i["name"], idx_norm, idx_toks, stmt)
        h = hint(i["name"], idx_toks, stmt) if not tier else []
        res.append((i, tier, ref, h))
    json.dump([{"name": i["name"], "category": i["category"], "tier": t, "ref": r, "hints": h} for i, t, r, h in res],
              open(os.path.join(HERE, ".match_cache.json"), "w"))
    c = collections.Counter(t for _, t, _, _ in res)
    print(len(rows), "rows;", len(names), "n1;", len(uniq), "n2;", c)


if __name__ == "__main__":
    main()
