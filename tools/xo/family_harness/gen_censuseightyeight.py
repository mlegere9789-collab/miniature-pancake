#!/usr/bin/env python3
"""Generator of the census88 family: Rhino command-prompt rows (result words, getters and command options).

    python3 tools/xo/family_harness/gen_censuseightyeight.py

Writes dino8-kernel/tests/extra/data/fam_censuseightyeight_data.h, dino8-kernel/tests/extra/fam_censuseightyeight_tests.cpp and
tools/xo/family_harness/censuseightyeight_rows.json. Every expected value comes from censuseightyeight_oracle.py (a separate Python reading of
the grammar); the spec tables below (names, kinds, ranges, words, defaults) are this family's own choice, not any vendor's values.
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import censuseightyeight_oracle as O  # noqa: E402

ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
NS = "fam_censuseightyeight"


def cs(s):
    """C string literal of a latin-1 text (octal escapes for everything not plainly printable)"""
    out = ['"']
    for ch in s:
        c = ord(ch)
        if ch == '"' or ch == "\\":
            out.append("\\" + ch)
        elif 0x20 <= c <= 0x7E and ch != "?":
            out.append(ch)
        else:
            out.append("\\%03o" % c)
    out.append('"')
    return "".join(out)


def num(v):
    return repr(float(v)) if v == int(v) and abs(v) < 1e15 else "%.17g" % v


# ---- the option sets (own spec tables) -------------------------------------------------------------------------------------------------

def opt(name, kind, d, lo=0, hi=0, words=()):
    return dict(name=name, kind=kind, **{"def": d}, lo=lo, hi=hi, words=list(words))


SETS = {
    "toggles": [opt("closed", "switch", "off"), opt("shaded", "switch", "on")],
    "reals": [opt("radius", "real", "2.5", 0.001, 1000), opt("pitch", "real", "0", -50, 50)],
    "wholes": [opt("count", "whole", "4", 1, 64), opt("offset", "whole", "0", -100, 100)],
    "colours": [opt("tint", "colour", "0,0,0"), opt("edge", "colour", "255,128,0")],
    "words": [opt("mode", "words", "b", words=["a", "b", "c"]), opt("side", "words", "left", words=["left", "right"])],
    "write_model": [opt("version", "whole", "8", 2, 8), opt("save_small", "switch", "off"), opt("save_textures", "switch", "on"),
                    opt("unit_scale", "real", "1", 0.0001, 1000000)],
    "read": [opt("import_layers", "switch", "on"), opt("import_hidden", "switch", "off"), opt("scale", "real", "1", 0.000001, 1000000),
             opt("up_axis", "words", "z", words=["y", "z"])],
    "write_other": [opt("overwrite", "switch", "off"), opt("precision", "whole", "6", 0, 15), opt("line_end", "words", "lf", words=["lf", "crlf"]),
                    opt("background", "colour", "255,255,255")],
}

SWITCH_ACC = lambda n: [n, n + "=on", n + "=OFF", n + "=true", n + "=False", " " + n.upper() + " = on ", n, n + "=off", n + "=off"]
SWITCH_REJ = lambda n: [n + "=1", n + "=yes", n + "=", n + "=onn", n + "=on off", n + "s", n + " on", "=on", n + "=0", n + "=ON,"]


def fmt_real(v):
    return "%.12g" % v


def real_inputs(s):
    n, lo, hi = s["name"], s["lo"], s["hi"]
    mid = (lo + hi) / 4.0
    below = lo - max(abs(lo), 1.0) * 1e-4
    above = hi + max(abs(hi), 1.0) * 1e-4
    acc = [n + "=" + fmt_real(lo), n + "=" + fmt_real(hi), n + "=" + fmt_real(mid), n + "=%.3e" % mid, n + "=+" + fmt_real(hi),
           n + "=" + "0" * 39 + "3" if lo <= 3 <= hi else n + "=" + fmt_real(hi), n + "=-0" if lo <= 0 <= hi else n + "=" + fmt_real(lo),
           n + "=" + fmt_real(lo) + "000", n + "=" + fmt_real(hi)]
    rej = [n + "=" + fmt_real(below), n + "=" + fmt_real(above), n + "=abc", n + "=1.", n + "=.5", n + "=1e", n + "=0x10", n + "=nan", n + "=inf",
           n + "=1e999", n + "=", n, n + "=1,5", n + "=--1", n + "=+-1", n + "=1.2.3", n + "=1e+", n + "=" + "0" * 40 + "3", n + "=1 2"]
    return acc, rej


def whole_inputs(s):
    n, lo, hi = s["name"], int(s["lo"]), int(s["hi"])
    mid = (lo + hi) // 2
    acc = [n + "=%d" % lo, n + "=%d" % hi, n + "=%d" % mid, n + "=+%d" % hi, n + "=000000009" if lo <= 9 <= hi else n + "=%d" % hi,
           n + "=-0" if lo <= 0 else n + "=%d" % lo, n + "=%d" % hi]
    rej = [n + "=%d" % (lo - 1), n + "=%d" % (hi + 1), n + "=%d.5" % mid, n + "=a", n + "=", n, n + "=1e1", n + "=1.0", n + "=+", n + "=-", n + "=0x1",
           n + "=0000000009", n + "=1234567890", n + "=--1", n + "=1 2"]
    return acc, rej


COLOUR_ACC = lambda n: [n + "=0,0,0", n + "=255,255,255", n + "=#ff8000", n + "=#FF8001", n + "=12, 34 ,56", n + "=#00000A", n + "=007,08,9",
                        n + "=#ffffff", n + "=#aaffbb", n + "=#09AF09", n + "=#a0F0f0", n + "=#ffffff"]
COLOUR_REJ = lambda n: [n + "=256,0,0", n + "=0,256,0", n + "=0,0,256", n + "=-1,0,0", n + "=1,2", n + "=1,2,3,4", n + "=#12345", n + "=#1234567", n + "=#gg0000",
                        n + "=ff8000", n + "=1.5,2,3", n + "=a,b,c", n + "=1,,3", n + "=#12345G", n + "=#0g0000", n + "=#00000/", n + "=#00000:", n + "=#00000@", n + "=#00000`", n + "=#00000g", n + "=#00000G", n + "=", n, n + "=#", n + "=1;2;3", n + "=0,0,0,"]


def words_inputs(s):
    n, w = s["name"], s["words"]
    acc = [n + "=" + w[0], n + "=" + w[-1].upper(), n, n, n, n + "=" + w[0] + " ", n + "= " + w[-1]]
    rej = [n + "=zz", n + "=" + w[0] + "x", n + "=", n + "=" + w[0][:1], n + "=" + w[0] + " " + w[-1], n + "=1", n + "==" + w[0]]
    return acc, rej


def inputs_for(sname):
    acc, rej = [], []
    for s in SETS[sname]:
        k = s["kind"]
        if k == "switch":
            a, r = SWITCH_ACC(s["name"]), SWITCH_REJ(s["name"])
        elif k == "real":
            a, r = real_inputs(s)
        elif k == "whole":
            a, r = whole_inputs(s)
        elif k == "colour":
            a, r = COLOUR_ACC(s["name"]), COLOUR_REJ(s["name"])
        else:
            a, r = words_inputs(s)
        acc.append(a)
        rej.append(r)
    return acc, rej


class Rec:
    def __init__(self, sname):
        self.p = O.Prompt(SETS[sname])
        self.steps = []

    def _push(self, inp, result, msg, save=""):
        self.steps.append(dict(inp=inp, result=result, msg=msg, values="|".join(self.p.values), undo=len(self.p.undo), redo=len(self.p.redo), save=save))

    def apply(self, e):
        r, m = self.p.apply(e)
        self._push(e, r, m)
        return r

    def undo(self):
        self._push("!undo", int(self.p.do_undo()), "")

    def redo(self):
        self._push("!redo", int(self.p.do_redo()), "")

    def save(self):
        self._push("!save", 0, "", self.p.save())

    def load(self, text):
        bad = self.p.load(text)
        self._push("!load:" + text, bad, "")


def changing(sname, acc_lists):
    """accepted entries (one list per option) that change the value when applied to a fresh prompt, in order"""
    out = []
    for lst in acc_lists:
        for e in lst:
            p = O.Prompt(SETS[sname])
            before = list(p.values)
            r, _ = p.apply(e)
            if r == O.SUCCESS and p.values != before:
                out.append(e)
                break
    return out


def fresh_change(p, acc_lists):
    """the first accepted entry that changes the values of prompt p"""
    import copy
    for lst in acc_lists:
        for e in lst:
            q = copy.deepcopy(p)
            before = list(q.values)
            res, _ = q.apply(e)
            if res == O.SUCCESS and q.values != before:
                return e
    raise SystemExit("no changing entry")


def build_scripts(sname):
    acc, rej = inputs_for(sname)
    scripts = []
    # accept
    r = Rec(sname)
    r.apply("")
    r.apply("   ")
    for lst in acc:
        for e in lst:
            r.apply(e)
    scripts.append(("accept", r.steps))
    # reject
    r = Rec(sname)
    first = changing(sname, acc)[0]
    r.apply(first)
    for lst in rej:
        for e in lst:
            r.apply(e)
    r.undo()
    r.undo()
    scripts.append(("reject", r.steps))
    # undo and redo
    r = Rec(sname)
    ch = changing(sname, acc)
    for e in ch:
        r.apply(e)
    r.undo()
    r.undo()
    r.redo()
    r.apply(fresh_change(r.p, acc))
    r.redo()
    for _ in range(len(ch) + 2):
        r.undo()
    for _ in range(len(ch) + 2):
        r.redo()
    scripts.append(("undo", r.steps))
    # save and load
    r = Rec(sname)
    for e in ch:
        r.apply(e)
    r.save()
    saved = r.p.save()
    r.load(saved)
    names = [s["name"] for s in SETS[sname]]
    alt = []
    for i, lst in enumerate(acc):
        p = O.Prompt(SETS[sname])
        for e in lst:
            p.apply(e)
        alt.append("%s=%s" % (names[i], p.values[i]))
    text = "\n".join(alt) + "\n"
    text += "\n   \n" + names[0] + "=zzz\nnovalue\nunknownopt=1\n" + names[0].upper() + " = " + alt[0].split("=", 1)[1] + "\nq"
    r.load(text)
    r.save()
    r.undo()
    r.load("")
    scripts.append(("saveload", r.steps))
    return scripts


# ---- getters ----------------------------------------------------------------------------------------------------------------------------

NUM_SPECS = [
    dict(whole=False, lo=0.5, hi=100.0, lo_excl=False, has_default=False, **{"def": 0.0}),
    dict(whole=False, lo=0.0, hi=10.0, lo_excl=True, has_default=True, **{"def": 1.5}),
    dict(whole=True, lo=-5.0, hi=5.0, lo_excl=False, has_default=True, **{"def": 2.0}),
    dict(whole=True, lo=1.0, hi=9.0, lo_excl=False, has_default=False, **{"def": 0.0}),
]
COMMON = ["", "  ", "\t", "cancel", "Cancel", " CANCEL\t", "cancelx", "can", "cancel now"]
NUM_IN = {
    0: ["0.5", "100", "0.49999", "100.0001", "50", "  2.50  ", "1e1", "1E1", "+3", "-1", "3.", "0.5000000000001", "abc", "1,5", "2.5.1"],
    1: ["0", "1e-300", "10", "10.5", "5", "-0", "0.0000001", "-1e-9", "+10", "1e1", "x"],
    2: ["-5", "5", "6", "-6", "0", "+3", "003", "2.0", "1e1", "abc", "--1", "x1", "-0", "1234567890", "123456789"],
    3: ["1", "9", "0", "10", "5", "123456789", "1234567890", "-0", "+9", "4.5"],
}
TEXT_SPECS = [dict(max_len=5, has_default=False, **{"def": ""}), dict(max_len=8, has_default=True, **{"def": "dflt"}), dict(max_len=1, has_default=False, **{"def": ""})]
TEXT_IN = COMMON + ["abc", "  abc  ", "abcde", "abcdef", "abc def", "a\tb", "\tab\t", "caf\xc3\xa9", "~~~~~", "\x7f", "\x1f", "a\nb", " x ", "ab", "x", "abcdefgh",
                    "abcdefghi", "\xe9", "a b"]
LASTS = [(0.0, 0.0, 0.0), (1.0, 2.0, 3.0), (-5.0, 0.5, 100.0)]
POINT_IN = COMMON + ["1,2", "1,2,3", "  4 , 5 ,6 ", "@1,1", "@1,1,1", "@-1,-2,-3", "2<0", "2<90", "2<180", "2<270", "2<-90", "2<450", "@2<90", "10<30", "10<45",
                     "1e3<60", "2<", "<30", "@", "@@1,1", "1", "1,2,3,4", "1,,3", "a,b", "1e9,0", "1000000001,0", "-1e9,1", "@999999999,0", "@1e9,0", "1e9<0",
                     "1000000001<0", "2<1e999", "2<abc", " 3 < 45 ", "@ 1 , 2", "-3<-30", "0<45", "1,2,3 ", "7<360", "7<-360", "7<720", "5<135", "5<225", "5<315",
                     "5<-45", "0.5<22.5", "@0,1e9", "@0,999999999", "@0,999999998", "2<1", "2<89", "2<91", "2<179", "2<181", "2<269", "2<271", "2<359", "2<-1", "7<-270", "7<-180", "7<540", "7<-450", "3<30.5", "1e9,1e9,1e9", "@1,2,1e9"]
WORD_LISTS = [["line", "circle", "arc", "area"], ["ar", "arc", "area"], ["x"]]
WORD_IN = COMMON + ["line", "LINE", " Line ", "l", "li", "lin", "linee", "c", "ci", "cir", "circ", "circle", "circles", "a", "ar", "arc", "are", "area", "areas", "x", "q",
                    "ar c", "X", "xx"]


def getcases_num(inputs_by_spec):
    out = []
    for i, ins in inputs_by_spec.items():
        for t in COMMON + ins:
            r, text, msg, idx = O.get_number(NUM_SPECS[i], t)
            out.append((i, t, r, text, msg, idx))
    return out


def getcases_str():
    out = []
    for i, sp in enumerate(TEXT_SPECS):
        for t in TEXT_IN:
            r, text, msg, idx = O.get_string(sp, t)
            out.append((i, t, r, text, msg, idx))
    return out


def getcases_words(inputs):
    out = []
    for i, w in enumerate(WORD_LISTS):
        for t in inputs:
            r, text, msg, idx = O.get_option(w, t)
            out.append((i, t, r, text, msg, idx))
    return out


def point_cases():
    out = []
    for last in LASTS:
        for t in POINT_IN:
            r, text, msg, idx = O.get_point(last, t)
            out.append((last, t, r, text, msg))
    return out


REAL_IN = ["1", "-1", "+1", "0", "00", "1.5", "-0.5", "1e5", "1E+5", "1e-5", "1.", ".5", "1e", "1e+", "e5", "+", "-", "", "1 ", " 1", "0x10", "nan", "inf", "1_0", "1e999",
           "0" * 39 + "7", "0" * 40 + "7", "--1", "+-1", "1.2.3", "1,5", ".", "1.e5", "-1e-3", "12345678901234567890", "0.1", "3.14159265358979", "1e308", "-1e308", "1e-320",
           "5e", "1ee1", "\xd9\xa3"]
WHOLE_IN = ["0", "-0", "+5", "123456789", "-123456789", "1234567890", "-1234567890", "", "+", "-", "1.0", "1e1", "12a", "a12", " 1", "1 ", "0x1", "000000007", "0000000007",
            "+000000007", "--1", "+-1", "\xd9\xa3"]


def read_cases():
    rc, wc = [], []
    for t in REAL_IN:
        v = O.parse_real(t)
        rc.append((t, v is not None, v if v is not None else 0.0))
    for t in WHOLE_IN:
        v = O.parse_whole(t)
        wc.append((t, v is not None, float(v) if v is not None else 0.0))
    return rc, wc


def class_cases():
    out = []
    for t in COMMON + ["x", " a b ", "\tcancel", "CaNcEl", " cancel ", "cancel\t\t", "x cancel", "Cancel!"]:
        k, v = O.classify(t)
        out.append((t, {"empty": 1, "cancel": 2, "value": 3}[k], v))
    return out


def result_cases():
    ins = ["success", "cancel", "failure", "nothing", "0", "1", "2", "3", "4", "-1", "00", "01", "Success", "CANCEL", " cancel", "cancel ", "", "ok", "success1", "10",
           "+1", "nothing\n", "fail", "3.0"]
    out = []
    for t in ins:
        v = O.parse_result(t)
        out.append((t, v is not None, v if v is not None else 0))
    return out


# ---- rows -------------------------------------------------------------------------------------------------------------------------------

GRAMMAR_NOTE = "the text grammar below is this model's own choice, pinned by the tests, and is no statement about any other program"
TOL = {"class": "EXACT", "threshold": "result codes, canonical texts, messages, chosen indexes, history depths and saved texts compared exactly; read numbers equal to the last bit"}

OPT_CLAUSES = [
    ("c1", "the set declares each option with its kind, default, range or words, a fresh prompt holds the defaults and has no history"),
    ("c2", "every accepted entry (name alone where the kind allows it, name=value, letter case and blanks as declared, both range edges) sets the canonical text of that option and no other"),
    ("c3", "every refused entry (just outside both edges, wrong shapes and digit counts, missing value, unknown name) is refused with a message that starts with the option name and leaves values and history unchanged; an empty entry gives nothing"),
    ("c4", "one undo or redo step walks one changed value back and forth, a new change clears the redo list, and an entry that does not change the value is not a step"),
    ("c5", "the saved text lists name=value lines in declared order, loads back to the same values, and loading counts the lines it refuses"),
]

OPT_REST = "whether the reference application offers these options in its command line the same way, its prompt text, its keyboard shortcuts and its remembering of last-used values between sessions"


def optrow(rid, code, item, what, tname, sname, kindword, extra_decl=""):
    names = ", ".join("%s (%s)" % (s["name"], s["kind"]) for s in SETS[sname])
    st = ("Dino 8 keeps the %s item (%s) as the option set \"%s\" of its command prompt model (command_prompt_census88.h): %s; an option is changed by typing its name "
          "alone (a switch flips, a word list steps to its next word) or name=value, it accepts exactly the declared values and stores them in a canonical text, refuses every other "
          "entry with a message that starts with the option name and leaves the values and the history unchanged, restores values by undo and redo, and writes them into a saved text "
          "that loads back to the same values; %s." % (item, what, sname, kindword + ": " + names + extra_decl, GRAMMAR_NOTE))
    return dict(id=rid, code=code, test=tname, sname=sname, base_name=item, base_what=what, statement=st, clauses=OPT_CLAUSES, rest=OPT_REST)


ROWS = []


def addrow(r):
    r["split_id"] = "D8-RHINO-SPLITB-95%02d" % (len(ROWS) + 1)
    ROWS.append(r)


addrow(dict(id="D8-RHINO-CENSUS-0289", test="ResultWords", base_name="Result", base_what="command result enumeration",
            statement=("Dino 8 keeps the Result item (command result enumeration) as the result word set of its command prompt model (command_prompt_census88.h): exactly four "
                       "results, code 0 cancel, 1 success, 2 failure, 3 nothing, each with its lower-case word; a result is read back from its lower-case word or its single code digit "
                       "and every other text (other letter case, blanks, empty, codes outside 0 to 3, longer digit strings, signs) is refused; " + GRAMMAR_NOTE + "."),
            clauses=[("c1", "the four codes 0 to 3 carry the words cancel, success, failure and nothing"),
                     ("c2", "a text is read as a result exactly when it is one of the four lower-case words or one of the digits 0 to 3, and gives that code; every other text is refused")],
            rest="the full set of results of the reference application, the way commands return them and the way a script sees them",
            calls=[("c1", "CheckResults"), ("c2", "CheckResults")]))
addrow(dict(id="D8-RHINO-CENSUS-0292", test="GetPoint", base_name="GetPoint", base_what="class that prompts for a point",
            statement=("Dino 8 keeps the GetPoint item (class that prompts for a point) as the point getter of its command prompt model (command_prompt_census88.h): a typed entry "
                       "x,y or x,y,z (z is 0 when missing, blanks around parts allowed) or r<a (distance r, angle a in degrees counter-clockwise from the x axis, exact at the four axis "
                       "directions, z is 0), each optionally with a leading @ that adds the last point; every typed number is a plain decimal number of at most 40 characters with an absolute value "
                       "of at most 1e9 for coordinates and distances, and every coordinate of the result is within 1e9 of zero; the result text is x,y,z in at most ten significant digits; an "
                       "empty line gives nothing, the word cancel (any letter case) gives cancel, every other entry fails with a message that starts with point; " + GRAMMAR_NOTE + "."),
            clauses=[("c1", "x,y and x,y,z entries give the typed coordinates (z = 0 when missing) and relative entries add the last point"),
                     ("c2", "polar entries r<a give r times cosine and sine of the angle in degrees, exactly at multiples of 90 degrees and for negative angles and angles of 360 or more"),
                     ("c3", "empty line gives nothing and cancel gives cancel in any letter case; blanks around the entry and its parts are ignored"),
                     ("c4", "malformed entries, wrong coordinate counts, numbers beyond 1e9 and results beyond 1e9 fail with a message that starts with point; both sides of the 1e9 limit are pinned")],
            rest="clicking the point in a viewport, object snaps, the rubber-band preview, distance constraints and the exact prompt wording of the reference application",
            calls=[("c1", "CheckPoints"), ("c2", "CheckPoints"), ("c3", "CheckPoints"), ("c4", "CheckPoints")]))
addrow(dict(id="D8-RHINO-CENSUS-0293", test="GetNumber", base_name="GetNumber", base_what="class that prompts for a number",
            statement=("Dino 8 keeps the GetNumber item (class that prompts for a number) as the number getter of its command prompt model (command_prompt_census88.h): one typed number, "
                       "either a decimal number (digits with optional sign, fraction and exponent, at most 40 characters, finite) or a whole number (optional sign and 1 to 9 digits), inside "
                       "a declared range whose lower end may be excluded; an empty line takes the declared default when there is one and gives nothing otherwise, the word cancel (any letter "
                       "case) gives cancel, blanks around the entry are ignored, the result text is canonical (at most ten significant digits for decimals), and every other entry fails with "
                       "a message that starts with number; " + GRAMMAR_NOTE + "."),
            clauses=[("c1", "decimal numbers inside the range are read to their canonical text, at both range edges and with the lower edge excluded where declared"),
                     ("c2", "whole numbers inside the range are read to their canonical decimal text, including signs and leading zeros up to nine digits"),
                     ("c3", "an empty line gives the default or nothing, cancel gives cancel in any letter case"),
                     ("c4", "entries outside the range or not numbers fail with a message that starts with number, just outside both edges"),
                     ("c5", "the decimal and whole number readers accept exactly their grammar: sign, digits, fraction, exponent, the 40 character and 9 digit limits, no hexadecimal, no nan or inf")],
            rest="the reference application's unit-aware number entry (values with units, expressions, distances picked in the viewport), its prompt and its limits dialogs",
            calls=[("c1", "CheckNumbers"), ("c2", "CheckNumbers"), ("c3", "CheckNumbers"), ("c4", "CheckNumbers"), ("c5", "CheckReads")]))
addrow(dict(id="D8-RHINO-CENSUS-0294", test="GetString", base_name="GetString", base_what="class that prompts for text",
            statement=("Dino 8 keeps the GetString item (class that prompts for text) as the text getter of its command prompt model (command_prompt_census88.h): one typed text of 1 to a "
                       "declared number of bytes of printable ASCII characters (blanks and tabs at both ends removed first, inner blanks kept, inner tabs refused); an empty line takes the "
                       "declared default when there is one and gives nothing otherwise, the word cancel (any letter case) gives cancel, and every other entry fails with a message that starts "
                       "with string; " + GRAMMAR_NOTE + "."),
            clauses=[("c1", "a typed text up to the declared length is returned without the blanks at both ends, both sides of the length limit pinned"),
                     ("c2", "texts with control characters, delete or bytes above 126 fail with a message that starts with string; too long texts fail with the length message"),
                     ("c3", "an empty line gives the default or nothing; cancel gives cancel in any letter case")],
            rest="non-ASCII text, text with an editor or history, auto-completion of the prompt and the exact wording of the reference application's prompts",
            calls=[("c1", "CheckStrings"), ("c2", "CheckStrings"), ("c3", "CheckStrings")]))
addrow(dict(id="D8-RHINO-CENSUS-0295", test="GetOption", base_name="GetOption", base_what="class that prompts for options",
            statement=("Dino 8 keeps the GetOption item (class that prompts for options) as the option word getter and the word-list option of its command prompt model "
                       "(command_prompt_census88.h): a typed word picks one word of a declared list, an exact match (letter case ignored) wins, otherwise the one word that starts with the "
                       "entry, and a start shared by several words fails; an empty line gives nothing, the word cancel (any letter case) gives cancel, other entries fail with a message that "
                       "starts with option and the result names the chosen position; a word-list option of a prompt set takes name=word or its bare name to step to the next word (wrapping), "
                       "with the same undo, redo, save and load rules as other options (set \"words\": mode, side); " + GRAMMAR_NOTE + "."),
            clauses=[("c1", "exact words are chosen with their position, letter case ignored, even when they are also the start of other words"),
                     ("c2", "a unique start chooses its word, a shared start or an unknown start fails with a message that starts with option"),
                     ("c3", "empty gives nothing and cancel gives cancel; blanks around the entry are ignored"),
                     ("c4", "the word-list options of a prompt set follow the option rules: declared words and defaults, name=word and the bare name stepping with wrap, refusals with the option name, undo and redo, save and load")],
            rest="the reference application's option lists shown in its command line, clicking an option, abbreviation rules of its own and the exact prompt wording",
            calls=[("c1", "CheckWords"), ("c2", "CheckWords"), ("c3", "CheckWords"), ("c4", "CheckSet:words")]))
addrow(dict(id="D8-RHINO-CENSUS-0296", test="GetBaseClass", base_name="GetBaseClass", base_what="base class of getters",
            statement=("Dino 8 keeps the GetBaseClass item (base class of getters) as the shared entry reading of every getter of its command prompt model (command_prompt_census88.h): "
                       "blanks and tabs at both ends of an entry are removed, an empty result is the empty entry, the word cancel in any letter case is the cancel entry, anything else is a "
                       "value; the number, text, point and option getters all give cancel for the cancel entry and, for the empty entry, their default or nothing, with no message; "
                       + GRAMMAR_NOTE + "."),
            clauses=[("c1", "the shared reading splits entries into empty, cancel and value and returns the trimmed text"),
                     ("c2", "every getter (number with and without default, text with and without default, point, option word) gives cancel for the cancel entry and no message"),
                     ("c3", "every getter handles the empty entry the same way: its default when it has one, nothing otherwise")],
            rest="the reference application's escape key, enter key, right-click and mouse driven completion of a prompt, and the lifetime of a getter object",
            calls=[("c1", "CheckClassify"), ("c2", "CheckBase"), ("c3", "CheckBase")]))
addrow(optrow("D8-RHINO-CENSUS-0297", "0297", "OptionToggle", "toggle option", "OptionToggle", "toggles", "two switch options"))
addrow(optrow("D8-RHINO-CENSUS-0298", "0298", "OptionDouble", "numeric option", "OptionDouble", "reals",
              "two decimal options with ranges", "; a decimal value is read with at most 40 characters and written with at most ten significant digits, negative zero is written 0"))
addrow(optrow("D8-RHINO-CENSUS-0299", "0299", "OptionInteger", "integer option", "OptionInteger", "wholes",
              "two whole number options with ranges", "; a whole number has an optional sign and 1 to 9 digits"))
addrow(optrow("D8-RHINO-CENSUS-0300", "0300", "OptionColor", "colour option", "OptionColor", "colours",
              "two colour options", "; a colour is r,g,b (three whole numbers 0 to 255, blanks allowed) or # and six hexadecimal digits in either letter case, stored as r,g,b"))
addrow(optrow("D8-RHINO-CENSUS-0320", "0320", "File3dmWriteOptions", "options for writing 3dm", "File3dmWriteOptions", "write_model",
              "the options the kernel declares for writing a model file (ModelWriteOptions)", ""))
addrow(optrow("D8-RHINO-CENSUS-0321", "0321", "FileReadOptions", "options for reading files", "FileReadOptions", "read",
              "the options the kernel declares for reading a file (FileReadOptions)", ""))
addrow(optrow("D8-RHINO-CENSUS-0322", "0322", "FileWriteOptions", "options for writing files", "FileWriteOptions", "write_other",
              "the options the kernel declares for writing a file of another format (FileWriteOptions)", ""))
for r in ROWS:
    if "calls" not in r:
        r["calls"] = [("c1", "CheckHeaderSet"), ("c2", "CheckScripts:accept"), ("c3", "CheckScripts:reject"), ("c4", "CheckScripts:undo"), ("c5", "CheckScripts:saveload")]
        if r["sname"] in ("toggles", "reals", "wholes", "colours"):
            r["calls"][0] = ("c1", "CheckDeclData")


def pascal(s):
    return s


# ---- emit -------------------------------------------------------------------------------------------------------------------------------

def emit_data(path):
    L = []
    w = L.append
    w("// GENERATED by tools/xo/family_harness/gen_censuseightyeight.py - do not edit; regenerate with the script.")
    w("// Expected values come from tools/xo/family_harness/censuseightyeight_oracle.py (an independent Python reading of the grammar).")
    w("#pragma once")
    w("")
    w('#include "../fam_censuseightyeight_types.h"')
    w("")
    w("namespace %s {" % NS)
    w("")
    w("inline const std::vector<SetDecl> k_sets = {")
    for name, specs in SETS.items():
        w("    {%s, {" % cs(name))
        for s in specs:
            w("         {%s, %s, %s, %s, %s, %s}," % (cs(s["name"]), cs(s["kind"]), cs(s["def"]), num(s["lo"]), num(s["hi"]), cs("|".join(s["words"]))))
        w("    }},")
    w("};")
    w("")
    w("inline const std::vector<Script> k_scripts = {")
    total_steps = 0
    for name in SETS:
        for label, steps in build_scripts(name):
            w("    {%s, %s, {" % (cs(label), cs(name)))
            for s in steps:
                w("        {%s, %d, %s, %s, %d, %d, %s}," % (cs(s["inp"]), s["result"], cs(s["msg"]), cs(s["values"]), s["undo"], s["redo"], cs(s["save"])))
                total_steps += 1
            w("    }},")
    w("};")
    w("")
    w("inline const std::vector<NumDecl> k_num_specs = {")
    for s in NUM_SPECS:
        w("    {%s, %s, %s, %s, %s, %s}," % (str(s["whole"]).lower(), num(s["lo"]), num(s["hi"]), str(s["lo_excl"]).lower(), str(s["has_default"]).lower(), num(s["def"])))
    w("};")
    w("inline const std::vector<GetCase> k_num_cases = {")
    nc = getcases_num(NUM_IN)
    for c in nc:
        w("    {%d, %s, %d, %s, %s, %d}," % (c[0], cs(c[1]), c[2], cs(c[3]), cs(c[4]), c[5]))
    w("};")
    w("")
    w("inline const std::vector<TextDecl> k_text_specs = {")
    for s in TEXT_SPECS:
        w("    {%d, %s, %s}," % (s["max_len"], str(s["has_default"]).lower(), cs(s["def"])))
    w("};")
    w("inline const std::vector<GetCase> k_text_cases = {")
    sc = getcases_str()
    for c in sc:
        w("    {%d, %s, %d, %s, %s, %d}," % (c[0], cs(c[1]), c[2], cs(c[3]), cs(c[4]), c[5]))
    w("};")
    w("")
    w("inline const std::vector<PointCase> k_point_cases = {")
    pc = point_cases()
    for c in pc:
        w("    {{%s, %s, %s}, %s, %d, %s, %s}," % (num(c[0][0]), num(c[0][1]), num(c[0][2]), cs(c[1]), c[2], cs(c[3]), cs(c[4])))
    w("};")
    w("")
    w("inline const std::vector<std::vector<std::string>> k_word_lists = {")
    for ws in WORD_LISTS:
        w("    {%s}," % ", ".join(cs(x) for x in ws))
    w("};")
    w("inline const std::vector<GetCase> k_word_cases = {")
    wc = getcases_words(WORD_IN)
    for c in wc:
        w("    {%d, %s, %d, %s, %s, %d}," % (c[0], cs(c[1]), c[2], cs(c[3]), cs(c[4]), c[5]))
    w("};")
    w("")
    w("inline const std::vector<ClassCase> k_class_cases = {")
    for c in class_cases():
        w("    {%s, %d, %s}," % (cs(c[0]), c[1], cs(c[2])))
    w("};")
    base_in = ["", "  ", "\t", "cancel", "CaNcEl", " cancel\t", "cancel!", "can", "x", "CANCEL"]
    w("// the empty and cancel entries (and near misses) given to every getter")
    w("inline const std::vector<GetCase> k_base_num_cases = {")
    for i in range(len(NUM_SPECS)):
        for t in base_in:
            r, text, msg, idx = O.get_number(NUM_SPECS[i], t)
            w("    {%d, %s, %d, %s, %s, %d}," % (i, cs(t), r, cs(text), cs(msg), idx))
    w("};")
    w("inline const std::vector<GetCase> k_base_text_cases = {")
    for i in range(len(TEXT_SPECS)):
        for t in base_in:
            r, text, msg, idx = O.get_string(TEXT_SPECS[i], t)
            w("    {%d, %s, %d, %s, %s, %d}," % (i, cs(t), r, cs(text), cs(msg), idx))
    w("};")
    w("inline const std::vector<PointCase> k_base_point_cases = {")
    for t in base_in:
        r, text, msg, idx = O.get_point(LASTS[1], t)
        w("    {{%s, %s, %s}, %s, %d, %s, %s}," % (num(LASTS[1][0]), num(LASTS[1][1]), num(LASTS[1][2]), cs(t), r, cs(text), cs(msg)))
    w("};")
    w("inline const std::vector<GetCase> k_base_word_cases = {")
    for i in range(len(WORD_LISTS)):
        for t in base_in:
            r, text, msg, idx = O.get_option(WORD_LISTS[i], t)
            w("    {%d, %s, %d, %s, %s, %d}," % (i, cs(t), r, cs(text), cs(msg), idx))
    w("};")
    w("")
    rc, wcs = read_cases()
    w("inline const std::vector<ReadCase> k_real_reads = {")
    for t, ok, v in rc:
        w("    {%s, %s, %s}," % (cs(t), str(ok).lower(), "%.17g" % v))
    w("};")
    w("inline const std::vector<ReadCase> k_whole_reads = {")
    for t, ok, v in wcs:
        w("    {%s, %s, %s}," % (cs(t), str(ok).lower(), "%.17g" % v))
    w("};")
    w("")
    w("inline const std::vector<ResultCase> k_result_cases = {")
    for t, ok, v in result_cases():
        w("    {%s, %s, %d}," % (cs(t), str(ok).lower(), v))
    w("};")
    w('inline const char* const k_result_names[4] = {"cancel", "success", "failure", "nothing"};')
    w("")
    w("}  // namespace %s" % NS)
    open(path, "w", encoding="utf-8", newline="\n").write("\n".join(L) + "\n")
    return dict(steps=total_steps, num=len(nc), text=len(sc), point=len(pc), words=len(wc), reads=len(rc) + len(wcs))


CALL = {
    "CheckResults": 'CheckResults("%(id)s", k_result_cases, k_result_names);',
    "CheckPoints": 'CheckPoints("%(id)s", k_point_cases);',
    "CheckNumbers": 'CheckNumbers("%(id)s", k_num_specs, k_num_cases);',
    "CheckReads": 'CheckReads("%(id)s", k_real_reads, k_whole_reads);',
    "CheckStrings": 'CheckStrings("%(id)s", k_text_specs, k_text_cases);',
    "CheckWords": 'CheckWords("%(id)s", k_word_lists, k_word_cases);',
    "CheckClassify": 'CheckClassify("%(id)s", k_class_cases);',
    "CheckBase": ('CheckNumbers("%(id)s", k_num_specs, k_base_num_cases);\n  CheckStrings("%(id)s", k_text_specs, k_base_text_cases);\n'
                  '  CheckPoints("%(id)s", k_base_point_cases);\n  CheckWords("%(id)s", k_word_lists, k_base_word_cases);'),
}

SET_FN = {"write_model": "k::ModelWriteOptions()", "read": "k::FileReadOptions()", "write_other": "k::FileWriteOptions()"}


def emit_tests(path):
    L = []
    w = L.append
    w("// GENERATED by tools/xo/family_harness/gen_censuseightyeight.py - do not edit; regenerate with the script.")
    w("// One registered test per Register row; each runs only its own row's cases from data/fam_censuseightyeight_data.h through fam_censuseightyeight_support.h.")
    w('#include "data/fam_censuseightyeight_data.h"')
    w('#include "fam_censuseightyeight_support.h"')
    w('#include "test_registry.h"')
    w("")
    for r in ROWS:
        w("D8_EXTRA_TEST(FamCensusEightyEight%s) {" % r["test"])
        w("  using namespace fam_censuseightyeight;")
        groups = []
        for cid, fn in r["calls"]:
            if groups and groups[-1][1] == fn:
                groups[-1][0].append(cid)
            else:
                groups.append(([cid], fn))
        for cids, fn in groups:
            for cid in cids:
                w("  // clause: %s %s" % (r["id"], cid))
            if ":" in fn:
                fname, arg = fn.split(":")
            else:
                fname, arg = fn, None
            if fname == "CheckScripts":
                w('  CheckScripts("%s", k_scripts, "%s", "%s", %s);' % (r["id"], r["sname"], arg, "MakeSpecs(*FindSet(k_sets, \"%s\"))" % r["sname"] if r["sname"] not in SET_FN else "%s" % SET_FN[r["sname"]]))
            elif fname == "CheckSet":
                for lab in ("accept", "reject", "undo", "saveload"):
                    w('  CheckScripts("%s", k_scripts, "%s", "%s", MakeSpecs(*FindSet(k_sets, "%s")));' % (r["id"], arg, lab, arg))
                w('  CheckDecl("%s", *FindSet(k_sets, "%s"), MakeSpecs(*FindSet(k_sets, "%s")));' % (r["id"], arg, arg))
            elif fname == "CheckDeclData":
                w('  CheckDecl("%s", *FindSet(k_sets, "%s"), MakeSpecs(*FindSet(k_sets, "%s")));' % (r["id"], r["sname"], r["sname"]))
            elif fname == "CheckHeaderSet":
                w('  CheckDecl("%s", *FindSet(k_sets, "%s"), %s);' % (r["id"], r["sname"], SET_FN[r["sname"]]))
            else:
                for line in (CALL[fname] % dict(id=r["id"])).split("\n"):
                    w("  " + line if not line.startswith("  ") else line)
        w("}")
        w("")
    open(path, "w", encoding="utf-8", newline="\n").write("\n".join(L) + "\n")


def emit_rows(path):
    out = []
    for r in ROWS:
        tname = "extra::FamCensusEightyEight" + r["test"]
        notes = ("P2 census88 2026-12-31: test %s in dino8-kernel/tests/extra/fam_censuseightyeight_tests.cpp, tables from tools/xo/family_harness/gen_censuseightyeight.py "
                 "(an independent Python oracle censuseightyeight_oracle.py written from the clause grammar, with its own spec tables); the claim is the command prompt model of "
                 "command_prompt_census88.h only, equality with the reference application is the open remainder row %s." % (tname, r["split_id"]))
        out.append(dict(id=r["id"], base_name=r["base_name"], base_what=r["base_what"], split_id=r["split_id"], test=tname, program="rhino",
                        op="the command prompt model of command_prompt_census88.h", statement=r["statement"],
                        corpus="fam_censuseightyeight_tests.cpp with data/fam_censuseightyeight_data.h (gen_censuseightyeight.py): " + CORPUS(r),
                        tolerance=TOL, clauses=[{"id": c, "text": t} for c, t in r["clauses"]], rest=r["rest"], notes=notes))
    json.dump(out, open(path, "w", encoding="utf-8"), indent=1, ensure_ascii=False)
    open(path, "a").write("\n")


def CORPUS(r):
    if "sname" in r:
        return "option set %s: %d options, scripts accept, reject, undo and saveload replayed step by step (result, message, values, undo and redo depth, saved text)" % (r["sname"], len(SETS[r["sname"]]))
    return "table cases of the %s getter computed by the oracle" % r["base_name"]


if __name__ == "__main__":
    stats = emit_data(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censuseightyeight_data.h"))
    emit_tests(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censuseightyeight_tests.cpp"))
    emit_rows(os.path.join(HERE, "censuseightyeight_rows.json"))
    print(stats)
