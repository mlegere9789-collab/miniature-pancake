#!/usr/bin/env python3
"""Draw every case of arc_cases.observed_cases() in the Archicad window (arc_gui), read the NEW elements back over the JSON interface by diffing element ids,
and write one golden record per case. Cases that cannot be verified (wrong element count or wrong extent) are logged and skipped, never guessed.
Usage: python observe_archicad.py OUT.jsonl [ONLY_PREFIX]
"""
import json, math, sys, time
import arc_gui as g
import arc_cases as A
import run_archicad as R
from archicad import ACConnection

OUT = sys.argv[1]
ONLY = sys.argv[2] if len(sys.argv) > 2 else ""
LOG = open(OUT + ".log", "w", encoding="utf-8")


def log(*a):
    s = " ".join(str(x) for x in a)
    print(s, flush=True)
    LOG.write(s + "\n")
    LOG.flush()


def conn(tries=40):
    for _ in range(tries):
        g.clear_dialogs()
        c = ACConnection.connect()
        if c is not None:
            return c
        time.sleep(1.5)
    raise RuntimeError("no JSON connection")


def guid_set(c):
    return {str(e.elementId.guid) for e in c.commands.GetAllElements()}


def new_of_type(c, etype, before):
    return [e for e in c.commands.GetElementsByType(etype) if str(e.elementId.guid) not in before]


def read_els(c, etype, els):
    acc = c.commands
    if not els:
        return []
    names = {n.nonLocalizedName: n for n in acc.GetAllPropertyNames() if getattr(n, "type", None) == "BuiltIn"}
    keys = list(R.PROPS[etype])
    pids = [acc.GetPropertyIds([names[R.PROPS[etype][k]]])[0] for k in keys]
    vals = acc.GetPropertyValuesOfElements(els, pids)
    return [{k: getattr(pv.propertyValue, "value", None) for k, pv in zip(keys, v.propertyValues)} for v in vals]


def bbox(c, els):
    bb = [b.boundingBox2D for b in c.commands.Get2DBoundingBoxes(els)]
    return (min(b.xMin for b in bb), min(b.yMin for b in bb), max(b.xMax for b in bb), max(b.yMax for b in bb))


# ---------------- layout of cases on the plan (frame units, window relative) ----------------
COL0, COLW, ROW0, ROWH, NCOL, NROW = 130, 90, 150, 100, 7, 6
import os
cursor = [0, int(os.environ.get("D8_START_ROW", "0"))]


def alloc(width):
    col, row = cursor
    if col + width > NCOL:
        col, row = 0, row + 1
    if row >= NROW:
        raise RuntimeError("plan full")
    cursor[0], cursor[1] = col + width, row
    return COL0 + COLW * col, ROW0 + ROWH * row + 50


# ---------------- drawing primitives ----------------
def start_tool(tool):
    g.select_tool(tool)


def tracker_segment(dist, ang):
    """angle field via the A shortcut, distance field via D, Return places the node (verified in the window: 1 m at 60 degrees gives the expected extents)"""
    g.typ("a")
    g.typ(f"{ang}")
    g.typ("d")
    g.typ(f"{int(round(dist * 1000))}")
    g.key("return")


def draw_wall_chain(sx, sy, segs):
    start_tool("wall")
    g.click(sx, sy)
    for i, (dist, ang) in enumerate(segs):
        g.move(sx + 25 + 7 * i, sy - 10)   # a fresh mouse movement is needed to wake the tracker of each new segment
        g.move(sx + 29 + 7 * i, sy - 12)
        tracker_segment(dist, ang)
    g.key("escape")
    g.clear_dialogs()
    g.escape_to_arrow()


def draw_wall_single(sx, sy, length):
    draw_wall_chain(sx, sy, [[length, 0]])


def draw_slab(sx, sy, w, h):
    start_tool("slab")
    g.click(sx, sy)
    g.move(sx + 30, sy + 30)
    g.typ(f"{int(round(w * 1000))}")
    g.key("tab")
    g.typ(f"{int(round(h * 1000))}")
    g.key("return")
    g.key("escape")
    g.clear_dialogs()
    g.escape_to_arrow()


def draw_beam(sx, sy, length):
    start_tool("beam")
    g.click(sx, sy)
    g.move(sx + 25, sy)
    g.typ(f"{int(round(length * 1000))}")
    g.key("return")
    g.key("escape")
    g.clear_dialogs()
    g.escape_to_arrow()


def draw_column(sx, sy):
    start_tool("column")
    g.click(sx, sy)
    g.key("escape")
    g.clear_dialogs()
    g.escape_to_arrow()


def place_zone(zx, zy):
    start_tool("zone")
    g.click(zx, zy)
    time.sleep(0.8)
    g.clear_dialogs()
    g.click(zx, zy)  # label position
    g.key("escape")
    g.clear_dialogs()
    g.escape_to_arrow()


def expected_chain_extent(segs, closed):
    x = y = 0.0
    xs, ys = [0.0], [0.0]
    for d, a in segs:
        x += d * math.cos(math.radians(a))
        y += d * math.sin(math.radians(a))
        xs.append(x)
        ys.append(y)
    return (min(xs), min(ys), max(xs), max(ys)), (round(x, 6), round(y, 6))


# ---------------- the run ----------------
c = conn()
build = R.build_string(c.commands)
g.focus()
g.close_learning_center()
records, skipped = [], []

# calibration: two 1 m walls at different mouse positions give the model-to-screen mapping (frame units)
cal = []
for (sx, sy) in ((700, 140), (600, 170)):
    b0 = guid_set(c)
    draw_wall_single(sx, sy, 1.0)
    c = conn()
    ws = new_of_type(c, "Wall", b0)
    if len(ws) != 1:
        log("calibration failed", len(ws))
        sys.exit(2)
    bx = bbox(c, ws)
    cal.append(((sx, sy), bx))
(sx1, sy1), b1 = cal[0]
(sx2, sy2), b2 = cal[1]
AX = (sx2 - sx1) / (b2[0] - b1[0])
AY = (sy2 - sy1) / (b2[1] - b1[1])
log("calibration frame px per metre x/y:", round(AX, 3), round(AY, 3))


def model_to_frame(X, Y):
    return sx1 + (X - b1[0]) * AX, sy1 + (Y - b1[1]) * AY


for case in A.observed_cases():
    if ONLY and not case["id"].startswith(tuple(ONLY.split(","))):
        continue
    t0 = time.time()
    try:
        sx, sy = alloc(A.cell_width(case))
        c = conn()
        before = guid_set(c)
        op, a = case["op"], case["args"]
        out = None
        if op == "wall_default":
            draw_wall_single(sx, sy, a["length"])
            c = conn()
            ws = new_of_type(c, "Wall", before)
            if len(ws) != 1:
                raise RuntimeError(f"expected 1 wall, got {len(ws)}")
            out = dict(read_els(c, "Wall", ws)[0], count=1)
        elif op == "wall_chain":
            segs = a["segs"]
            draw_wall_chain(sx, sy, segs)
            c = conn()
            ws = new_of_type(c, "Wall", before)
            exp_n = len(segs)
            if len(ws) != exp_n:
                raise RuntimeError(f"expected {exp_n} walls, got {len(ws)}")
            rows = read_els(c, "Wall", ws)
            for r_, (d, _) in zip(rows, segs):
                if abs(r_["length"] - d) > 1e-6:
                    raise RuntimeError(f"wall length {r_['length']} != typed {d}")
            ext, _end = expected_chain_extent(segs, a.get("closed"))
            bx = bbox(c, ws)
            if abs((bx[2] - bx[0]) - (ext[2] - ext[0])) > 0.7 or abs((bx[3] - bx[1]) - (ext[3] - ext[1])) > 0.7:
                raise RuntimeError(f"extent {round(bx[2]-bx[0],2)}x{round(bx[3]-bx[1],2)} != expected {round(ext[2]-ext[0],2)}x{round(ext[3]-ext[1],2)}")
            out = {"count": exp_n}
            for i, r_ in enumerate(rows, 1):
                for k in ("length", "inside_skin_volume", "outside_skin_volume", "net_inside_area"):
                    out[f"w{i}_{k}"] = r_[k]
            if a.get("zone"):
                bx = bbox(c, ws)
                zx, zy = model_to_frame((bx[0] + bx[2]) / 2, (bx[1] + bx[3]) / 2)
                zb = guid_set(c)
                place_zone(zx, zy)
                c = conn()
                zs = new_of_type(c, "Zone", zb)
                if len(zs) == 1:
                    z = read_els(c, "Zone", zs)[0]
                    for k, v in z.items():
                        out[f"z_{k}"] = v
                else:
                    log(case["id"], "zone not created", len(zs))
        elif op == "slab_rect_default":
            draw_slab(sx, sy, a["w"], a["h"])
            c = conn()
            es = new_of_type(c, "Slab", before)
            if len(es) != 1:
                raise RuntimeError(f"expected 1 slab, got {len(es)}")
            out = dict(read_els(c, "Slab", es)[0], count=1)
            if abs(out["area_top"] - a["w"] * a["h"]) > 1e-6 or abs(out["perimeter"] - 2 * (a["w"] + a["h"])) > 1e-6:
                raise RuntimeError(f"slab area {round(out['area_top'],4)} != typed {a['w']*a['h']}")
        elif op == "beam_default":
            draw_beam(sx, sy, a["length"])
            c = conn()
            es = new_of_type(c, "Beam", before)
            if len(es) != 1:
                raise RuntimeError(f"expected 1 beam, got {len(es)}")
            out = dict(read_els(c, "Beam", es)[0], count=1)
            if abs(out["length"] - a["length"]) > 1e-6:
                raise RuntimeError(f"beam length {out['length']} != typed {a['length']}")
        elif op == "column_default":
            draw_column(sx, sy)
            c = conn()
            es = new_of_type(c, "Column", before)
            if len(es) != 1:
                raise RuntimeError(f"expected 1 column, got {len(es)}")
            out = dict(read_els(c, "Column", es)[0], count=1)
        rec = {"id": case["id"], "build": build, "tolerance": 1e-6, "ok": True, "out": out, "ms": round((time.time() - t0) * 1000)}
        records.append(rec)
        log("OK  ", case["id"], round(time.time() - t0, 1), "s")
    except Exception as e:
        skipped.append((case["id"], str(e)[:150]))
        log("SKIP", case["id"], str(e)[:150])
        try:
            g.clear_dialogs()
            g.escape_to_arrow()
        except Exception:
            pass

with open(OUT, "w", encoding="utf-8", newline="\n") as f:
    for r_ in records:
        f.write(json.dumps(r_, sort_keys=True) + "\n")
log(f"{len(records)} records, {len(skipped)} skipped")
