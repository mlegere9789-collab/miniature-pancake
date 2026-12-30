#!/usr/bin/env python3
"""Oracle generator of the census35 family (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censusthirtyfive_data.h, dino8-kernel/tests/extra/fam_censusthirtyfive_tests.cpp and
tools/xo/family_harness/censusthirtyfive_rows.json. `--check` fails when a committed output differs.

Oracles (all outside the C++ under test, none reads a C++ table):
  * aliases: the alias/command pair is the one written in the Register row statement (read from parity/register/autocad/CENSUS.jsonl); the lookup,
    noise, file-reader and ordering expectations come from a small Python model of the plain "ALIAS, *COMMAND" file layout (case folded to upper
    case, ';' starts a comment, a line needs a comma and a '*' before a command without blanks or separators, a later definition replaces an earlier
    one, the listing is sorted by byte order);
  * system variables: the spec table SPEC below, typed here from the clause texts (type, default, inclusive range, drawing-saved flag, read-only
    flag); accepted and refused offers, stored values and the 'NAME=value' drawing-text lines are computed from it by the rules written in the
    clause texts (an integer variable takes whole numbers only, a real takes finite numbers, a refused offer changes nothing).
"""
import json
import os
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
A = "D8-AUTOCAD-CENSUS-"
SPLIT0 = 8901
BASE_REF = "origin/claude/pdf-audit-i2bvwm"


def q(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n").replace("\t", "\\t") + '"'


def d(v):
    return repr(float(v))


def load_register():
    rows = {}
    # the census statements as they were before this family narrowed them (the generator must give the same output when run again)
    text = subprocess.run(["git", "-C", ROOT, "show", BASE_REF + ":parity/register/autocad/CENSUS.jsonl"], stdout=subprocess.PIPE, universal_newlines=True, check=True).stdout
    for ln in text.split("\n"):
        if ln.strip():
            r = json.loads(ln)
            rows[r["id"]] = r
    return rows


# ---------------------------------------------------------------------------------------------------------------- alias model
ALIAS_IDS = ["0013", "0014", "0015", "0017", "0019", "0021", "0024", "0031", "0032", "0034", "0037", "0038", "0040", "0042", "0044", "0048",
             "0050", "0051", "0054", "0055", "0056", "0058", "0059", "0061", "0065", "0067", "0068", "0069", "0070", "0072"]


def parse_alias_text(text):
    """model of the file reader: returns (dict alias->command, number of malformed lines)"""
    table, bad = {}, 0
    for line in text.split("\n"):
        line = line.split(";")[0].strip()
        if not line:
            continue
        if "," not in line:
            bad += 1
            continue
        a, c = line.split(",", 1)
        a, c = a.strip(), c.strip()
        if not c.startswith("*"):
            bad += 1
            continue
        c = c[1:].strip()
        if any((not x) or any(ch in " \t,;*" for ch in x) for x in (a, c)):
            bad += 1
            continue
        table[a.upper()] = c.upper()
    return table, bad


def mixed_case(s):
    return "".join(ch.lower() if i % 2 == 0 else ch for i, ch in enumerate(s))


FILE_CASES = [
    "; only a comment\n\n",
    "NOCOMMA\n",
    "X1, ARRAY2\n",
    "X1, *\n",
    "X 1, *ABC\n",
    ", *ABC\n",
    "X1, *AB C\n",
    "x1 , *abc ; note\n",
    "X1, *A\nX1, *B\n",
    "  \t X1 ,\t*Abc  \n",
    "   \n\t\n",
    " \t X1 \t, *ABC\n",
    "X1, * Abc  \n",
    "NOCOMMA\nX1, *ABC\n",
    "X9, ARRAY\nX1, *ABC\n",
    "X1,*ABC\n",
    "  X1, * Abc  \n",
]
SET_CASES = [("X1", "ABC"), (" ", "ABC"), ("", "ABC"), ("A B", "ABC"), ("A,B", "ABC"), ("A;B", "ABC"), ("A*", "ABC"), ("A\tB", "ABC"), ("X1", ""), ("X1", "AB C"), ("X1", "*ABC")]


def set_ok(a, c):
    return all(x and not any(ch in " \t,;*" for ch in x) for x in (a, c))


def alias_rows(reg):
    out = []
    pairs = []
    for n in ALIAS_IDS:
        st = reg[A + n]["statement"]
        words = st.split()
        a, c = words[words.index("alias") + 1], words[-1].rstrip(".")
        assert words[words.index("alias") + 2:words.index("alias") + 6] == ["as", "a", "shortcut", "for"], st
        pairs.append((A + n, a, c))
    order = sorted(a for _, a, _ in pairs)
    assert len(set(order)) == len(order)
    return pairs, order


# ---------------------------------------------------------------------------------------------------------------- variable model
# name: (row suffix, type, default, lo, hi, lo_exclusive, saved, readonly, what the variable controls, short phrase)
SPEC = {
    "ATTDIA": ("0207", "i", 1, 0, 1, False, True, False),
    "ATTMULTI": ("0208", "i", 1, 0, 1, False, True, False),
    "BLIPMODE": ("0218", "i", 0, 0, 1, False, True, False),
    "CAMERADISPLAY": ("0227", "i", 0, 0, 1, False, True, False),
    "COMPASS": ("0249", "i", 0, 0, 1, False, True, False),
    "DEFAULTLIGHTING": ("0263", "i", 1, 0, 1, False, True, False),
    "QTEXTMODE": ("0501", "i", 0, 0, 1, False, False, False),
    "GRIDMAJOR": ("0375", "i", 4, 1, 100, False, True, False),
    "HALOGAP": ("0388", "i", 1, 0, 100, False, True, False),
    "CAMERAHEIGHT": ("0228", "r", 0.0, 0.0, None, False, True, False),
    "LENSLENGTH": ("0419", "r", 50.0, 1.0, 1000.0, False, True, False),
    "CMLSTYLE": ("0247", "t", "STANDARD", None, None, False, True, False),
    "ATTREQ": ("0209", "i", 1, 0, 1, False, False, False),
    "CALCINPUT": ("0226", "i", 1, 0, 1, False, False, False),
    "GRIPTIPS": ("0384", "i", 1, 0, 1, False, False, False),
    "HPDOUBLE": ("0393", "i", 0, 0, 1, False, False, False),
    "IMAGEHLT": ("0400", "i", 0, 0, 1, False, False, False),
    "MENUBAR": ("0439", "i", 0, 0, 1, False, False, False),
    "EXPERT": ("0343", "i", 0, 0, 5, False, False, False),
    "MTEXTTOOLBAR": ("0446", "i", 2, 0, 2, False, False, False),
    "OLEHIDE": ("0465", "i", 0, 0, 3, False, False, False),
    "CURSORSIZE": ("0260", "i", 10, 1, 100, False, False, False),
    "GRIPSIZE": ("0383", "i", 6, 1, 255, False, False, False),
    "RASTERDPI": ("0503", "i", 300, 100, 32767, False, False, False),
    "CIRCLERAD": ("0235", "r", 0.0, 0.0, None, False, False, False),
    "DONUTID": ("0327", "r", 0.5, 0.0, None, False, False, False),
    "DONUTOD": ("0328", "r", 1.0, 0.0, None, True, False, False),
    "PRODUCT": ("0489", "t", "Dino 8", None, None, False, False, True),
}
TYPE_WORD = {"i": "an integer", "r": "a real number", "t": "a text"}


def fmt_num(v):
    return "%.17g" % v


def var_offers(name):
    """(accept, reject, numbers, alt) computed from the spec"""
    _, t, dflt, lo, hi, excl, saved, ro = SPEC[name]

    def mk(text, value):
        if t == "t":
            line = "%s=%s" % (name, value)
            return (text, "Ok", 0.0, value, line)
        return (text, "Ok", float(value), "", "%s=%s" % (name, fmt_num(float(value))))

    acc, rej, nums = [], [], []
    if ro:
        for txt in ("Other", "", "7"):
            rej.append((txt, "ReadOnly", 0.0, "", ""))
        nums.append((1.0, "ReadOnly"))
        return acc, rej, nums, -1
    if t == "t":
        acc += [mk("Walls", "Walls"), mk("  Plan A  ", "Plan A"), mk("x", "x")]
        rej += [("   ", "OutOfRange", 0.0, "", ""), ("", "OutOfRange", 0.0, "", "")]
        nums.append((1.0, "BadType"))
    elif t == "i":
        mid = (lo + hi) // 2
        acc += [mk(str(lo), lo), mk(str(hi), hi), mk(str(mid), mid), mk(" %d " % hi, hi)]
        rej += [(str(lo - 1), "OutOfRange", 0.0, "", ""), (str(hi + 1), "OutOfRange", 0.0, "", ""), ("abc", "BadType", 0.0, "", ""), ("", "BadType", 0.0, "", ""),
                ("1.5", "BadType", 0.0, "", ""), ("0x10", "BadType", 0.0, "", ""), ("5x", "BadType", 0.0, "", "")]
        nums += [(float(mid), "Ok"), (float(hi), "Ok"), (float(lo - 1), "OutOfRange"), (float(hi + 1), "OutOfRange"), (float(mid) + 0.5, "BadType")]
    else:
        if excl:
            acc += [mk("1e-9", 1e-9), mk("3.25", 3.25)]
            rej += [("0", "OutOfRange", 0.0, "", ""), ("-1", "OutOfRange", 0.0, "", "")]
            nums += [(3.25, "Ok"), (0.0, "OutOfRange")]
        else:
            top = hi if hi is not None else 1e6
            acc += [mk(repr(lo) if lo else "0", lo), mk("2.5", 2.5), mk(repr(top) if hi is not None else "1e6", top)]
            if hi is not None:
                acc += [mk("%s" % repr(hi), hi)]
            rej += [(repr(lo - 0.001), "OutOfRange", 0.0, "", "")]
            if hi is not None:
                rej += [(repr(hi + 0.001), "OutOfRange", 0.0, "", "")]
                nums += [(hi + 0.001, "OutOfRange")]
            nums += [(2.5, "Ok"), (lo - 0.001, "OutOfRange")]
        rej += [("abc", "BadType", 0.0, "", ""), ("", "BadType", 0.0, "", ""), ("nan", "BadType", 0.0, "", ""), ("inf", "BadType", 0.0, "", ""), ("2.5x", "BadType", 0.0, "", "")]
    alt = -1
    for i, a in enumerate(acc):
        same = (a[3] == dflt) if t == "t" else (a[2] == float(dflt))
        if not same:
            alt = i
            break
    return acc, rej, nums, alt


def range_text(name):
    _, t, dflt, lo, hi, excl, saved, ro = SPEC[name]
    if ro:
        return "read-only text, always the product name"
    if t == "t":
        return "a style name (blanks around it removed, an empty name refused), default %s" % dflt
    if t == "i":
        return "an integer from %d to %d, default %d" % (lo, hi, dflt)
    if excl:
        return "a real number above %s, default %s" % (fmt_num(lo), fmt_num(dflt))
    if hi is None:
        return "a real number of at least %s, default %s" % (fmt_num(lo), fmt_num(dflt))
    return "a real number from %s to %s, default %s" % (fmt_num(lo), fmt_num(hi), fmt_num(dflt))


# ---------------------------------------------------------------------------------------------------------------- rows
def build_rows(reg):
    rows = []
    pairs, order = alias_rows(reg)
    cl_alias = {
        "c1": "the alias resolves to its command, in any letter case (upper, lower, alternating)",
        "c2": "a word that is not an alias is not defined, resolves to itself in upper case and cannot be removed; a definition with an empty part, a blank, comma, semicolon or star in a part is refused and changes nothing",
        "c3": "the alias file text saved and read back gives the same table and the same text; a line with blanks, odd case and a trailing comment reads cleanly, malformed lines are counted, a later definition replaces an earlier one",
        "c4": "no earlier shipped alias has this name and every new alias adds an entry (none replaces another)",
        "c5": "the saved list is in strictly ascending alphabetical order and the alias holds its place among the thirty new ones",
    }
    for i, (rid, a, c) in enumerate(pairs):
        rows.append({
            "id": rid, "kind": "alias", "alias": a, "command": c, "test": "FamCensusThirtyFiveAlias" + a.capitalize() if a.isalpha() else "FamCensusThirtyFiveAlias" + a,
            "op": "the shipped alias %s for %s" % (a, c),
            "statement": "Dino 8 ships the command alias %s as a shortcut for %s: the alias file text resolves it to that command in any letter case, a word that is not an alias is not defined, a definition with a bad part is refused, the alias file text saved and read back keeps it, no other shipped alias is replaced by it and the saved list stays alphabetical." % (a, c),
            "clauses": cl_alias, "split": "D8-AUTOCAD-SPLITB-%d" % (SPLIT0 + len(rows)),
            "rest": "running %s when %s is typed at the command line, per-profile rebinding of the alias and showing the target command in suggestions" % (c, a),
            "tol": "resolved command text equal to the command written in the row statement; every pair, case, refusal and position compared exactly",
            "oracle": "the alias/command pair written in the Register statement and a Python model of the plain alias file layout",
            "corpus": "fam_censusthirtyfive_tests.cpp: the shipped alias text loaded; %s resolved in three spellings, two unknown words, 11 refused definitions, saved and read back, 10 file texts, no shadowing, listing position" % a,
        })
    cl_var = {
        "c1": "the variable exists with its default (the same in imperial and metric drawings), is read as its own type only, and its name is found in any letter case but not as a longer or shorter name",
        "c2": "every offered value inside the declared type and range is accepted, in upper and lower case name, and stored exactly (a padded integer text is accepted)",
        "c3": "every value outside the range, of the wrong type or not a finite number is refused with the status OutOfRange or BadType and the stored value stays as it was",
        "c4": "setting it as a number follows the same rules (the same status, a non-whole number refused for an integer, a text variable refused with BadType)",
        "c5": "drawing text: a drawing-saved variable writes NAME=value and is restored by reload (a drawing text without it resets it to the default) and the reload counts the lines it applied (refused, unknown, session-only and viewport-keyed lines are not applied and do not stop the reading); a session variable is not written and is left alone by a reload; a line keyed for a viewport or space variable restores that key only and leaves the current viewport and space as they were",
    }
    cl_ro = {
        "c1": cl_var["c1"],
        "c2": "every attempt to set it, as text or as a number, is refused with the status ReadOnly and the value stays the default",
        "c3": "it is not written into the drawing text and a drawing text line for it is not applied",
    }
    for suffix, name in sorted((v[0], k) for k, v in SPEC.items()):
        s = SPEC[name]
        st = reg[A + suffix]["statement"]
        what = st.split("which holds or controls: ", 1)[1].rstrip(".")
        ro = s[7]
        rows.append({
            "id": A + suffix, "kind": "var", "name": name, "test": "FamCensusThirtyFiveVar" + name.capitalize(),
            "op": "the %s system variable as %s" % (name, range_text(name)),
            "statement": "Dino 8 provides the %s system variable as %s%s: set, get%s under the declared rules, with the refusal status and unchanged value for anything else." % (
                name, range_text(name), ", " + ("drawing-saved" if s[6] else "session-only") if not ro else "", "" if ro else ", save and reload"),
            "clauses": cl_ro if ro else cl_var, "split": "D8-AUTOCAD-SPLITB-%d" % (SPLIT0 + len(rows)),
            "rest": "what the variable %s in the application (%s), undo of a change and the reference application's own values and ranges" % (
                "controls" if not ro else "reports", what),
            "tol": "stored value compared exactly (equal as a double or as text); status of each offer compared exactly",
            "oracle": "a Python spec table typed from the clause texts (type, default, inclusive range, saved and read-only flags)",
            "corpus": "fam_censusthirtyfive_tests.cpp: %s offered the oracle's accepted, refused and numeric cases, default read in two drawing kinds, drawing text saved and reloaded" % name,
        })
    return rows, pairs, order


def tolerance(r):
    return {"class": "EXACT", "threshold": r["tol"]}


# ---------------------------------------------------------------------------------------------------------------- emit
def emit(reg):
    rows, pairs, order = build_rows(reg)
    D, T = [], []
    D.append("// GENERATED by tools/xo/family_harness/gen_censusthirtyfive.py - do not edit; regenerate with the script.")
    D.append("// Case tables of the census35 family. Every expected value comes from the Python models named in the generator.")
    D.append("#pragma once")
    D.append("")
    D.append("#include <vector>")
    D.append("")
    D.append('#include "../fam_censusthirtyfive_types.h"')
    D.append("")
    D.append("namespace fam_censusthirtyfive {")
    D.append("")
    D.append("inline const std::vector<AliasCase> k_alias = {")
    for rid, a, c in pairs:
        noisy = "  %s ,\t*%s  ; note" % (mixed_case(a), mixed_case(c))
        table, bad = parse_alias_text(noisy + "\n")
        assert table == {a: c} and bad == 0
        D.append("    {%s, %s, %s, %s, %s, %s, %s, %d}," % (q(rid), q(a), q(c), q(mixed_case(a)), q(a + "ZZ"), q("z" + a.lower()), q(noisy), order.index(a)))
    D.append("};")
    D.append("inline const int k_alias_count = %d;" % len(pairs))
    D.append("")
    D.append("inline const std::vector<SetCase> k_set = {")
    for a, c in SET_CASES:
        D.append("    {%s, %s, %s}," % (q(a), q(c), "true" if set_ok(a, c) else "false"))
    D.append("};")
    D.append("")
    D.append("inline const std::vector<FileCase> k_file = {")
    for txt in FILE_CASES:
        table, bad = parse_alias_text(txt)
        probe = "X1" if "X1" in table else ""
        D.append("    {%s, %d, %s, %s}," % (q(txt), bad, q(probe), q(table.get("X1", ""))))
    D.append("};")
    D.append("")
    D.append("inline const std::vector<VarCase> k_var = {")
    for r in rows:
        if r["kind"] != "var":
            continue
        name = r["name"]
        _, t, dflt, lo, hi, excl, saved, ro = SPEC[name]
        acc, rej, nums, alt = var_offers(name)

        def offers(lst):
            return "{" + ", ".join("{%s, %s, %s, %s, %s}" % (q(o[0]), q(o[1]), d(o[2]), q(o[3]), q(o[4])) for o in lst) + "}"
        D.append("    {%s, %s, '%s', %s, %s, %s, %s,\n     %s,\n     %s,\n     {%s}, %d}," % (
            q(r["id"]), q(name), t, d(0.0 if t == "t" else dflt), q(dflt if t == "t" else ""), "true" if saved else "false", "true" if ro else "false",
            offers(acc), offers(rej), ", ".join("{%s, %s}" % (d(v), q(res)) for v, res in nums), alt))
    D.append("};")
    D.append("")
    D.append("}  // namespace fam_censusthirtyfive")
    T.append("// GENERATED by tools/xo/family_harness/gen_censusthirtyfive.py - do not edit; regenerate with the script.")
    T.append("// One registered test per Register row; each runs only its own row's cases from data/fam_censusthirtyfive_data.h through fam_censusthirtyfive_support.h.")
    T.append('#include "data/fam_censusthirtyfive_data.h"')
    T.append('#include "fam_censusthirtyfive_support.h"')
    T.append('#include "test_registry.h"')
    T.append("")
    ns = "fam_censusthirtyfive::"
    for r in rows:
        rid = r["id"]
        T.append("D8_EXTRA_TEST(%s) {" % r["test"])
        if r["kind"] == "alias":
            calls = [("c1", 'CheckAliasLookup("%s", %sk_alias);'), ("c2", 'CheckAliasUnknown("%s", %sk_alias, %sk_set);'),
                     ("c3", 'CheckAliasRoundTrip("%s", %sk_alias, %sk_file);'), ("c4", 'CheckAliasNoShadow("%s", %sk_alias, %sk_alias_count);'),
                     ("c5", 'CheckAliasOrder("%s", %sk_alias);')]
            for cl, tpl in calls:
                T.append("  // clause: %s %s" % (rid, cl))
                n = tpl.count("%s")
                args = (rid,) + (ns,) * (n - 1)
                T.append("  " + ns + (tpl % args))
        else:
            ro = SPEC[r["name"]][7]
            if ro:
                calls = [("c1", "CheckVarDefault"), ("c2", "CheckVarReadOnly"), ("c3", "CheckVarDrawingText")]
            else:
                calls = [("c1", "CheckVarDefault"), ("c2", "CheckVarAccept"), ("c3", "CheckVarReject"), ("c4", "CheckVarNumbers"), ("c5", "CheckVarDrawingText")]
            for cl, fn in calls:
                T.append("  // clause: %s %s" % (rid, cl))
                T.append('  %s%s("%s", %sk_var);' % (ns, fn, rid, ns))
        T.append("}")
        T.append("")
    return "\n".join(D), "\n".join(T), rows, pairs


def rows_json(rows, reg):
    out = []
    for r in rows:
        notes = "P2 census35 2026-12-30: test extra::%s in dino8-kernel/tests/extra/fam_censusthirtyfive_tests.cpp, tables from tools/xo/family_harness/gen_censusthirtyfive.py (oracle: %s); clauses %s all asserted; narrowed to %s, remainder in open row %s" % (
            r["test"], r["oracle"], ", ".join(sorted(r["clauses"])), r["op"], r["split"])
        out.append({"id": r["id"], "split_id": r["split"], "test": "extra::" + r["test"], "program": "autocad", "op": r["op"], "statement": r["statement"],
                    "corpus": r["corpus"], "tolerance": tolerance(r), "clauses": [{"id": c, "text": r["clauses"][c]} for c in sorted(r["clauses"])],
                    "rest": r["rest"], "notes": notes})
    return out


def main():
    reg = load_register()
    data, tests, rows, pairs = emit(reg)
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusthirtyfive_data.h"): data + "\n",
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusthirtyfive_tests.cpp"): tests + "\n",
        os.path.join(ROOT, "tools", "xo", "family_harness", "censusthirtyfive_rows.json"): json.dumps(rows_json(rows, reg), indent=1, ensure_ascii=False) + "\n",
    }
    bad = 0
    for p, txt in outs.items():
        if "--check" in sys.argv:
            if not os.path.exists(p) or open(p, encoding="utf-8").read() != txt:
                print("DIFFERS:", p)
                bad = 1
        else:
            os.makedirs(os.path.dirname(p), exist_ok=True)
            open(p, "w", encoding="utf-8", newline="\n").write(txt)
            print("wrote", os.path.relpath(p, ROOT))
    sys.exit(bad)


if __name__ == "__main__":
    main()
