#!/usr/bin/env python3
"""Applies the CENSUS4 batch to the Register: rewrites 30 render-anim census rows into the measurable statements their tests pin, sets their acceptance, adds one notes line each
and creates the open remainder rows (uncredited) in blender/SPLIT.jsonl.  Idempotent: run it again and nothing changes.  Python 3.9, standard library only."""
import json
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from census4_rows import ROWS  # noqa: E402

ROOT = os.path.normpath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
NOTE_DATE = "P2 census4 2026-12-24"
CENSUS = os.path.join(ROOT, "parity", "register", "blender", "CENSUS.jsonl")
SPLIT = os.path.join(ROOT, "parity", "register", "blender", "SPLIT.jsonl")


def load(path):
    with open(path, encoding="utf-8") as f:
        lines = [l.rstrip("\n") for l in f]
    return [json.loads(l) if l.strip() else None for l in lines]


def save(path, rows):
    with open(path, "w", encoding="utf-8") as f:
        f.write("\n".join(json.dumps(r, ensure_ascii=False) if r else "" for r in rows) + "\n")


def main():
    cen = load(CENSUS)
    spl = load(SPLIT)
    cby = {r["id"]: i for i, r in enumerate(cen) if r}
    sby = {r["id"]: i for i, r in enumerate(spl) if r}
    template = next(r for r in spl if r and r["id"].startswith("D8-BLENDER-SPLITB-"))
    for spec in ROWS:
        r = cen[cby[spec["id"]]]
        r["statement"] = spec["statement"]
        r["acceptance"] = [{"test_id": t, "corpus": spec["corpus"], "tolerance": spec["tolerance"]} for t in spec["tests"]]
        note = r.get("notes", "")
        base_note = note.split(NOTE_DATE)[0].rstrip()
        r["notes"] = (base_note + " " if base_note else "") + NOTE_DATE + ": " + spec["note"]
        rem_id = spec["remainder"]
        rem = {k: template[k] for k in template}
        rem.update({
            "id": rem_id, "program": r["program"], "statement": spec["remainder_text"], "source": r["source"], "tier_now": r["tier_now"], "target": r["target"],
            "superiority": r["superiority"],
            "acceptance": [{"test_id": "T-" + rem_id, "corpus": "to be set by the squad from the parent row statement and notes",
                            "tolerance": {"class": "BEHAVIOURAL", "threshold": "every clause named in the statement gets a test that fails when that behaviour is removed"}}],
            "budget_ref": None, "factory": r["factory"], "domain": "SPLIT", "alias_of": None, "status": "open", "evidence": None,
            "notes": "SPLIT 2026-12-24 by P2 census4: parent " + spec["id"] + " is rewritten to the behaviour its test pins; the remainder named here is open.",
        })
        if rem_id in sby:
            spl[sby[rem_id]] = rem
        else:
            spl.append(rem)
            sby[rem_id] = len(spl) - 1
    save(CENSUS, cen)
    save(SPLIT, spl)
    print("applied %d rows" % len(ROWS))


if __name__ == "__main__":
    main()
