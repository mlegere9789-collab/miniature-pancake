#!/usr/bin/env python3
"""Writes tools/xo/family_harness/censusseventytwo_claims.json: the claim map of the census72 rows (which gated line ranges each row relies on)."""
import json
import os
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
rows = json.load(open(os.path.join(ROOT, "tools", "xo", "family_harness", "censusseventytwo_rows.json"), encoding="utf-8"))
ids = [r["id"] for r in rows]
sched_builders = {"D8-ARCHICAD-CENSUS-%s" % n for n in ("0691", "0692", "0693", "0694", "0695", "0696")}
exchange = {"D8-ARCHICAD-CENSUS-%s" % n for n in ("0249", "0250", "0251", "0343")}
H = "dino8-kernel/include/dino8/kernel/"
G = "parity/qc/w0_p2_census72_gate/"
seed = sys.argv[1] if len(sys.argv) > 1 else "505"
tip = sys.argv[2] if len(sys.argv) > 2 else ""
ranges = {"bimdoc": "33-644", "schedule": "25-367", "mstable": "36-108,184-267"}
claims = {
    "file": H + "censusseventytwo_bimdoc.h",
    "note": ("Claimed code: the new document-model header censusseventytwo_bimdoc.h (CleanName and name helpers, StoryTable with its checks, undo journal, text form and level constraints, "
             "AttributeStore with the nine kind definitions, creation, field changes, undo, text form, PropertyStore), the new schedule header censusseventytwo_schedule.h (id order, the six schedule builders, "
             "polygon measures, CSV, XML and HTML writers, CSV reader) and the relied-on helpers of the typed settings table model_settings_table.h (TrimBlanks, Lower, the Mk builders, RealText, AllDigits, Canonical; "
             "its BuildRegistry, Registry, FindSpec and Model are not used by these rows and are gated by the rows that use them). Every mutant the tool generates for these ranges, nothing sampled out "
             "(--max 3000, --max-per-line 100, above the candidate counts), run at the branch tip %s with seed %s on all 40 tests of the family." % (tip, seed)),
    "tests_run": "all 40 tests of the family",
    "groups": [
        {"gate": G + "bimdoc.json", "file": H + "censusseventytwo_bimdoc.h", "lines": ranges["bimdoc"], "what": "the whole BIM document-model header", "excluded": "nothing",
         "rows": [i for i in ids if i not in exchange]},
        {"gate": G + "schedule.json", "file": H + "censusseventytwo_schedule.h", "lines": ranges["schedule"], "what": "the whole schedule header", "excluded": "nothing",
         "rows": [i for i in ids if i in sched_builders or i in exchange]},
        {"gate": G + "mstable.json", "file": H + "model_settings_table.h", "lines": ranges["mstable"], "what": "the helpers of the typed settings table that the attribute fields and names rely on (TrimBlanks to MkText, AllDigits and Canonical)",
         "excluded": "BuildRegistry, Registry, FindSpec and Model (lines 109-183 and 269-354), which no row of this family calls",
         "rows": [i for i in ids if i not in exchange]},
    ],
}
json.dump(claims, open(os.path.join(ROOT, "tools", "xo", "family_harness", "censusseventytwo_claims.json"), "w"), indent=1)
print("claims written for %d rows" % len(ids))
