#!/usr/bin/env python3
"""Census helper for Rhino: inventory A (Register), recall loading, comparison.

usage: census.py a            -> prints n1
       census.py compare      -> writes gaps.jsonl and prints n2, m, gaps
Names are normalised: lower-case, spaces, underscores and hyphens removed.
"""
import glob, json, os, re, sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
REG = os.path.join(ROOT, "parity", "register", "rhino")
OUT = os.path.join(ROOT, "census", "rhino")
SKIP = {"PAIN", "REQ", "UX", "CENSUS"}
STOP = {"the", "a", "an", "of", "and", "to", "for", "in", "on", "with", "or"}


def norm(s):
    return re.sub(r"[\s_\-]+", "", s.lower())


def words(s):
    s = re.sub(r"([a-z0-9])([A-Z])", r"\1 \2", s)
    toks = re.findall(r"[A-Za-z0-9]+", s.lower())
    out = []
    for t in toks:
        if t in STOP:
            continue
        if len(t) > 3 and t.endswith("s") and not t.endswith("ss"):
            t = t[:-1]
        out.append(t)
    return frozenset(out)


def load_register():
    rows = []
    for f in sorted(glob.glob(os.path.join(REG, "*.jsonl"))):
        dom = os.path.basename(f)[:-6]
        if dom in SKIP:
            continue
        for line in open(f):
            line = line.strip()
            if line:
                r = json.loads(line)
                r["_dom"] = dom
                rows.append(r)
    return rows


def inventory_a(rows):
    names = {}
    wordsets = {}
    for r in rows:
        ref = r["source"]["ref"]
        cands = {ref, re.sub(r"\s*\(.*?\)\s*", "", ref)}
        # alias words: CamelCase command names inside the statement
        for tok in re.findall(r"\b[A-Z][a-z0-9]+(?:[A-Z][A-Za-z0-9]+)+\b", r["statement"]):
            cands.add(tok)
        for c in cands:
            c = c.strip()
            if c:
                names.setdefault(norm(c), r["id"])
                wordsets.setdefault(words(c), r["id"])
    return names, wordsets


def load_recall():
    items, seen = [], set()
    for line in open(os.path.join(OUT, "recall.jsonl")):
        line = line.strip()
        if not line:
            continue
        o = json.loads(line)
        n = norm(o["name"])
        if n in seen:
            continue
        seen.add(n)
        items.append(o)
    return items


def main():
    rows = load_register()
    names, wordsets = inventory_a(rows)
    # n1 counts distinct normalised source.ref names only (plus ref without parenthesis)
    ref_names = set()
    for r in rows:
        ref = r["source"]["ref"]
        ref_names.add(norm(ref))
        ref_names.add(norm(re.sub(r"\s*\(.*?\)\s*", "", ref)))
    n1 = len(ref_names)
    if len(sys.argv) > 1 and sys.argv[1] == "a":
        print("rows", len(rows), "n1", n1, "alias-augmented names", len(names))
        return
    items = load_recall()
    n2 = len(items)
    matched, gaps = [], []
    for o in items:
        n = norm(o["name"])
        how = None
        if n in names:
            how = "exact"
        elif words(o["name"]) in wordsets and len(words(o["name"])) >= 2:
            how = "wordset"
        elif n.endswith("s") and n[:-1] in names:
            how = "plural"
        elif (n + "s") in names:
            how = "plural"
        if how:
            matched.append((o, how))
        else:
            gaps.append(o)
    m = len(matched)
    json.dump({"n1": n1, "n2": n2, "m": m, "gaps": len(gaps)}, sys.stdout)
    print()
    with open(os.path.join(OUT, "gaps_raw.jsonl"), "w") as fh:
        for o in gaps:
            fh.write(json.dumps(o, ensure_ascii=False) + "\n")
    with open(os.path.join(OUT, "matched.tsv"), "w") as fh:
        for o, how in matched:
            fh.write("%s\t%s\t%s\n" % (o["name"], how, o["category"]))


if __name__ == "__main__":
    main()
