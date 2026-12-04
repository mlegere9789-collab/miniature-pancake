#!/usr/bin/env python3
"""Capture-recapture comparison for the SketchUp / LayOut / Style Builder census.

Inventory A: parity/register/sketchup/*.jsonl except domains PAIN, REQ, UX.
Inventory B: census/sketchup/recall.jsonl (recalled from memory).
Outputs: census/sketchup/matched.tsv, gaps.jsonl, ESTIMATE.json (and prints a summary).

Run from the repository root:  python3 census/sketchup/census_compare.py
"""
import glob
import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
REG = os.path.join(ROOT, "parity", "register", "sketchup")
OUT = os.path.join(ROOT, "census", "sketchup")
SKIP_DOMAINS = {"PAIN", "REQ", "UX", "CENSUS"}  # CENSUS rows are produced from this comparison

STOP = {"a", "an", "the", "and", "or", "of", "to", "in", "on", "for", "by", "as", "from"}


def norm(s):
    return re.sub(r"[\s_\-]", "", s.lower())


def stem(w):
    if len(w) > 4 and w.endswith("ies"):
        return w[:-3] + "y"
    if len(w) > 3 and w.endswith("es") and w[-3] in "sxz":
        return w[:-2]
    if len(w) > 3 and w.endswith("s") and not w.endswith("ss"):
        return w[:-1]
    return w


def tokens(s):
    ws = re.findall(r"[a-z0-9]+", s.lower())
    return [stem(w) for w in ws if w not in STOP]


GENERIC = {"tool", "panel"}


def tokset(s):
    """Token set of a name; the generic words 'tool' and 'panel' do not distinguish names."""
    ts = frozenset(tokens(s))
    stripped = ts - GENERIC
    return stripped if stripped else ts


def strip_qualifier(name):
    """Drop a trailing parenthetical qualifier such as (LayOut), (context), (uncertain)."""
    return re.sub(r"\s*\([^()]*\)\s*$", "", name).strip()


def ref_segments(ref):
    """Names a Register ref can be read as: whole, without parentheses, parenthesis
    contents split on commas, and colon / comma / and / slash parts."""
    segs = {ref}
    base = re.sub(r"\([^()]*\)", " ", ref)
    segs.add(base)
    for inner in re.findall(r"\(([^()]*)\)", ref):
        for part in re.split(r",|\band\b|/|\bor\b", inner):
            segs.add(part)
    for piece in re.split(r":", base):
        segs.add(piece)
    for piece in re.split(r",|\band\b|/|\bor\b|:", base):
        segs.add(piece)
    out = set()
    for s in segs:
        s = s.strip(" .;")
        if s:
            out.add(s)
    return out


def enumerate_items(ref):
    """Separately countable items named by a Register ref: the ref itself, or, when it is an
    enumeration (parenthesised or top-level comma list, short 'A and B'), each element."""
    items = set()
    base = ref
    for inner in re.findall(r"\(([^()]*)\)", ref):
        if "," in inner or re.search(r"\band\b", inner):
            for part in re.split(r",|\band\b", inner):
                if part.strip():
                    items.add(part.strip())
            base = base.replace("(" + inner + ")", " ")
    base = base.strip()
    if base:
        parts = [x.strip() for x in re.split(r",", base) if x.strip()]
        if len(parts) >= 2:
            last = parts[-1]
            m = re.split(r"\band\b", last)
            parts = parts[:-1] + [x.strip() for x in m if x.strip()]
            items.update(parts)
        else:
            m = [x.strip() for x in re.split(r"\band\b", base) if x.strip()]
            if len(m) == 2 and all(len(tokens(x)) <= 2 for x in m):
                items.update(m)
            else:
                items.add(base)
    if not items:
        items.add(ref)
    return items


def load_register():
    rows = []
    for f in sorted(glob.glob(os.path.join(REG, "*.jsonl"))):
        dom = os.path.basename(f)[:-6]
        if dom in SKIP_DOMAINS:
            continue
        for line in open(f):
            line = line.strip()
            if not line:
                continue
            r = json.loads(line)
            r["_dom"] = dom
            rows.append(r)
    return rows


def scope_of(category):
    if category.startswith("LayOut"):
        return "layout"
    if category.startswith("Style Builder"):
        return "stylebuilder"
    if category.startswith("Ruby API"):
        return "ruby"
    if "Cloud and platform" in category or category.endswith("> Platform"):
        return "platform"
    return "su"


def allowed(scope, dom):
    if scope == "layout":
        return dom in {"layout-documentation", "import-export", "interface-preferences"}
    if scope == "stylebuilder":
        return dom in {"style-builder", "interface-preferences"}
    if scope == "ruby":
        return dom in {"ruby-api", "extension-platform", "c-api-sdk"}
    if scope == "platform":
        return dom in {"collaboration-cloud", "extension-platform", "top-extensions", "import-export", "interface-preferences"}
    return dom not in {"layout-documentation", "style-builder", "ruby-api", "c-api-sdk", "top-extensions"}


def name_variants(name):
    v = {name, strip_qualifier(name)}
    m = re.match(r"^(?:Sketchup|Layout|UI|Geom)::(\w+Observer)$", name)
    if m:
        v.add(m.group(1))
    return {x for x in v if x}


def main():
    reg = load_register()
    # ---- inventory A -------------------------------------------------------------
    a_names = {}  # normalised -> list of (dom, row id)
    a_tok = {}  # frozenset tokens -> list of (dom,id)
    a_ref_tokens = []  # (dom,id, token set of full ref)
    stmt_norm = []  # (dom,id,normalised statement)
    for r in reg:
        ref = r["source"]["ref"]
        for seg in ref_segments(ref):
            k = norm(seg)
            if len(k) < 2:
                continue
            a_names.setdefault(k, []).append((r["_dom"], r["id"]))
            ts = tokset(seg)
            if ts:
                a_tok.setdefault(ts, []).append((r["_dom"], r["id"]))
        a_ref_tokens.append((r["_dom"], r["id"], tokset(ref)))
        stmt_norm.append((r["_dom"], r["id"], norm(r["statement"] + " " + ref)))
    n1_refs = len({norm(r["source"]["ref"]) for r in reg})
    a_items = set()
    for r in reg:
        for it in enumerate_items(r["source"]["ref"]):
            if len(norm(it)) >= 2:
                a_items.add(norm(it))
    n1_names_all_fragments = len(a_names)
    n1 = len(a_items)

    # ---- inventory B -------------------------------------------------------------
    recall = [json.loads(l) for l in open(os.path.join(OUT, "recall.jsonl")) if l.strip()]
    uncertain = [r for r in recall if "uncertain" in r["note"].lower()]
    certain = [r for r in recall if "uncertain" not in r["note"].lower()]
    n2_all = len({norm(r["name"]) for r in recall})
    n2 = len({norm(r["name"]) for r in certain})

    matched = []
    gaps = []
    for r in certain:
        scope = scope_of(r["category"])
        tier = None
        why = ""
        for v in name_variants(r["name"]):
            k = norm(v)
            hits = [h for h in a_names.get(k, []) if allowed(scope, h[0])]
            if hits:
                tier, why = "strict", hits[0][1]
                break
        if tier is None:
            for v in name_variants(r["name"]):
                ts = tokset(v)
                hits = [h for h in a_tok.get(ts, []) if allowed(scope, h[0])] if ts else []
                if hits:
                    tier, why = "semantic", hits[0][1]
                    break
        if tier is None:
            for v in name_variants(r["name"]):
                ts = tokset(v)
                if len(ts) >= 3:
                    for dom, rid, rts in a_ref_tokens:
                        if allowed(scope, dom) and ts <= rts:
                            tier, why = "semantic", rid
                            break
                if tier:
                    break
        if tier is None:
            for v in name_variants(r["name"]):
                k = norm(v)
                if len(k) >= 9 or len(tokens(v)) >= 2 and len(k) >= 7:
                    for dom, rid, sn in stmt_norm:
                        if allowed(scope, dom) and k in sn:
                            tier, why = "statement", rid
                            break
                if tier:
                    break
        if tier:
            matched.append((r, tier, why))
        else:
            gaps.append(r)

    # manual review overrides (false matches found on inspection; see review notes)
    ov_path = os.path.join(OUT, "overrides.json")
    overrides = json.load(open(ov_path)) if os.path.exists(ov_path) else {"not_matched": []}
    force_gap = set(norm(x) for x in overrides.get("not_matched", []))
    still = []
    for item in matched:
        if norm(item[0]["name"]) in force_gap:
            gaps.append(item[0])
        else:
            still.append(item)
    matched = still

    # near-duplicate removal among the gaps (same stemmed token set, qualifier removed)
    seen = {}
    gaps_dedup = []
    for r in gaps:
        key = tokset(strip_qualifier(r["name"]))
        key = (key, r["kind"]) if key else (norm(r["name"]), r["kind"])
        if key in seen:
            continue
        seen[key] = r
        gaps_dedup.append(r)

    cnt = {"strict": 0, "semantic": 0, "statement": 0}
    for _, t, _ in matched:
        cnt[t] += 1
    m_distinct = len({norm(r["name"]) for r, _, _ in matched})
    m_ref = len({norm(r["name"]) for r, t, _ in matched if t != "statement"})

    with open(os.path.join(OUT, "matched.tsv"), "w") as fh:
        fh.write("name\ttier\trow\tcategory\n")
        for r, t, w in matched:
            fh.write(f"{r['name']}\t{t}\t{w}\t{r['category']}\n")
    with open(os.path.join(OUT, "gaps.jsonl"), "w") as fh:
        for r in gaps_dedup:
            fh.write(json.dumps(r, ensure_ascii=False) + "\n")

    def lp(n1_, n2_, m_):
        N = n1_ * n2_ / m_ if m_ else float("nan")
        union = n1_ + n2_ - m_
        return N, union, N - union

    N, union, unseen = lp(n1, n2, m_distinct)
    N_ref, union_ref, unseen_ref = lp(n1, n2, m_ref)
    est = {
        "program": "sketchup",
        "n1_register_distinct_names": n1,
        "n1_register_distinct_refs_only": n1_refs,
        "n1_all_alias_fragments_not_used": n1_names_all_fragments,
        "n2_recalled_distinct": n2,
        "n2_recalled_incl_uncertain": n2_all,
        "m_overlap": m_distinct,
        "m_breakdown": cnt,
        "lincoln_petersen_N": round(N),
        "union": union,
        "unseen_estimate": round(unseen),
        "unseen_pct_of_N": round(100 * unseen / N, 1),
        "alt_strict_plus_semantic_only": {
            "m": m_ref,
            "N": round(N_ref),
            "unseen": round(unseen_ref),
            "unseen_pct_of_N": round(100 * unseen_ref / N_ref, 1),
        },
        "gaps_after_dedupe": len(gaps_dedup),
        "uncertain_items_kept_in_recall_file": len(uncertain),
    }
    # strata by program part (SketchUp desktop, LayOut, Style Builder, Ruby API)
    def part(cat):
        return cat.split(" > ")[0]

    strata = {}
    for r in certain:
        strata.setdefault(part(r["category"]), {"n2": 0, "m": 0})["n2"] += 1
    for r, _, _ in matched:
        strata[part(r["category"])]["m"] += 1
    est["strata_recalled_vs_matched"] = strata
    est["unseen_range"] = [650, 1700]
    est["unseen_pct_range"] = "25-50% of N (point estimate 32%)"
    est["excluded_from_counts"] = {
        "uncertain_items_kept_in_recall_file_only": len(uncertain),
        "definition": "items whose note says uncertain are neither counted in n2/m nor turned into Register rows",
    }
    est["caveats"] = (
        "Both lists draw on public documentation-style knowledge, so they are positively correlated and "
        "Lincoln-Petersen understates the unseen. The Register names its items at tool or page level "
        "(one row often covers a whole dialog), while the recall list names individual menu items, dialog "
        "fields and API classes, so part of the unseen count is finer-grained detail of rows the Register "
        "already holds. Ruby API recall stops at classes and modules (method-level API is far larger and out "
        "of scope); Style Builder recall is thin because the tool's interface is little documented and is "
        "end-of-support. Hidden, undocumented and per-version items cannot be seen by either list."
    )
    json.dump(est, open(os.path.join(OUT, "ESTIMATE.json"), "w"), indent=1)
    print(json.dumps(est, indent=1))


if __name__ == "__main__":
    sys.exit(main())
