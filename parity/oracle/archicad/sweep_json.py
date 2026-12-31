#!/usr/bin/env python3
"""Call EVERY command of the Archicad JSON interface once (all 73 in the 29.3000 package) against the open project and record, per command:
status (ok / error type / not attempted + reason), the result type name and element count. Counts and flags only (no vendor data kept).
Usage: python sweep_json.py OUT.jsonl
"""
import inspect, json, sys, time
from archicad import ACConnection
from archicad.releases.ac29 import b3000commands as M

OUT = sys.argv[1]
c = ACConnection.connect()
acc, act = c.commands, c.types
Cmd = M.Commands
names = [n for n, f in inspect.getmembers(Cmd, inspect.isfunction) if not n.startswith("_")]
build = acc.GetProductInfo()
build = f"{build[0]}.{build[1]}.{build[2]}"

els = acc.GetAllElements()
all_props = acc.GetAllPropertyIds()
prop_ids = all_props[:6]
ATTR_TYPES = {"GetBuildingMaterialAttributes": "BuildingMaterial", "GetCompositeAttributes": "Composite", "GetFillAttributes": "Fill",
              "GetLayerAttributes": "Layer", "GetLayerCombinationAttributes": "LayerCombination", "GetLineAttributes": "Line",
              "GetPenTableAttributes": "PenTable", "GetProfileAttributes": "Profile", "GetSurfaceAttributes": "Surface",
              "GetZoneCategoryAttributes": "ZoneCategory", "GetProfileAttributePreview": "Profile"}


def wrap_attrs(atype, limit=5):
    heads = acc.GetAttributesByType(atype)
    return [act.AttributeIdWrapperItem(h.attributeId) for h in heads[:limit]]


def nav_items(tree_type="ProjectMap"):
    tree = acc.GetNavigatorItemTree(act.NavigatorTreeId(type=tree_type))
    return tree


def first_nav_ids(limit=3):
    t = nav_items()
    out = []

    def walk(n):
        if len(out) >= limit:
            return
        iid = getattr(n, "navigatorItemId", None) or getattr(getattr(n, "navigatorItem", None), "navigatorItemId", None)
        if iid is not None:
            out.append(iid)
        for ch in (getattr(n, "children", None) or []):
            walk(ch)
    root = getattr(t, "rootItem", None)
    if root is not None:
        walk(root)
    return out


def args_for(name):
    """best-effort arguments; returns (args, reason_if_not_attempted)"""
    s = inspect.signature(getattr(Cmd, name))
    ps = [p for p in s.parameters if p != "self"]
    if not ps:
        return [], None
    if name in ATTR_TYPES:
        w = wrap_attrs(ATTR_TYPES[name])
        if not w:
            return None, "no attributes of that type in the project"
        return ([w, 64, 64, None] if name == "GetProfileAttributePreview" else [w]), None
    if name == "GetAttributesByType":
        return ["Composite"], None
    if name == "GetAttributeFolderStructure":
        return ["Composite"], None
    if name == "GetElementsByType":
        return ["Wall"], None
    if name in ("Get2DBoundingBoxes", "Get3DBoundingBoxes", "GetTypesOfElements", "GetComponentsOfElements"):
        return [els[:5]], None
    if name == "GetAllPropertyIds" or name == "GetAllPropertyGroupIds":
        return ["BuiltIn"], None
    if name == "GetAllPropertyIdsOfElements":
        return [els[:5], "BuiltIn"], None
    if name == "GetPropertyValuesOfElements":
        return [els[:5], prop_ids, None], None
    if name == "GetDetailsOfProperties" or name == "GetPropertyDefinitionAvailability":
        return [prop_ids if name == "GetDetailsOfProperties" else [p.propertyId for p in prop_ids]], None
    if name == "GetPropertyGroups":
        return [acc.GetAllPropertyGroupIds("BuiltIn")[:3]], None
    if name == "GetClassificationSystems":
        return [acc.GetClassificationSystemIds()[:2]], None
    if name == "GetAllClassificationsInSystem":
        ids = acc.GetClassificationSystemIds()
        return ([ids[0].classificationSystemId], None) if ids else (None, "no classification systems")
    if name == "GetClassificationsOfElements":
        return [els[:3], acc.GetClassificationSystemIds()[:1]], None
    if name == "GetSelectedElements":
        return [None, None], None
    if name == "GetElementsRelatedToZones":
        z = acc.GetElementsByType("Zone")
        return ([z[:2], ["Wall"]], None) if z else (None, "no zone in the project")
    if name == "GetNavigatorItemTree":
        return [act.NavigatorTreeId(type="ProjectMap")], None
    if name in ("GetNavigatorItemsType", "GetStoryNavigatorItems", "GetSectionNavigatorItems", "GetElevationNavigatorItems",
                "GetInteriorElevationNavigatorItems", "GetDetailNavigatorItems", "GetWorksheetNavigatorItems", "GetDocument3DNavigatorItems",
                "GetBuiltInContainerNavigatorItems"):
        ids = first_nav_ids()
        return ([[act.NavigatorItemIdWrapper(i) for i in ids]], None) if ids else (None, "no navigator items resolved")
    if name == "IsAddOnCommandAvailable":
        return [act.AddOnCommandId("Nothing", "Nothing")], None
    return None, "arguments need project objects this sweep does not build (see sweep notes)"


records, summary = [], {"ok": 0, "error": 0, "skipped": 0}
for n in names:
    rec = {"id": f"ARC-JSON-{n}", "build": build, "tolerance": 0, "ok": True, "out": {}, "ms": 0}
    t0 = time.time()
    try:
        a, why = args_for(n)
    except Exception as e:
        a, why = None, f"argument setup failed: {type(e).__name__}"
    if a is None:
        rec["ok"] = False
        rec["error"] = "NotAttempted"
        rec["out"] = {"attempted": 0}
        rec["reason"] = why
        summary["skipped"] += 1
    else:
        try:
            r = getattr(acc, n)(*a)
            rec["out"] = {"attempted": 1, "result_len": len(r) if hasattr(r, "__len__") and not isinstance(r, str) else 1, "result_none": r is None}
            summary["ok"] += 1
        except Exception as e:
            rec["ok"] = False
            rec["error"] = type(e).__name__
            rec["out"] = {"attempted": 1}
            summary["error"] += 1
    rec["ms"] = round((time.time() - t0) * 1000)
    records.append(rec)
    print(("ok   " if rec["ok"] else ("skip " if rec.get("error") == "NotAttempted" else "err  ")), n, rec.get("error", ""), rec.get("reason", ""), flush=True)

with open(OUT, "w", encoding="utf-8", newline="\n") as f:
    for r in records:
        f.write(json.dumps(r, sort_keys=True) + "\n")
print(len(records), "commands:", summary)
