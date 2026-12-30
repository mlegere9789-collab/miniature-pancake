"""Shared harness for Blender Phase B families (observer side). Numbers/flags only.

Case file: one JSON per line {id, family, op, args}. Runner contract: env D8_CASES, D8_OUT,
optional D8_LIMIT, D8_ONLY (id prefix). Each case runs in a fresh factory-startup scene, in two
passes; records whose normalised output differs between passes are quarantined (written to
<out>.quarantine.jsonl, absent from golden).
"""
import json, os, sys, time, math, datetime

def build_string():
    import bpy
    return "blender-%s+%s" % (bpy.app.version_string, bpy.app.build_hash.decode())

def today():
    return datetime.date.today().isoformat()

def write_cases(path, cases):
    seen = set()
    with open(path, "w") as f:
        for c in cases:
            assert c["id"] not in seen, c["id"]; seen.add(c["id"])
            f.write(json.dumps(c, sort_keys=True, separators=(",", ":")) + "\n")
    return len(cases)

def clean(v, nd=7):
    """Make output JSON-safe: floats rounded to 7 significant-ish decimals, nan/inf as strings, short strings only."""
    if isinstance(v, bool) or v is None or isinstance(v, int): return v
    if isinstance(v, float):
        if math.isnan(v): return "nan"
        if math.isinf(v): return "inf" if v > 0 else "-inf"
        return float("%.7g" % v)
    if isinstance(v, str): return v[:190]
    if isinstance(v, dict): return {str(k)[:100]: clean(x) for k, x in v.items()}
    if isinstance(v, (list, tuple)): return [clean(x) for x in v]
    try: return [clean(x) for x in v]
    except TypeError: return str(v)[:190]

def reset():
    import bpy
    bpy.ops.wm.read_factory_settings(use_empty=True)

def run(handler, family):
    """handler(case)->dict out. Called inside a freshly reset empty scene."""
    import bpy
    cases_path = os.environ["D8_CASES"]; out_path = os.environ["D8_OUT"]
    limit = int(os.environ.get("D8_LIMIT", "0")); only = os.environ.get("D8_ONLY", "")
    build = build_string()
    cases = [json.loads(l) for l in open(cases_path) if l.strip()]
    if only: cases = [c for c in cases if c["id"].startswith(only)]
    if limit: cases = cases[:limit]
    passes = []
    for p in range(2):
        res = {}
        for c in cases:
            t0 = time.time()
            try:
                reset()
                out = clean(handler(c)); rec = {"ok": True, "error": None, "out": out}
            except Exception as e:
                rec = {"ok": False, "error": type(e).__name__, "out": {}}
            rec["ms"] = int((time.time() - t0) * 1000)
            res[c["id"]] = rec
        passes.append(res)
    good, bad = [], []
    for c in cases:
        a, b = passes[0][c["id"]], passes[1][c["id"]]
        rec = {"id": c["id"], "build": build, "tolerance": {"scale_rel": 1e-5, "abs": 1e-5}, **a}
        if (a["ok"], a["error"], a["out"]) == (b["ok"], b["error"], b["out"]): good.append(rec)
        else: bad.append(rec)
    with open(out_path, "w") as f:
        for r in good: f.write(json.dumps(r, sort_keys=True, separators=(",", ":")) + "\n")
    with open(out_path + ".quarantine.jsonl", "w") as f:
        for r in bad: f.write(json.dumps(r, sort_keys=True, separators=(",", ":")) + "\n")
    print("family=%s cases=%d golden=%d quarantined=%d build=%s" % (family, len(cases), len(good), len(bad), build))

def mesh_stats(obj, depsgraph=True):
    """counts, bbox, area, volume (signed, via triangulated bmesh), manifold flag, euler. Numbers only."""
    import bpy, bmesh
    from mathutils import Vector
    if depsgraph:
        dg = bpy.context.evaluated_depsgraph_get(); ev = obj.evaluated_get(dg); me = ev.to_mesh()
    else: me = obj.data
    bm = bmesh.new(); bm.from_mesh(me)
    nv, ne, nf = len(bm.verts), len(bm.edges), len(bm.faces)
    area = sum(f.calc_area() for f in bm.faces)
    vol = 0.0
    for f in bm.faces:
        vs = [l.vert.co for l in f.loops]
        for i in range(1, len(vs) - 1):
            vol += vs[0].dot(vs[i].cross(vs[i + 1])) / 6.0
    if nv:
        mn = [min(v.co[i] for v in bm.verts) for i in range(3)]; mx = [max(v.co[i] for v in bm.verts) for i in range(3)]
    else: mn = mx = [0, 0, 0]
    manifold = all(e.is_manifold for e in bm.edges) if ne else False
    out = {"v": nv, "e": ne, "f": nf, "tris": sum(len(f.verts) - 2 for f in bm.faces), "area": area, "vol": vol,
           "bmin": mn, "bmax": mx, "manifold": manifold, "euler": nv - ne + nf,
           "loose_v": sum(1 for v in bm.verts if not v.link_edges)}
    bm.free()
    if depsgraph: ev.to_mesh_clear()
    return out
