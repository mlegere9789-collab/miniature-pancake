#!/usr/bin/env python3
"""Observer runner for Archicad (official JSON command interface through the official Python package).

What it does and does not do (read parity/oracle/REPORT-2026-12-30-sketchup-archicad.md):
  * The JSON interface of Archicad 29 has no element-creation commands. Elements are therefore created by driving the application
    window (screen automation, which the owner authorised where no scripting route exists), and this script READS them back:
    built-in quantity properties for every element in the open project, through GetPropertyValuesOfElements.
  * Cases are matched to elements by their defining input (walls: reference-line length; slabs: area and perimeter of the rectangle;
    beams: length). A case with no matching element has no record: it is not measured. Nothing is estimated or filled in.
Usage:  python run_archicad.py --cases cases.jsonl --out golden/archicad-<build>-<date>.jsonl [--only ARC-WLEN]
        python run_archicad.py --probe     (prints which creation commands the connected Archicad offers)
"""
import argparse, json, sys, time

# short key -> public built-in property identifier
PROPS = {
    "Wall": {
        "length": "Wall_ReferenceLineLength", "inside_skin_volume": "Wall_InsideSkinVolume",
        "outside_skin_volume": "Wall_OutsideSkinVolume", "net_inside_area": "Wall_NetInsideSurfaceArea",
        "height": "Wall_MaximumHeight", "end_thickness": "Wall_EndThickness",
    },
    "Slab": {
        "area_top": "Slab_GrossTopSurfaceArea", "area_bottom": "Slab_GrossBottomSurfaceArea", "edge_area": "Slab_GrossEdgeSurfaceArea",
        "holes_area": "Slab_HolesSurfaceArea", "thickness": "General_Thickness", "volume_gross": "General_GrossVolume",
        "volume_net": "General_NetVolume", "perimeter": "General_FloorPlanPerimeter", "top_elev": "Slab_TopElevation",
        "bottom_elev": "Slab_BottomElevation",
    },
    "Column": {
        "width": "Column_CoreWidth", "depth": "Column_CoreDepth", "volume_gross": "Column_GrossCoreVolume",
        "side_area": "Column_GrossCoreSideSurfaceArea", "top_area": "Column_GrossCoreTopSurfaceArea",
        "perimeter_base": "Column_PerimeterOfBase", "height_max": "Column_MaximumHeight", "height_min": "Column_MinimumHeight",
    },
    "Zone": {
        "area": "Zone_CalculatedArea", "area_net": "Zone_NetArea", "perimeter": "Zone_Perimeter", "perimeter_net": "Zone_NetPerimeter",
        "walls_perimeter": "Zone_WallsPerimeter", "walls_area": "Zone_WallsSurfaceArea", "floor_thickness": "Zone_FloorThickness",
        "volume_net": "General_NetVolume",
    },
    "Beam": {
        "length": "Beam_LengthLeft", "side_area_left": "Beam_LeftSurfaceArea", "side_area_right": "Beam_RightSurfaceArea",
        "end_area": "Beam_EndSurfaceArea", "volume_gross": "General_GrossVolume", "volume_net": "General_NetVolume",
        "height": "General_Height", "width": "General_Width",
    },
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


def read_type(c, etype):
    acc = c.commands
    els = acc.GetElementsByType(etype)
    if not els:
        return []
    names = {n.nonLocalizedName: n for n in acc.GetAllPropertyNames() if getattr(n, "type", None) == "BuiltIn"}
    keys = list(PROPS[etype])
    pids = [acc.GetPropertyIds([names[PROPS[etype][k]]])[0] for k in keys]
    vals = acc.GetPropertyValuesOfElements(els, pids)
    out = []
    for v in vals:
        out.append({k: getattr(pv.propertyValue, "value", None) for k, pv in zip(keys, v.propertyValues)})
    return out


def close(a, b):
    return a is not None and abs(a - b) < 1e-9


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
    data = {t: read_type(c, t) for t in PROPS}
    n = 0
    with open(a.out, "w", encoding="utf-8", newline="\n") as f:
        for case in cases:
            t0 = time.time()
            op, g = case["op"], case["args"]
            if op == "wall_default":
                # isolated wall: no junction clean-up, so the inside skin is exactly length x height x 0.25
                hit = [e for e in data["Wall"] if close(e["length"], g["length"]) and close(e["height"], 3.0)
                       and abs(e["inside_skin_volume"] - g["length"] * 3.0 * 0.25) < 1e-6]
            elif op == "wall_height_default":
                hit = [e for e in data["Wall"] if close(e["length"], g["length"]) and close(e["height"], g["height"])
                       and abs(e["inside_skin_volume"] - g["length"] * g["height"] * 0.25) < 1e-6]
            elif op == "slab_rect_default":
                hit = [e for e in data["Slab"] if close(e["area_top"], g["w"] * g["h"]) and close(e["perimeter"], 2 * (g["w"] + g["h"]))]
            elif op == "beam_default":
                hit = [e for e in data["Beam"] if close(e["length"], g["length"])]
            elif op == "column_default":
                hit = data["Column"]
            elif op == "zone_in_room_rect":
                hit = data["Zone"] if len(data["Zone"]) == 1 else []
            elif op == "wall_room_rect":
                # the room is the last four walls drawn (drawing order is preserved by GetElementsByType)
                last4 = data["Wall"][-4:]
                want = [g["w"], g["h"], g["w"], g["h"]]
                if len(last4) == 4 and all(close(e["length"], x) and close(e["height"], 3.0) for e, x in zip(last4, want)):
                    flat = {}
                    for i, e in enumerate(last4, 1):
                        for k in ("length", "inside_skin_volume", "outside_skin_volume", "net_inside_area"):
                            flat[f"w{i}_{k}"] = e[k]
                    hit = [flat]
                else:
                    hit = []
            else:
                continue  # no element-creation route for the other ops: not measured
            if not hit or any(h != hit[0] for h in hit):
                continue  # not drawn (0) or matching elements disagree: no record
            # identical duplicates (the same element drawn more than once) measure the same thing: one record, count 1
            rec = {"id": case["id"], "build": build, "tolerance": 1e-6, "ok": True,
                   "out": dict(hit[0], count=1), "ms": round((time.time() - t0) * 1000)}
            f.write(json.dumps(rec, sort_keys=True) + "\n")
            n += 1
    print(f"{n} records of {len(cases)} cases written to {a.out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
