#!/usr/bin/env python3
"""Census helpers for Revit: Register inventory (A), recall parser (B), matching."""
import glob, json, os, re

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
REG = os.path.join(ROOT, "parity", "register", "revit")
SKIP = {"PAIN.jsonl", "REQ.jsonl", "UX.jsonl"}
KIND = {"c": "command", "command": "command", "t": "tool", "tool": "tool", "f": "feature", "feat": "feature",
        "feature": "feature", "s": "setting", "setting": "setting", "m": "modifier", "modifier": "modifier",
        "n": "node", "node": "node", "p": "component", "component": "component", "o": "operator",
        "operator": "operator", "k": "constraint", "constraint": "constraint", "e": "editor", "editor": "editor"}
STOP = set("a an the of in on to for and or with from by as at is are be this that it its into onto "
           "place create add about use using work specify set video example how what new".split())


def norm(s):
    return re.sub(r"[^a-z0-9]", "", s.lower())


def stem(w):
    for suf in ("ies", "es", "s"):
        if len(w) > 3 and w.endswith(suf):
            return w[: -len(suf)] + ("y" if suf == "ies" else "")
    return w


def toks(s, keepstop=False):
    s = re.sub(r"([a-z])([A-Z])", r"\1 \2", s)  # camelCase
    w = re.findall(r"[a-z0-9]+", s.lower())
    w = [stem(x) for x in w]
    return [x for x in w if keepstop or x not in STOP]


def load_register():
    rows = []
    for f in sorted(glob.glob(os.path.join(REG, "*.jsonl"))):
        b = os.path.basename(f)
        if b in SKIP or b == "CENSUS.jsonl":
            continue
        for l in open(f, encoding="utf-8"):
            if l.strip():
                r = json.loads(l)
                rows.append(r)
    return rows


def inventory_a():
    rows = load_register()
    names = {}
    for r in rows:
        ref = r["source"]["ref"]
        names.setdefault(norm(ref), ref)
    return rows, names


def parse_chunks(srcdir):
    out, cat, fac = [], "", "bim-arch"
    for f in sorted(glob.glob(os.path.join(srcdir, "*.txt"))):
        for l in open(f, encoding="utf-8").read().split("\n"):
            l = l.rstrip()
            if not l.strip():
                continue
            if l.startswith("#"):
                h = l[1:].strip()
                m = re.match(r"(.*?)\s*@([a-z0-9\-]+)\s*$", h)
                cat, fac = (m.group(1), m.group(2)) if m else (h, fac)
                continue
            fld = [x.strip() for x in l.split(" | ")]
            if len(fld) < 3 or fld[1] == "uncertain" or fld[1] not in KIND:
                continue
            out.append({"name": fld[0], "category": cat, "kind": KIND[fld[1]], "note": " | ".join(fld[2:]), "factory": fac})
    return out
