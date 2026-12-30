#!/usr/bin/env python3
"""Compare Dino 8 results against SketchUp golden records, check golden shape, and diff two observation passes.

Inputs (JSON lines, one record per case id):
  --golden  golden/*.jsonl   written by run_sketchup.rb on the owner's SketchUp
  --dino    dino_results.jsonl written by the Dino 8 case runner (same cases.jsonl, same record shape)
  --pass-a/--pass-b          two observation passes of the same corpus: ids whose records differ are quarantined (not averaged)
Record: {"id","build","tolerance","ok","error","out":{...},"ms"}   (lengths in inches)

Tolerance classes are FIXED here (PLAN.md). They are changed only by the reviewer with a written reason. Never widen them to make a case pass.
  exact      : counts, flags, enumerated results
  rel 1e-6   : lengths, areas, volumes, angles, camera numbers (absolute floor 1e-4 inch near the geometry tolerance)
"""
import argparse, glob, json, sys

EXACT_KEYS = {"faces", "edges", "vertices", "faces_up", "faces_found", "groups", "instances", "definitions", "soft", "smooth", "hidden",
              "visible", "manifold", "created", "result", "solid_a", "solid_b", "parsed", "perspective", "obj_v", "obj_f", "stl_facets",
              "dxf_3dface", "dxf_line", "dxf_polyline", "dxf_total", "bytes_nonzero", "str_len"}
REL_KEYS = {"area", "area2", "volume", "vol_a", "vol_b", "inches", "roundtrip", "fov", "height", "pick_center_dot", "halfangle_x",
            "halfangle_y"}
VEC_KEYS = {"dir", "up", "xaxis", "normal", "bbox"}
ALLOWED = EXACT_KEYS | REL_KEYS | VEC_KEYS
REL = 1e-6
ABS_FLOOR = 1e-4


def load(paths):
    recs = {}
    for p in paths:
        for line in open(p, encoding="utf-8"):
            line = line.strip()
            if line:
                r = json.loads(line)
                recs[r["id"]] = r
    return recs


def check_golden(golden, cases):
    bad = []
    for cid, r in golden.items():
        if cid not in cases:
            bad.append((cid, "unknown case id"))
        extra = set(r.get("out", {})) - ALLOWED
        if extra:
            bad.append((cid, f"disallowed output keys {sorted(extra)}"))
        for k, v in r.items():
            if k not in ("id", "ok", "error", "tolerance", "build", "out", "ms") and not isinstance(v, (int, float, bool)):
                bad.append((cid, f"unexpected field {k}"))
        if isinstance(r.get("error"), str) and len(r["error"]) > 200:
            bad.append((cid, "error string longer than 200 chars"))
        if not r.get("build"):
            bad.append((cid, "missing build string"))
    return bad


def close_len(a, b):
    """relative 1e-6 with an absolute floor of 1e-4 inch for values that are themselves near zero"""
    if a is None or b is None:
        return a is b
    return abs(a - b) <= max(REL * max(abs(a), abs(b)), ABS_FLOOR if max(abs(a), abs(b)) < 1.0 else 0.0)


def cmp_key(key, g, d):
    if key in EXACT_KEYS:
        return g == d
    if key in REL_KEYS:
        return close_len(g, d)
    if key in VEC_KEYS:
        return isinstance(g, list) and isinstance(d, list) and len(g) == len(d) and all(close_len(x, y) for x, y in zip(g, d))
    return g == d


def diff_passes(a, b):
    """ids whose record differs between two passes (ignoring wall-clock ms): quarantined"""
    q = []
    for cid in sorted(set(a) | set(b)):
        ra, rb = a.get(cid), b.get(cid)
        if ra is None or rb is None:
            q.append(cid)
            continue
        ka = {k: v for k, v in ra.items() if k != "ms"}
        kb = {k: v for k, v in rb.items() if k != "ms"}
        if ka != kb:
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
    ap.add_argument("--quarantine-out")
    ap.add_argument("--report")
    a = ap.parse_args()
    cases = load([a.cases])
    if a.pass_a and a.pass_b:
        q = diff_passes(load([a.pass_a]), load([a.pass_b]))
        print(f"quarantined (differ between passes): {len(q)}")
        if a.quarantine_out:
            with open(a.quarantine_out, "w", encoding="utf-8") as f:
                for cid in q:
                    f.write(json.dumps({"id": cid}) + "\n")
        return 1 if q else 0
    golden = load(sorted(sum((glob.glob(g) for g in a.golden), [])))
    bad = check_golden(golden, cases)
    for cid, why in bad:
        print(f"GOLDEN REJECT {cid}: {why}")
    print(f"golden records: {len(golden)} of {len(cases)} cases, {len(bad)} rejected")
    if a.check_golden or not a.dino:
        return 1 if bad else 0
    dino = load([a.dino])
    rows, n_ok, n_div, n_missing = [], 0, 0, 0
    for cid, g in sorted(golden.items()):
        d = dino.get(cid)
        if d is None:
            n_missing += 1
            rows.append((cid, "dino result missing", cases[cid]["family"]))
            continue
        if g.get("ok") != d.get("ok"):
            n_div += 1
            rows.append((cid, f"outcome differs: sketchup ok={g.get('ok')} ({g.get('error')}), dino ok={d.get('ok')} ({d.get('error')})", cases[cid]["family"]))
            continue
        if not g.get("ok"):
            n_ok += 1
            continue
        diffs = []
        for k, gv in g["out"].items():
            dv = d.get("out", {}).get(k)
            if not cmp_key(k, gv, dv):
                diffs.append(f"{k}: sketchup={gv} dino={dv}")
        if diffs:
            n_div += 1
            rows.append((cid, "; ".join(diffs), cases[cid]["family"]))
        else:
            n_ok += 1
    print(f"match {n_ok}, diverge {n_div}, missing {n_missing}")
    fam = {}
    for _, _, f in rows:
        fam[f] = fam.get(f, 0) + 1
    print("divergences by family:", fam)
    if a.report:
        with open(a.report, "w", encoding="utf-8") as f:
            for cid, why, fm in rows:
                f.write(json.dumps({"id": cid, "family": fm, "why": why}) + "\n")
    return 1 if (n_div or n_missing or bad) else 0


if __name__ == "__main__":
    sys.exit(main())
