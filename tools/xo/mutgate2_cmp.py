#!/usr/bin/env python3
"""mutgate2_cmp.py OLD.json NEW.json [--ratio-wall]: compare two mutgate / mutgate2 reports mutant by mutant.

A mutant is identified by (file, line, mutated line text).  Verdicts are killed / survived / compile_failed (the timeout/crash/check
tag of a kill is shown separately).  Prints one line per difference, a summary, and the speed ratio of the mutant-execution phase
(seconds.wall_total) and, when present, of the whole run.  Exit code 0 only when the two verdict lists are identical.
Standard library only."""
import json
import sys


def load(path):
    j = json.load(open(path))
    d = {}
    for m in j["all_mutants"]:
        d[(m["file"], m["line"], m["mutated"])] = m
    return j, d


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        return 2
    jo, do = load(sys.argv[1])
    jn, dn = load(sys.argv[2])
    only_old = sorted(set(do) - set(dn))
    only_new = sorted(set(dn) - set(do))
    diffs = []
    same = 0
    for k in sorted(set(do) & set(dn)):
        a, b = do[k]["status"], dn[k]["status"]
        if a == b:
            same += 1
        else:
            diffs.append((k, a, do[k].get("tag"), b, dn[k].get("tag")))
    for k, a, ta, b, tb in diffs:
        print("DIFF %s:%d old=%s/%s new=%s/%s  %s" % (k[0].split("/")[-1], k[1], a, ta, b, tb, k[2].strip()[:100]))
    for k in only_old:
        print("ONLY-OLD %s:%d %s %s" % (k[0].split("/")[-1], k[1], do[k]["status"], k[2].strip()[:80]))
    for k in only_new:
        print("ONLY-NEW %s:%d %s %s" % (k[0].split("/")[-1], k[1], dn[k]["status"], k[2].strip()[:80]))
    ident = not diffs and not only_old and not only_new
    print("verdicts: %d mutants in common, %d identical, %d different, %d only in old, %d only in new -> %s" %
          (len(set(do) & set(dn)), same, len(diffs), len(only_old), len(only_new), "IDENTICAL" if ident else "NOT IDENTICAL"))
    for label, j in (("old", jo), ("new", jn)):
        print("%s: tool=%s killed=%s survived=%s compile_failed=%s kill_rate=%s wall_total=%ss end_to_end=%s paths=%s" % (
            label, j.get("tool"), j["killed"], j["survived"], j["compile_failed"], j["kill_rate"], j["seconds"].get("wall_total"),
            j["seconds"].get("end_to_end"), json.dumps(j.get("paths"))))
    wo, wn = jo["seconds"]["wall_total"], jn["seconds"]["wall_total"]
    if wo and wn:
        print("speed-up of the mutant phase (old wall_total / new wall_total): %.1fx" % (wo / wn))
    if jn["seconds"].get("end_to_end") and jo["seconds"].get("end_to_end"):
        print("speed-up end to end: %.1fx" % (jo["seconds"]["end_to_end"] / jn["seconds"]["end_to_end"]))
    return 0 if ident else 1


if __name__ == "__main__":
    sys.exit(main())
