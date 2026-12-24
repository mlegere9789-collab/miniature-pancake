#!/usr/bin/env python3
"""Hand-written mutants of the AutoLISP implement-and-test family (rows D8-AUTOCAD-LISP-0085, -0086, -0087, -0560, -0112, -0141).

    python3 tools/xo/family_harness/own_mutants_lispimpl.py --worktree W --build B --out parity/qc/w0_p2_lispimpl_own_mutants.json [--list]

The script copies dino8-app/src/script/Lisp.cpp, writes a variant in which each mutant is switched on by the environment variable D8_OWN (one
number per mutant, 0 or unset is the original), builds the kernel test binary, runs the row's test once per mutant and records killed (the test
failed or the process died) or survived. The worktree file is restored in every case. Python 3.9, standard library only.

The mutants are written by hand, not drawn by an operator list: wrong return values of the error-mode functions, their argument limits, state they
could change, argument kinds they could accept; and, for function, the branch that tells a symbol from a lambda expression, the argument count,
and returning the raw lambda list instead of the function made from it.
"""
import argparse
import json
import os
import shutil
import subprocess
import sys

SRC = os.path.join("dino8-app", "src", "script", "Lisp.cpp")

HELPER = ("namespace {\n"
          "int OwnMut() { static const int k = std::getenv(\"D8_OWN\") ? std::atoi(std::getenv(\"D8_OWN\")) : 0; return k; }\n"
          "}  // namespace\n")
ANCHOR = "void NeedArgs(const char* fn, const List& a, size_t lo, size_t hi) {"

# the error-mode functions: (row id, test, symbol, base number)
MODES = [("0085", "*pop-error-mode*", 1000), ("0086", "*push-error-using-command*", 2000), ("0087", "*push-error-using-stack*", 3000)]
MODE_VARIANTS = {
    1: "returns nil instead of T",
    2: "returns the integer 1",
    3: "returns the real 1.0",
    4: "returns the string \"T\"",
    5: "returns the symbol T (not the true value)",
    6: "argument limit 1 instead of 0",
    7: "argument minimum 1 instead of 0",
    8: "argument limit 2 instead of 0",
    9: "no argument check at all",
    10: "no upper argument limit",
    11: "erases the program variable keep",
    12: "sets the program variable keep to 0",
    13: "sets *error* to 1",
    14: "returns nil on every third call",
    15: "returns nil from the fifth call on",
    16: "returns the list (T)",
    17: "accepts a nil argument",
    18: "accepts the argument T",
    19: "erases the program function keepf",
}


def mode_body(name, base):
    return ("    t[\"%s\"] = [](Interp& in, List& a) {\n"
            "      const int m = OwnMut() - %d;\n"
            "      if (m == 17 && a.size() == 1 && IsNil(a[0])) return True();\n"
            "      if (m == 18 && a.size() == 1 && a[0].t == Value::T::True) return True();\n"
            "      if (m != 9) NeedArgs(\"%s\", a, m == 7 ? 1 : 0, m == 6 ? 1 : m == 8 ? 2 : m == 10 ? static_cast<size_t>(-1) : 0);\n"
            "      static int calls = 0;\n"
            "      ++calls;\n"
            "      switch (m) {\n"
            "        case 1: return Nil();\n"
            "        case 2: return Int(1);\n"
            "        case 3: return Real(1.0);\n"
            "        case 4: return Str(\"T\");\n"
            "        case 5: return Sym(\"T\");\n"
            "        case 11: in.Globals().erase(\"keep\"); break;\n"
            "        case 12: in.Globals()[\"keep\"] = Int(0); break;\n"
            "        case 13: in.Globals()[\"*error*\"] = Int(1); break;\n"
            "        case 14: if (calls %% 3 == 0) return Nil(); break;\n"
            "        case 15: if (calls > 4) return Nil(); break;\n"
            "        case 16: return MakeList({True()});\n"
            "        case 19: in.Globals().erase(\"keepf\"); break;\n"
            "        default: break;\n"
            "      }\n"
            "      return True();\n"
            "    };\n") % (name, base, name)


FUNC_ORIG = '  if (n == "function") { if (items.size() != 2) Fail("function takes one argument"); return items.at(1).t == Value::T::List ? Eval(items.at(1)) : items.at(1); }\n'
FUNC_BASE = 4000
FUNC_VARIANTS = {
    1: "a lambda expression gives the raw (lambda ...) list instead of the function",
    2: "the symbol and the list branches are swapped",
    3: "no argument count check",
    4: "refuses only more than two items",
    5: "refuses only fewer than two items",
    6: "a symbol gives nil",
    7: "always evaluates its argument",
    8: "never evaluates its argument",
    9: "gives a list holding the function",
}
FUNC_NEW = ('  if (n == "function") {\n'
            '    const int m = OwnMut() - 4000;\n'
            '    if (m == 3) {} else if (m == 4) { if (items.size() > 3) Fail("function takes one argument"); } else if (m == 5) { if (items.size() < 2) Fail("function takes one argument"); }\n'
            '    else if (items.size() != 2) Fail("function takes one argument");\n'
            '    const bool is_list = items.at(1).t == Value::T::List;\n'
            '    if (m == 1) return items.at(1);\n'
            '    if (m == 2) return is_list ? items.at(1) : Eval(items.at(1));\n'
            '    if (m == 6 && !is_list) return Nil();\n'
            '    if (m == 7) return Eval(items.at(1));\n'
            '    if (m == 8) return items.at(1);\n'
            '    if (m == 9) return MakeList({is_list ? Eval(items.at(1)) : items.at(1)});\n'
            '    return is_list ? Eval(items.at(1)) : items.at(1);\n'
            '  }\n')

# angtof: the mutant of the first review (th < 0 relaxed) and one more on the same condition
ANG_ORIG = "      if (!ParseDms(Lower(s.substr(1, s.size() - 2)), th) || th < 0 || th > 90) return false;\n"
ANG_BASE = 5000
ANG_VARIANTS = {1: "a bearing angle is refused only below -100 degrees", 2: "a bearing angle is refused only above 100 degrees", 3: "a bearing angle of exactly 0 is refused",
                4: "a bearing angle of exactly 90 is refused"}
ANG_NEW = ("      { const int m = OwnMut() - 5000;\n"
           "        if (!ParseDms(Lower(s.substr(1, s.size() - 2)), th) || th < (m == 1 ? -100 : m == 3 ? 1e-300 : 0) || th > (m == 2 ? 100 : m == 4 ? 89.999999999 : 90)) return false; }\n")


# cvunit: the test of equal dimension vectors with some of the five exponents left out, and the unit-name lookup without the bar check
CV_ORIG = "  if (from.d != to.d) return false;\n"
CV_BASE = 6000
CV_VARIANTS = {1: "dimension vectors compared on length only", 2: "dimension vectors compared on length and mass only", 3: "dimension vectors compared on length, mass and time only",
               4: "dimension vectors compared without the angle exponent", 5: "dimension vectors compared without the length exponent", 6: "dimension vectors compared without the mass exponent",
               7: "dimension vectors compared without the time exponent", 8: "dimension vectors compared without the temperature exponent", 9: "unit lookup without the bar check"}
CV_NEW = ("  { const int m = OwnMut() - 6000; const int mask = m == 1 ? 1 : m == 2 ? 3 : m == 3 ? 7 : m == 4 ? 15 : m == 5 ? 30 : m == 6 ? 29 : m == 7 ? 27 : m == 8 ? 23 : 31;\n"
          "    for (int i = 0; i < 5; ++i) if (((mask >> i) & 1) && from.d[static_cast<size_t>(i)] != to.d[static_cast<size_t>(i)]) return false; }\n")
UN_ORIG = "    if (name.find('|') == std::string::npos && all.find"
UN_NEW = "    if ((OwnMut() == 6009 || name.find('|') == std::string::npos) && all.find"


def mutants():
    out = []
    for rid, name, base in MODES:
        for k, text in MODE_VARIANTS.items():
            out.append({"id": base + k, "row": "D8-AUTOCAD-LISP-" + rid, "test": "extra::FamLispImplRow" + rid, "function": name, "mutant": text})
    for k, text in FUNC_VARIANTS.items():
        out.append({"id": FUNC_BASE + k, "row": "D8-AUTOCAD-LISP-0560", "test": "extra::FamLispImplRow0560", "function": "function", "mutant": text})
    for k, text in ANG_VARIANTS.items():
        out.append({"id": ANG_BASE + k, "row": "D8-AUTOCAD-LISP-0112", "test": "extra::FamLispImplRow0112", "function": "angtof", "mutant": text})
    for k, text in CV_VARIANTS.items():
        out.append({"id": CV_BASE + k, "row": "D8-AUTOCAD-LISP-0141", "test": "extra::FamLispImplRow0141", "function": "cvunit", "mutant": text})
    return out


def patched(text):
    assert text.count(ANCHOR) == 1
    text = text.replace(ANCHOR, HELPER + ANCHOR)
    for rid, name, base in MODES:
        old = None
        for ln in text.split("\n"):
            if ln.lstrip().startswith('t["%s"] = [](Interp&, List& a) {' % name):
                old = ln + "\n"
        assert old, name
        assert text.count(old) == 1
        text = text.replace(old, mode_body(name, base))
    assert text.count(FUNC_ORIG) == 1
    text = text.replace(FUNC_ORIG, FUNC_NEW)
    assert text.count(ANG_ORIG) == 1
    text = text.replace(ANG_ORIG, ANG_NEW)
    assert text.count(CV_ORIG) == 1
    text = text.replace(CV_ORIG, CV_NEW)
    assert text.count(UN_ORIG) == 1
    text = text.replace(UN_ORIG, UN_NEW)
    return text


def run(cmd, env=None):
    return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True, env=env)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--worktree", required=True)
    ap.add_argument("--build", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--build-script", default="/tmp/claude-0/s/182825443961/scratchpad/kb/build_kernel.sh")
    ap.add_argument("--list", action="store_true")
    a = ap.parse_args()
    ms = mutants()
    if a.list:
        for m in ms:
            print(m["id"], m["row"], m["mutant"])
        return 0
    src = os.path.join(a.worktree, SRC)
    backup = src + ".own_orig"
    shutil.copyfile(src, backup)
    try:
        with open(src, encoding="utf-8", newline="") as f:
            orig = f.read()
        with open(src, "w", encoding="utf-8", newline="") as f:
            f.write(patched(orig))
        r = run(["bash", a.build_script, a.worktree, a.build, "dino8_kernel_tests"])
        print(r.stdout[-400:])
        exe = os.path.join(a.build, "tests", "dino8_kernel_tests")
        results = []
        base_tests = sorted(set(m["test"] for m in ms))
        for t in base_tests:   # the unmutated patched binary must pass
            env = dict(os.environ, DINO8_TEST_FILTER=t)
            env.pop("D8_OWN", None)
            p = run([exe], env)
            if p.returncode != 0 or "FAILED" in p.stdout:
                print("BASELINE FAILS for", t)
                return 2
        for m in ms:
            env = dict(os.environ, DINO8_TEST_FILTER=m["test"], D8_OWN=str(m["id"]))
            p = run([exe], env)
            killed = p.returncode != 0 or "FAILED" in p.stdout
            results.append(dict(m, killed=killed))
            print(m["id"], m["row"], "killed" if killed else "SURVIVED", m["mutant"])
    finally:
        shutil.copyfile(backup, src)
        os.remove(backup)
    summary = {}
    for m in results:
        s = summary.setdefault(m["row"], {"own_mutants": 0, "own_killed": 0})
        s["own_mutants"] += 1
        s["own_killed"] += 1 if m["killed"] else 0
    with open(a.out, "w", encoding="utf-8") as f:
        json.dump({"tool": "own_mutants_lispimpl.py", "source": SRC, "summary": summary, "mutants": results}, f, indent=1, sort_keys=True)
        f.write("\n")
    print(json.dumps(summary, indent=1))
    return 0


if __name__ == "__main__":
    sys.exit(main())
