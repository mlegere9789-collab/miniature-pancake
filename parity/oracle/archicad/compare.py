#!/usr/bin/env python3
"""Compare Dino 8 results against Archicad golden records, check golden shape, and diff two observation passes.

  --golden  golden/*.jsonl   written by run_archicad.py
  --dino    dino_results.jsonl from the Dino 8 case runner (same cases.jsonl, same record shape)
  --pass-a/--pass-b          two passes over the same corpus: ids whose records differ are quarantined (not averaged)
Units: metres, square metres, cubic metres, radians. Golden holds only cases that were actually observed; a case without a golden
record is "not measured", never "zero".
Tolerance classes are FIXED here (PLAN.md): relative 1e-6 for areas and volumes, exact counts, absolute 1e-6 m for coordinates and lengths.
They are changed only by the reviewer with a written reason. Never widen them to make a case pass.
"""
import argparse, glob, json, sys

EXACT = {"count", "faces", "edges", "treads", "risers", "panels", "frames", "ok", "ifc_wall", "ifc_slab", "ifc_roof", "ifc_space",
         "ifc_column", "ifc_beam"}
REL = {"inside_skin_volume", "outside_skin_volume", "net_inside_area", "area", "volume", "area_gross", "qto_area",
       "qto_volume", "surface_area", "profile_area", "area_top", "area_bottom", "edge_area", "holes_area", "volume_gross",
       "volume_net", "side_area_left", "side_area_right", "end_area"}
ABS = {"length", "height", "end_thickness", "ridge_height", "inches", "thickness", "perimeter", "top_elev", "bottom_elev", "width"}
REL |= {"area_net", "volume_net", "walls_area", "side_area", "top_area"}
ABS |= {"perimeter_net", "walls_perimeter", "floor_thickness", "depth", "perimeter_base", "height_max", "height_min"}
ALLOWED = EXACT | REL | ABS | {"value", "rounded", "parsed", "layer_volumes"}
REL_TOL, ABS_TOL = 1e-6, 1e-6


def load(paths):
    recs = {}
    for p in paths:
        for line in open(p, encoding="utf-8"):
            if line.strip():
                r = json.loads(line)
                recs[r["id"]] = r
    return recs


def check_golden(golden, cases):
    bad = []
    for cid, r in golden.items():
        if cid not in cases:
            bad.append((cid, "unknown case id"))
        extra = {k for k in r.get("out", {}) if base_key(k) not in ALLOWED}
        if extra:
            bad.append((cid, f"disallowed output keys {sorted(extra)}"))
        if isinstance(r.get("error"), str) and len(r["error"]) > 200:
            bad.append((cid, "error string longer than 200 chars"))
        if not r.get("build"):
            bad.append((cid, "missing build string"))
    return bad


def base_key(key):
    """w1_length -> length (per-wall keys of the room case)"""
    if len(key) > 3 and key[0] == "w" and key[1].isdigit() and key[2] == "_":
        return key[3:]
    return key


def same(key, g, d):
    key = base_key(key)
    if g is None or d is None:
        return g is d
    if key in EXACT:
        return g == d
    if key in REL:
        return abs(g - d) <= REL_TOL * max(abs(g), abs(d))
    if key in ABS:
        return abs(g - d) <= ABS_TOL
    return g == d


def diff_passes(a, b):
    q = []
    for cid in sorted(set(a) | set(b)):
        ra, rb = a.get(cid), b.get(cid)
        if ra is None or rb is None or {k: v for k, v in ra.items() if k != "ms"} != {k: v for k, v in rb.items() if k != "ms"}:
            q.append(cid)
    return q


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--cases", default="cases.jsonl")
    ap.add_argument("--golden", nargs="*", default=[])
    ap.add_argument("--dino")
    ap.add_argument("--check-golden", action="store_true")
    ap.add_argument("--pass-a")
    ap.add_argument("--pass-b")
    ap.add_argument("--report")
    a = ap.parse_args()
    cases = load([a.cases])
    if a.pass_a and a.pass_b:
        q = diff_passes(load([a.pass_a]), load([a.pass_b]))
        print(f"quarantined (differ between passes): {len(q)} {q[:10]}")
        return 1 if q else 0
    golden = load(sorted(sum((glob.glob(g) for g in a.golden), [])))
    bad = check_golden(golden, cases)
    for cid, why in bad:
        print(f"GOLDEN REJECT {cid}: {why}")
    print(f"golden records: {len(golden)} of {len(cases)} cases, {len(bad)} rejected")
    if a.check_golden or not a.dino:
        return 1 if bad else 0
    dino = load([a.dino])
    rows, ok, div, miss = [], 0, 0, 0
    for cid, g in sorted(golden.items()):
        d = dino.get(cid)
        if d is None:
            miss += 1
            rows.append({"id": cid, "why": "dino result missing"})
            continue
        if g.get("ok") != d.get("ok"):
            div += 1
            rows.append({"id": cid, "why": "outcome differs"})
            continue
        diffs = [f"{k}: archicad={v} dino={d.get('out', {}).get(k)}" for k, v in g.get("out", {}).items()
                 if not same(k, v, d.get("out", {}).get(k))]
        if diffs:
            div += 1
            rows.append({"id": cid, "why": "; ".join(diffs)})
        else:
            ok += 1
    print(f"match {ok}, diverge {div}, missing {miss}")
    if a.report:
        with open(a.report, "w", encoding="utf-8") as f:
            for r in rows:
                f.write(json.dumps(r) + "\n")
    return 1 if (div or miss or bad) else 0


if __name__ == "__main__":
    sys.exit(main())
