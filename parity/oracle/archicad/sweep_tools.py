#!/usr/bin/env python3
"""Try EVERY tool of the Archicad toolbox (Design, Viewpoint and Document groups) with default settings: select it, place it with plain clicks in a fresh area of the plan,
and record what it created (element types, counts) and every numeric built-in quantity the new elements report. Quantities are read over the JSON interface.
Output: golden-shaped jsonl  (id ARC-TOOL-<group>-<row>-<col>; out = counts and numeric properties; error = reason when nothing was created).
Usage: python sweep_tools.py OUT.jsonl
"""
import json, sys, time
import arc_gui as g
import run_archicad as R
from archicad import ACConnection

OUT = sys.argv[1]
ROWS = {"design": [149 + 21.4 * k for k in range(10)], "viewpoint": [378, 399, 420], "document": [460 + 20.9 * k for k in range(8)]}
COLS = (16, 47)
TOOLS = []
for grp, ys in ROWS.items():
    for ri, y in enumerate(ys):
        for ci, x in enumerate(COLS):
            TOOLS.append((grp, ri, ci, x, y))


def conn(tries=30):
    for _ in range(tries):
        g.clear_dialogs()
        c = ACConnection.connect()
        if c is not None:
            return c
        time.sleep(1.5)
    raise RuntimeError("no JSON connection")


def guids(c):
    return {str(e.elementId.guid): e for e in c.commands.GetAllElements()}


def numeric_props(c, els):
    acc = c.commands
    ids = acc.GetAllPropertyIdsOfElements(els, "BuiltIn")
    out = {}
    names = {}
    for n in acc.GetAllPropertyNames():
        if getattr(n, "type", None) == "BuiltIn":
            names[str(acc.GetPropertyIds([n])[0].propertyId.guid)] = n.nonLocalizedName
    return out, names


log = open(OUT + ".log", "w", encoding="utf-8")


def say(*a):
    s = " ".join(str(x) for x in a)
    print(s, flush=True)
    log.write(s + "\n")
    log.flush()


g.focus()
g.key("escape")
g.key("escape")
g.select_tool("arrow")
g.close_learning_center()
c = conn()
build = R.build_string(c.commands)
recs = []
k = 0
for grp, ri, ci, x, y in TOOLS:
    k += 1
    tid = f"ARC-TOOL-{grp}-{ri + 1:02d}-{ci + 1}"
    cx, cy = 150 + 90 * (k % 6), 210 + 90 * ((k // 6) % 6)
    t0 = time.time()
    try:
        c = conn()
        before = guids(c)
        # raw coordinate click on the toolbox cell
        g.focus()
        g.hclick(*g.P(x, y))
        time.sleep(0.4)
        g.pyautogui.moveTo(*g.P(700, 790))
        # place with plain clicks: one click, a second click nearby, a third, then finish
        for dx, dy in ((0, 0), (45, 0), (45, 35), (0, 35)):
            g.click(cx + dx, cy + dy)
        g.key("return")
        g.key("escape")
        g.key("escape")
        g.clear_dialogs()
        g.select_tool("arrow")
        c = conn()
        after = guids(c)
        new = [e for k_, e in after.items() if k_ not in before]
        types = {}
        if new:
            for tw in c.commands.GetTypesOfElements(new):
                t_ = tw.typeOfElement.elementType
                types[t_] = types.get(t_, 0) + 1
        out = {"created": len(new)}
        for t_, n_ in types.items():
            out["count_" + t_] = n_
        # every numeric built-in quantity for the first new element of each type
        if new:
            acc = c.commands
            by_type = {}
            for e, tw in zip(new, acc.GetTypesOfElements(new)):
                by_type.setdefault(tw.typeOfElement.elementType, []).append(e)
            names = {str(acc.GetPropertyIds([n])[0].propertyId.guid): n.nonLocalizedName for n in acc.GetAllPropertyNames() if getattr(n, "type", None) == "BuiltIn"}
            for t_, es in by_type.items():
                per = acc.GetAllPropertyIdsOfElements(es[:1], "BuiltIn")
                ids = list(per[0].propertyIdsOfElement.propertyIds) if per else []
                if not ids:
                    continue
                vals = acc.GetPropertyValuesOfElements(es[:1], ids)
                for pid, pv in zip(ids, vals[0].propertyValues):
                    v = getattr(getattr(pv, "propertyValue", None), "value", None)
                    if isinstance(v, (int, float)) and not isinstance(v, bool):
                        nm = names.get(str(pid.propertyId.guid), "prop")
                        out[f"{t_}.{nm}"] = round(float(v), 9)
        rec = {"id": tid, "build": build, "tolerance": 1e-6, "ok": len(new) > 0, "out": out, "ms": round((time.time() - t0) * 1000)}
        if not new:
            rec["error"] = "NothingCreated"
        recs.append(rec)
        say(tid, "created", len(new), types, round(time.time() - t0, 1), "s")
    except Exception as e:
        recs.append({"id": tid, "build": build, "tolerance": 1e-6, "ok": False, "error": type(e).__name__, "out": {}, "ms": round((time.time() - t0) * 1000)})
        say(tid, "ERROR", type(e).__name__, str(e)[:100])
        try:
            g.key("escape")
            g.key("escape")
            g.clear_dialogs()
            g.select_tool("arrow")
        except Exception:
            pass

with open(OUT, "w", encoding="utf-8", newline="\n") as f:
    for r in recs:
        f.write(json.dumps(r, sort_keys=True) + "\n")
say(len(recs), "tools tried,", sum(1 for r in recs if r["ok"]), "created at least one element")
