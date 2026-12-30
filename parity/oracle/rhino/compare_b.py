#!/usr/bin/env python3
"""Compare Dino 8 results against Rhino golden records for corpus B (cases_b.jsonl), with a tolerance class per family and key.

Same contract as compare.py (golden schema check G2, then Dino 8 vs golden), extended with classes the first corpus did not need.
Classes are FIXED here and are changed only by the reviewer with a written reason (CLEANROOM.md rule 3). Never widen one to make a case pass.

  exact    ==                                   counts, flags, enumerated results, topology numbers
  pure     rel 1e-9, abs 1e-12                  closed-form double math: curve/surface evaluation, derivatives, unit scales
  kernel   rel 1e-4, abs = document tolerance   area, volume, length (as compare.py)
  pos      abs = document tolerance             points, bounding boxes, closest points and distances
  unit3    abs 1e-6                             unit normals, directions, curve/line parameters
  zero     dino <= golden + 1e-9                deviation after an edit that is exact in theory (knot insertion, degree elevation)
  dev      dino <= golden + document tolerance  deviation after an approximating edit (rebuild, fit, tolerance-limited knot removal):
                                                Dino 8 must not be worse than the reference by more than the document tolerance
  mesh     rel 2e-2                             area/volume of a mesh made by the program's own mesher from a brep (the mesher is an
                                                approximation; the golden stores the value and this window is the reviewer's, not Dino 8's)
  info     reported, never a divergence         vertex/face counts of mesher output that the mesh class cannot make exact; listed in
                                                the report so that a reviewer can promote them to exact once the mesher is specified
Points lists compare unordered (sorted) except for the ordered ops below. A record with error "RunnerApiError" is a defect of the
Observer's runner and is rejected by --check-golden.
"""
import argparse, glob, json, math, sys

KEY_CLASS = {
    "area": "kernel", "volume": "kernel", "length": "kernel",
    "bbox": "pos", "points": "pos", "point": "pos", "dist": "pos",
    "normals": "unit3", "dir": "unit3", "t": "unit3", "tfrac": "unit3",
    "d1": "pure", "domain": "pure", "value": "pure",
    "maxdev": "dev",
}
# keys not listed above are compared exactly (counts, flags)
FAMILY_CLASS = {
    "curve_eval": {"points": "pure", "bbox": "pos"},
    "surface_eval": {"points": "pure"},
    "knot_edit": {"maxdev": "zero"},
    "degree_edit": {"maxdev": "zero"},
    "surface_edit": {"maxdev": "zero"},
    "units": {"value": "pure", "volume": "kernel", "area": "kernel"},
}
OP_CLASS = {
    "knot_remove": {"maxdev": "dev"},
    "crv_rebuild": {"maxdev": "dev"},
    "crv_fit": {"maxdev": "dev"},
    "srf_rebuild": {"maxdev": "dev"},
    "mesh_brep": {"area": "mesh", "volume": "mesh", "mesh_vertices": "info", "mesh_faces": "info"},
    "mesh_boolean": {"mesh_faces": "info"},
    "srf_cyl_patch": {"points": "pure"},
}
ORDERED_OPS = {"crv_eval", "srf_eval", "srf_cyl_patch"}
ALLOWED_OUT_KEYS = {
    "area", "volume", "bbox", "valid", "solid", "faces", "edges", "vertices", "euler", "count", "points", "length", "degree", "ctrlpts",
    "knotcount", "rational", "closed", "ok", "maxdev", "domain", "d1", "normals", "ctrlpts_u", "ctrlpts_v", "degreeu", "degreev", "pieces",
    "mesh_vertices", "mesh_faces", "subd_faces", "subd_edges", "subd_vertices", "dist", "point", "t", "tfrac", "dir", "hit", "overlaps", "value",
}
REL = {"kernel": 1e-4, "pure": 1e-9, "mesh": 2e-2}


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
        if r.get("error") == "RunnerApiError":
            bad.append((cid, "runner defect (RunnerApiError): fix the public-API call in run_rhino_b.py and re-run"))
        extra = set(r.get("out", {})) - ALLOWED_OUT_KEYS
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


def class_of(case, key):
    return (OP_CLASS.get(case["op"], {}).get(key) or FAMILY_CLASS.get(case["family"], {}).get(key) or KEY_CLASS.get(key) or "exact")


def close(a, b, rel, absol):
    return abs(a - b) <= max(absol, rel * max(abs(a), abs(b)))


def flat(x):
    if isinstance(x, (list, tuple)):
        for y in x:
            yield from flat(y)
    else:
        yield x


def cmp_value(cls, g, d, tol, ordered):
    """True when Dino value d agrees with golden value g under class cls."""
    if cls in ("exact", "info"):
        return g == d
    if cls == "zero":
        return d is not None and g is not None and d <= g + 1e-9
    if cls == "dev":
        return d is not None and g is not None and d <= g + tol
    rel, absol = {"pure": (1e-9, 1e-12), "kernel": (1e-4, tol), "mesh": (2e-2, 0.0), "pos": (0.0, tol), "unit3": (0.0, 1e-6)}[cls]
    if isinstance(g, list):
        if not isinstance(d, list) or len(g) != len(d):
            return False
        if not ordered and g and isinstance(g[0], list):
            g, d = sorted(g), sorted(d)
        gf, df = list(flat(g)), list(flat(d))
        return len(gf) == len(df) and all(close(x, y, rel, absol) for x, y in zip(gf, df))
    if g is None or d is None:
        return g == d
    return close(g, d, rel, absol)


def compare_record(case, g, d):
    """Return (divergences, info_diffs) for one case."""
    tol = float(g.get("tolerance", 0.001))
    div, info = [], []
    ordered = case["op"] in ORDERED_OPS
    for k, gv in g["out"].items():
        dv = d.get("out", {}).get(k)
        cls = class_of(case, k)
        ok = dv is not None and cmp_value(cls, gv, dv, tol, ordered) if gv is not None else dv is None
        if not ok:
            (info if cls == "info" else div).append(f"{k}[{cls}]: rhino={gv} dino={dv}")
    return div, info


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--cases", default="cases_b.jsonl")
    ap.add_argument("--golden", nargs="+", required=True)
    ap.add_argument("--dino")
    ap.add_argument("--check-golden", action="store_true")
    ap.add_argument("--report")
    a = ap.parse_args()
    cases = load([a.cases])
    golden = load(sorted(sum((glob.glob(g) for g in a.golden), [])))
    bad = check_golden(golden, cases)
    for cid, why in bad:
        print(f"GOLDEN REJECT {cid}: {why}")
    print(f"golden records: {len(golden)} of {len(cases)} cases, {len(bad)} rejected")
    if a.check_golden or not a.dino:
        return 1 if bad else 0
    dino = load([a.dino])
    rows, n_ok, n_div, n_missing, n_info = [], 0, 0, 0, 0
    for cid, g in sorted(golden.items()):
        c = cases[cid]
        d = dino.get(cid)
        if d is None:
            n_missing += 1
            rows.append((cid, "dino result missing", c["family"]))
            continue
        if g.get("ok") != d.get("ok"):
            n_div += 1
            rows.append((cid, f"outcome differs: rhino ok={g.get('ok')} ({g.get('error')}), dino ok={d.get('ok')} ({d.get('error')})", c["family"]))
            continue
        if not g.get("ok"):
            n_ok += 1
            continue
        div, info = compare_record(c, g, d)
        if info:
            n_info += 1
        if div:
            n_div += 1
            rows.append((cid, "; ".join(div), c["family"]))
        else:
            n_ok += 1
    print(f"match {n_ok}, diverge {n_div}, missing {n_missing}, records with informational-only differences {n_info}")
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
