#!/usr/bin/env python3
"""Build recall.jsonl, gaps.jsonl and ESTIMATE.json for the Revit census."""
import collections, json, os, re, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import census_lib as L
import compare as C
import curation as K


def main():
    rows, names = L.inventory_a()
    n1 = len(names)
    items = L.parse_chunks(os.path.join(HERE, "src"))
    seen, uniq = set(), []
    for i in items:
        if i["name"] in K.DROP:
            continue
        k = L.norm(i["name"])
        if k in seen:
            continue
        seen.add(k)
        unc = i["name"] in K.UNCERTAIN or i["note"].startswith("uncertain") or (
            i["name"].startswith("Family Template:") and i["name"] not in K.FT_OK)
        if unc and not i["note"].startswith("uncertain"):
            i["note"] = "uncertain: " + i["note"]
        i["uncertain"] = unc
        uniq.append(i)
    # recall.jsonl: exactly the four requested fields
    with open(os.path.join(HERE, "recall.jsonl"), "w", encoding="utf-8") as f:
        for i in uniq:
            f.write(json.dumps({"name": i["name"], "category": i["category"], "kind": i["kind"], "note": i["note"]},
                               ensure_ascii=False) + "\n")
    real = [i for i in uniq if not i["uncertain"]]
    idx_norm, idx_toks, stmt = C.build_index(rows)
    matched, gaps = [], []
    for i in real:
        tier, ref = C.match(i["name"], idx_norm, idx_toks, stmt)
        if not tier and i["name"] in K.COVERED:
            h = C.hint(i["name"], idx_toks, stmt)
            if h:
                tier, ref = "manual-cover", h[0][1]
        if tier:
            matched.append((i, tier, ref))
        else:
            gaps.append(i)
    # near-duplicate removal among gaps: same stemmed token set, or same name without parentheses
    seen_t, seen_n, gaps2, dups = set(), set(), [], 0
    for g in gaps:
        key = tuple(sorted(set(L.toks(g["name"]))))
        key2 = L.norm(re.sub(r"\s*\([^)]*\)", "", g["name"]))
        if (key and key in seen_t) or key2 in seen_n:
            dups += 1
            continue
        seen_t.add(key); seen_n.add(key2)
        gaps2.append(g)
    gaps = gaps2
    # m: one-to-one (distinct refs) and by recalled names
    m_B = len(matched)
    refs_hit = {r for _, _, r in matched}
    m_A = len(refs_hit)
    n2 = len(real)
    cat = collections.Counter(g["category"] for g in gaps)
    out = {"program": "revit", "n1_register": n1, "n2_recalled": n2, "m_overlap_recalled_names": m_B,
           "m_overlap_distinct_register_names": m_A}
    m = m_A
    N = n1 * n2 / m
    union = n1 + n2 - m
    json.dump({"matched": [(i["name"], t, r) for i, t, r in matched]}, open(os.path.join(HERE, ".matched.json"), "w"))
    with open(os.path.join(HERE, "gaps.jsonl"), "w", encoding="utf-8") as f:
        for g in gaps:
            f.write(json.dumps({"name": g["name"], "category": g["category"], "kind": g["kind"], "note": g["note"],
                                "factory": g["factory"]}, ensure_ascii=False) + "\n")
    out.update({"recall_total_incl_uncertain": len(uniq), "uncertain_excluded": len(uniq) - n2,
                "gaps_found": len(gaps), "near_duplicates_removed_from_gaps": dups, "N_LP_point": round(N),
                "N_LP_lower_bound": round(n1 * n2 / m_B), "union": union, "unseen_point": round(N - union),
                "unseen_pct_of_N": round(100 * (N - union) / N, 1)})
    json.dump(out, open(os.path.join(HERE, ".stats.json"), "w"), indent=1)
    print(json.dumps(out, indent=1))
    print(cat.most_common(70))


if __name__ == "__main__":
    main()
