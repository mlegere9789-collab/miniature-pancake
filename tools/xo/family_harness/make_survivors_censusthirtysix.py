#!/usr/bin/env python3
"""Writes parity/qc/w0_p2_census36_gate/survivors.json: every survivor of the four gate JSONs with its label (equivalent with proof, outside the claim with reason, or killed under
sanitizers). Labels are read from the previous survivors.json (same gate, line and description, in order) and from NEW below for survivors that appeared after the claim ranges grew.

    make_survivors_censusthirtysix.py <gate dir with lists.json diesel.json apiget.json apiput.json> <asan.json> <old survivors.json> <out survivors.json>
Python 3.9, standard library only."""
import json
import sys

NEW = {
    ("diesel", 394, "< -> <="): ("outside the claim", "the written form of whole numbers of magnitude 1e15 and above is not claimed (the fix row states whole numbers below 1e15 only; remainder row names it); the mutant changes the result only at exactly 1e15"),
    ("diesel", 394, "1e15 -> 2000000000000000.0"): ("outside the claim", "the written form of whole numbers of magnitude 1e15 and above is not claimed (the fix row states whole numbers below 1e15 only; remainder row names it); the mutant changes the result only between 1e15 and 2e15"),
    ("diesel", 561, "2048 -> 2047"): ("outside the claim", "default of the output-length cut of the marked evaluator (an implementation limit); no row claims the cut, the remainder row of the strlen row names it"),
    ("diesel", 561, "2048 -> 2049"): ("outside the claim", "default of the output-length cut of the marked evaluator (an implementation limit); no row claims the cut, the remainder row of the strlen row names it"),
    ("diesel", 561, "insert unary minus before 2048"): ("outside the claim", "default of the output-length cut of the marked evaluator (an implementation limit); no row claims the cut, the remainder row of the strlen row names it"),
    ("apiget", 135, "0 -> 1"): ("outside the claim", "default fuzz of Equal: it is read only when both values are numbers, which no automation-object row claims (the identity claims use object values)"),
}


def main():
    gdir, asan, oldp, outp = sys.argv[1:5]
    old = json.load(open(oldp))
    pool = {}
    for o in old["survivors"]:
        pool.setdefault((o["gate"], o["line"], o["desc"]), []).append(o)
    out = {"note": "", "gate_groups": {}, "sanitizer_runs": json.load(open(asan)), "survivors": []}
    for n in ("lists", "diesel", "apiget", "apiput"):
        g = json.load(open("%s/%s.json" % (gdir, n)))
        out["gate_groups"][n] = {"tried": g["mutants_tried"], "killed": g["killed"], "survived": g["survived"], "compile_failed": g["compile_failed"], "kill_rate": g["kill_rate"], "seed": str(g["seed"]), "commit": g["commit"]}
        tip = g["commit"]
        for s in g["survivors"]:
            k = (n, s["line"], s["desc"])
            if pool.get(k):
                o = dict(pool[k].pop(0))
            elif k in NEW:
                o = {"gate": n, "file": s["file"], "line": s["line"], "desc": s["desc"], "label": NEW[k][0], "reason": NEW[k][1]}
            else:
                raise SystemExit("no label for %r" % (k,))
            out["survivors"].append(o)
    out["note"] = ("Survivors of the mutgate2 runs at the branch tip %s (seeds %s). Every survivor is either provably equivalent (proof given), outside what the rows claim (reason given), or undefined behaviour "
                   "(a read past the end) that was killed in a sanitizer run (AddressSanitizer plus undefined-behaviour and return checks, abort = kill; tools/xo/family_harness/asan_mutants_censusthirtysix.py). "
                   "Nothing is excluded from the gated ranges." % (tip[:9], ", ".join(v["seed"] for v in out["gate_groups"].values())))
    json.dump(out, open(outp, "w"), indent=1)
    print(len(out["survivors"]), "survivors labelled")


main()
