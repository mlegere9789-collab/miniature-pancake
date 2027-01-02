#!/usr/bin/env python3
"""Picks the rows of the census165 family from the Register (python 3.9, standard library only) and writes censusonehundredsixtyfive_spec.json.

A candidate is an open SPLITB remainder row of the AutoCAD, Archicad or Revit program whose statement names one typed model setting
("modelled with the <noun> <key> as <type text>, default <D>") of the switch, word list, whole number or decimal kind, that is not credited and is not edited on
any origin/w0-* branch (ids listed in the file given with --edited, one '<branch> "id": "<id>"' per line). Kind, words, bounds and default are read from the
row's own statement (Dino 8's definitions). Usage: select_censusonehundredsixtyfive.py --edited FILE --credits FILE [--count N]
"""
import argparse
import glob
import json
import math
import os
import re

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
ap = argparse.ArgumentParser()
ap.add_argument("--edited", required=True)
ap.add_argument("--credits", required=True)
ap.add_argument("--count", type=int, default=150)
a = ap.parse_args()
edited = {re.search(r'"(D8-[A-Z0-9-]+)"', ln).group(1) for ln in open(a.edited) if '"D8-' in ln}
credited = {json.loads(ln)["id"] for ln in open(a.credits) if ln.strip()}
PAT = re.compile(r"\(modelled with the ([a-z ,]+?) (\S+) as (.*?), default (.*?)\): what the setting does in the application \((.*?)\), the reference application")
NUM = r"-?[0-9]+(?:\.[0-9]+)?(?:e[-+]?[0-9]+)?"
cands = []
seen_keys = set()
stat = {}
for path in sorted(glob.glob(os.path.join(ROOT, "parity", "register", "*", "SPLIT.jsonl"))):
    for ln in open(path, encoding="utf-8"):
        if not ln.strip():
            continue
        r = json.loads(ln)
        rid = r["id"]
        prog = rid.split("-")[1]
        if "-SPLITB-" not in rid or prog not in ("AUTOCAD", "ARCHICAD", "REVIT") or r["status"] != "open":
            continue
        if not all(x["test_id"].startswith("T-") for x in r["acceptance"]) or rid in credited or rid in edited:
            stat["unavailable"] = stat.get("unavailable", 0) + 1
            continue
        m = PAT.search(r["statement"])
        if not m:
            stat["nomatch"] = stat.get("nomatch", 0) + 1
            continue
        noun, key, tt, dflt, does = m.groups()
        spec = None
        if not re.fullmatch(r"[a-z0-9_]+(\.[a-z0-9_]+)*", key):
            stat["badkey"] = stat.get("badkey", 0) + 1
            continue
        if tt.startswith("a switch"):
            if dflt in ("true", "false"):
                spec = ("b", dflt == "true", None)
        elif tt.startswith("one of the words "):
            ws = tt[len("one of the words "):].split(" (")[0].split(", ")
            if len(ws) >= 2 and len(set(ws)) == len(ws) and all(re.fullmatch(r"[a-z0-9_]+", w) for w in ws) and dflt in ws:
                spec = ("c", dflt, ws)
        elif tt.startswith("a whole number from "):
            mm = re.fullmatch(r"a whole number from (-?[0-9]+) to (-?[0-9]+)", tt)
            if mm and re.fullmatch(r"-?[0-9]+", dflt):
                lo, hi, d = int(mm.group(1)), int(mm.group(2)), int(dflt)
                if lo < hi and abs(lo) <= 10 ** 9 and abs(hi) <= 10 ** 9 and lo <= d <= hi:
                    spec = ("i", d, (lo, hi))
        elif tt.startswith("a decimal number "):
            mm = re.fullmatch(r"a decimal number (above|from) (%s) up to (%s)(?: \(bounds compared to double precision\))?" % (NUM, NUM), tt)
            if mm and re.fullmatch(NUM, dflt):
                lo, hi, d = float(mm.group(2)), float(mm.group(3)), float(dflt)
                ex = mm.group(1) == "above"
                if lo < hi and abs(lo) <= 1e7 and abs(hi) <= 1e7 and (lo < d if ex else lo <= d) and d <= hi and (lo == 0 or abs(lo) >= 1e-3) and (d == 0 or abs(d) >= 1e-9):
                    spec = ("r", d, (lo, hi, ex))
        if spec is None:
            stat["untyped"] = stat.get("untyped", 0) + 1
            continue
        cands.append({"id": rid, "key": key, "kind": spec[0], "default": spec[1], "params": spec[2], "does": does.replace("  ", " "), "prog": prog})
print("candidates", len(cands), stat)
out, keys = [], set()
by = {"c": [], "b": [], "i": [], "r": []}
for c in cands:
    if c["key"] in keys:
        continue
    keys.add(c["key"])
    by[c["kind"]].append(c)
print({k: len(v) for k, v in by.items()})
# a mix: a fixed share of every kind and every program, taken in id order with a stride so that the rows are spread over the Register
share = {"c": 0.34, "b": 0.24, "i": 0.24, "r": 0.18}
for k, lst in by.items():
    want = int(round(a.count * share[k]))
    lst.sort(key=lambda c: (c["prog"], c["id"]))
    step = max(1, len(lst) // max(want, 1))
    out += lst[::step][:want]
out = out[:a.count]
out.sort(key=lambda c: c["id"])
print("picked", len(out), {p: sum(1 for c in out if c["prog"] == p) for p in ("AUTOCAD", "ARCHICAD", "REVIT")})
json.dump(out, open(os.path.join(ROOT, "tools", "xo", "family_harness", "censusonehundredsixtyfive_spec.json"), "w"), indent=1)
