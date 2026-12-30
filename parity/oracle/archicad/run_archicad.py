#!/usr/bin/env python3
"""Observer runner for Archicad (official JSON command interface through the official Python package).

What it does and does not do (read parity/oracle/REPORT-2026-12-30-sketchup-archicad.md):
  * The JSON interface of Archicad 29 has no element-creation commands. Elements are therefore created by driving the application
    window (screen automation, which the owner authorised where no scripting route exists), and this script READS them back:
    built-in quantity properties for every element in the open project, through GetPropertyValuesOfElements.
  * Cases are matched to elements by their defining input (for walls: the reference-line length). A case with no matching element
    has no record: it is not measured. Nothing is estimated or filled in.
Usage:  python run_archicad.py --cases cases.jsonl --out golden/archicad-<build>-<date>.jsonl [--only ARC-WLEN]
        python run_archicad.py --probe     (prints which creation commands the connected Archicad offers)
"""
import argparse, json, sys, time

WALL_PROPS = {
    "length": "Wall_ReferenceLineLength",
    "inside_skin_volume": "Wall_InsideSkinVolume",
    "outside_skin_volume": "Wall_OutsideSkinVolume",
    "net_inside_area": "Wall_NetInsideSurfaceArea",
    "height": "Wall_MaximumHeight",
    "end_thickness": "Wall_EndThickness",
}


def connect():
    from archicad import ACConnection
    c = ACConnection.connect()
    if c is None:
        sys.exit("no Archicad JSON port found (is Archicad running with a project open?)")
    return c


def build_string(acc):
    p = acc.GetProductInfo()
    return f"{p[0]}.{p[1]}.{p[2]}"


def probe(c):
    import urllib.request
    res = {}
    for name in ("CreateColumns", "CreateSlabs", "CreateZones", "CreateWalls", "CreateMorphs", "CreateObjects"):
        d = json.dumps({"command": f"API.{name}", "parameters": {}}).encode()
        r = urllib.request.Request("http://127.0.0.1:19723", data=d, headers={"Content-Type": "application/json"})
        res[name] = json.loads(urllib.request.urlopen(r, timeout=20).read()).get("succeeded", False)
    print(json.dumps(res))


def read_walls(c):
    acc = c.commands
    els = acc.GetElementsByType("Wall")
    if not els:
        return []
    names = {n.nonLocalizedName: n for n in acc.GetAllPropertyNames() if getattr(n, "type", None) == "BuiltIn"}
    keys = list(WALL_PROPS)
    pids = [acc.GetPropertyIds([names[WALL_PROPS[k]]])[0] for k in keys]
    vals = acc.GetPropertyValuesOfElements(els, pids)
    out = []
    for v in vals:
        out.append({k: pv.propertyValue.value for k, pv in zip(keys, v.propertyValues)})
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--cases", default="cases.jsonl")
    ap.add_argument("--out")
    ap.add_argument("--only", default="")
    ap.add_argument("--probe", action="store_true")
    a = ap.parse_args()
    c = connect()
    if a.probe:
        probe(c)
        return 0
    cases = [json.loads(l) for l in open(a.cases, encoding="utf-8") if l.strip()]
    cases = [x for x in cases if x["id"].startswith(a.only)]
    build = build_string(c.commands)
    walls = read_walls(c)
    n = 0
    with open(a.out, "w", encoding="utf-8", newline="\n") as f:
        for case in cases:
            if case["op"] != "wall_default":
                continue  # no element-creation route for the other ops: not measured
            t0 = time.time()
            hit = [w for w in walls if abs(w["length"] - case["args"]["length"]) < 1e-9]
            if len(hit) != 1:
                continue  # not drawn (0) or ambiguous (>1): no record
            rec = {"id": case["id"], "build": build, "tolerance": 1e-6, "ok": True,
                   "out": dict(hit[0], count=len(hit)), "ms": round((time.time() - t0) * 1000)}
            f.write(json.dumps(rec, sort_keys=True) + "\n")
            n += 1
    print(f"{n} records of {len(cases)} cases written to {a.out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())

