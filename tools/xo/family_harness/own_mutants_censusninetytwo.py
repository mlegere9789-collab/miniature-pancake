#!/usr/bin/env python3
"""Own mutants of the census92 family that the mutgate2 operators do not generate (they replace a call or a member function, which the tool never does).
Each mutant is applied to a copy of the header in the worktree, the family test of the row is built and run, and the header is restored.

    own_mutants_censusninetytwo.py <worktree> <build dir> <out dir>

Writes <out dir>/own_mutants_<row number>.json (a list of records with a status; 'killed' = the named test reports a FAILED check). Python 3.9, standard library only."""
import json
import os
import subprocess
import sys

H = "dino8-kernel/include/dino8/kernel/"
OUT = "censusninetytwo_outline.h"
FOR = "censusninetytwo_formula.h"
MUTANTS = [
    ("0029", OUT, "context_.pop_back();", "(void)0;", "close leaves the context as it is", "extra::FamCensusNinetyTwoCloseContext"),
    ("0029", OUT, "context_.pop_back();", "context_.clear();", "close leaves every level at once", "extra::FamCensusNinetyTwoCloseContext"),
    ("0029", OUT, "context_.pop_back();", "context_.erase(context_.begin());", "close leaves the outermost level instead of the innermost", "extra::FamCensusNinetyTwoCloseContext"),
    ("0132", OUT, "context_.empty() ? 0 : context_.back()", "context_.empty() ? 0 : context_.front()", "edit_component checks against the outermost open level", "extra::FamCensusNinetyTwoEditComponent"),
    ("0420", OUT, "const std::string key = LowerAscii(w[1]);", "context_.clear(); const std::string key = LowerAscii(w[1]);", "filter clears the edit context", "extra::FamCensusNinetyTwoOutlinerFilter"),
    ("0420", OUT, "const std::string key = LowerAscii(w[1]);", "for (Node& q : nodes_) q.expanded = true; const std::string key = LowerAscii(w[1]);", "filter opens every fold",
     "extra::FamCensusNinetyTwoOutlinerFilter"),
    ("0420", OUT, "const std::string key = LowerAscii(w[1]);", "redo_.clear(); const std::string key = LowerAscii(w[1]);", "filter empties the redo list", "extra::FamCensusNinetyTwoOutlinerFilter"),
    ("0447", FOR, "n >= static_cast<double>(t.size())", "n > static_cast<double>(t.size()) + 1", "RIGHT takes the whole text only when n is more than one above its length", "extra::FamCensusNinetyTwoDcRight"),
]


def sh(cmd, **kw):
    return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True, **kw)


def main():
    wt, build, out = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), os.path.abspath(sys.argv[3])
    kb = os.environ.get("D8_KB", os.path.join(os.path.dirname(os.path.abspath(__file__))))
    build_sh = os.environ["D8_BUILD_SH"]
    recs = {}
    saved = {}
    try:
        for row, fn, old, new, why, test in MUTANTS:
            path = os.path.join(wt, H + fn)
            if path not in saved:
                saved[path] = open(path, encoding="utf-8").read()
            src = saved[path]
            assert src.count(old) == 1, (old, src.count(old))
            open(path, "w", encoding="utf-8", newline="").write(src.replace(old, new))
            b = sh(["bash", build_sh, wt, build, "dino8_kernel_tests"])
            status, first = "compile_failed", ""
            if b.returncode == 0:
                r = sh([os.path.join(build, "tests", "dino8_kernel_tests")], env=dict(os.environ, DINO8_TEST_FILTER=test.split("::")[1]))
                fails = [l for l in r.stdout.split("\n") if l.startswith("FAILED")]
                status = "killed" if fails or r.returncode != 0 else "survived"
                first = fails[0][:200] if fails else ""
            recs.setdefault(row, []).append({"file": H + fn, "original": old, "mutated": new, "why": why, "test": test, "status": status, "first_failing_check": first})
            open(path, "w", encoding="utf-8", newline="").write(src)
    finally:
        for path, src in saved.items():
            open(path, "w", encoding="utf-8", newline="").write(src)
    os.makedirs(out, exist_ok=True)
    for row, lst in recs.items():
        with open(os.path.join(out, "own_mutants_%s.json" % row), "w", encoding="utf-8", newline="\n") as f:
            json.dump(lst, f, indent=1)
            f.write("\n")
        print(row, [r["status"] for r in lst])


if __name__ == "__main__":
    main()
