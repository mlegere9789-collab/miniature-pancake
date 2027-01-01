#!/usr/bin/env python3
"""Generator and independent oracle for the census112 family harness (python 3.9, standard library only).

Two families, one generator:
  * text: multiline text codes (\\P \\L \\O \\K \\F \\H \\W \\T \\A \\C), the percent and escape codes of single-line text
    (%%d %%p %%c %%o %%u, \\U+XXXX) and the UTF-8 encoding they rest on;
  * linetype: the eight named linetypes and their half (suffix 2) and double (suffix X2) scale variants laid out along a line.

The oracle below is written from the rules stated in the row clauses (see ROWS): a small tokenizer for the text codes, Python's own
str/bytes handling for UTF-8, exact fraction arithmetic for the dash layout. It never calls the C++ under test. The generated case
table goes to dino8-kernel/tests/extra/data/fam_censusonehundredtwelve_data.h, the test file to
dino8-kernel/tests/extra/fam_censusonehundredtwelve_tests.cpp, and the rows' claims to censusonehundredtwelve_rows.json.
"""
import json
import math
import os
import re
import sys
from fractions import Fraction

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
OUT_DATA = os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusonehundredtwelve_data.h")
OUT_TESTS = os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusonehundredtwelve_tests.cpp")
OUT_ROWS = os.path.join(HERE, "censusonehundredtwelve_rows.json")


def g15(v):
    return "%.15g" % v


# ----------------------------------------------------------------------------------------------------------------------------------
# Oracle 1: multiline text codes.
DEC = re.compile(r"^-?(\d+(\.\d*)?|\.\d+)$")
PLAIN = dict(o=False, u=False, k=False, col=(0, 0), font=(0, "", False, False, 0, 0), h=0.0, hx=False, w=0.0, t=0.0, q=0.0, a=0)


def num(text, allow_x=False):
    """Plain decimal before the terminating semicolon; returns (value, x_flag) or None."""
    x = False
    if allow_x and text[-1:] in ("x", "X"):
        text = text[:-1]
        x = True
    if not DEC.match(text):
        return None
    return float(text), x


def parse_mtext(s):
    """Returns (ok, runs). A run is a dict: text/stack parts and its format."""
    fmt = dict(PLAIN)
    groups = []
    runs = []

    def add_text(t):
        if runs and not runs[-1]["stack"] and runs[-1]["fmt"] == fmt:
            runs[-1]["text"] += t
        else:
            runs.append(dict(text=t, stack=False, num="", den="", kind="/", fmt=dict(fmt)))

    i = 0
    n = len(s)
    while i < n:
        ch = s[i]
        if ch == "{":
            groups.append(dict(fmt))
            i += 1
            continue
        if ch == "}":
            if not groups:
                return False, runs
            fmt = groups.pop()
            i += 1
            continue
        if ch != "\\":
            add_text(ch)
            i += 1
            continue
        if i + 1 >= n:
            return False, runs
        k = s[i + 1]
        i += 2
        if k in "\\{}":
            add_text(k)
        elif k == "~":
            add_text("\u00a0")
        elif k == "P":
            add_text("\n")
        elif k in "OoLlKk":
            key = {"O": "o", "L": "u", "K": "k"}[k.upper()]
            fmt = dict(fmt)
            fmt[key] = k.isupper()
        elif k in "Cc":
            semi = s.find(";", i)
            if semi < 0:
                return False, runs
            r = num(s[i:semi])
            if r is None or r[0] != int(r[0]):
                return False, runs
            v = int(r[0])
            top = 256 if k == "C" else 16777215
            if v < 0 or v > top:
                return False, runs
            i = semi + 1
            fmt = dict(fmt)
            fmt["col"] = (1 if k == "C" else 2, v)
        elif k in "Ff":
            semi = s.find(";", i)
            if semi < 0:
                return False, runs
            parts = s[i:semi].split("|")
            i = semi + 1
            if parts[0] == "":
                return False, runs
            b = it = False
            cs = pt = 0
            if k == "F" and len(parts) != 1:
                return False, runs
            for p in parts[1:]:
                if len(p) < 2 or not re.match(r"^\d+$", p[1:]):
                    return False, runs
                v = int(p[1:])
                if p[0] == "b":
                    if v > 1:
                        return False, runs
                    b = v == 1
                elif p[0] == "i":
                    if v > 1:
                        return False, runs
                    it = v == 1
                elif p[0] == "c":
                    cs = v
                elif p[0] == "p":
                    pt = v
                else:
                    return False, runs
            fmt = dict(fmt)
            fmt["font"] = (1 if k == "F" else 2, parts[0], b, it, cs, pt)
        elif k in "HWTQ":
            semi = s.find(";", i)
            if semi < 0:
                return False, runs
            r = num(s[i:semi], allow_x=(k == "H"))
            if r is None:
                return False, runs
            v, x = r
            if k != "Q" and not v > 0:
                return False, runs
            i = semi + 1
            fmt = dict(fmt)
            if k == "H":
                fmt["h"], fmt["hx"] = v, x
            elif k == "W":
                fmt["w"] = v
            elif k == "T":
                fmt["t"] = v
            else:
                fmt["q"] = v
        elif k == "A":
            semi = s.find(";", i)
            if semi < 0:
                return False, runs
            r = num(s[i:semi])
            if r is None or r[0] not in (0.0, 1.0, 2.0):
                return False, runs
            i = semi + 1
            fmt = dict(fmt)
            fmt["a"] = int(r[0])
        elif k == "S":
            semi = s.find(";", i)
            if semi < 0:
                return False, runs
            body = s[i:semi]
            m = re.search(r"[/#^]", body)
            if not m:
                return False, runs
            i = semi + 1
            runs.append(dict(text="", stack=True, num=body[:m.start()], den=body[m.start() + 1:], kind=m.group(0), fmt=dict(fmt)))
        else:
            return False, runs
    return True, runs


def cesc(s):
    """C string body for a python str holding utf-8 text."""
    out = []
    for b in s.encode("utf-8") if isinstance(s, str) else s:
        c = chr(b)
        if c == "\\":
            out.append("\\\\")
        elif c == '"':
            out.append('\\"')
        elif c == "?":
            out.append("\\?")
        elif 32 <= b < 127:
            out.append(c)
        else:
            out.append("\\%03o" % b)
    return "".join(out)


def esc_bytes(t):
    """Text rendered byte by byte: printable ASCII as is (quote and backslash escaped), anything else as \\xHH."""
    out = []
    for b in t.encode("utf-8"):
        if b == 0x5C:
            out.append("\\\\")
        elif b == 0x22:
            out.append('\\"')
        elif 32 <= b < 127:
            out.append(chr(b))
        else:
            out.append("\\x%02x" % b)
    return '"' + "".join(out) + '"'


def render_fmt(f):
    return "o%d u%d k%d col%d:%d font%d:%s:%d:%d:%d:%d h%s:%d w%s t%s q%s a%d" % (
        f["o"], f["u"], f["k"], f["col"][0], f["col"][1], f["font"][0], f["font"][1], f["font"][2], f["font"][3], f["font"][4], f["font"][5],
        g15(f["h"]), f["hx"], g15(f["w"]), g15(f["t"]), g15(f["q"]), f["a"])


def render_runs(runs):
    lines = []
    for r in runs:
        if r["stack"]:
            lines.append("stack %s|%s|%s %s" % (r["kind"], r["num"], r["den"], render_fmt(r["fmt"])))
        else:
            lines.append("text %s %s" % (esc_bytes(r["text"]), render_fmt(r["fmt"])))
    return "\n".join(lines)


def write_mtext(runs):
    """Writer oracle: the codes of what differs from plain, as a group around the run."""
    out = []
    for r in runs:
        f = r["fmt"]
        codes = ""
        if f["o"]:
            codes += "\\O"
        if f["u"]:
            codes += "\\L"
        if f["k"]:
            codes += "\\K"
        if f["col"][0] == 2:
            codes += "\\c%d;" % f["col"][1]
        elif f["col"][0] == 1:
            codes += "\\C%d;" % f["col"][1]
        if f["font"][0] == 2:
            codes += "\\f%s|b%d|i%d|c%d|p%d;" % (f["font"][1], f["font"][2], f["font"][3], f["font"][4], f["font"][5])
        elif f["font"][0] == 1:
            codes += "\\F%s;" % f["font"][1]
        if f["h"] != 0.0:
            codes += "\\H%s%s;" % (g15(f["h"]), "x" if f["hx"] else "")
        if f["w"] != 0.0:
            codes += "\\W%s;" % g15(f["w"])
        if f["t"] != 0.0:
            codes += "\\T%s;" % g15(f["t"])
        if f["q"] != 0.0:
            codes += "\\Q%s;" % g15(f["q"])
        if f["a"] != 0:
            codes += "\\A%d;" % f["a"]
        if r["stack"]:
            body = "\\S%s%s%s;" % (r["num"], r["kind"], r["den"])
        else:
            body = ""
            t = r["text"]
            j = 0
            while j < len(t):
                c = t[j]
                if c in "\\{}":
                    body += "\\" + c
                elif c == "\n":
                    body += "\\P"
                elif c == "\u00a0":
                    body += "\\~"
                else:
                    body += c
                j += 1
        out.append(body if not codes else "{" + codes + body + "}")
    return "".join(out)


# ----------------------------------------------------------------------------------------------------------------------------------
# Oracle 2: percent codes, escapes, UTF-8.
def expand_codes(s):
    out = []
    i = 0
    while i < len(s):
        if s[i:i + 2] == "%%" and i + 2 < len(s) and s[i + 2].lower() in "dpc":
            out.append({"d": "\u00b0", "p": "\u00b1", "c": "\u2300"}[s[i + 2].lower()])
            i += 3
            continue
        if s[i:i + 3] == "\\U+" and i + 6 < len(s) and re.match(r"^[0-9A-Fa-f]{4}$", s[i + 3:i + 7]):
            out.append(chr(int(s[i + 3:i + 7], 16)))
            i += 7
            continue
        out.append(s[i])
        i += 1
    return "".join(out)


def expand_runs(s):
    """Segments with overline and underline toggles; the symbol codes of expand_codes apply inside."""
    segs = []
    over = under = False
    i = 0
    buf = ""

    def push():
        nonlocal buf
        if buf == "":
            return
        t = expand_codes(buf)
        buf = ""
        if segs and segs[-1][1] == over and segs[-1][2] == under:
            segs[-1][0] += t
        else:
            segs.append([t, over, under])

    while i < len(s):
        if s[i:i + 2] == "%%" and i + 2 < len(s) and s[i + 2].lower() in "ou":
            push()
            if s[i + 2].lower() == "o":
                over = not over
            else:
                under = not under
            i += 3
            continue
        buf += s[i]
        i += 1
    push()
    return segs


def render_segs(segs):
    return "\n".join("seg %s o%d u%d" % (esc_bytes(t), o, u) for t, o, u in segs)


# ----------------------------------------------------------------------------------------------------------------------------------
# Oracle 3: linetypes. Own numbers, written for this program (the table of the C++ is a separate copy).
BASES = {
    "BORDER": ["0.5", "-0.25", "0.5", "-0.25", "0", "-0.25"],
    "CENTER": ["1.25", "-0.25", "0.25", "-0.25"],
    "DASHDOT": ["0.5", "-0.25", "0", "-0.25"],
    "DASHED": ["0.5", "-0.25"],
    "DIVIDE": ["0.5", "-0.25", "0", "-0.25", "0", "-0.25"],
    "DOT": ["0.05", "-0.25"],
    "HIDDEN": ["0.25", "-0.125"],
    "PHANTOM": ["1.25", "-0.25", "0.25", "-0.25", "0.25", "-0.25"],
}


def fr(x):
    return Fraction(x)


EPS_END = Fraction(1, 10**12)   # a line this close below one repeat plus the opening dash still counts as reaching it
EPS_COUNT = Fraction(1, 10**9)  # allowance when the number of whole repeats is worked out
EPS_JOIN = Fraction(1, 10**12)  # two dashes this close together are one dash
TIE = Fraction(1, 10**13)       # the table never puts a case this close to a tolerance edge


def lt_layout(pattern, length, scale, edge_float=False):
    """Layout with the stated tolerances, in exact fractions. Returns a list of (from, to, dot) or None when refused.
    edge_float: the end test (line shorter than one repeat plus the opening dash less 1e-12) is decided in double precision, for the
    cases that sit exactly on the double nearest that edge."""
    if not scale > 0 or not length > 0 or not pattern:
        return None
    if not pattern[0] > 0 or not any(e < 0 for e in pattern):
        return None
    d0 = pattern[0] * scale
    period = sum(abs(e) for e in pattern) * scale
    thr = d0 + period - EPS_END
    if edge_float:
        d0f = float(pattern[0]) * float(scale)
        perf = 0.0
        for e in pattern:
            perf += abs(float(e)) * float(scale)
        short = float(length) < (d0f + perf) - 1e-12
    else:
        assert abs(length - thr) > TIE, ("tie at the end tolerance", pattern, length, scale)
        short = length < thr
    if short:
        return [(Fraction(0), length, False)]
    q = (length - d0) / period + EPS_COUNT
    assert abs(q - round(q)) * period > TIE, ("tie at the count tolerance", pattern, length, scale)
    reps = int(q // 1)
    pieces = []
    pos = Fraction(0)

    def dash(a, b):
        gap = abs(pieces[-1][1] - a) if pieces and not pieces[-1][2] else None
        if gap is not None:
            assert abs(gap - EPS_JOIN) > TIE, ("tie at the join tolerance", pattern, length, scale)
        if gap is not None and gap < EPS_JOIN:
            pieces[-1] = (pieces[-1][0], b, False)
        else:
            pieces.append((a, b, False))

    for _ in range(reps):
        for e in pattern:
            ln = abs(e) * scale
            if e > 0:
                dash(pos, pos + ln)
            elif e == 0:
                pieces.append((pos, pos, True))
            pos += ln
    dash(length - d0, length)
    return pieces


def render_pieces(p):
    if p is None:
        return "REFUSED"
    return ";".join("%s,%s,%d" % ("%.12g" % float(a), "%.12g" % float(b), 1 if d else 0) for a, b, d in p)


def resolve_name(name):
    n = name.upper() if name.isascii() else name
    f = Fraction(1)
    if len(n) > 2 and n.endswith("X2"):
        f = Fraction(2)
        n = n[:-2]
    elif len(n) > 1 and n.endswith("2"):
        f = Fraction(1, 2)
        n = n[:-1]
    if n in BASES:
        return n, f
    return None


def render_res(name):
    r = resolve_name(name)
    if r is None:
        return "NO"
    base, f = r
    return "OK factor=%s scaled=%s" % ("%.12g" % float(f), ",".join("%.12g" % float(fr(e) * f) for e in BASES[base]))


# ----------------------------------------------------------------------------------------------------------------------------------
# Case table.
CASES = []  # dict(row, clause, kind, a, b, c, expect)


def add(row, clause, kind, a, expect, b="", c=""):
    CASES.append(dict(row=row, clause=clause, kind=kind, a=a, b=b, c=c, expect=expect))


def mt(row, clause, s):
    ok, runs = parse_mtext(s)
    add(row, clause, "mtext", s, ("OK\n" + render_runs(runs)) if ok else "FAIL")


def mt_rt(row, clause, s):
    ok, runs = parse_mtext(s)
    assert ok, s
    add(row, clause, "mtext_rt", s, write_mtext(runs))


def pct(row, clause, s):
    add(row, clause, "pct", s, expand_codes(s))


def pctruns(row, clause, s):
    add(row, clause, "pctruns", s, render_segs(expand_runs(s)))


def utf8(row, clause, cp):
    add(row, clause, "utf8", str(cp), chr(cp).encode("utf-8"))


def ltres(row, clause, name):
    add(row, clause, "ltres", name, render_res(name))


def ltlay(row, clause, name, length, scale):
    r = resolve_name(name)
    L, S = fr(length), fr(scale)
    if r is None:
        exp = "REFUSED"
    else:
        base, f = r
        pat = [fr(e) * f for e in BASES[base]]  # the variant pattern, laid out at the global scale
        exp = render_pieces(lt_layout(pat, L, S))
    add(row, clause, "ltlay", name, exp, b=length, c=scale)


def ltraw(row, clause, pattern, length, scale, edge_float=False):
    p = [fr(x) for x in pattern.split(",")] if pattern else []
    add(row, clause, "ltraw", pattern, render_pieces(lt_layout(p, fr(length), fr(scale or "1"), edge_float)), b=length, c=scale)


# --- multiline text rows --------------------------------------------------------------------------------------------------------
M = "D8-AUTOCAD-CENSUS-"
TOGGLES = {  # row: (on code, off code, flag word)
    "1026": ("L", "l", "underline"), "1027": ("O", "o", "overline"), "1028": ("K", "k", "strike-through"),
}

TEXT_ROWS = {}


def text_row(num, code_text, summary, clauses, extra_remainder):
    TEXT_ROWS[num] = dict(code=code_text, summary=summary, clauses=clauses, remainder=extra_remainder)


GENERIC_CLAUSES_TEXT = {
    "c1": "the code is read: text before it keeps the plain format, text after it carries the declared effect, and a run of text is not split by a code that changes nothing",
    "c3": "the effect ends at the end of the curly-brace group it was set in (a group still open at the end of the text is closed there), and a closing brace with no opening one makes the whole text refused",
    "c4": "the effect combines with the effects of the other codes in the same text without disturbing them, and backslash escapes keep a literal backslash",
    "c5": "writing the parsed runs back as code text gives the declared spelling, and reading that text gives the same runs",
}


def build_toggle(num):
    on, off, word = TOGGLES[num]
    row = M + num
    bs = "\\"
    U, Lo = bs + on, bs + off
    for s in ["ab" + U + "cd", U + "cd", "ab" + U, U + U + "cd", "ab" + U + "cd" + Lo + "ef", Lo + "ab", "ab" + U + Lo + "cd", U + Lo, "plain"]:
        mt(row, "c1", s)
    mt(row, "c2", U + ";x")  # the code takes no value: a semicolon after it is text
    mt(row, "c2", "a" + bs + bs + on + "b")  # escaped backslash then the letter
    mt(row, "c2", "a" + bs + "Z" + "b")  # unknown code letter refused
    mt(row, "c2", "a" + bs)  # lone backslash at the end refused
    for s in ["a{" + U + "b}c", "a{" + U + "b", "{" + U + "{" + Lo + "b}c}d", "a}", "{" + U + "a}}", "{}a", "{" + U + "}b", "{{" + U + "a}b}c"]:
        mt(row, "c3", s)
    for other in "OLK":
        if other != on:
            mt(row, "c4", U + bs + other + "ab")
            mt(row, "c4", bs + other + "a" + U + "b")
    mt(row, "c4", U + bs + "C3;ab")
    mt(row, "c4", U + bs + "H2;ab" + bs + "P" + "cd")
    mt(row, "c4", U + "a" + bs + "Sx/y;" + "b")
    mt(row, "c4", bs + bs + U + "ab")
    for s in [U + "ab", "a" + U + "b" + Lo + "c", "{" + U + "a}b", U + "a" + bs + "Pb", U + bs + "C7;a{" + bs + "H2x;b}"]:
        mt_rt(row, "c5", s)


def build_P():
    row = M + "1025"
    bs = "\\"
    for s in [bs + "P", "a" + bs + "Pb", bs + "Pa", "a" + bs + "P", "a" + bs + "P" + bs + "Pb", "a" + bs + "Pb" + bs + "Pc"]:
        mt(row, "c1", s)
    for s in [bs + bs + "P", "a" + bs + bs + bs + "Pb", bs + "p", "a" + bs + "P;b", bs + "P" + bs + bs]:
        mt(row, "c2", s)
    for s in ["a{" + bs + "Pb}c", "{" + bs + "P", "{a" + bs + "Pb}" + bs + "Pc", "a}" + bs + "P"]:
        mt(row, "c3", s)
    for s in [bs + "La" + bs + "Pb", bs + "Pa" + bs + "Ob", "a" + bs + "P" + bs + "C5;b", "{" + bs + "Ka" + bs + "P}b", bs + "Sx/y;" + bs + "Pz"]:
        mt(row, "c4", s)
    for s in ["a" + bs + "Pb", bs + "P" + bs + "P", bs + "La" + bs + "Pb", "a" + bs + bs + "b" + bs + "Pc", bs + "{" + bs + "P" + bs + "}"]:
        mt_rt(row, "c5", s)


def build_F():
    row = M + "1029"
    bs = "\\"
    for s in ["ab" + bs + "Fsimplex;cd", bs + "Fsimplex;cd", "ab" + bs + "Ftxt.shx;", bs + "Fsimplex;a" + bs + "Fromans;b", bs + "Ftxt;a" + bs + "Ftxt;b",
              bs + "fArial|b0|i0|c0|p0;xy", bs + "fTimes New Roman|b1|i1|c2|p34;xy", bs + "fArial;xy", bs + "fArial|b1;x", bs + "fArial|p18|c0|i1;x",
              "a" + bs + "fArial|b0|i0|c0|p0;b" + bs + "Fsimplex;c"]:
        mt(row, "c1", s)
    for s in [bs + "F;x", bs + "Fsimplex", bs + "Fsimplex|b1;x", bs + "f;x", bs + "f|b1;x", bs + "fArial|b2;x", bs + "fArial|i2;x", bs + "fArial|z1;x",
              bs + "fArial|b;x", bs + "fArial|b1x;x", bs + "fArial|bb;x", bs + "fArial|;x", bs + "fArial|c12;x", bs + "fArial|p0|b1;x", bs + "fArial|i0;x",
              bs + "fArial|b0;x", bs + "fArial|c;x"]:
        mt(row, "c2", s)
    for s in ["a{" + bs + "Fsimplex;b}c", "{" + bs + "fArial|b1;a}b", "{" + bs + "Fa;{" + bs + "Fb;x}y}z", "{" + bs + "Fa;x", "a}" + bs + "Fb;x"]:
        mt(row, "c3", s)
    for s in [bs + "Fsimplex;" + bs + "Lab", bs + "fArial|b1;" + bs + "H2;a" + bs + "Pb", bs + "Fsimplex;" + bs + "C3;a" + bs + "A1;b", bs + "fArial|b1;a" + bs + "Sx/y;b",
              bs + bs + "Fsimplex;a"]:
        mt(row, "c4", s)
    for s in [bs + "Fsimplex;ab", bs + "fArial|b1|i0|c0|p0;ab", "a" + bs + "Ftxt.shx;b", "{" + bs + "Fsimplex;a}b", bs + "fTimes New Roman|b0|i1|c3|p4;x" + bs + "Pz"]:
        mt_rt(row, "c5", s)


def valued_row(num, letter, minimum_open, label, extra=None):
    """H W T rows: a positive real value."""
    row = M + num
    bs = "\\"
    C = bs + letter
    good = ["2.5", "1", "0.5", "10", "0.001", "100.75", ".5", "3.", "9", "0.9", "99.9", "19"]
    for v in good[:5]:
        mt(row, "c1", "ab" + C + v + ";cd")
    mt(row, "c1", C + "2;a" + C + "4;b")
    mt(row, "c1", C + "2;a" + C + "2;b")
    mt(row, "c1", "a" + C + "1;")
    for v in good:
        mt(row, "c2", C + v + ";x")
    for v in ["0", "0.0", "-1", "-0.5", "", "abc", "1.5.2", "--1", "1,5", "1 2", "x", "+", ".", " 2", "2 ", " 2 ", "+2", "1e1", "1E1", "2e0", "0x10", "inf", "nan", "infinity", "-inf", "1e+1", "-", "-."]:
        mt(row, "c2", C + v + ";x")
    mt(row, "c2", C + "2x")  # no terminating semicolon
    mt(row, "c2", C)
    mt(row, "c2", C + ";x")
    if letter == "H":
        for v in ["2x", "0.5x", "1x", "1.5X", "x", "0x", "-1x", "2xx", "x2", "2x3"]:
            mt(row, "c2", C + v + ";a")
        mt(row, "c1", C + "2x;a" + C + "3;b")
        mt(row, "c1", C + "3;a" + C + "2x;b")
    else:
        for v in ["2x", "0.5x"]:
            mt(row, "c2", C + v + ";a")
    for s in ["a{" + C + "2;b}c", "a{" + C + "2;b", "{" + C + "2;{" + C + "3;b}c}d", "a}", "{" + C + "2;a}}", "{" + C + "2;}b"]:
        mt(row, "c3", s)
    for s in [C + "2;" + bs + "Lab", bs + "Lab" + C + "2;c", C + "2;" + bs + "C5;a" + bs + "P" + "b", C + "2;a" + bs + "A1;b", bs + "Fx;" + C + "2;a", bs + bs + C + "2;a"]:
        mt(row, "c4", s)
    if letter != "H":
        other = "T" if letter == "W" else "W"
        mt(row, "c4", C + "2;" + bs + other + "3;ab")
        mt(row, "c4", C + "2;a" + bs + "H3;b")
    else:
        mt(row, "c4", C + "2;a" + bs + "W3;b")
        mt(row, "c4", C + "2;a" + bs + "T3;b")
    for s in [C + "2;ab", "a" + C + "2.5;b", "{" + C + "2;a}b", C + "2;a" + bs + "Pb"] + ([C + "2x;ab", "a" + C + "0.5x;b"] if letter == "H" else []):
        mt_rt(row, "c5", s)


def build_Q_extra(row):
    """Oblique angle code Q shares its program line with W and T: its values (any sign or zero) are pinned with the W row."""
    bs = "\\"
    for v in ["0", "15", "-15", "0.5", "-0.5", "45.25", "-5", "-.5", "-9", "-0.9", "9"]:
        mt(row, "c2", bs + "Q" + v + ";a")
    for v in ["", "abc", "1.2.3", "-", ".", "-.", "..", "1..", " 5", "5 ", "+5", "1e1", "0x10", "inf", "nan", "-inf", "--5"]:
        mt(row, "c2", bs + "Q" + v + ";a")
    mt(row, "c4", bs + "Q12;a" + bs + "Q0;b")
    mt_rt(row, "c5", bs + "Q12;ab")
    mt_rt(row, "c5", "a" + bs + "Q-3.5;b")


def build_A():
    row = M + "1034"
    bs = "\\"
    for s in ["ab" + bs + "A1;cd", bs + "A2;cd", "ab" + bs + "A0;cd", bs + "A0;a", bs + "A1;a" + bs + "A2;b", bs + "A1;a" + bs + "A1;b", "a" + bs + "A1;"]:
        mt(row, "c1", s)
    for v in ["0", "1", "2"]:
        mt(row, "c2", bs + "A" + v + ";x")
    mt(row, "c2", bs + "A" + "00" + ";x")
    for v in ["3", "-1", "1.5", "0.5", "", "a", "10", "12", "1 ", "--1", " 1", "+1", "1e0", "0x1", "1 0", "inf", "nan"]:
        mt(row, "c2", bs + "A" + v + ";x")
    mt(row, "c2", bs + "A1x")
    for v in ["1x", "0x", "2x"]:
        mt(row, "c2", bs + "A" + v + ";a")
    mt(row, "c2", bs + "A")
    mt(row, "c2", bs + "a1;x")
    for s in ["a{" + bs + "A1;b}c", "a{" + bs + "A2;b", "{" + bs + "A1;{" + bs + "A2;b}c}d", "a}", "{" + bs + "A2;a}}", "{" + bs + "A1;}b"]:
        mt(row, "c3", s)
    for s in [bs + "A1;" + bs + "Lab", bs + "A1;" + bs + "C5;a" + bs + "P" + "b", bs + "A2;a" + bs + "H2;b", bs + "Fx;" + bs + "A1;a", bs + "A2;" + bs + "W2;a", bs + bs + "A1;a"]:
        mt(row, "c4", s)
    for s in [bs + "A1;ab", "a" + bs + "A2;b", "{" + bs + "A1;a}b", bs + "A2;a" + bs + "Pb"]:
        mt_rt(row, "c5", s)


def build_C():
    row = M + "1035"
    bs = "\\"
    for s in ["ab" + bs + "C1;cd", bs + "C3;cd", "ab" + bs + "c255;cd", bs + "C1;a" + bs + "C2;b", bs + "C1;a" + bs + "C1;b", "a" + bs + "C1;", bs + "C1;a" + bs + "c16711680;b", bs + "c16711680;a" + bs + "C7;b"]:
        mt(row, "c1", s)
    for v in ["0", "1", "9", "99", "255", "256", "007"]:
        mt(row, "c2", bs + "C" + v + ";x")
    for v in ["257", "-1", "1.5", "", "a", "1a", "1000", "2560", "--1", "0.5", " 1", "1 ", "+1", "1e1", "0x1", "inf", "nan"]:
        mt(row, "c2", bs + "C" + v + ";x")
    for v in ["0", "1", "255", "16777215", "16711680"]:
        mt(row, "c2", bs + "c" + v + ";x")
    for v in ["16777216", "-1", "1.5", "", "a", "99999999", "100000000", "16777217", " 1", "1 ", "+1", "1e1", "0x1", "inf", "nan"]:
        mt(row, "c2", bs + "c" + v + ";x")
    mt(row, "c2", bs + "C1x")
    for v in ["1x", "2x", "0x"]:
        mt(row, "c2", bs + "C" + v + ";a")
        mt(row, "c2", bs + "c" + v + ";a")
    mt(row, "c2", bs + "C")
    mt(row, "c2", bs + "c")
    for s in ["a{" + bs + "C1;b}c", "a{" + bs + "C1;b", "{" + bs + "C1;{" + bs + "C2;b}c}d", "a}", "{" + bs + "c255;a}}", "{" + bs + "C1;}b"]:
        mt(row, "c3", s)
    for s in [bs + "C1;" + bs + "Lab", bs + "C1;" + bs + "Fx;a" + bs + "P" + "b", bs + "C1;a" + bs + "H2;b", bs + "C1;" + bs + "A1;a", bs + "c255;" + bs + "W2;a", bs + bs + "C1;a"]:
        mt(row, "c4", s)
    for s in [bs + "C1;ab", "a" + bs + "c255;b", "{" + bs + "C1;a}b", bs + "C256;a" + bs + "Pb", bs + "c16777215;a"]:
        mt_rt(row, "c5", s)


def build_common_base(row):
    """Escapes, non-breaking space and stacks share lines of the program with the codes; pinned with the P row so that no line of the
    claimed range is unexercised."""
    bs = "\\"
    mt(row, "c2", "a" + bs + "{b" + bs + "}c")
    mt(row, "c2", "a" + bs + "~b")
    for s in [bs + "Sa/b;", bs + "S1#2;x", bs + "S1^2;", bs + "Sab;", bs + "S;", bs + "S1/2", "x" + bs + "S1/2;y"]:
        mt(row, "c4", s)
    mt_rt(row, "c5", "a" + bs + "~b")
    mt_rt(row, "c5", bs + "~ab")
    mt_rt(row, "c5", "ab" + bs + "~")
    mt_rt(row, "c5", "a\u00a9b")
    mt_rt(row, "c5", "\u00a9")
    mt_rt(row, "c5", bs + "S1/2;x")
    mt_rt(row, "c5", bs + "S1#2;" + bs + "S3^4;")


# --- percent rows --------------------------------------------------------------------------------------------------------------------
def build_U():
    row = M + "1036"
    bs = "\\"
    for hexv in ["00A0", "aAfF", "A000", "0041", "00e9", "00E9", "0080", "007f", "07FF", "0800", "20ac", "FFFF", "2300", "00b0", "0001"]:
        pct(row, "c1", bs + "U+" + hexv)
    pct(row, "c1", "a" + bs + "U+0041" + "b")
    pct(row, "c1", bs + "U+0041" + bs + "U+0042")
    for s in [bs + "U+004", bs + "U+", bs + "U+00", bs + "U+004G", bs + "U+00 1", bs + "U+0041" + "0", bs + "u+0041", bs + "U-0041", bs + "U0041", bs + "U+00414",
              "U+0041", bs + bs + "U+0041", bs + "U+zzzz", bs + "U+-041", bs + "U+ 041", "x" + bs + "U+004"]:
        pct(row, "c2", s)
    for cp in [0x00, 0x41, 0x7f, 0x80, 0x7ff, 0x800, 0xffff, 0x10000, 0x10ffff, 0x20ac, 0x1f600, 0xe000]:
        if cp == 0:
            continue
        utf8(row, "c3", cp)


def build_pct_symbol(num, letter, symbol_desc):
    row = M + num
    bs = "\\"
    for s in ["%%" + letter, "%%" + letter.upper(), "45%%" + letter, "%%" + letter + "45", "a%%" + letter + "b", "%%" + letter + "%%" + letter, "%%" + letter + "%%" + letter.upper() + "x"]:
        pct(row, "c1", s)
    for s in ["%%", "%" + letter, "%%x", "a%%", "%%%" + letter, "%%%%" + letter, "% %" + letter, "%%" + " " + letter, "%" + "%" + "%", letter, "%%q", "%%0", "%%" + bs + "P"]:
        pct(row, "c2", s)
    for s in ["%%d%%p%%c", "%%c%%d", "a%%p%%cb", "%%d" + bs + "U+0041", bs + "U+0041%%p", "%%u%%" + letter, "%%" + letter + "%%u"]:
        pct(row, "c3", s)


def build_toggle_pct(num, letter, word):
    row = M + num
    L = letter
    for s in ["%%" + L, "a%%" + L + "b", "a%%" + L + "b%%" + L + "c", "%%" + L + "a", "a%%" + L, "%%" + L + "%%" + L, "%%" + L.upper() + "a", "a%%" + L.upper() + "b%%" + L + "c",
              "%%" + L + "a%%" + L + "b%%" + L + "c"]:
        pctruns(row, "c1", s)
    for s in ["%%", "a%%", "%" + L, "%%" + L.upper() + "", "%%x", "%%%" + L + "a", "%%%%" + L + "a", "% %" + L + "a", "%x" + L + "a", "a%y" + L + "%%" + L + "b"]:
        pctruns(row, "c2", s)
    other = "u" if L == "o" else "o"
    for s in ["%%" + L + "a%%" + other + "b", "%%" + L + "%%" + other + "a%%" + L + "b", "a%%" + other + "b%%" + L + "c%%" + other + "d", "%%" + L + "45%%d", "%%" + L + "%%p%%c", "%%" + L + "\\U+0041",
              "%%" + L + "a%%d%%" + L + "b"]:
        pctruns(row, "c3", s)


# --- linetype rows --------------------------------------------------------------------------------------------------------------------
LT_ROWS = {  # row number -> (name, kind)
    "1127": ("BORDER", "base"), "1128": ("BORDER2", "half"), "1129": ("BORDERX2", "double"),
    "1130": ("CENTER2", "half"), "1131": ("CENTERX2", "double"),
    "1132": ("DASHDOT", "base"), "1133": ("DASHDOT2", "half"), "1134": ("DASHDOTX2", "double"),
    "1135": ("DASHED", "base"), "1136": ("DASHED2", "half"), "1137": ("DASHEDX2", "double"),
    "1138": ("DIVIDE2", "half"), "1139": ("DIVIDEX2", "double"),
    "1140": ("DOT", "base"), "1141": ("DOT2", "half"), "1142": ("DOTX2", "double"),
    "1143": ("HIDDEN", "base"), "1144": ("HIDDEN2", "half"), "1145": ("HIDDENX2", "double"),
    "1146": ("PHANTOM", "base"), "1147": ("PHANTOM2", "half"), "1148": ("PHANTOMX2", "double"),
}


def case_variants(name):
    out = [name, name.lower(), name.capitalize() if name.isalpha() else name.lower()]
    mixed = "".join(ch.lower() if i % 2 else ch.upper() for i, ch in enumerate(name))
    out.append(mixed)
    return out


def build_lt(num):
    name, kind = LT_ROWS[num]
    row = M + num
    base = re.sub(r"(X2|2)$", "", name) if kind != "base" else name
    for v in case_variants(name):
        ltres(row, "c1", v)
    ltres(row, "c2", name)
    # near misses: declared names are exact; suffixes and paddings refused
    if kind == "base":
        misses = [name + "3", name + "X", name + "X3", name + "22", name + "X22", name + "2X", name + "XX2", name[:-1], name + " ", " " + name, name + "\t", name + "\r", name + "\f",
                  name + "\x00", name + "\u00a0", "\u00a0" + name, name + "_", "2" + name, "X2" + name, name + "-2", name + "02"]
    else:
        suffix = "2" if kind == "half" else "X2"
        misses = [base + suffix + "2", base + suffix + " ", " " + base + suffix, base + suffix + "\t", base + suffix + "\r", base + suffix + "\f", base + suffix + "\x00",
                  base + suffix + "\u00a0", base + "3", base + "X3", base + "X", base + "22", base + "X22", base + "XX2", base + ("X2" if kind == "half" else "2") + "2",
                  base[:-1] + suffix, base + "_" + suffix, suffix]
    for m in misses:
        ltres(row, "c3", m)
    ltres(row, "c3", "")
    ltres(row, "c3", "2")
    ltres(row, "c3", "X2")
    ltres(row, "c3", "UNKNOWN")
    for length, scale in [("12", "1"), ("12", "2"), ("12", "0.5"), ("5", "1"), ("3.3", "1"), ("0.3", "1"), ("100", "1"), ("37.3", "0.75"), ("9.5", "1"), ("6.5", "1")]:
        ltlay(row, "c4", name, length, scale)
    # lengths exactly at a whole number of repeats and just below it, for this very name
    r = resolve_name(name)
    bname, f = r
    pat = [fr(e) * f for e in BASES[bname]]
    d0 = pat[0]
    period = sum(abs(e) for e in pat)
    for k in (1, 2, 3):
        exact = d0 + k * period
        ltlay(row, "c5", name, str(exact if exact.denominator == 1 else "%s" % float(exact)), "1")
        ltlay(row, "c5", name, "%.6f" % (float(exact) - 1e-6), "1")
        ltlay(row, "c5", name, "%.6f" % (float(exact) + 1e-6), "1")
    ltlay(row, "c5", name, "%.6f" % float(d0 + period), "1")
    ltlay(row, "c5", name, "%.6f" % (float(d0 + period) - 1e-6), "1")
    for length, scale in [("0", "1"), ("-3", "1"), ("10", "0"), ("10", "-1"), ("nan", "1"), ("10", "nan"), ("inf", "1"), ("10", "inf")]:
        add(row, "c6", "ltlay", name, "REFUSED", b=length, c=scale)
    add(row, "c6", "ltlay", "NOSUCH", "REFUSED", b="10", c="1")


def build_lt_raw(row):
    """The layout routine itself, with patterns outside the table: a dash pair, a leading dot, refusals."""
    for pat, length, scale in [("1,-1", "10", "1"), ("1,-1", "10", "2"), ("1,-1", "1.999", "1"), ("1,-1", "2", "1"), ("1,-1", "3", "1"), ("1,-1", "4.5", "1"),
                               ("0.5,0.25,-0.25", "7", "1"), ("0.5,0.25,-0.25", "1", "1"), ("0.5,-0.25,0,-0.25", "9", "1"), ("2,-1,0,-1,0,-1", "30", "0.5"),
                               ("1,-0.5", "0.1", "1"), ("1,-0.5", "1.4", "1"), ("1,-0.5", "1.5", "1"), ("1,-0.5", "2.5", "1"), ("1,-0.5", "2.4", "1"),
                               ("1,-0.5,1,-0.5", "8.25", "3")]:
        ltraw(row, "c4", pat, length, scale)
    for pat, length, scale in [("", "10", "1"), ("0,-1", "10", "1"), ("-1,1", "10", "1"), ("1,1", "10", "1"), ("1,0", "10", "1"), ("1,0,0.5", "10", "1"), ("1,-1", "0", "1"), ("1,-1", "-5", "1"), ("1,-1", "10", "0"),
                               ("1,-1", "10", "-2"), ("1,-1", "nan", "1"), ("1,-1", "10", "nan"), ("1,-1", "inf", "1"), ("1,-1", "10", "inf"), ("1,nan,-1", "10", "1"),
                               ("1,inf,-1", "10", "1"), ("1,-inf", "10", "1")]:
        if any(w in (pat + length + scale) for w in ("nan", "inf")):
            add(row, "c6", "ltraw", pat, "REFUSED", b=length, c=scale)
        else:
            ltraw(row, "c6", pat, length, scale)
    # tolerance edges, each side: the end tolerance (1e-12 below one repeat plus the opening dash) and the count allowance (1e-9 of a repeat)
    for pat, scale in [("1,-1", "1"), ("0.5,-0.25", "1"), ("0.5,-0.25", "2"), ("1,-0.5,0,-0.5", "0.5")]:
        p_ = [fr(x) for x in pat.split(",")]
        d0_ = p_[0] * fr(scale)
        per_ = sum(abs(e) for e in p_) * fr(scale)
        for delta in (Fraction(5, 10**13), Fraction(2, 10**12)):
            ltraw(row, "c5", pat, "%.17g" % float(d0_ + per_ - delta), scale)
        for delta in (Fraction(5, 10**10), Fraction(2, 10**9)):
            ltraw(row, "c5", pat, "%.17g" % float(d0_ + 2 * per_ - delta * per_), scale)
    # the double-precision edge itself: a line of exactly (opening dash + repeat - 1e-12) as doubles is not short, the next double below is
    for pat, scale in [("1,-1", "1"), ("0.5,-0.25", "2"), ("0.5,-0.25,0,-0.25", "1")]:
        p_ = [float(fr(x)) for x in pat.split(",")]
        d0f = p_[0] * float(scale)
        perf = 0.0
        for e in p_:
            perf += abs(e) * float(scale)
        thr = (d0f + perf) - 1e-12
        for lv in (thr, math.nextafter(thr, 0.0), math.nextafter(thr, 1e9)):
            ltraw(row, "c5", pat, repr(lv), scale, edge_float=True)
    # dashes closer than 1e-12 join, dashes 1e-10 apart do not
    for pat, length, scale in [("0.5,-5e-13,0.5,-0.25", "5", "1"), ("0.5,-1e-10,0.5,-0.25", "5", "1"), ("0.5,-2e-12,0.5,-0.25", "5", "1"), ("0.5,-0.25,0.5", "5", "1")]:
        ltraw(row, "c4", pat, length, scale)
    # the call without the scale argument uses scale 1
    for pat, length in [("1,-1", "10"), ("0.5,-0.25", "6.3"), ("1,-1", "0"), ("0,-1", "5")]:
        ltraw(row, "c4" if length not in ("0", "5") else "c6", pat, length, "")


ROW_INFO = {}  # row id -> dict(family, name, clauses, summary)


def build_all():
    build_P()
    build_common_base(M + "1025")
    for n in TOGGLES:
        build_toggle(n)
    build_F()
    valued_row("1030", "H", False, "height")
    valued_row("1031", "W", False, "width")
    valued_row("1033", "T", False, "tracking")
    build_Q_extra(M + "1031")
    build_A()
    build_C()
    build_U()
    build_pct_symbol("1037", "d", "degree")
    build_pct_symbol("1038", "p", "plus-minus")
    build_pct_symbol("1039", "c", "diameter")
    build_toggle_pct("1040", "o", "overline")
    build_toggle_pct("1041", "u", "underline")
    for n in LT_ROWS:
        build_lt(n)
    for n in LT_ROWS:
        build_lt_raw(M + n)


# ----------------------------------------------------------------------------------------------------------------------------------
# Rows: names, statements (narrowed) and clauses.
def lt_summary(num):
    name, kind = LT_ROWS[num]
    return name, kind


TEST_NAMES = {}
for _n, _nm in [("1025", "MtextParagraphCode"), ("1026", "MtextUnderlineCode"), ("1027", "MtextOverlineCode"), ("1028", "MtextStrikeCode"), ("1029", "MtextFontCode"),
                ("1030", "MtextHeightCode"), ("1031", "MtextWidthCode"), ("1033", "MtextTrackingCode"), ("1034", "MtextAlignCode"), ("1035", "MtextColourCode"),
                ("1036", "UnicodeEscape"), ("1037", "PercentDegree"), ("1038", "PercentPlusMinus"), ("1039", "PercentDiameter"), ("1040", "PercentOverline"),
                ("1041", "PercentUnderline")]:
    TEST_NAMES[_n] = "FamCensusOneHundredTwelve" + _nm
for _n in LT_ROWS:
    _name, _kind = LT_ROWS[_n]
    TEST_NAMES[_n] = "FamCensusOneHundredTwelveLinetype" + _name[0] + _name[1:].lower()


def main():
    build_all()
    rows = sorted({c["row"] for c in CASES})
    clause_ids = {}
    for c in CASES:
        clause_ids.setdefault(c["row"], [])
        if c["clause"] not in clause_ids[c["row"]]:
            clause_ids[c["row"]].append(c["clause"])
    # data header
    lines = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredtwelve.py - do not edit; regenerate with the script.",
             "#pragma once", "", "#include <string_view>", "", "namespace fam_censusonehundredtwelve {", "", "using namespace std::string_view_literals;", "",
             "struct Case {", "  std::string_view row, clause, kind, a, b, c, expect;", "};", "",
             "static const Case kCases[] = {"]
    for c in CASES:
        lines.append('    {"%s"sv, "%s"sv, "%s"sv, "%s"sv, "%s"sv, "%s"sv, "%s"sv},' % (c["row"], c["clause"], c["kind"], cesc(c["a"]), cesc(c["b"]), cesc(c["c"]), cesc(c["expect"])))
    lines += ["};", "", "static const unsigned kCaseCount = sizeof(kCases) / sizeof(kCases[0]);", "", "}  // namespace fam_censusonehundredtwelve", ""]
    os.makedirs(os.path.dirname(OUT_DATA), exist_ok=True)
    with open(OUT_DATA, "w", newline="\n") as f:
        f.write("\n".join(lines))
    # tests
    t = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredtwelve.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases of data/fam_censusonehundredtwelve_data.h through the checker of",
         "// fam_censusonehundredtwelve_support.h.", '#include "data/fam_censusonehundredtwelve_data.h"', '#include "fam_censusonehundredtwelve_support.h"', '#include "test_registry.h"', ""]
    for r in rows:
        num = r[-4:]
        t.append("D8_EXTRA_TEST(%s) {" % TEST_NAMES[num])
        for cl in clause_ids[r]:
            t.append("  // clause: %s %s" % (r, cl))
            t.append('  fam_censusonehundredtwelve::CheckClause("%s", "%s");' % (r, cl))
        t.append("}")
        t.append("")
    with open(OUT_TESTS, "w", newline="\n") as f:
        f.write("\n".join(t))
    info = {r: dict(test=TEST_NAMES[r[-4:]], clauses=clause_ids[r], cases=sum(1 for c in CASES if c["row"] == r)) for r in rows}
    with open(OUT_ROWS, "w") as f:
        json.dump(info, f, indent=1, sort_keys=True)
    print("rows", len(rows), "cases", len(CASES))


if __name__ == "__main__":
    main()
