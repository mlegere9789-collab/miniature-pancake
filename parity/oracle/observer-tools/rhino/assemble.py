"""Assemble the fresh Rhino observation into one repo-ready package (own code).
Publishes: command identifiers, option NAMES (identifiers), numbers, flags, counts, public API names/signatures.
Keeps LOCAL ONLY (never copied): menu labels, dialog titles, Options-page labels/text, screenshots."""
import json, os, glob, gzip, collections, re, sys, shutil

OUT = r"C:\Dino8Observer\fresh\out"
PKG = sys.argv[1]
os.makedirs(PKG, exist_ok=True)


def lines(p):
    return [json.loads(l) for l in open(p, encoding="utf-8") if l.strip()]


def write(name, recs):
    with open(os.path.join(PKG, name), "w", encoding="utf-8", newline="\n") as f:
        for r in recs:
            f.write(json.dumps(r, sort_keys=True, separators=(",", ":")) + "\n")
    return len(recs)


stats = {}
# 1. effect sweep (replace wrongly denied commands by the supplementary run)
sw = {}
for p in sorted(glob.glob(os.path.join(OUT, "sweep_[0-9].jsonl"))):
    for r in lines(p):
        sw[r["name"]] = r
for r in lines(os.path.join(OUT, "supp_sweep.jsonl")):
    if "skipped" not in r["out"] or r["name"] not in sw:
        sw[r["name"]] = r
recs = [sw[k] for k in sorted(sw, key=lambda n: sw[n]["id"])]
stats["sweep_commands"] = write("commands_effect_sweep.jsonl", recs)
stats["sweep_skipped"] = sum(1 for r in recs if "skipped" in r["out"])
stats["sweep_crashed"] = sum(1 for r in recs if r.get("error") == "RhinoCrashed")
stats["sweep_geometry_changing"] = sum(1 for r in recs if any(v.get("add") or v.get("rem") or v.get("mod") for v in r["out"].get("recipes", {}).values()))
# 2. prompt walk (dedupe by name, prefer the record with the most stages)
wk = {}
for p in sorted(glob.glob(os.path.join(OUT, "walk*.jsonl"))):
    if os.path.basename(p) == "test.jsonl":
        continue
    for r in lines(p):
        old = wk.get(r["name"])
        if old is None or len(json.dumps(r)) > len(json.dumps(old)):
            wk[r["name"]] = r
recs = [wk[k] for k in sorted(wk, key=lambda n: wk[n]["id"])]
stats["walk_commands"] = write("commands_prompt_walk.jsonl", recs)
stats["walk_with_options"] = sum(1 for r in recs if any(s["o"] for c in r["out"].get("ctx", {}).values() for s in c["stages"]))
stats["walk_skipped"] = sum(1 for r in recs if "skipped" in r["out"])
optnames = collections.Counter()
for r in recs:
    for c in r["out"].get("ctx", {}).values():
        for s in c["stages"]:
            for o in s["o"]:
                optnames[o] += 1
stats["distinct_option_names"] = len(optnames)
# 3. file I/O
io = lines(os.path.join(OUT, "io_sweep.jsonl"))
stats["io_formats"] = write("file_io_roundtrip.jsonl", io)
stats["io_written"] = sum(1 for r in io if r["out"].get("written"))
# 4. menu walk (ids and command identifiers only; no labels)
mw = {}
mp = os.path.join(OUT, "menu_walk3.jsonl")
if os.path.exists(mp):
    for r in lines(mp):
        mw[r["menu_id"]] = r
    def kind(c):
        return "win32" if c == "#32770" else "managed-ui" if c.startswith("HwndWrapper") else "other"
    for r in mw.values():
        d = r["out"].get("dialogs")
        if d:
            nd = {}
            for k, v in d.items():
                nd[kind(k)] = nd.get(kind(k), 0) + v
            r["out"]["dialogs"] = nd
    stats["menu_items_walked"] = write("menu_item_commands.jsonl", [mw[k] for k in sorted(mw)])
    stats["menu_items_ran_command"] = sum(1 for r in mw.values() if r["out"].get("commands"))
    stats["menu_items_dialog"] = sum(1 for r in mw.values() if r["out"].get("dialogs"))
# menu structure digest
tsv = [l.rstrip("\n").split("\t") for l in open(os.path.join(OUT, "menu_dump.tsv"), encoding="utf-8")]
top = collections.Counter()
for d, k, i, path in tsv:
    top[path.split("/")[1].replace("&", "") if path.count("/") >= 1 else path] += 1
stats["menu_entries"] = len(tsv)
stats["menu_leaf_items"] = sum(1 for t in tsv if t[1] == "item")
stats["menu_submenus"] = sum(1 for t in tsv if t[1] == "sub")
stats["menu_max_depth"] = max(int(t[0]) for t in tsv)
# 5. Options digest (no labels): per page index, control count + non-label values/toggles
dig = []
OPT = os.path.join(OUT, "options_pages2.jsonl") if os.path.exists(os.path.join(OUT, "options_pages2.jsonl")) else os.path.join(OUT, "options_pages.jsonl")
for i, l in enumerate(open(OPT, encoding="utf-8-sig")):
    if not l.strip():
        continue
    r = json.loads(l)
    vals = []
    ctrls = r["controls"]
    if isinstance(ctrls, dict):
        ctrls = [ctrls]
    ctrls = [c for c in (ctrls or []) if isinstance(c, dict)]
    r["controls"] = ctrls
    for c in ctrls:
        if c.get("sty") in (2, 3, 5, 6) and c.get("chk") is not None:
            vals.append({"k": "check", "v": c["chk"], "on": bool(c.get("en"))})
        elif c.get("sty") in (4, 9) and c.get("chk") is not None:
            vals.append({"k": "radio", "v": c["chk"], "on": bool(c.get("en"))})
        elif c.get("tog") is not None:
            vals.append({"k": "toggle", "v": c["tog"], "on": bool(c.get("en"))})
        elif c.get("v") not in (None, "") and len(str(c["v"])) <= 40:
            vals.append({"k": "value", "v": str(c["v"]), "on": bool(c.get("en"))})
    dig.append({"id": "RHN-OPT-%04d" % (i + 1), "depth": r["page"].count("/") - 1, "controls": len(r["controls"]), "settings": vals})
stats["options_pages"] = write("options_defaults_digest.jsonl", dig)
stats["options_settings"] = sum(len(d["settings"]) for d in dig)
# 6. API surface (gzip)
src = os.path.join(OUT, "api_surface.jsonl")
with open(src, "rb") as fi, gzip.open(os.path.join(PKG, "api_surface.jsonl.gz"), "wb", 9) as fo:
    shutil.copyfileobj(fi, fo)
api = lines(src)
stats["api_assemblies"] = len(api[0]["assemblies"])
stats["api_types"] = len(api) - 1
stats["api_members"] = sum(len(r.get("m", [])) for r in api[1:])
stats["rhinocommon_types"] = sum(1 for r in api[1:] if r.get("asm") == "RhinoCommon")
json.dump(stats, open(os.path.join(PKG, "stats.json"), "w"), indent=1, sort_keys=True)
print(json.dumps(stats, indent=1, sort_keys=True))
json.dump(optnames.most_common(), open(os.path.join(PKG, "option_name_frequency.json"), "w"))
