#!/usr/bin/env python3
"""Apply the census112 rows to the Register: narrowed statement, acceptance (real registered test id, corpus, tolerance object) and one
'P2 census112' notes line on each parent row, plus one open remainder row D8-AUTOCAD-SPLITB-91nn per narrowed row in parity/register/autocad/SPLIT.jsonl.
Every other line stays byte for byte. Run from the repository root, then parity/tools/normalize_register.py and validate_register.py --strict."""
import glob
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
sys.path.insert(0, HERE)
import defs_censusonehundredtwelve as D  # noqa: E402

GATE_DIR = os.path.join(ROOT, "parity", "qc", "w0_p2_census112_gate")
SPLIT_BASE = 9150


def gate_numbers():
    v = k = 0
    for name in ("textcodes", "expandcodes", "newheader", "layout"):
        p = os.path.join(GATE_DIR, name + ".json")
        if os.path.exists(p):
            d = json.load(open(p))
            v += int(d["mutants_tried"]) - int(d.get("compile_failed", 0))
            k += int(d["killed"])
    return v, k


def build_rows():
    nums = sorted(D.DEFS)
    v, k = gate_numbers()
    out = {}
    for i, num in enumerate(nums):
        d = D.DEFS[num]
        info = D.INFO[D.P + num]
        text_family = int(num) < 1127
        out[D.P + num] = dict(
            id=D.P + num, statement=d["statement"], test="extra::" + info["test"],
            corpus="tables of %d cases in tools/xo/family_harness/gen_censusonehundredtwelve.py (independent Python oracle: %s), grouped into %d clauses" % (
                info["cases"], "a tokenizer for the text codes, Python's own UTF-8 encoding" if text_family else "exact fraction arithmetic for the dash layout", len(info["clauses"])),
            tolerance={"class": "EXACT", "threshold": "texts, run formats and flags compared byte for byte" if text_family else "piece positions within ABS 1e-9; texts and flags byte for byte"},
            notes="P2 census112 2026-12-31: test extra::%s in dino8-kernel/tests/extra/fam_censusonehundredtwelve_tests.cpp; oracle: independent Python model in tools/xo/family_harness/gen_censusonehundredtwelve.py; family gate: %d valid mutants, %d killed over the claimed ranges (parity/qc/w0_p2_census112_gate); NARROWED: the unpinned part lives in open row D8-AUTOCAD-SPLITB-%d." % (info["test"], v, k, SPLIT_BASE + i),
            split_id="D8-AUTOCAD-SPLITB-%d" % (SPLIT_BASE + i), rest=d["rest"], name=d["name"])
    return out


def main():
    rows = build_rows()
    done, parents = set(), {}
    for path in sorted(glob.glob(os.path.join(ROOT, "parity", "register", "autocad", "*.jsonl"))):
        if os.path.basename(path) == "SPLIT.jsonl":
            continue
        with open(path, encoding="utf-8", newline="") as f:
            lines = f.read().split("\n")
        out, changed = [], False
        for ln in lines:
            if ln.strip():
                r = json.loads(ln)
                p = rows.get(r.get("id"))
                if p:
                    parents[r["id"]] = dict(r)
                    r["statement"] = p["statement"]
                    r["acceptance"] = [{"test_id": p["test"], "corpus": p["corpus"], "tolerance": p["tolerance"]}]
                    old = (r.get("notes") or "").strip()
                    if "P2 census112" in old:
                        old = old[:old.index("P2 census112")].strip()
                    r["notes"] = (old + " " if old else "") + p["notes"]
                    ln = json.dumps(r, ensure_ascii=False)
                    done.add(r["id"])
                    changed = True
            out.append(ln)
        if changed:
            with open(path, "w", encoding="utf-8", newline="") as f:
                f.write("\n".join(out))
    split_path = os.path.join(ROOT, "parity", "register", "autocad", "SPLIT.jsonl")
    lines = [ln for ln in open(split_path, encoding="utf-8").read().split("\n") if ln.strip()]
    mine = {p["split_id"] for p in rows.values()}
    lines = [ln for ln in lines if json.loads(ln).get("id") not in mine]
    for rid, p in sorted(rows.items(), key=lambda kv: kv[1]["split_id"]):
        par = parents[rid]
        new = {"id": p["split_id"], "program": ["autocad"],
               "statement": "The part of %s not covered by its narrowed test (%s): %s; and, for the whole feature, the reference application's own definition of it, equality of its results with the reference application's for the same input, and the clear message it gives for invalid input." % (rid, p["name"], p["rest"]),
               "source": par["source"], "tier_now": "None", "target": "Strong", "superiority": par.get("superiority", "Match the reference application's tools and exceed them with exact-kernel precision."),
               "acceptance": [{"test_id": "T-" + p["split_id"], "corpus": "to be set by the squad that takes the row; the remainder of %s" % rid,
                               "tolerance": {"class": "BEHAVIOURAL", "threshold": "every clause named in the statement gets a test that fails when that behaviour is removed"}}],
               "budget_ref": None, "factory": par.get("factory"), "domain": "SPLIT", "alias_of": None, "status": "open", "evidence": None,
               "notes": "SPLIT 2026-12-31 by P2 census112: remainder of %s, whose test pins the narrowed statement; this row keeps the clauses named here, which no test exercises yet." % rid}
        lines.append(json.dumps(new, ensure_ascii=False))
    with open(split_path, "w", encoding="utf-8", newline="") as f:
        f.write("\n".join(lines) + "\n")
    print("split rows written: %d, parents updated: %d" % (len(rows), len(done)))
    missing = set(rows) - done
    if missing:
        print("NOT FOUND: %s" % sorted(missing))


if __name__ == "__main__":
    main()
