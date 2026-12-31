#!/usr/bin/env python3
"""Oracle generator of the census104 family: command-alias rows of the 2D drafting kernel (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censushundredfour_data.h, dino8-kernel/tests/extra/fam_censushundredfour_tests.cpp and
tools/xo/family_harness/censushundredfour_rows.json. `--check` fails when a committed output differs.

Oracle: the pairs (alias, command) are read from the Register statements of the rows ("the command alias X as a shortcut for Y"). Every other
expected value comes from the small Python model in this file, written from the rules stated in the row clauses: the PGP line layout
"ALIAS, *COMMAND", the word grammar of the editor (1 to 31 letters, digits, underscore or hyphen), capitals as canonical spelling, a sorted
saved text, line counting for Load, and a journal model for undo and redo. Nothing reads a C++ table and no value is taken from another program.
"""
import json
import os
import re
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
P = "D8-AUTOCAD-CENSUS-"
SPLIT0 = 9801
BASE_REF = "origin/claude/pdf-audit-i2bvwm"
# rows to take, in id order (the ones the register still has open and unclaimed)
SUFFIXES = ["0060", "0075", "0077", "0080", "0081", "0082", "0083", "0085", "0089", "0091", "0092", "0093", "0096", "0098", "0099", "0104", "0107",
            "0108", "0109", "0111", "0116", "0118", "0121", "0122", "0123", "0126", "0128", "0132", "0133", "0134", "0138"]
# probes of the earlier shipped lists (core list and the earlier further lists), alias and command as the shipped text spells them
PROBES = [("A", "ARC"), ("AA", "AREA"), ("C", "CIRCLE"), ("IMP", "IMPORT"), ("UN", "UNITS"), ("AL", "ALIGN"), ("BR", "BREAK"), ("PL", "PLINE"), ("REG", "REGION"), ("SU", "SUBTRACT"), ("XL", "XLINE")]
WS = " \t\n\v\f\r"


def q(s):
    out = ['"']
    for b in s.encode("utf-8"):
        ch = chr(b)
        if ch == "\\":
            out.append("\\\\")
        elif ch == '"':
            out.append('\\"')
        elif ch == "\n":
            out.append("\\n")
        elif b < 0x20 or b >= 0x7F:
            out.append("\\%03o" % b)
        else:
            out.append(ch)
    out.append('"')
    return "".join(out)


def raw(s):
    """an arbitrary byte string: C literal with octal escapes (a NUL is carried by the length, so the data uses std::string)"""
    return q(s)


def load_register():
    text = subprocess.run(["git", "-C", ROOT, "show", BASE_REF + ":parity/register/autocad/CENSUS.jsonl"], stdout=subprocess.PIPE, universal_newlines=True, check=True).stdout
    return {json.loads(ln)["id"]: json.loads(ln) for ln in text.split("\n") if ln.strip()}


def pair_of(reg, suffix):
    st = reg[P + suffix]["statement"]
    m = re.match(r"Dino 8 provides the command alias (\S+) as a shortcut for (\S+)\.$", st)
    assert m, st
    return m.group(1), m.group(2)


# ------------------------------------------------------------------------------------------------------------------ the model
def valid_word(s):
    return re.fullmatch(r"[A-Za-z0-9_-]{1,31}", s) is not None and "\n" not in s  # fullmatch with $-free pattern: a trailing newline is not matched


def lenient_ok(s):
    """the underlying AliasTable::Set rule: not empty and none of blank, tab, comma, semicolon, star"""
    return s != "" and not any(c in s for c in " \t,;*")


def parse_line_parts(line):
    """(alias, command) or None when the line has no comma or no star; empty parts are returned as ''"""
    if ";" in line:
        line = line[:line.index(";")]
    line = line.strip(WS)
    if not line:
        return "skip"
    if "," not in line:
        return None
    a, rest = line.split(",", 1)
    a = a.strip(WS)
    rest = rest.strip(WS)
    if not rest or rest[0] != "*":
        return None
    return a, rest[1:].strip(WS)


def model_load(text, strict, start=None):
    """(bad, table dict) of the PGP text; strict = the editor's word grammar, else the table's own rule"""
    table = dict(start or {})
    bad = 0
    for ln in text.split("\n"):
        r = parse_line_parts(ln)
        if r == "skip":
            continue
        if r is None:
            bad += 1
            continue
        a, c = r
        ok = (valid_word(a) and valid_word(c)) if strict else (lenient_ok(a) and lenient_ok(c))
        if not ok:
            bad += 1
            continue
        table[a.upper()] = c.upper()
    return bad, table


def save_text(table):
    return "".join("%s, *%s\n" % (a, table[a]) for a in sorted(table))


# the further list written the way the header writes it (my own words: the thirty pairs of the rows)
def mixed_case(s):
    return "".join(ch.lower() if i % 2 == 0 else ch.upper() for i, ch in enumerate(s))


REFUSE_WORDS = ["", " ", "A B", " LINE", "LINE ", "\tLINE", "LINE\t", "\fLINE", "LINE\f", "\rLINE", "LINE\r", "\nLINE", "LINE\n", "\u00a0LINE", "LINE\u00a0",
                "\x0bLINE", "A,B", "A;B", "*A", "A*", "A.B", "A/B", "A:B", "LINE\x1f", "\x1fLINE", "LINE\x7f", "\x7f", "caf\u00e9", "\u00e9", "A" * 32, "B" * 33, "X" * 64,
                "A=B", "A'B", "A\"B", "(A)", "A\\B", "A+B", "#A", "0x1f\x1f", "@", "[", "`", "{", "]", "^", "A@", "[A", "A`", "{A"]
ACCEPT_COMMANDS = [("ZOOMIN", "ZOOMIN"), ("zoom_in", "ZOOM_IN"), ("Mixed-Case9", "MIXED-CASE9"), ("a", "A"), ("9", "9"), ("_", "_"), ("-", "-"), ("a" * 31, "A" * 31),
                   ("Z" * 30, "Z" * 30), ("Q9_x-Y", "Q9_X-Y"), ("0123456789", "0123456789"), ("abcdefghijklmnopqrstuvwxyz", "ABCDEFGHIJKLMNOPQRSTUVWXYZ")]
NEW_ALIASES = [("ZZ", "ZZ"), ("x_1", "X_1"), ("Q-9", "Q-9"), ("n" * 31, "N" * 31), ("7", "7"), ("-", "-")]
TABLE_SET_CASES = [("A", "B", True), ("a-b_c", "x.y", True), ("A", "", False), ("", "B", False), ("A B", "C", False), ("A", "C D", False), ("A\tB", "C", False),
                   ("A", "C\tD", False), ("A,B", "C", False), ("A", "C,D", False), ("A;B", "C", False), ("A", "C;D", False), ("*A", "C", False), ("A", "*C", False),
                   ("A*", "C", False), ("A", "C*", False), ("alias", "command", True), ("9", "8", True), ("a.b", "c.d", True)]
TABLE_LOAD_CASES = ["", "A, *B\n", "a ,  * b \n", "A, *B\nA, *C\n", "A, *B ; note\n; whole line\n\n", "A *B\nC, DD\n, *E\nF, *\n", "A, *B\nno comma\nC, DD\n",
                    "A B, *C\n", "A, *C D\n", "A, *B\r\nC, *D\r\n", "A,*B", "A, *B\nC;D, *E\nF, *G*H\n", "\f A \t,\r *\v B \r\n", "x, *y\nX, *Z\n", "A.B, *C-D\n", "A, *B\n \t \n\f\n"]


def script_model(a, c, ops):
    """simulate the editor from the shipped table for the alias a (command c); returns step records"""
    cur = c  # the command a stands for, None when removed
    undo, redo, out = [], [], []

    def rec(op, text, ok):
        res = cur if cur is not None else a.upper()
        out.append((op, text, ok, res, cur is not None, len(undo), len(redo), delta[0]))
    delta = [0]
    for op, text in ops:
        if op == "S":
            ok = valid_word(a) and valid_word(text)
            new = text.upper()
            if cur != new:
                undo.append((cur, new))
                redo = []
                if cur is None:
                    delta[0] += 1
                cur = new
            rec(op, text, ok)
        elif op == "X":
            if cur is None:
                rec(op, "", False)
            else:
                undo.append((cur, None))
                redo = []
                cur = None
                delta[0] -= 1
                rec(op, "", True)
        elif op == "U":
            if not undo:
                rec(op, "", False)
            else:
                b, af = undo.pop()
                redo.append((b, af))
                if b is None:
                    delta[0] -= 1
                elif af is None:
                    delta[0] += 1
                cur = b
                rec(op, "", True)
        else:
            if not redo:
                rec(op, "", False)
            else:
                b, af = redo.pop()
                undo.append((b, af))
                if af is None:
                    delta[0] -= 1
                elif b is None:
                    delta[0] += 1
                cur = af
                rec(op, "", True)
    return out


def row_script(a, c):
    # a1, a2 differ from c and from each other; a3 differs from a1 and a2
    ops = [("U", ""), ("R", ""), ("S", "ZOOMA"), ("S", "zooma"), ("S", "ZOOMB"), ("X", ""), ("X", ""), ("U", ""), ("U", ""), ("S", "ZOOMC"), ("R", ""),
           ("U", ""), ("U", ""), ("U", ""), ("U", ""), ("R", ""), ("R", ""), ("R", ""), ("R", ""), ("U", ""), ("R", ""), ("S", c)]
    return script_model(a, c, ops)


def load_cases(a, c):
    A, C = a.upper(), c.upper()
    texts = ["", "%s, *%s\n" % (a, c), "%s , * %s ; comment\n\n" % (a.lower(), c.lower()), "%s, *ONE\n%s, *TWO\n" % (a, a), "%s, *ONE\n%s, *bad word\n" % (a, a),
             "%s, *%s\nnocomma\n%s *%s\n" % (a, c, a, c), "%s, *%s\nnocomma\nB, CD\n, *D\n" % (a, c), "%s, *%s\nnocomma\nB, CD\n, *D\nE, *\n" % (a, c),
             "nocomma\n%s, *%s\nB, CD\n, *D\nE, *\n" % (a, c),
             "%s, *%s\nnocomma\nB, CD\n, *D\nE, *\nF G, *H\n" % (a, c), "\f %s \t,\r*\v %s \r\n" % (a, c), "%s, *%s\r\nB, *D\r\n" % (a, c), "%s, *%s" % (a, c), "%s,*%s\n" % (a, c),
             "; %s, *%s\n" % (a, c), "%s.X, *%s\n" % (a, c), "%s, *%s.X\n" % (a, c), "%s, *%s\n" % ("A" * 32, c), "%s, *%s\n" % (a, "C" * 32),
             "%s, *%s ; later\n%s, *%s\n" % (a, "FIRST", a, "SECOND"), "B, *D\nE, *F\nG, *H\n", "%s, *%s\n%s, *%s\n" % (a, "UP", a.lower(), "low"),
             "%s, *%s\n  \t \n\f\r\n\v\nx" % (a, c), "x"]
    out = []
    for t in texts:
        bad, table = model_load(t, True)
        out.append((t, bad, table.get(A, A), A in table, len(table)))
    return out


def row_case(a, c):
    A, C = a.upper(), c.upper()
    variants = [a.lower(), A, mixed_case(a)]
    nonalias = [a + "_9x", "Z" + a + "9", C, C.lower(), a + "-", "0" + a + "0"]
    accept = [(t, cn) for t, cn in ACCEPT_COMMANDS] + [(c.lower(), C), (mixed_case(c), C)]
    return {"alias": a, "command": c, "variants": variants, "nonalias": nonalias, "accept": accept, "script": row_script(a, c), "loads": load_cases(a, c)}


def further_text_model(pairs):
    return save_text({a.upper(): c.upper() for a, c in pairs})


def emit(reg):
    pairs = [pair_of(reg, s) for s in SUFFIXES]
    rows = []
    for idx, s in enumerate(SUFFIXES):
        a, c = pairs[idx]
        rows.append({"suffix": s, "id": P + s, "alias": a, "command": c, "case": row_case(a, c), "split": "D8-AUTOCAD-SPLITB-%d" % (SPLIT0 + idx)})
    # the further list = every row pair except L (shipped in the core list)
    further = [(a, c) for a, c in pairs if a != "L"]
    assert len(further) == 30
    D = ["// GENERATED by tools/xo/family_harness/gen_censushundredfour.py - do not edit; regenerate with the script.",
         "// Case tables of the census104 family. Every expected value comes from the Python model named in the generator.",
         "#pragma once", "", "#include <string>", "#include <vector>", "", '#include "../fam_censushundredfour_types.h"', "", "namespace fam_censushundredfour {", ""]
    D.append("inline const std::string k_further_save = %s;" % q(further_text_model(further)))
    D.append("inline const size_t k_further_count = %d;" % len(further))
    D.append("inline const std::vector<Pair> k_probes = {" + ", ".join("{%s, %s}" % (q(a), q(c)) for a, c in PROBES) + "};")
    D.append("inline const std::vector<Pair> k_new_aliases = {" + ", ".join("{%s, %s}" % (q(a), q(c)) for a, c in NEW_ALIASES) + "};")
    D.append("inline const std::vector<std::string> k_refuse = {" + ", ".join(q(x) for x in REFUSE_WORDS) + "};")
    D.append("inline const std::vector<SetCase> k_table_set = {" + ", ".join("{%s, %s, %s}" % (q(a), q(c), "true" if ok else "false") for a, c, ok in TABLE_SET_CASES) + "};")
    D.append("inline const std::vector<TableLoad> k_table_load = {")
    for t in TABLE_LOAD_CASES:
        bad, table = model_load(t, False)
        D.append("    {%s, %d, %d, %s}," % (q(t), bad, len(table), "{" + ", ".join("{%s, %s}" % (q(a), q(table[a])) for a in sorted(table)) + "}"))
    D.append("};")
    D.append("inline const std::vector<RowCase> k_rows = {")
    for r in rows:
        k = r["case"]
        D.append("    {%s, %s, %s, %s," % (q(r["id"]), q(k["alias"]), q(k["command"]), "false" if k["alias"] == "L" else "true"))
        D.append("     {" + ", ".join(q(x) for x in k["variants"]) + "},")
        D.append("     {" + ", ".join(q(x) for x in k["nonalias"]) + "},")
        D.append("     {" + ", ".join("{%s, %s}" % (q(t), q(cn)) for t, cn in k["accept"]) + "},")
        D.append("     {" + ", ".join("{'%s', %s, %s, %s, %s, %d, %d, %d}" % (o, q(t), "true" if ok else "false", q(res), "true" if has else "false", u, rd, dl)
                                     for o, t, ok, res, has, u, rd, dl in k["script"]) + "},")
        D.append("     {" + ", ".join("{%s, %d, %s, %s, %d}" % (q(t), b, q(res), "true" if has else "false", n) for t, b, res, has, n in k["loads"]) + "}},")
    D.append("};")
    D.append("")
    D.append("}  // namespace fam_censushundredfour")
    T = ["// GENERATED by tools/xo/family_harness/gen_censushundredfour.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censushundredfour_data.h through fam_censushundredfour_support.h.",
         '#include "data/fam_censushundredfour_data.h"', '#include "fam_censushundredfour_support.h"', '#include "test_registry.h"', ""]
    for r in rows:
        r["test"] = "FamCensusHundredFourAlias" + r["alias"].lower().capitalize()
        T.append("D8_EXTRA_TEST(%s) {" % r["test"])
        for cl, fn in [("c1", "CheckShipped"), ("c2", "CheckNotAlias"), ("c3", "CheckRebind"), ("c4", "CheckRemove"), ("c5", "CheckSaveLoad"), ("c6", "CheckUndoRedo"),
                       ("c7", "CheckTable")]:
            T.append("  // clause: %s %s" % (r["id"], cl))
            T.append('  fam_censushundredfour::%s("%s");' % (fn, r["id"]))
        T.append("}")
        T.append("")
    return "\n".join(D), "\n".join(T), rows


CL = {
    "c1": "the shipped alias table maps the alias to the command in any letter case (all lower, all capitals, alternating), lists it as a line of the saved text, keeps earlier shipped aliases, and the further list holds exactly thirty aliases (a thirty-first one is caught)",
    "c2": "a word that is not an alias (the alias with a tail or a head, the command word itself in any case) resolves to itself in capitals and is not an alias",
    "c3": "the alias is rebound to any command word of 1 to 31 letters, digits, underscore or hyphen, kept in capitals, and every other text (empty, blank, comma, semicolon, star, other punctuation, padding by blank, tab, carriage return, form feed, vertical tab, newline, NUL or no-break space, control characters, 32 characters or more, non-ASCII) is refused with a message naming the alias, leaving the table and the undo list unchanged; new aliases follow the same word rule",
    "c4": "removing the alias makes the word resolve to itself and drops the line from the saved text, a second removal is refused with a message naming the alias, and undo brings the alias back",
    "c5": "the saved text loads into a fresh editor to the same table, and loading a PGP text replaces the table by its lines, counting the lines it cannot apply (no comma, no star, an empty or invalid word), applying the later of two lines for an alias, ignoring comments and empty lines and trimming blanks around the parts",
    "c6": "undo restores the table before the last change, redo applies it again, both report false at the ends of the list, a change that keeps the table adds no entry, and a new change in the middle of the list discards the pending redo entries",
    "c7": "the alias table underneath refuses an alias or command that is empty or holds a blank, tab, comma, semicolon or star, and reading PGP text counts the lines that have no comma, no star or such a word",
}


def rows_json(rows):
    out = []
    for r in rows:
        a, c = r["alias"], r["command"]
        op = "an entry of the command-alias table of the 2D drafting kernel (cad2d_census104_alias.h)"
        statement = ("Dino 8 provides the command alias %s as a shortcut for %s, held as an entry of its command-alias table (kernel cad2d_census104_alias.h): the shipped table "
                     "maps %s, in any letter case, to %s and every word that is not an alias to itself in capitals; the alias is rebound to a command word of 1 to 31 letters, digits, "
                     "underscore or hyphen (kept in capitals) and every other text is refused with a message naming the alias and leaving the table unchanged; the alias is removed; "
                     "the table is written as alias lines and read back, counting the lines it cannot apply; and each change is undone and redone." % (a, c, a, c))
        rest = ("that the command %s does what the reference application's command of that name does, equality of any result with it, the reference application's own alias file "
                "layout, its alias editing dialog and its per-profile handling of aliases" % c)
        notes = ("P2 census104 2026-12-31: test extra::%s in dino8-kernel/tests/extra/fam_censushundredfour_tests.cpp, tables from tools/xo/family_harness/gen_censushundredfour.py "
                 "(oracle: a Python model of the alias text layout, word grammar, capitals, sorted saved text, line counting and an undo journal); clauses %s all asserted; "
                 "narrowed to %s, remainder in open row %s" % (r["test"], ", ".join(sorted(CL)), op, r["split"]))
        badl = [t[1] for t in r["case"]["loads"] if t[1] >= 2]
        corpus = ("fam_censushundredfour_tests.cpp: alias %s read through three letter-case spellings, 6 further words that are not aliases, %d accepted command texts and %d refused texts "
                  "(with NUL padding built in the test), %d new-alias texts, removed and restored, saved and reloaded, loaded from %d PGP texts (%d of them with two or more bad lines, bad counts %s, of mixed kinds), walked through an undo and redo script of %d steps, plus %d table set cases and %d table load texts" % (
                      a, len(r["case"]["accept"]), len(REFUSE_WORDS) + 4, len(NEW_ALIASES), len(r["case"]["loads"]), len(badl), "/".join(str(x) for x in sorted(badl)), len(r["case"]["script"]), len(TABLE_SET_CASES), len(TABLE_LOAD_CASES)))
        out.append({"id": r["id"], "split_id": r["split"], "test": "extra::" + r["test"], "program": "autocad", "op": op, "statement": statement, "corpus": corpus,
                    "tolerance": {"class": "EXACT", "threshold": "resolved commands, saved text and counts compared exactly as text and integers; every refusal compared by result, message and unchanged state"},
                    "clauses": [{"id": k, "text": CL[k]} for k in sorted(CL)], "rest": rest, "notes": notes})
    return out


def main():
    reg = load_register()
    data, tests, rows = emit(reg)
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censushundredfour_data.h"): data + "\n",
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censushundredfour_tests.cpp"): tests + "\n",
        os.path.join(ROOT, "tools", "xo", "family_harness", "censushundredfour_rows.json"): json.dumps(rows_json(rows), indent=1, ensure_ascii=False) + "\n",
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
    print("rows", len(rows))
    sys.exit(bad)


if __name__ == "__main__":
    main()
