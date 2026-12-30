#!/usr/bin/env python3
"""Generator of the censusthirtysix family (AutoCAD census rows: list functions of the AutoLISP-style runtime, DIESEL string functions, and the
object model reached with the vla- functions). Writes:
  dino8-kernel/tests/extra/data/fam_censusthirtysix_data.h   the script tables (every expected value computed here)
  dino8-kernel/tests/extra/fam_censusthirtysix_tests.cpp      one registered test per row
  tools/xo/family_harness/censusthirtysix_rows.json           rows for apply_register / manifest
Oracle: this file alone. List functions: the car/cdr algebra on Python lists. DIESEL: the plain definitions written in the row table below
(text length, ASCII upper case, text equality, bitwise operations on the integer parts, truncation, a second evaluation of the text).
Objects: closed-form geometry (hypot, atan2 normalised to [0, 2 pi), pi r^2, r^2 d/2, shoelace area, rotation matrix, scaling about a base point).
Python 3.9, standard library only. Run from the repository root."""
import json
import math
import os
import random

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
TAU = 2 * math.pi
rng = random.Random(3636)
TOL = 1e-9


def cq(s):
    out = []
    for ch in s:
        if ch == "\\": out.append("\\\\")
        elif ch == '"': out.append('\\"')
        elif ch == "?": out.append("\\?")
        elif ch == "\n": out.append("\\n")
        else: out.append(ch)
    return '"' + "".join(out) + '"'


def num(x):
    """a Lisp real literal: plain decimal text that both languages read to the same double"""
    x = float(x)
    t = repr(round(x, 6))
    assert "e" not in t and "n" not in t, t
    return t


def pt(p):
    return "'(" + " ".join(num(v) for v in p) + ")"


def rl(p):
    return " ".join(repr(float(v)) for v in p)


class Group:
    def __init__(self, name):
        self.name = name
        self.steps = []
        self.raw = []

    def add(self, kind, expr, text="", n=0.0, tol=TOL, flag=0):
        self.raw.append((kind, expr, text))
        self.steps.append("{'%s', %s, %s, %s, %s, %d}" % (kind, cq(expr), cq(text), repr(float(n)), repr(float(tol)), int(flag)))

    def x(self, e): self.add("x", e)
    def i(self, e, v): self.add("i", e, flag=v)
    def r(self, e, v, tol=TOL): self.add("r", e, n=v, tol=tol)
    def s(self, e, v): self.add("s", e, text=v)
    def n(self, e): self.add("n", e)
    def t(self, e): self.add("t", e)
    def b(self, e, v): self.add("b", e, flag=1 if v else 0)
    def p(self, e, v): self.add("p", e, text=v)
    def e(self, e, part=""): self.add("e", e, text=part)
    def L(self, e, vals, tol=TOL): self.add("L", e, text=rl(vals), tol=tol)
    def d(self, e, text, ok=True): self.add("d", e, text=text, flag=1 if ok else 0)
    def h(self, e, text, ok=True): self.add("h", e, text=text, flag=1 if ok else 0)
    def m(self, e, text, ok=True): self.add("M", e, text=text, flag=1 if ok else 0)
    def u(self, e, n): self.add("u", e, flag=n)


GROUPS = []


def gset(*names):
    return [g for g in GROUPS if g.name in names]


def n_steps(*names):
    """number of table steps of the named groups (the corpus text is computed from the tables, never typed)"""
    return sum(len(g.raw) for g in gset(*names))


def n_kind(kind, *names, text=None):
    return sum(1 for g in gset(*names) for k, e, t in g.raw if k == kind and (text is None or text in t))


def n_expr(prefix, *names):
    return sum(1 for g in gset(*names) for k, e, t in g.raw if e.startswith(prefix))


def grp(name):
    g = Group(name)
    GROUPS.append(g)
    return g


# ---------------------------------------------------------------- list functions
def lit(x):
    if isinstance(x, list):
        return "nil" if not x else "(" + " ".join(lit(e) for e in x) + ")"
    if isinstance(x, str):
        return '"' + x + '"'
    return str(x)


def quoted(x):
    return "nil" if x == [] else "'" + lit(x)


def walk(path, x):
    for ch in reversed(path):
        if not isinstance(x, list):
            raise ValueError(x)
        x = (x[0] if x else []) if ch == "a" else x[1:]
    return x


def rand_item(depth=0):
    k = rng.randrange(4 if depth == 0 else 3)
    if k == 0: return rng.randrange(-9, 100)
    if k == 1: return "".join(rng.choice("abcxyz") for _ in range(rng.randrange(1, 4)))
    if k == 2: return rng.randrange(100, 200)
    return [rand_item(1) for _ in range(rng.randrange(0, 4))]


def list_cases():
    cases = [[], [1], [1, 2], [1, 2, 3], [1, 2, 3, 4], [1, 2, 3, 4, 5], [[]], [[], []], [[1]], [[1, 2]], [[1, 2, 3]], [[1], [2, 3], [4, 5, 6], [7]],
             [[1, 2, 3, 4], 5], [[[1, 2], 3], 4, 5, 6], ["a", "b", "c", "d", "e"], [[], 2, 3, 4]]
    for n in range(0, 7):
        for _ in range(7):
            cases.append([rand_item() for _ in range(n)])
    return cases


LIST_ROWS = [("cddr", "dd", "D8-AUTOCAD-CENSUS-0644"), ("caar", "aa", "D8-AUTOCAD-CENSUS-0645"), ("cdar", "da", "D8-AUTOCAD-CENSUS-0646"),
             ("cadar", "ada", "D8-AUTOCAD-CENSUS-0647"), ("cadddr", "addd", "D8-AUTOCAD-CENSUS-0648")]
for fn, path, rid in LIST_ROWS:
    gv, gn, ge, ga = grp(fn + "_value"), grp(fn + "_nil"), grp(fn + "_atom"), grp(fn + "_args")
    for c in list_cases():
        try:
            res = walk(path, c)
        except ValueError as err:
            ge.e("(%s %s)" % (fn, quoted(c)), "listp: %s in %s" % (lit(err.args[0]), fn))
            continue
        expr = "(%s %s)" % (fn, quoted(c))
        if res == []:
            gn.n(expr)
        else:
            gv.p(expr, lit(res))
    gn.n("(%s nil)" % fn)
    for atom, shown in [("5", "5"), ("2.5", ""), ('"abc"', '"abc"'), ("'sym", ""), ("T", "T")]:
        ge.e("(%s %s)" % (fn, atom), ("listp: %s in %s" % (shown, fn)) if shown else "bad argument type")
    ga.e("(%s)" % fn, "too few arguments")
    ga.e("(%s '(1 2) '(3 4))" % fn, "too many arguments")
    ga.e("(%s '(1 2) 3 4)" % fn, "too many arguments")
    five = [[1, 2, 3, 4, 5], [6], [7], [8], 9]
    ga.p("(%s %s)" % (fn, quoted(five)), lit(walk(path, five)))

# dotted pairs: (a . b) has car a and cdr b (an atom), so the car/cdr algebra continues only through lists
G0 = {g.name: g for g in GROUPS}
for fn, expr, want in [("cdar", "(cdar '((1 . 2)))", "2"), ("cdar", "(cdar '((1 . 2) 9))", "2"), ("cdar", "(cdar '((\"k\" . \"v\")))", '"v"'), ("caar", "(caar '((1 . 2)))", "1"), ("caar", "(caar '((1 . 2) 3))", "1"),
                       ("cadar", "(cadar '((1 . 2)))", None), ("cddr", "(cddr '(1 . 2))", None), ("cadddr", "(cadddr '(1 . 2))", None), ("cdar", "(cdar '(5 . 6))", None)]:
    if want is None:
        G0[fn + "_atom"].e(expr, "bad argument type")
    else:
        G0[fn + "_value"].p(expr, want)
gp1, gp2, gp3 = grp("plusp_value"), grp("plusp_refused"), grp("plusp_args")
for v in ["1", "2", "100", "7", "1.5", "0.001", "1e-300", "5.0", "123456.789", "0.5", "2147483647"]:
    gp1.t("(plusp %s)" % v) if True else None
for v in ["0", "0.0", "-0.0", "-1", "-2", "-100", "-1.5", "-0.001", "-1e-300", "-123456.789"]:
    gp1.n("(plusp %s)" % v)
gp1.t("(plusp (+ 1 2))")
gp1.n("(plusp (- 3 3))")
gp1.n("(plusp (- 2 5))")
for v, shown in [('"5"', '"5"'), ("'(1)", "(1)"), ("nil", "nil"), ("'a", ""), ("T", "T")]:
    gp2.e("(plusp %s)" % v, ("numberp: %s in plusp" % shown) if shown else "bad argument type")
gp3.e("(plusp)", "too few arguments")
gp3.e("(plusp 1 2)", "too many arguments")
gp3.t("(plusp 3)")

# ---------------------------------------------------------------- DIESEL
ALPHA = "abcXYZ019 .-_:;<>!@#%^&*[]{}|/~=+"
dstrlen, dupper, deq, dxor, dfix, deval = grp("diesel_strlen"), grp("diesel_upper"), grp("diesel_eq"), grp("diesel_xor"), grp("diesel_fix"), grp("diesel_eval")
for _ in range(25):
    s = "".join(rng.choice(ALPHA) for _ in range(rng.randrange(0, 21)))
    dstrlen.d("$(strlen,%s)" % s, str(len(s)))
for s in ["a", "abcdefghijkl", " lead", "trail ", "  "]:
    dstrlen.d("$(strlen,%s)" % s, str(len(s)))
dstrlen.d('$(strlen,"a,b")', "3")
dstrlen.d('$(strlen,"")', "0")
dstrlen.d("$(strlen,)", "0")
dstrlen.d("len=$(strlen,abcd);", "len=4;")
dstrlen.d("$(strlen,$(upper,abc))", "3")
dstrlen.d("$(strlen,$(strlen,abcdefghijkl))", "2")
dstrlen.d("$(STRLEN,abcde)", "5")
dstrlen.d("$(strlen)", "$?", False)
dstrlen.d("$(strlen,a,b)", "$?", False)
dstrlen.d("x$(strlen)y", "x$?y", False)
dstrlen.d("$(strlen,abc", "$?", False)
for body, n in [("a$b", 3), ("$5", 2), ("$", 1), ("$$", 2), ("($x)", 4), ("$a(b)", 5), ("f(x)", 4), ("(a)(b)", 6), ("($)", 3), ("a$", 2), ("(", 1)]:
    if body in ("(",):
        continue
    dstrlen.d("$(strlen,%s)" % body, str(n))
dstrlen.d("$( strlen ,xyz)", "3")
for plain in ["a(b)c", "$5", "cost$", "$$", "a$b", "$ (x)", "(", ")", "$", "()", "$)"]:
    dstrlen.d(plain, plain)
dstrlen.d("$(upper,a)$", "A$")
dstrlen.d("$$(upper,a)", "$A")
dstrlen.d("$(nosuchfn,1)", "$?", False)
dstrlen.d("x$(nosuchfn)y", "x$?y", False)
dstrlen.d("$(,1)", "$?", False)
dstrlen.d("$(", "$?", False)
dstrlen.d("ab$(", "ab$?", False)
dstrlen.d("$()", "$?", False)

for _ in range(15):
    s = "".join(rng.choice("abcxyzABCXYZ0189 _-.") for _ in range(rng.randrange(1, 12)))
    dupper.d("$(upper,%s)" % s, s.upper())
for s in ["", "a", "z", "A", "Z", "0123", "q9w"]:
    dupper.d("$(upper,%s)" % s, s.upper())
dupper.d('$(upper,"ab,cd")', "AB,CD")
dupper.d("$(UPPER,ab)", "AB")
dupper.d("$(Upper,ab)", "AB")
dupper.d("$(upper,$(strlen,abc))", "3")
dupper.d("$(upper,$(getvar,WORD))", "AB,CD")
dupper.d("$(upper)", "$?", False)
dupper.d("$(upper,a,b)", "$?", False)
dupper.d("pre-$(upper,x)-post", "pre-X-post")
dupper.d("$(upper,a)" * 70, "A" * 70)
dupper.d('$(upper,a"b")', 'A"B"')
dupper.d('$(upper,"ab"c)', '"AB"C')
dupper.d("$(upper,$(getvar,QUOTE))", '"')
dupper.d("$( upper ,x)", "X")
for _ in range(10):
    s2 = "".join(rng.choice("abcxyzABCXYZ0189 _-.") for _ in range(rng.randrange(1, 12)))
    dupper.d("$(lower,%s)" % s2, s2.lower())
dupper.d("$(LOWER,AbC)", "abc")
dupper.d('$(lower,"AB,CD")', "ab,cd")
dupper.d("$(lower)", "$?", False)
dupper.d("$(lower,A,B)", "$?", False)

for a, b in [("a", "a"), ("a", "A"), ("abc", "abc"), ("abc", "abd"), ("abc", "ab"), ("1", "1"), ("1", "1.0"), ("", ""), ("a", ""), ("", "a"), ("a", " a"),
             ("a b", "a b"), ("xyz", "xyz ")]:
    deq.d("$(eq,%s,%s)" % (a, b), "1" if a == b else "0")
deq.d('$(eq,"a",a)', "1")
deq.d('$(eq,"a,b","a,b")', "1")
deq.d('$(eq,"a,b","a;b")', "0")
deq.d("$(eq,$(+,1,2),3)", "1")
deq.d("$(eq,$(+,1,2),4)", "0")
deq.d("$(eq,$(upper,a),A)", "1")
deq.d("$(EQ,q,q)", "1")
deq.d("$(eq,a)", "$?", False)
deq.d("$(eq,a,b,c)", "$?", False)
deq.d("$(eq)", "$?", False)

for _ in range(14):
    k = rng.randrange(2, 10)
    vals = [rng.randrange(-60, 300) for _ in range(k)]
    for fn, op in (("xor", lambda p, q: p ^ q), ("and", lambda p, q: p & q), ("or", lambda p, q: p | q)):
        acc = vals[0]
        for v in vals[1:]: acc = op(acc, v)
        dxor.d("$(%s,%s)" % (fn, ",".join(str(v) for v in vals)), str(acc))
for a, b in [(6.9, 3), (-2.5, 7), (3, 5.99), (0, 0), (-1, 1), (255, 15), (1024, 1023), (-8, -3)]:
    dxor.d("$(xor,%s,%s)" % (a, b), str(int(a) ^ int(b)))
    dxor.d("$(and,%s,%s)" % (a, b), str(int(a) & int(b)))
    dxor.d("$(or,%s,%s)" % (a, b), str(int(a) | int(b)))
for fn in ("xor", "and", "or"):
    dxor.d("$(%s,5)" % fn, "$?", False)
    dxor.d("$(%s,%s)" % (fn, ",".join(["1"] * 10)), "$?", False)
    dxor.d("$(%s,%s)" % (fn, ",".join(["1"] * 9)), str({"xor": 1, "and": 1, "or": 1}[fn]))
    dxor.d("$(%s,1,abc)" % fn, "$?", False)
    dxor.d("$(%s,abc,1)" % fn, "$?", False)
dxor.d("$(xor,%s)" % ",".join(["1"] * 8), "0")
dxor.d("$(xor,%s)" % ",".join(["1"] * 9), "1")
dxor.d("$(xor,$(+,1,2),1)", "2")
dxor.d("$(XOR,6,3)", "5")
dxor.d('$(xor,"6","3")', "5")
dxor.d("$(xor, 6 , 3 )", "5")
dxor.d("$(and,  12,10  )", "8")
dxor.d("$(or, 12 ,10)", "14")
dxor.d("$(xor, , 3)", "$?", False)

for _ in range(18):
    v = round(rng.uniform(-1000, 1000), 3)
    dfix.d("$(fix,%s)" % repr(v), str(math.trunc(v)))
for v in ["0.5", "-0.5", "0.9", "-0.9", "2.7", "-2.7", "3", "-3", "123456789012.7", "-123456789012.7", "0", "7.0", "1.0000001", "-1.0000001"]:
    dfix.d("$(fix,%s)" % v, str(math.trunc(float(v))))
dfix.d('$(fix,"2.5")', "2")
dfix.d("$(fix,$(/,7,2))", "3")
dfix.d("$(FIX,9.9)", "9")
dfix.d("$(fix,abc)", "$?", False)
dfix.d("$(fix,)", "$?", False)
dfix.d("$(fix)", "$?", False)
dfix.d("$(fix,1,2)", "$?", False)
dfix.d("n=$(fix,4.8)!", "n=4!")
for v in ["999999999999999", "999999999999999.9", "-999999999999999", "-999999999999999.9", "100000000000000", "123456789012345"]:
    dfix.d("$(fix,%s)" % v, str(math.trunc(float(v))))
for v in [" 2.7", "2.7 ", "  -3.2  ", " 9 "]:
    dfix.d("$(fix,%s)" % v, str(math.trunc(float(v))))
dfix.d("$(fix, )", "$?", False)
dfix.d("$(fix,   )", "$?", False)

deval.d("$(eval,$(getvar,FORMULA))", "42")
deval.d("$(getvar,FORMULA)", "$(*,6,7)")
deval.d("$(eval,abc)", "abc")
deval.d("$(eval,$(+,1,2))", "3")
deval.d("$(eval,)", "")
deval.d("$(EVAL,$(getvar,FORMULA))", "42")
deval.d("a$(eval,$(getvar,FORMULA))b", "a42b")
deval.d('$(eval,"$(*,6,7)")', "42")
deval.d("$(eval)", "$?", False)
deval.d("$(eval,a,b)", "$?", False)
deval.d("$(eval,$(getvar,NOSUCH))", "$?", False)
deval.d("$(eval,$(getvar,WORD))", "ab,cd")
deval.d("$(getvar)", "$?", False)
deval.d("$(getvar,FORMULA,WORD)", "$?", False)
deval.d("$(getvar,NOSUCH)", "$?", False)
deval.d("$(getvar,WORD)", "ab,cd")
deval.h("$(getvar,FORMULA)", "$?", False)
deval.h("$(eval,abc)", "abc")

dmark = grp("diesel_marked")
dmark.m("$(strlen,a,b)", "$(strlen,??)", False)
dmark.m("$(strlen)", "$(strlen,??)", False)
dmark.m("$(STRLEN,a,b)", "$(STRLEN,??)", False)
dmark.m("x$(upper)y", "x$(upper,??)y", False)
dmark.m("$(strlen,$(upper,a),b)", "$(strlen,??)", False)
dmark.m("$(upper,$(strlen,a,b))", "$(STRLEN,??)", False)
dmark.m("$(nosuch,1)", "$(nosuch)??", False)
dmark.m("a$(nosuch)b", "a$(nosuch)??b", False)
dmark.m("$(,1)", "$?", False)
dmark.m("$(xor,$(+,1,1),abc)", "$(xor,??)", False)
dmark.m("$(strlen,abc)", "3")
dmark.m("$(fix,abc)", "$(fix,??)", False)

# ---------------------------------------------------------------- object model
BASE = ["(setq app (vlax-get-acad-object))", "(setq doc (vla-get-activedocument app))", "(setq ms (vla-get-modelspace doc))"]


def objgrp(name):
    g = grp(name)
    for e in BASE: g.x(e)
    return g


def rpt(lo=-50, hi=50):
    return [round(rng.uniform(lo, hi), 3) for _ in range(3)]


def ang(v):
    a = math.atan2(v[1], v[0])
    return a + TAU if a < 0 else a


# application / document / model space
ga1, ga2, ga3 = grp("app_basic"), grp("app_refused"), grp("app_doc")
ga1.x("(setq app (vlax-get-acad-object))")
ga1.t("(eq (type app) 'vla-object)")
ga1.s("(vla-get-name app)", "Dino 8")
ga1.s("(vlax-get-property app \"Name\")", "Dino 8")
ga1.s("(vlax-get-property app \"NAME\")", "Dino 8")
ga1.s("(vla-get-NAME app)", "Dino 8")
ga1.t("(eq (type (vla-get-activedocument app)) 'vla-object)")
ga1.t("(equal (vla-get-activedocument app) (vla-get-activedocument app))")
ga1.n("(equal app (vla-get-activedocument app))")
ga1.t("(equal app (vlax-get-acad-object))")
ga1.n("(equal app 5)")
ga1.n("(equal 5 app)")
ga1.n("(equal app nil)")
ga1.n("(equal app 0)")
ga1.n("(equal 0 app)")
ga1.n("(equal app 0.0)")
ga2.x("(setq app (vlax-get-acad-object))")
ga2.e("(vla-get-nosuchthing app)", "no property")
ga2.e("(vla-put-name app \"x\")", "Application object has no writable property")
ga2.e("(vla-put-activedocument app app)", "Application object has no writable property")
ga2.e("(vla-get-name 5)", "VLA-OBJECT")
ga2.e("(vla-get-name app app)", "too many arguments")
ga2.e("(vla-put-name app)", "too few arguments")
ga2.e("(vla-put-name app 1 2)", "too many arguments")
ga2.e("(vla-saveall app)", "Application object has no method")
ga2.e("(avla-get-name app)", "")
ga2.e("(xvla-item app 0)", "")
ga2.e("(vlax-get-acad-object 1)", "too many arguments")
ga2.s("(vla-get-name app)", "Dino 8")
ga3.x("(setq app (vlax-get-acad-object))")
ga3.x("(setq doc (vla-get-activedocument app))")
ga3.t("(eq (type doc) 'vla-object)")
ga3.t("(eq (type (vla-get-modelspace doc)) 'vla-object)")
ga3.s("(vla-get-name (vla-get-application doc))", "Dino 8")
ga3.t("(equal (vla-get-modelspace doc) (vla-get-modelspace doc))")
ga3.n("(equal (vla-get-modelspace doc) doc)")
ga3.t("(equal (vla-get-application doc) app)")
ga3.n("(equal (vla-get-application doc) doc)")
ga3.e("(vla-get-nosuchthing doc)", "no property")
ga3.e("(vla-put-modelspace doc doc)", "Document object has no writable property")
ga3.e("(vla-addline doc '(0 0 0) '(1 1 0))", "Document object has no method")
ga3.e("(vla-delete doc)", "Document object has no method")
ga3.i("(vla-get-count (vla-get-modelspace doc))", 0)

# model space
gm1, gm2, gm3, gm4 = objgrp("ms_count_item"), objgrp("ms_index_refused"), objgrp("ms_delete"), objgrp("ms_methods")
gm1.i("(vla-get-count ms)", 0)
gm1.s("(vla-get-name ms)", "*Model_Space")
made = []
for k in range(9):
    kind = k % 3
    if kind == 0:
        a, b = rpt(), rpt()
        gm1.x("(setq o%d (vla-addline ms %s %s))" % (k, pt(a), pt(b)))
        made.append(("len", math.dist(a, b)))
    elif kind == 1:
        c, r = rpt(), round(rng.uniform(0.5, 30), 3)
        gm1.x("(setq o%d (vla-addcircle ms %s %s))" % (k, pt(c), num(r)))
        made.append(("rad", r))
    else:
        c = rpt()
        gm1.x("(setq o%d (vla-addpoint ms %s))" % (k, pt(c)))
        made.append(("pt", c))
    gm1.i("(vla-get-count ms)", k + 1)
for k, (kind, v) in enumerate(made):
    if kind == "len": gm1.r("(vla-get-length (vla-item ms %d))" % k, v)
    elif kind == "rad": gm1.r("(vla-get-radius (vla-item ms %d))" % k, v)
    else: gm1.L("(vla-get-coordinates (vla-item ms %d))" % k, v)
gm1.t("(equal (vla-item ms 0) o0)")
gm1.n("(equal (vla-item ms 1) o0)")
gm1.t("(equal (vla-item ms 8) o8)")
gm1.i("(vla-get-count ms)", 9)
gm1.t("(equal (vlax-invoke-method ms \"Item\" 2) o2)")
gm1.t("(equal (vlax-get-property ms \"Count\") 9)")
gm2.x("(vla-addpoint ms '(1 2 3))")
gm2.x("(vla-addpoint ms '(4 5 6))")
for bad in ["-1", "2", "3", "100", "1.0", '"0"', "nil", "'(0)"]:
    gm2.e("(vla-item ms %s)" % bad, "invalid index")
gm2.e("(vla-item ms)", "wrong number of arguments")
gm2.e("(vla-item ms 0 1)", "wrong number of arguments")
gm2.e("(vla-put-count ms 5)", "ModelSpace object has no writable property")
gm2.e("(vla-put-name ms \"x\")", "ModelSpace object has no writable property")
gm2.e("(vla-get-nosuchthing ms)", "no property")
gm2.i("(vla-get-count ms)", 2)
gm2.L("(vla-get-coordinates (vla-item ms 1))", [4, 5, 6])
gm3.x("(setq a (vla-addcircle ms '(0 0 0) 1.0))")
gm3.x("(setq b (vla-addcircle ms '(0 0 0) 2.0))")
gm3.x("(setq c (vla-addcircle ms '(0 0 0) 3.0))")
gm3.i("(vla-get-count ms)", 3)
gm3.x("(vla-delete b)")
gm3.i("(vla-get-count ms)", 2)
gm3.r("(vla-get-radius (vla-item ms 0))", 1.0)
gm3.r("(vla-get-radius (vla-item ms 1))", 3.0)
gm3.e("(vla-item ms 2)", "invalid index")
gm3.x("(vla-erase a)")
gm3.i("(vla-get-count ms)", 1)
gm3.r("(vla-get-radius (vla-item ms 0))", 3.0)
gm3.x("(vla-delete c)")
gm3.i("(vla-get-count ms)", 0)
gm3.e("(vla-item ms 0)", "invalid index")
gm4.x("(setq p (vla-addpoint ms '(1 2 3)))")
gm4.e("(vla-frobnicate ms)", "ModelSpace object has no method")
gm4.e("(vla-delete ms)", "ModelSpace object has no method")
gm4.e("(vla-addline ms '(0 0 0))", "wrong number of arguments")
gm4.e("(vla-addline ms '(0 0 0) '(1 1 1) '(2 2 2))", "wrong number of arguments")
gm4.e("(vla-addcircle ms '(0 0 0))", "wrong number of arguments")
gm4.e("(vla-addarc ms '(0 0 0) 1.0 0.0)", "wrong number of arguments")
gm4.e("(vla-addpoint ms)", "wrong number of arguments")
gm4.e("(vla-addellipse ms '(0 0 0) '(1 0 0))", "wrong number of arguments")
gm4.e("(vla-addlightweightpolyline ms)", "wrong number of arguments")
gm4.i("(vla-get-count ms)", 1)
gm4.x("(vla-addline ms '(0 0 0) '(1 1 1))")
gm4.x("(vla-addcircle ms '(0 0 0) 1)")
gm4.x("(vla-addarc ms '(0 0 0) 1.0 0.0 1.0)")
gm4.x("(vla-addellipse ms '(0 0 0) '(2 0 0) 0.5)")
gm4.x("(vla-addlightweightpolyline ms '(0 0 1 0 1 1))")
gm4.i("(vla-get-count ms)", 6)
gm4.t("(eq (type (vlax-invoke-method ms \"AddPoint\" '(1 1 1))) 'vla-object)")
gm4.i("(vla-get-count ms)", 7)

gm5 = objgrp("ms_nohost")
gm5.i("(vla-get-count ms)", 0)
gm5.e("(vla-item ms 0)", "invalid index")
gm5.e("(vla-addline ms '(0 0 0) '(1 1 1))", "not available")
gm5.e("(vla-addpoint ms '(0 0 0))", "not available")
gm5.i("(vla-get-count ms)", 0)

# line
gl1, gl2, gl3 = objgrp("line_geometry"), objgrp("line_put"), objgrp("line_refused")
lines = [([0, 0, 0], [3, 4, 0]), ([1, 1, 1], [1, 1, 1]), ([0, 0, 0], [-5, 0, 0]), ([0, 0, 0], [0, -2, 0]), ([2, 2, 0], [-1, 3, 0]), ([0, 0, 0], [-3, -4, 0]),
         ([0, 0, 0], [5, 0, 0]), ([0, 0, 0], [0, 5, 0]), ([1, 2, 3], [4, 6, 15])]
for _ in range(10): lines.append((rpt(), rpt()))
for k, (a, b) in enumerate(lines):
    gl1.x("(setq o (vla-addline ms %s %s))" % (pt(a), pt(b)))
    d = [b[i] - a[i] for i in range(3)]
    gl1.L("(vla-get-startpoint o)", a)
    gl1.L("(vla-get-endpoint o)", b)
    gl1.r("(vla-get-length o)", math.sqrt(sum(v * v for v in d)))
    gl1.r("(vla-get-angle o)", ang(d))
    gl1.L("(vla-get-delta o)", d)
for _ in range(5):
    a, b, c = rpt(), rpt(), rpt()
    gl2.x("(setq o (vla-addline ms %s %s))" % (pt(a), pt(b)))
    gl2.x("(vla-put-startpoint o %s)" % pt(c))
    gl2.L("(vla-get-startpoint o)", c)
    gl2.L("(vla-get-endpoint o)", b)
    d = [b[i] - c[i] for i in range(3)]
    gl2.r("(vla-get-length o)", math.sqrt(sum(v * v for v in d)))
    gl2.r("(vla-get-angle o)", ang(d))
    gl2.x("(vla-put-endpoint o %s)" % pt(a))
    gl2.L("(vla-get-endpoint o)", a)
    d = [a[i] - c[i] for i in range(3)]
    gl2.L("(vla-get-delta o)", d)
    gl2.r("(vla-get-length o)", math.sqrt(sum(v * v for v in d)))
gl2.x("(vla-put-startpoint o '(7 8))")
gl2.L("(vla-get-startpoint o)", [7, 8, 0])
gl3.x("(setq o (vla-addline ms '(0 0 0) '(3 4 0)))")
for prop in ("length", "angle", "delta"):
    gl3.e("(vla-put-%s o 1.0)" % prop, "read-only")
for bad in ["5", "'(1)", "'(1 2 3 4)", "'(1 \"a\")", "\"x\"", "nil"]:
    gl3.e("(vla-put-startpoint o %s)" % bad, "bad point in Put")
    gl3.e("(vla-put-endpoint o %s)" % bad, "bad point in Put")
gl3.e("(vla-addline ms '(0 0 0) 5)", "bad point in AddLine")
gl3.e("(vla-addline ms '(0 0 0 0) '(1 1 1))", "bad point in AddLine")
gl3.e("(vla-addline ms '(1 \"a\") '(1 1 1))", "coordinates must be numbers")
gl3.e("(vla-addline ms '(1) '(1 1 1))", "list of two or three numbers")
gl3.e("(vla-put-coordinates o '(1 1 1))", "no property")
gl3.e("(vla-put-center o '(1 1 1))", "no property")
gl3.e("(vla-get-radius o)", "no property")
gl3.e("(vla-get-center o)", "no property")
gl3.e("(vla-put-radius o 1.0)", "no property")
gl3.e("(vla-frobnicate o)", "no method")
gl3.L("(vla-get-startpoint o)", [0, 0, 0])
gl3.L("(vla-get-endpoint o)", [3, 4, 0])
gl3.i("(vla-get-count ms)", 1)

# circle
gc1, gc2, gc3 = objgrp("circle_geometry"), objgrp("circle_put"), objgrp("circle_refused")
for _ in range(14):
    c, r = rpt(), round(rng.uniform(0.25, 40), 3)
    gc1.x("(setq o (vla-addcircle ms %s %s))" % (pt(c), num(r)))
    gc1.L("(vla-get-center o)", c)
    gc1.r("(vla-get-radius o)", r)
    gc1.r("(vla-get-diameter o)", 2 * r)
    gc1.r("(vla-get-circumference o)", TAU * r)
    gc1.r("(vla-get-area o)", math.pi * r * r)
gc1.x("(setq o (vla-addcircle ms '(0 0 0) 3))")
gc1.r("(vla-get-radius o)", 3.0)
gc1.r("(vla-get-area o)", 9 * math.pi)
for _ in range(6):
    c, r, r2, d3, c2 = rpt(), round(rng.uniform(1, 9), 3), round(rng.uniform(1, 9), 3), round(rng.uniform(1, 9), 3), rpt()
    gc2.x("(setq o (vla-addcircle ms %s %s))" % (pt(c), num(r)))
    gc2.x("(vla-put-radius o %s)" % num(r2))
    gc2.r("(vla-get-radius o)", r2)
    gc2.r("(vla-get-diameter o)", 2 * r2)
    gc2.r("(vla-get-area o)", math.pi * r2 * r2)
    gc2.r("(vla-get-circumference o)", TAU * r2)
    gc2.x("(vla-put-diameter o %s)" % num(d3))
    gc2.r("(vla-get-radius o)", d3 / 2)
    gc2.r("(vla-get-area o)", math.pi * d3 * d3 / 4)
    gc2.x("(vla-put-center o %s)" % pt(c2))
    gc2.L("(vla-get-center o)", c2)
    gc2.r("(vla-get-radius o)", d3 / 2)
gc2.x("(vla-put-radius o 4)")
gc2.r("(vla-get-radius o)", 4.0)
gc3.x("(setq o (vla-addcircle ms '(1 2 3) 2.5))")
for prop in ("area", "circumference"):
    gc3.e("(vla-put-%s o 1.0)" % prop, "read-only")
for bad, shown in [('"5"', '"5"'), ("nil", "nil"), ("'(1)", "(1)")]:
    gc3.e("(vla-put-radius o %s)" % bad, "numberp: %s for Radius" % shown)
    gc3.e("(vla-put-diameter o %s)" % bad, "numberp: %s for Diameter" % shown)
    gc3.e("(vla-addcircle ms '(0 0 0) %s)" % bad, "numberp: %s in AddCircle" % shown)
for bad in ["5", "'(1)", "'(1 2 3 4)", "'(1 \"a\")"]:
    gc3.e("(vla-put-center o %s)" % bad, "bad point in Put")
gc3.e("(vla-addcircle ms 5 1.0)", "bad point in AddCircle")
gc3.e("(vla-put-startpoint o '(1 1 1))", "no property")
gc3.e("(vla-put-coordinates o '(1 1 1))", "no property")
gc3.e("(vla-put-normal o '(0 0 1))", "read-only")
gc3.x("(entmake '((0 . \"CIRCLE\") (10 1 2 3) (40 . 2.0) (210 0 0 1)))")
gc3.x("(setq nc (vlax-ename->vla-object (entlast)))")
gc3.L("(vla-get-normal nc)", [0, 0, 1])
gc3.x("(vla-move nc '(0 0 0) '(5 5 5))")
gc3.L("(vla-get-normal nc)", [0, 0, 1])
gc3.L("(vla-get-center nc)", [6, 7, 8])
gc3.x("(vla-rotate nc '(0 0 0) 0.5)")
gc3.L("(vla-get-normal nc)", [0, 0, 1])
gc3.x("(vla-scaleentity nc '(0 0 0) 3.0)")
gc3.L("(vla-get-normal nc)", [0, 0, 1])
gc3.r("(vla-get-radius nc)", 6.0)
gc3.e("(vla-get-startangle o)", "no property")
gc3.e("(vla-get-length o)", "no property")
gc3.e("(vla-put-startangle o 1.0)", "no property")
gc3.r("(vla-get-radius o)", 2.5)
gc3.L("(vla-get-center o)", [1, 2, 3])
gc3.i("(vla-get-count ms)", 2)

# arc
ar1, ar2, ar3 = objgrp("arc_geometry"), objgrp("arc_put"), objgrp("arc_refused")
for _ in range(14):
    c, r = rpt(), round(rng.uniform(0.5, 30), 3)
    a0 = round(rng.uniform(0, 3), 3)
    a1 = round(a0 + rng.uniform(0.2, 3.0), 3)
    ar1.x("(setq o (vla-addarc ms %s %s %s %s))" % (pt(c), num(r), num(a0), num(a1)))
    ar1.L("(vla-get-center o)", c)
    ar1.r("(vla-get-radius o)", r)
    ar1.r("(vla-get-diameter o)", 2 * r)
    ar1.r("(vla-get-startangle o)", a0)
    ar1.r("(vla-get-endangle o)", a1)
    ar1.r("(vla-get-totalangle o)", a1 - a0)
    ar1.r("(vla-get-arclength o)", r * (a1 - a0))
    ar1.r("(vla-get-area o)", r * r * (a1 - a0) / 2)
    ar1.L("(vla-get-startpoint o)", [c[0] + r * math.cos(a0), c[1] + r * math.sin(a0), c[2]])
    ar1.L("(vla-get-endpoint o)", [c[0] + r * math.cos(a1), c[1] + r * math.sin(a1), c[2]])
for _ in range(6):
    c, r, r2 = rpt(), round(rng.uniform(1, 9), 3), round(rng.uniform(1, 9), 3)
    a0 = round(rng.uniform(0, 2), 3)
    a1 = round(a0 + rng.uniform(0.5, 2.5), 3)
    b0 = round(rng.uniform(0, 2), 3)
    b1 = round(b0 + rng.uniform(0.5, 2.5), 3)
    c2 = rpt()
    ar2.x("(setq o (vla-addarc ms %s %s %s %s))" % (pt(c), num(r), num(a0), num(a1)))
    ar2.x("(vla-put-startangle o %s)" % num(b0))
    ar2.r("(vla-get-startangle o)", b0)
    ar2.r("(vla-get-endangle o)", a1)
    ar2.r("(vla-get-totalangle o)", a1 - b0 if a1 > b0 else a1 - b0)
    ar2.x("(vla-put-endangle o %s)" % num(b1))
    ar2.r("(vla-get-endangle o)", b1)
    ar2.r("(vla-get-totalangle o)", b1 - b0)
    ar2.x("(vla-put-radius o %s)" % num(r2))
    ar2.r("(vla-get-arclength o)", r2 * (b1 - b0))
    ar2.L("(vla-get-startpoint o)", [c[0] + r2 * math.cos(b0), c[1] + r2 * math.sin(b0), c[2]])
    ar2.x("(vla-put-center o %s)" % pt(c2))
    ar2.L("(vla-get-endpoint o)", [c2[0] + r2 * math.cos(b1), c2[1] + r2 * math.sin(b1), c2[2]])
    ar2.x("(vla-put-diameter o %s)" % num(2 * r))
    ar2.r("(vla-get-radius o)", r)
ar3.x("(setq o (vla-addarc ms '(0 0 0) 2.0 0.5 1.5))")
for prop in ("startpoint", "endpoint"):
    ar3.e("(vla-put-%s o '(1 1 1))" % prop, "read-only")
for prop in ("arclength", "totalangle", "area"):
    ar3.e("(vla-put-%s o 1.0)" % prop, "read-only")
for bad, shown in [('"5"', '"5"'), ("nil", "nil"), ("'(1)", "(1)")]:
    ar3.e("(vla-put-startangle o %s)" % bad, "numberp: %s for angle" % shown)
    ar3.e("(vla-put-endangle o %s)" % bad, "numberp: %s for angle" % shown)
    ar3.e("(vla-addarc ms '(0 0 0) 1.0 %s 1.0)" % bad, "numberp: %s in AddArc" % shown)
    ar3.e("(vla-addarc ms '(0 0 0) 1.0 0.5 %s)" % bad, "numberp: %s in AddArc" % shown)
    ar3.e("(vla-addarc ms '(0 0 0) %s 0.5 1.0)" % bad, "numberp: %s in AddArc" % shown)
ar3.e("(vla-addarc ms 5 1.0 0.0 1.0)", "bad point in AddArc")
ar3.e("(vla-get-circumference o)", "no property")
ar3.e("(vla-get-length o)", "no property")
ar3.r("(vla-get-startangle o)", 0.5)
ar3.r("(vla-get-endangle o)", 1.5)
ar3.i("(vla-get-count ms)", 1)

# point
pp1, pp2 = objgrp("point_geometry"), objgrp("point_refused")
for _ in range(10):
    c, c2 = rpt(), rpt()
    pp1.x("(setq o (vla-addpoint ms %s))" % pt(c))
    pp1.L("(vla-get-coordinates o)", c)
    pp1.x("(vla-put-coordinates o %s)" % pt(c2))
    pp1.L("(vla-get-coordinates o)", c2)
pp1.x("(setq o (vla-addpoint ms '(1 2)))")
pp1.L("(vla-get-coordinates o)", [1, 2, 0])
pp1.x("(vla-put-coordinates o '(5 6))")
pp1.L("(vla-get-coordinates o)", [5, 6, 0])
pp2.x("(setq o (vla-addpoint ms '(1 2 3)))")
for bad in ["5", "'(1)", "'(1 2 3 4)", "'(1 \"a\")", "nil", "\"x\""]:
    pp2.e("(vla-put-coordinates o %s)" % bad, "bad point in Put")
    pp2.e("(vla-addpoint ms %s)" % bad, "bad point in AddPoint")
pp2.e("(vla-get-radius o)", "no property")
pp2.e("(vla-get-length o)", "no property")
pp2.e("(vla-get-startpoint o)", "no property")
pp2.e("(vla-put-center o '(1 1 1))", "no property")
pp2.e("(vla-put-startpoint o '(1 1 1))", "no property")
pp2.e("(vla-put-endpoint o '(1 1 1))", "no property")
pp2.L("(vla-get-coordinates o)", [1, 2, 3])
pp2.i("(vla-get-count ms)", 1)

# lightweight polyline
def shoelace(v):
    s = 0.0
    for k in range(len(v)):
        a, b = v[k], v[(k + 1) % len(v)]
        s += a[0] * b[1] - b[0] * a[1]
    return abs(s) / 2


def plen(v, closed):
    s = sum(math.dist(v[k], v[k + 1]) for k in range(len(v) - 1))
    if closed: s += math.dist(v[0], v[-1])
    return s


def flat(v):
    return [c for p in v for c in p]


def lw(vs):
    return "'(" + " ".join(num(c) for c in flat(vs)) + ")"


polys = [[(0, 0), (4, 0), (4, 3)], [(0, 0), (4, 0), (4, 3), (0, 3)], [(0, 0), (4, 0), (4, 1), (1, 1), (1, 4), (0, 4)], [(0, 0), (1, 0), (2, 0)], [(-3, -2), (5, -2), (5, 6), (-3, 6), (1, 2)]]
for n in (5, 6, 8):
    rr = round(rng.uniform(2, 9), 3)
    polys.append([(round(rr * math.cos(TAU * k / n), 4), round(rr * math.sin(TAU * k / n), 4)) for k in range(n)])
for _ in range(4):
    polys.append([(round(rng.uniform(-20, 20), 3), round(rng.uniform(-20, 20), 3)) for _ in range(rng.randrange(3, 8))])
pl1, pl2, pl3 = objgrp("lwpoly_geometry"), objgrp("lwpoly_closed_put"), objgrp("lwpoly_refused")
for v in polys:
    pl1.x("(setq o (vla-addlightweightpolyline ms %s))" % lw(v))
    pl1.L("(vla-get-coordinates o)", flat(v))
    pl1.i("(cdr (assoc 90 (entget (vlax-vla-object->ename o))))", len(v))
    pl1.r("(nth 3 (assoc 10 (entget (vlax-vla-object->ename o))))", 0.0)
    pl1.n("(vla-get-closed o)")
    pl1.r("(vla-get-length o)", plen(v, False))
    pl1.r("(vla-get-area o)", shoelace(v))
    pl1.x("(vla-put-closed o T)")
    pl1.t("(vla-get-closed o)")
    pl1.r("(vla-get-length o)", plen(v, True))
    pl1.r("(vla-get-area o)", shoelace(v))
    pl1.x("(vla-put-closed o nil)")
    pl1.n("(vla-get-closed o)")
    pl1.r("(vla-get-length o)", plen(v, False))
for _ in range(4):
    v, w = rng.choice(polys), rng.choice(polys)
    pl2.x("(setq o (vla-addlightweightpolyline ms %s))" % lw(v))
    pl2.x("(vla-put-coordinates o %s)" % lw(w))
    pl2.L("(vla-get-coordinates o)", flat(w))
    pl2.r("(vla-get-length o)", plen(w, False))
    pl2.r("(vla-get-area o)", shoelace(w))
    pl2.x("(vla-put-closed o T)")
    pl2.x("(vla-put-coordinates o %s)" % lw(v))
    pl2.t("(vla-get-closed o)")
    pl2.r("(vla-get-length o)", plen(v, True))
pl2.x("(entmake '((0 . \"LWPOLYLINE\") (90 . 3) (10 0 0 5) (10 1 0 5) (10 1 1 5)))")
pl2.x("(setq z (vlax-ename->vla-object (entlast)))")
pl2.x("(vla-put-coordinates z '(0 0 2 0 2 2 0 2 1 1))")
pl2.i("(cdr (assoc 90 (entget (vlax-vla-object->ename z))))", 5)
pl2.r("(nth 3 (assoc 10 (entget (vlax-vla-object->ename z))))", 5.0)
pl2.L("(vla-get-coordinates z)", [0, 0, 2, 0, 2, 2, 0, 2, 1, 1])
pl2.x("(vla-put-coordinates z '(0 0 1 0 1 1))")
pl2.i("(cdr (assoc 90 (entget (vlax-vla-object->ename z))))", 3)
pl3.x("(setq o (vla-addlightweightpolyline ms '(0 0 4 0 4 3)))")
pl3.e("(vla-put-startpoint o '(1 1 1))", "no property")
for bad in ["'(0 0 1 1)", "'(0 0)", "'()", "'(0 0 1 0 1 1 5)", "'(0 0 1 0 \"a\" 1)", "'(0 0 1 0 1 \"b\")", "5", "\"x\"", "'(0 0 1 0 (1) 1)"]:
    pl3.e("(vla-addlightweightpolyline ms %s)" % bad, "")
    pl3.e("(vla-put-coordinates o %s)" % bad, "")
pl3.e("(vla-addlightweightpolyline ms '(0 0 1 1))", "at least three vertices")
pl3.e("(vla-put-coordinates o '(0 0 1 0 1 1 5))", "flat list")
pl3.e("(vla-put-length o 1.0)", "read-only")
pl3.e("(vla-put-area o 1.0)", "read-only")
pl3.e("(vla-get-radius o)", "no property")
pl3.e("(vla-put-radius o 1.0)", "no property")
pl3.e("(vla-get-startpoint o)", "no property")
pl3.L("(vla-get-coordinates o)", [0, 0, 4, 0, 4, 3])
pl3.i("(vla-get-count ms)", 1)

# ellipse
el1, el2 = objgrp("ellipse_geometry"), objgrp("ellipse_refused")
for _ in range(10):
    c = rpt()
    m = [round(rng.uniform(-9, 9), 3), round(rng.uniform(-9, 9), 3), round(rng.uniform(-3, 3), 3)]
    if all(abs(v) < 0.5 for v in m): m[0] = 5.0
    ratio = round(rng.uniform(0.05, 1.0), 3)
    a = math.sqrt(sum(v * v for v in m))
    el1.x("(setq o (vla-addellipse ms %s %s %s))" % (pt(c), pt(m), num(ratio)))
    el1.L("(vla-get-center o)", c)
    el1.L("(vla-get-majoraxis o)", m)
    el1.r("(vla-get-majorradius o)", a)
    el1.r("(vla-get-minorradius o)", a * ratio)
    el1.r("(vla-get-radiusratio o)", ratio)
    el1.r("(vla-get-area o)", math.pi * a * a * ratio)
    el1.r("(vla-get-startangle o)", 0.0)
    el1.r("(vla-get-endangle o)", TAU)
el1.x("(entmake '((0 . \"ELLIPSE\") (10 1 2 0) (11 4 0 0) (40 . 0.5) (41 . 0.25) (42 . 1.5)))")
el1.x("(setq o (vlax-ename->vla-object (entlast)))")
el1.r("(vla-get-startangle o)", 0.25)
el1.r("(vla-get-endangle o)", 1.5)
el1.r("(vla-get-majorradius o)", 4.0)
el1.r("(vla-get-minorradius o)", 2.0)
el1.x("(setq o (vla-addellipse ms '(0 0 0) '(3 4 0) 0.5))")
el1.r("(vla-get-majorradius o)", 5.0)
el1.r("(vla-get-minorradius o)", 2.5)
el2.x("(setq o (vla-addellipse ms '(0 0 0) '(3 4 0) 0.5))")
el2.x("(vla-put-layer o \"AXIS\")")
el2.s("(vla-get-layer o)", "AXIS")
el2.x("(vla-put-color o 3)")
el2.i("(vla-get-color o)", 3)
for prop, val in (("center", "'(1 1 1)"), ("radiusratio", "0.2"), ("majoraxis", "'(1 0 0)"), ("startangle", "0.1"), ("endangle", "1.0")):
    el2.e("(vla-put-%s o %s)" % (prop, val), "cannot be changed")
for prop in ("majorradius", "minorradius"):
    el2.e("(vla-put-%s o 1.0)" % prop, "cannot be changed")
el2.e("(vla-put-area o 1.0)", "read-only")
el2.e("(vla-get-radius o)", "no property")
el2.e("(vla-get-length o)", "no property")
el2.e("(vla-addellipse ms 5 '(1 0 0) 0.5)", "bad point in AddEllipse")
el2.e("(vla-addellipse ms '(0 0 0) 5 0.5)", "bad point in AddEllipse")
el2.e("(vla-addellipse ms '(0 0 0) '(1 0 0) \"x\")", "numberp: \"x\" in AddEllipse")
el2.r("(vla-get-majorradius o)", 5.0)
el2.L("(vla-get-center o)", [0, 0, 0])

# spline (made with entmake)
sp1, sp2 = objgrp("spline_properties"), objgrp("spline_refused")
for deg, cps in ((3, [(0, 0, 0), (1, 2, 0), (3, 1, 0), (4, 4, 0)]), (2, [(0, 0, 0), (2, 3, 1), (5, 0, 2)]), (3, [(1, 1, 1), (2, 2, 2), (3, 1, 3), (4, 2, 4), (5, 1, 5)])):
    ent = "(entmake '((0 . \"SPLINE\") (71 . %d) %s))" % (deg, " ".join("(10 %s)" % " ".join(str(c) for c in p) for p in cps))
    sp1.x(ent)
    sp1.x("(setq o (vlax-ename->vla-object (entlast)))")
    sp1.i("(vla-get-degree o)", deg)
    sp1.i("(vla-get-numberofcontrolpoints o)", len(cps))
    sp1.L("(vla-get-controlpoints o)", [c for p in cps for c in p])
sp2.x("(entmake '((0 . \"SPLINE\") (71 . 3) (10 0 0 0) (10 1 2 0) (10 3 1 0) (10 4 4 0)))")
sp2.x("(setq o (vlax-ename->vla-object (entlast)))")
sp2.x("(vla-put-layer o \"CURVES\")")
sp2.s("(vla-get-layer o)", "CURVES")
for prop, val in (("degree", "2"), ("controlpoints", "'(0 0 0 1 1 1)"), ("numberofcontrolpoints", "2")):
    sp2.e("(vla-put-%s o %s)" % (prop, val), "cannot be changed")
sp2.e("(vla-get-radius o)", "no property")
sp2.e("(vla-get-length o)", "no property")
sp2.i("(vla-get-degree o)", 3)
sp2.i("(vla-get-numberofcontrolpoints o)", 4)

# object base (ids, handles, erase)
ob1, ob2 = objgrp("object_identity"), objgrp("object_erased")
kinds = ["(vla-addline ms '(0 0 0) '(1 1 1))", "(vla-addcircle ms '(0 0 0) 2.0)", "(vla-addpoint ms '(3 3 3))", "(vla-addarc ms '(0 0 0) 1.0 0.0 1.0)",
         "(vla-addellipse ms '(0 0 0) '(2 0 0) 0.5)", "(vla-addlightweightpolyline ms '(0 0 1 0 1 1))"]
for k, mk in enumerate(kinds):
    ob1.x("(setq o%d %s)" % (k, mk))
    ob1.i("(vla-get-objectid o%d)" % k, 100 + k)
    ob1.s("(vla-get-handle o%d)" % k, format(100 + k, "X"))
    ob1.t("(= (vla-get-objectid o%d) (vlax-vla-object->ename o%d))" % (k, k))
    ob1.t("(equal (vlax-ename->vla-object (vlax-vla-object->ename o%d)) o%d)" % (k, k))
    ob1.t("(eq (type o%d) 'vla-object)" % k)
for k in range(1, len(kinds)):
    ob1.n("(equal o%d o%d)" % (k, k - 1))
    ob1.t("(/= (vla-get-objectid o%d) (vla-get-objectid o%d))" % (k, k - 1))
    ob1.n("(equal (vla-get-handle o%d) (vla-get-handle o%d))" % (k, k - 1))
ob1.e("(vla-put-objectid o0 5)", "read-only")
ob1.e("(vla-put-handle o0 \"1F\")", "read-only")
ob1.e("(vla-put-objectname o0 \"x\")", "read-only")
ob1.e("(vlax-vla-object->ename ms)", "bad argument type")
ob1.e("(vlax-vla-object->ename 5)", "bad argument type")
ob1.e("(vlax-ename->vla-object 0)", "bad argument type")
ob1.e("(vlax-ename->vla-object -3)", "bad argument type")
ob1.e("(vlax-ename->vla-object 1)", "does not exist")
ob1.e("(vlax-ename->vla-object 4000)", "does not exist")
ob1.e("(vlax-ename->vla-object)", "too few arguments")
ob1.e("(vlax-ename->vla-object 100 101)", "too many arguments")
ob1.e("(vlax-vla-object->ename)", "too few arguments")
ob1.e("(vlax-vla-object->ename o0 o1)", "too many arguments")
ob1.e("(vlax-get-property o0)", "too few arguments")
ob1.e("(vlax-get-property o0 \"Layer\" 1)", "too many arguments")
ob1.e("(vlax-get-property ms 5)", "bad argument type")
ob1.e("(vlax-get-property 5 \"Layer\")", "VLA-OBJECT")
ob1.e("(vlax-put-property o0 \"Layer\")", "too few arguments")
ob1.e("(vlax-put-property o0 \"Layer\" \"A\" 1)", "too many arguments")
ob1.e("(vlax-put-property 5 \"Layer\" \"A\")", "VLA-OBJECT")
ob1.e("(vlax-invoke-method o0)", "too few arguments")
ob1.e("(vlax-invoke-method)", "too few arguments")
ob1.e("(vlax-invoke-method 5 \"Update\")", "VLA-OBJECT")
ob1.n("(vlax-invoke-method o0 \"Update\")")
ob1.n("(vlax-invoke o0 \"Update\")")
ob2.x("(setq a (vla-addcircle ms '(0 0 0) 1.0))")
ob2.x("(setq b (vla-addline ms '(0 0 0) '(1 0 0)))")
ob2.r("(vla-get-radius a)", 1.0)
ob2.x("(setq ea (vlax-vla-object->ename a))")
ob2.x("(vla-delete a)")
ob2.e("(vlax-ename->vla-object ea)", "does not exist")
ob2.i("(vla-get-count ms)", 1)
for pe in ("(vla-get-radius a)", "(vla-get-layer a)", "(vla-get-color a)", "(vla-get-handle a)", "(vla-put-layer a \"X\")", "(vla-put-radius a 2.0)", "(vla-delete a)",
           "(vla-erase a)", "(vla-copy a)", "(vla-move a '(0 0 0) '(1 1 1))"):
    ob2.e(pe, "erased")
ob2.x("(vla-erase b)")
ob2.i("(vla-get-count ms)", 0)
ob2.e("(vla-get-length b)", "erased")
ob2.e("(vla-erase b)", "erased")

# entity base: layer, colour, copy, move, rotate, scale
en1, en2, en3, en4 = objgrp("entity_layer_color"), objgrp("entity_copy"), objgrp("entity_transform"), objgrp("entity_refused")
for k, mk in enumerate(kinds):
    en1.x("(setq o %s)" % mk)
    en1.i("(vla-get-color o)", 256)
    en1.x("(vla-put-layer o \"WALL%d\")" % k)
    en1.s("(vla-get-layer o)", "WALL%d" % k)
    en1.x("(vla-put-layer o \"\")")
    en1.s("(vla-get-layer o)", "")
    for c in (0, 1, 7, 255, 256, 3):
        en1.x("(vla-put-color o %d)" % c)
        en1.i("(vla-get-color o)", c)
    en1.s("(vlax-get-property o \"Layer\")", "")
    en1.x("(vlax-put-property o \"Layer\" \"VIA\")")
    en1.s("(vla-get-layer o)", "VIA")
    for bad in ["5", "nil", "2.5", "'(1)", "'a"]:
        en1.e("(vla-put-layer o %s)" % bad, "bad argument type")
    for bad in ['"3"', "nil", "2.5", "'(1)", "'a"]:
        en1.e("(vla-put-color o %s)" % bad, "bad argument type")
    en1.s("(vla-get-layer o)", "VIA")
    en1.i("(vla-get-color o)", 3)
en2.x("(setq o (vla-addline ms '(1 2 3) '(4 6 3)))")
en2.x("(vla-put-layer o \"A\")")
en2.x("(vla-put-color o 5)")
en2.x("(setq c (vla-copy o))")
en2.i("(vla-get-count ms)", 2)
en2.t("(/= (vla-get-objectid c) (vla-get-objectid o))")
en2.n("(equal c o)")
en2.s("(vla-get-layer c)", "A")
en2.i("(vla-get-color c)", 5)
en2.L("(vla-get-startpoint c)", [1, 2, 3])
en2.L("(vla-get-endpoint c)", [4, 6, 3])
en2.r("(vla-get-length c)", 5.0)
en2.n("(equal (vla-get-handle c) (vla-get-handle o))")
en2.x("(vla-move c '(0 0 0) '(10 0 0))")
en2.L("(vla-get-startpoint c)", [11, 2, 3])
en2.L("(vla-get-startpoint o)", [1, 2, 3])
en2.x("(setq d (vla-copy c))")
en2.i("(vla-get-count ms)", 3)
en2.L("(vla-get-startpoint d)", [11, 2, 3])
en2.e("(vla-copy o 1)", "wrong number of arguments")
en2.i("(vla-get-count ms)", 3)
en2.x("(setq e (vla-copy (vla-addcircle ms '(1 1 1) 2.5)))")
en2.r("(vla-get-radius e)", 2.5)
en2.u("(vla-update o)", 1)
en2.u("(vlax-invoke-method o \"Update\")", 2)
en2.u("(vla-update c)", 3)
# transforms with closed forms
def rot(p, b, a):
    x, y = p[0] - b[0], p[1] - b[1]
    return [b[0] + math.cos(a) * x - math.sin(a) * y, b[1] + math.sin(a) * x + math.cos(a) * y, p[2]]


def sc(p, b, f):
    return [b[0] + f * (p[0] - b[0]), b[1] + f * (p[1] - b[1]), b[2] + f * (p[2] - b[2])]


for _ in range(5):
    a, b = rpt(), rpt()
    f, t, base = rpt(), rpt(), rpt()
    s0 = round(rng.uniform(0, 2), 3)
    e0 = round(s0 + rng.uniform(0.5, 2.0), 3)
    # the turn keeps both arc angles inside [0, 2 pi) so the table does not depend on how angles outside that range are normalised
    angle = round(rng.uniform(max(-3.0, 0.01 - s0), min(3.0, TAU - e0 - 0.01)), 3)
    assert 0.0 <= s0 + angle and e0 + angle < TAU
    fac = round(rng.uniform(0.25, 4), 3)
    en3.x("(setq o (vla-addline ms %s %s))" % (pt(a), pt(b)))
    en3.x("(vla-move o %s %s)" % (pt(f), pt(t)))
    d = [t[i] - f[i] for i in range(3)]
    a1, b1 = [a[i] + d[i] for i in range(3)], [b[i] + d[i] for i in range(3)]
    en3.L("(vla-get-startpoint o)", a1)
    en3.L("(vla-get-endpoint o)", b1)
    en3.x("(vla-rotate o %s %s)" % (pt(base), num(angle)))
    a2, b2 = rot(a1, base, angle), rot(b1, base, angle)
    en3.L("(vla-get-startpoint o)", a2)
    en3.L("(vla-get-endpoint o)", b2)
    en3.r("(vla-get-length o)", math.dist(a, b))
    en3.x("(vla-scaleentity o %s %s)" % (pt(base), num(fac)))
    a3, b3 = sc(a2, base, fac), sc(b2, base, fac)
    en3.L("(vla-get-startpoint o)", a3)
    en3.L("(vla-get-endpoint o)", b3)
    en3.r("(vla-get-length o)", math.dist(a, b) * fac)
    c, r = rpt(), round(rng.uniform(1, 9), 3)
    en3.x("(setq q (vla-addcircle ms %s %s))" % (pt(c), num(r)))
    en3.x("(vla-move q %s %s)" % (pt(f), pt(t)))
    c1 = [c[i] + d[i] for i in range(3)]
    en3.L("(vla-get-center q)", c1)
    en3.r("(vla-get-radius q)", r)
    en3.x("(vla-rotate q %s %s)" % (pt(base), num(angle)))
    en3.L("(vla-get-center q)", rot(c1, base, angle))
    en3.r("(vla-get-radius q)", r)
    en3.x("(vla-scaleentity q %s %s)" % (pt(base), num(fac)))
    en3.L("(vla-get-center q)", sc(rot(c1, base, angle), base, fac))
    en3.r("(vla-get-radius q)", r * fac)
    en3.r("(vla-get-area q)", math.pi * (r * fac) ** 2)
    ac, ar_ = rpt(), round(rng.uniform(1, 9), 3)
    en3.x("(setq w (vla-addarc ms %s %s %s %s))" % (pt(ac), num(ar_), num(s0), num(e0)))
    en3.x("(vla-move w %s %s)" % (pt(f), pt(t)))
    en3.r("(vla-get-startangle w)", s0)
    en3.r("(vla-get-endangle w)", e0)
    en3.r("(vla-get-radius w)", ar_)
    ac = [ac[i] + d[i] for i in range(3)]
    en3.L("(vla-get-center w)", ac)
    en3.x("(vla-rotate w %s %s)" % (pt(base), num(angle)))
    en3.r("(vla-get-startangle w)", s0 + angle)
    en3.r("(vla-get-endangle w)", e0 + angle)
    en3.r("(vla-get-totalangle w)", e0 - s0)
    sp_old = [ac[0] + ar_ * math.cos(s0), ac[1] + ar_ * math.sin(s0), ac[2]]
    en3.L("(vla-get-startpoint w)", rot(sp_old, base, angle))
    en3.x("(vla-scaleentity w %s %s)" % (pt(base), num(fac)))
    en3.r("(vla-get-startangle w)", s0 + angle)
    en3.r("(vla-get-endangle w)", e0 + angle)
    en3.r("(vla-get-radius w)", ar_ * fac)
    en3.r("(vla-get-arclength w)", ar_ * fac * (e0 - s0))
    pnt = rpt()
    en3.x("(setq z (vla-addpoint ms %s))" % pt(pnt))
    en3.x("(vla-move z %s %s)" % (pt(f), pt(t)))
    en3.L("(vla-get-coordinates z)", [pnt[i] + d[i] for i in range(3)])
    en3.x("(vla-scaleentity z %s %s)" % (pt(base), num(fac)))
    en3.L("(vla-get-coordinates z)", sc([pnt[i] + d[i] for i in range(3)], base, fac))
poly = polys[2]
base, d = [1.0, -2.0, 0.0], [3.0, 4.0, 0.0]
en3.x("(setq y (vla-addlightweightpolyline ms %s))" % lw(poly))
en3.x("(vla-move y '(0 0 0) %s)" % pt(d))
en3.L("(vla-get-coordinates y)", flat([(p[0] + 3, p[1] + 4) for p in poly]))
en3.r("(vla-get-area y)", shoelace(poly))
en3.x("(vla-scaleentity y %s 2.0)" % pt(base))
sc_poly = [(base[0] + 2 * (p[0] + 3 - base[0]), base[1] + 2 * (p[1] + 4 - base[1])) for p in poly]
en3.L("(vla-get-coordinates y)", flat(sc_poly))
en3.r("(vla-get-area y)", shoelace(sc_poly))
en3.x("(setq h (vla-addlightweightpolyline ms '(0 0 2 0 2 1)))")
qa = round(math.pi / 2, 6)
en3.x("(vla-rotate h '(0 0 0) %s)" % num(qa))
en3.L("(vla-get-coordinates h)", [0, 0] + [c for p in [(2, 0), (2, 1)] for c in rot([p[0], p[1], 0], [0, 0, 0], qa)[:2]])
en4.x("(setq o (vla-addline ms '(0 0 0) '(3 4 0)))")
en4.x("(setq q (vla-addellipse ms '(0 0 0) '(2 0 0) 0.5))")
en4.x("(entmake '((0 . \"SPLINE\") (71 . 3) (10 0 0 0) (10 1 2 0) (10 3 1 0) (10 4 4 0)))")
en4.x("(setq s (vlax-ename->vla-object (entlast)))")
for o in ("q", "s"):
    en4.e("(vla-move %s '(0 0 0) '(1 1 1))" % o, "not supported")
    en4.e("(vla-rotate %s '(0 0 0) 1.0)" % o, "not supported")
    en4.e("(vla-scaleentity %s '(0 0 0) 2.0)" % o, "not supported")
# the refused calls change nothing: the ellipse and the spline keep every value they had
en4.L("(vla-get-center q)", [0, 0, 0])
en4.L("(vla-get-majoraxis q)", [2, 0, 0])
en4.r("(vla-get-radiusratio q)", 0.5)
en4.r("(vla-get-majorradius q)", 2.0)
en4.r("(vla-get-minorradius q)", 1.0)
en4.i("(vla-get-degree s)", 3)
en4.i("(vla-get-numberofcontrolpoints s)", 4)
en4.L("(vla-get-controlpoints s)", [0, 0, 0, 1, 2, 0, 3, 1, 0, 4, 4, 0])
for fac in ("0", "0.0", "-1", "-2.5"):
    en4.e("(vla-scaleentity o '(0 0 0) %s)" % fac, "positive scale factor")
en4.e("(vla-scaleentity o '(0 0 0) \"2\")", "bad argument type")
en4.e("(vla-scaleentity o 5 2.0)", "bad point")
en4.e("(vla-scaleentity o '(0 0 0))", "wrong number of arguments")
en4.e("(vla-rotate o '(0 0 0) \"1\")", "bad argument type")
en4.e("(vla-rotate o 5 1.0)", "bad point")
en4.e("(vla-rotate o '(0 0 0))", "wrong number of arguments")
en4.e("(vla-move o 5 '(1 1 1))", "bad point")
en4.e("(vla-move o '(0 0 0) '(1))", "bad point")
en4.e("(vla-move o '(0 0 0))", "wrong number of arguments")
en4.e("(vla-move o '(0 0 0) '(1 1 1) '(2 2 2))", "wrong number of arguments")
en4.x("(entmake '((0 . \"LINE\") (10 0 0 0) (11 3 4 0) (210 0 0 1)))")
en4.x("(setq ln (vlax-ename->vla-object (entlast)))")
en4.x("(vla-move ln '(0 0 0) '(1 2 3))")
en4.L("(vla-get-startpoint ln)", [1, 2, 3])
en4.L("(vla-get-endpoint ln)", [4, 6, 3])
en4.L("(cdr (assoc 210 (entget (vlax-vla-object->ename ln))))", [0, 0, 1])
en4.x("(vla-rotate ln '(0 0 0) 0.5)")
en4.L("(cdr (assoc 210 (entget (vlax-vla-object->ename ln))))", [0, 0, 1])
en4.x("(vla-scaleentity ln '(0 0 0) 2.0)")
en4.L("(cdr (assoc 210 (entget (vlax-vla-object->ename ln))))", [0, 0, 1])
en4.L("(vla-get-startpoint o)", [0, 0, 0])
en4.L("(vla-get-endpoint o)", [3, 4, 0])
en4.x("(vla-move o '(1 1 1) '(2 3 4))")
en4.L("(vla-get-endpoint o)", [4, 6, 3])

# ---------------------------------------------------------------- rows
G = {g.name: g for g in GROUPS}
DL = "AutoLISP-style list function"
rows = []


def mk(group, fn):
    return n_expr("(setq o (vla-%s " % fn, group)


TOK = {
    "@lines@": mk("line_geometry", "addline"), "@line_puts@": mk("line_put", "addline"), "@line_ref@": n_kind("e", "line_refused"),
    "@circles@": mk("circle_geometry", "addcircle"), "@circle_puts@": mk("circle_put", "addcircle"), "@circle_ref@": n_kind("e", "circle_refused"),
    "@arcs@": mk("arc_geometry", "addarc"), "@arc_puts@": mk("arc_put", "addarc"), "@arc_ref@": n_kind("e", "arc_refused"),
    "@points@": mk("point_geometry", "addpoint"), "@point_ref@": n_kind("e", "point_refused"),
    "@polys@": mk("lwpoly_geometry", "addlightweightpolyline"), "@poly_puts@": n_expr("(setq o (vla-addlightweightpolyline", "lwpoly_closed_put"), "@poly_ref@": n_kind("e", "lwpoly_refused"),
    "@ellipses@": mk("ellipse_geometry", "addellipse") + n_expr("(entmake '((0 . \"ELLIPSE\"", "ellipse_geometry"), "@ellipse_ref@": n_kind("e", "ellipse_refused"),
    "@splines@": n_expr("(entmake '((0 . \"SPLINE\"", "spline_properties"), "@spline_steps@": n_steps("spline_refused"),
    "@app_exist@": n_steps("app_basic"), "@app_ref@": n_kind("e", "app_refused"), "@doc_steps@": n_steps("app_doc"),
    "@ms_adds@": n_expr("(setq o", "ms_count_item"), "@ms_idx@": n_kind("e", "ms_index_refused", text="invalid index"), "@ms_del@": n_expr("(vla-delete", "ms_delete") + n_expr("(vla-erase", "ms_delete"),
    "@ms_argc@": n_kind("e", "ms_index_refused", "ms_methods", text="wrong number of arguments"),
    "@objs@": n_expr("(setq o", "object_identity"), "@erased_uses@": n_kind("e", "object_erased", text="erased"),
    "@ent_ref@": n_kind("e", "entity_refused"), "@ent_lines@": mk("entity_transform", "addline"),
    "@xor_steps@": n_steps("diesel_xor"), "@fix_steps@": n_steps("diesel_fix"), "@eval_steps@": n_steps("diesel_eval"), "@strlen_steps@": n_steps("diesel_strlen"),
    "@upper_steps@": n_steps("diesel_upper"), "@eq_steps@": n_steps("diesel_eq"), "@marked_steps@": n_steps("diesel_marked"),
}


def row(rid, name, op, statement, clauses, rest, corpus):
    for t, v in TOK.items():
        statement, corpus = statement.replace(t, str(v)), corpus.replace(t, str(v))
        clauses = [(c[0], c[1].replace(t, str(v)), c[2]) for c in clauses]
    rows.append({"id": rid, "name": name, "op": op, "statement": statement, "clauses": clauses, "rest": rest, "corpus": corpus})


for fn, path, rid in LIST_ROWS:
    desc = {"cddr": "the list after its first two items", "caar": "the first item of the first item", "cdar": "the rest of the first item",
            "cadar": "the second item of the first item", "cadddr": "the fourth item of the list"}[fn]
    row(rid, fn.capitalize(), "the %s function" % fn,
        "Dino 8's script runtime provides the %s function over its list values: it returns %s for any list (the empty list and a missing item give nil, nested lists are returned whole), refuses an argument that is not a list with a bad-argument-type message and refuses a wrong number of arguments with a too-few or too-many message." % (fn, desc),
        [("c1", "returns the item or sublist defined by the car/cdr path for lists of 0 to 6 items with number, text and nested-list items", fn + "_value"),
         ("c2", "gives nil when the path runs past the end of a list (and for nil itself)", fn + "_nil"),
         ("c3", "an argument that is a number, text or symbol, or whose path meets a non-list, is refused with a bad argument type message", fn + "_atom"),
         ("c4", "no argument and more than one argument are refused with a too few or too many message; a five-item list of lists still works", fn + "_args")],
        "the exact printed form of dotted pairs, performance on long lists and the vendor program's own results", "fam_censusthirtysix_tests.cpp: lists of 0 to 6 items, nil, atoms and argument counts through the script runtime")
row("D8-AUTOCAD-CENSUS-0643", "Plusp", "the plusp function",
    "Dino 8's script runtime provides the plusp function: it returns T for a whole or real number greater than zero and nil for zero (either sign) and every negative number, refuses a value that is not a number (text, list, symbol, nil) with a bad-argument-type message and refuses a wrong number of arguments.",
    [("c1", "T exactly for numbers above zero (integers and reals, very small values on both sides of zero), nil for 0, 0.0, -0.0 and negatives", "plusp_value"),
     ("c2", "text, a list, nil and symbols are refused with a bad argument type message", "plusp_refused"),
     ("c3", "no argument and two arguments are refused with a too few or too many message", "plusp_args")],
    "the vendor program's behaviour for this name, which is not part of its documented function set", "fam_censusthirtysix_tests.cpp: 11 positive numbers, 10 non-positive numbers, 5 refused values, 3 argument counts")


def dsl(rid, fn, short, statement, clauses, rest, corpus):
    row(rid, "Diesel" + fn.capitalize(), "the DIESEL function " + short, statement, clauses, rest, corpus)


dsl("D8-AUTOCAD-CENSUS-0684", "strlen", "strlen",
    "Dino 8's status-line expression evaluator provides a strlen function: $(strlen,text) is the number of characters of its argument text (a quoted argument loses its quotes and keeps commas, blanks count), arguments are evaluated first, the name is read in any letter case, a wrong number of arguments gives the error text $? and marks the result as failed; in the marked variant the failing call is replaced by $(name,??) (unknown function: $(name)??) and the rest of the text is kept.",
    [("c1", "the length in characters of random texts, blanks included, with quoted, empty, nested and surrounding text, dollar signs and brackets that do not start a call, plain text kept, unknown functions refused", "diesel_strlen"),
     ("c2", "in the marked variant of the evaluator a call with bad arguments becomes $(name,??) with the name as typed, an unknown function $(name)?? and a nameless call $?", "diesel_marked")],
    "the status line's own error marker format, the cut of over-long marked output, counting of non-ASCII characters and the vendor program's results", "fam_censusthirtysix_tests.cpp: @strlen_steps@ table calls of the plain evaluator and @marked_steps@ of the marked evaluator (random and fixed texts, quoted, nested, case and error forms)")
dsl("D8-AUTOCAD-CENSUS-0685", "upper", "upper",
    "Dino 8's status-line expression evaluator provides an upper function: $(upper,text) is its argument text with every ASCII letter in upper case and every other character unchanged, quoted text loses its quotes, arguments are evaluated first, the name is read in any letter case and a wrong number of arguments gives $?.",
    [("c1", "random mixed texts, digits, punctuation, quoted and nested forms, name case, and error forms", "diesel_upper")],
    "upper-casing of non-ASCII letters and the vendor program's results", "fam_censusthirtysix_tests.cpp: @upper_steps@ table calls (random and fixed texts, quoted, nested, case and error forms, upper and lower)")
dsl("D8-AUTOCAD-CENSUS-0691", "eq", "eq",
    "Dino 8's status-line expression evaluator provides an eq function: $(eq,a,b) is 1 when the two argument texts (after evaluation and removal of enclosing quotes) are identical character for character, and 0 otherwise (letter case, blanks and number spelling matter); a wrong number of arguments gives $?.",
    [("c1", "identical and different pairs: case, length, blanks, number spelling (1 and 1.0), empty texts, quoted, nested and error forms", "diesel_eq")],
    "numeric comparison of differently spelled numbers and the vendor program's results", "fam_censusthirtysix_tests.cpp: @eq_steps@ table calls (text pairs, quoted, nested, case and error forms)")
dsl("D8-AUTOCAD-CENSUS-0689", "xor", "xor",
    "Dino 8's status-line expression evaluator provides an xor function: $(xor,a,b,...) with two to nine numeric arguments is the bitwise exclusive or of their whole parts (a real is cut towards zero), written as a plain whole number; one argument, ten arguments and a non-number give $? (the limit of nine arguments is current Dino 8 behaviour, pinned as such, not a rule of the language); the sibling functions and and or follow the same argument rules and are checked in the same table.",
    [("c1", "random 2 to 9 argument calls for xor, and, or against the Python bit operators, reals cut towards zero, negative numbers, and the argument-count and non-number refusals", "diesel_xor")],
    "the vendor program's results", "fam_censusthirtysix_tests.cpp: @xor_steps@ table calls for xor, and, or (random calls, fixed pairs, refusals)")
dsl("D8-AUTOCAD-CENSUS-0690", "fix", "fix",
    "Dino 8's status-line expression evaluator provides a fix function: $(fix,x) is the whole part of the number x (cut towards zero, so -2.7 gives -2 and -0.5 gives 0), written as a plain whole number for numbers below 1e15 in magnitude (larger numbers are not claimed); quoted numbers are read, a non-number, an empty argument and a wrong number of arguments give $?.",
    [("c1", "random reals between -1000 and 1000, fixed edge values, quoted and nested forms and refusals", "diesel_fix")],
    "numbers of magnitude 1e15 and above (including where the written form changes) and the vendor program's results", "fam_censusthirtysix_tests.cpp: @fix_steps@ table calls (random reals, fixed values below 1e15 in magnitude, quoted, nested and refusal forms)")
dsl("D8-AUTOCAD-CENSUS-0683", "eval", "eval",
    "Dino 8's status-line expression evaluator provides an eval function: $(eval,text) evaluates its argument and then evaluates the resulting text again as an expression (so a variable holding the text $(*,6,7) gives 42 where the plain variable gives the text itself), plain text evaluates to itself, and a wrong number of arguments or a failing argument gives $?.",
    [("c1", "second evaluation of a variable that holds an expression, plain text, quoted expression, surrounding text, name case and refusals", "diesel_eval")],
    "the vendor program's results and the nesting depth limit", "fam_censusthirtysix_tests.cpp: @eval_steps@ evaluation forms")

API = "Dino 8's automation layer (the vla- functions)"
row("D8-AUTOCAD-CENSUS-0692", "ApiApplication", "the application automation object",
    API + " provides an application object: vlax-get-acad-object returns an object value whose Name is Dino 8 and whose ActiveDocument is the same document object every time; the name can be read with get-property in any letter case, an unknown property, a write to Name or ActiveDocument, a non-object argument and wrong argument counts are refused with a message.",
    [("c1", "the object exists, has the name and the active document", "app_basic"), ("c2", "unknown properties, writes, methods and wrong argument counts are refused with a message", "app_refused")],
    "the application's other properties and methods (preferences, menus, window state, version, save and quit) and the vendor program's results", "fam_censusthirtysix_tests.cpp: @app_exist@ steps for existence and @app_ref@ refused calls")
row("D8-AUTOCAD-CENSUS-0694", "ApiDocument", "the document automation object",
    API + " provides a document object: it is reached as the application's ActiveDocument, gives its ModelSpace collection (the same one on each call) and the Application it belongs to, counts the objects of the model space, and refuses an unknown property, a write to ModelSpace, any method (it has none yet) and a non-object argument with a message.",
    [("c1", "the document gives its model space and application", "app_doc")],
    "the document's other members (name, path, save, layers, blocks, selection sets, undo) and the vendor program's results", "fam_censusthirtysix_tests.cpp: @doc_steps@ steps")
row("D8-AUTOCAD-CENSUS-0695", "ApiModelSpace", "the model space collection object",
    API + " provides a model-space collection (without a drawing host Count is 0, Item is refused and the Add methods say the entity access is not available): Count is the number of objects added and not deleted, Item(i) gives the i-th object in creation order and refuses a negative, too large, non-whole or non-number index with an invalid-index message, deleting an object lowers Count and shifts the later items, Name is *Model_Space, Count and Name cannot be written, the Add methods refuse a wrong number of arguments and leave Count unchanged, and unknown methods and properties are refused.",
    [("c1", "Count and Item after @ms_adds@ mixed additions", "ms_count_item"), ("c2", "invalid indexes and read-only properties are refused with a message", "ms_index_refused"),
     ("c3", "deleting objects lowers the count and shifts the items", "ms_delete"), ("c4", "wrong argument counts of the Add methods and unknown methods are refused; every Add method works", "ms_methods"),
     ("c5", "with no drawing host Count is 0, Item is refused and the Add methods say the entity access is not available", "ms_nohost")],
    "paper space, layouts, block insertion, enumeration by name and the vendor program's results", "fam_censusthirtysix_tests.cpp: @ms_adds@ additions, @ms_idx@ invalid-index refusals, @ms_del@ deletions, @ms_argc@ argument-count refusals")
row("D8-AUTOCAD-CENSUS-0788", "ApiLine", "the line automation object",
    API + " provides a line object made by AddLine: StartPoint and EndPoint read back what was given, Length is the 3D distance, Angle the direction of the XY difference in radians in the range 0 up to 2 pi, Delta the coordinate difference, StartPoint and EndPoint can be written (a two-number point gets z 0) and update the derived values, Length, Angle and Delta are read-only, points that are not two or three numbers are refused, unrelated properties and methods are refused.",
    [("c1", "geometry of @lines@ lines (all quadrants, axes, zero length)", "line_geometry"), ("c2", "writing the end points updates length, angle and delta", "line_put"), ("c3", "read-only properties, bad points and unknown members are refused and change nothing", "line_refused")],
    "line thickness, linetype, normal, intersections and offsets, and the vendor program's results", "fam_censusthirtysix_tests.cpp: @lines@ lines, @line_puts@ put sequences, @line_ref@ refused calls")
row("D8-AUTOCAD-CENSUS-0771", "ApiCircle", "the circle automation object",
    API + " provides a circle object made by AddCircle: Center, Radius, Diameter (twice the radius), Circumference (2 pi r) and Area (pi r squared) agree for @circles@ circles, Radius, Diameter and Center can be written (Diameter sets the radius to half) and update the derived values, Area and Circumference are read-only, a non-number radius or diameter and bad points are refused (the message names the value and the property), arc-only and line-only properties are refused, and a stored Normal is read and left alone by Move, Rotate and ScaleEntity.",
    [("c1", "values of @circles@ circles", "circle_geometry"), ("c2", "writing radius, diameter and centre updates the derived values", "circle_put"), ("c3", "read-only, wrong-type and unknown members are refused and change nothing", "circle_refused")],
    "negative or zero radius handling, normal, thickness, offsets and the vendor program's results", "fam_censusthirtysix_tests.cpp: @circles@ circles, @circle_puts@ put sequences, @circle_ref@ refused calls")
row("D8-AUTOCAD-CENSUS-0767", "ApiArc", "the arc automation object",
    API + " provides an arc object made by AddArc with a start angle below its end angle (a sweep of at most 2 pi): Center, Radius, Diameter, StartAngle, EndAngle, TotalAngle (end minus start), ArcLength (r times the sweep), Area (r squared times the sweep over 2) and the StartPoint and EndPoint on the circle agree for @arcs@ arcs (moving an arc leaves its angles and radius alone, scaling leaves its angles alone), the angles, radius and centre can be written and update the derived values, the end points and derived values are read-only, a non-number angle and bad points are refused.",
    [("c1", "values of @arcs@ arcs", "arc_geometry"), ("c2", "writing angles, radius, diameter and centre updates the derived values", "arc_put"), ("c3", "read-only, wrong-type and unknown members are refused and change nothing", "arc_refused")],
    "arcs whose end angle is below the start angle, angle normalisation, chord and sagitta members and the vendor program's results", "fam_censusthirtysix_tests.cpp: @arcs@ arcs, @arc_puts@ put sequences, @arc_ref@ refused calls")
row("D8-AUTOCAD-CENSUS-0798", "ApiPoint", "the point automation object",
    API + " provides a point object made by AddPoint: Coordinates reads back the three numbers (a two-number point gets z 0) and can be written, points that are not two or three numbers are refused on creation and on writing, and unrelated properties are refused.",
    [("c1", "coordinates of @points@ points, written and read back", "point_geometry"), ("c2", "bad points and unknown members are refused and change nothing", "point_refused")],
    "point display size and style and the vendor program's results", "fam_censusthirtysix_tests.cpp: @points@ points, @point_ref@ refused calls")
row("D8-AUTOCAD-CENSUS-0789", "ApiLwPolyline", "the lightweight polyline automation object",
    API + " provides a lightweight polyline object made by AddLightWeightPolyline from a flat list of x y values with at least three vertices: Coordinates reads back the list, Closed starts as nil and can be written, Length is the sum of the segments (plus the closing segment when Closed), Area is the shoelace area of the vertex list, Coordinates can be replaced (the vertex count in the drawing data follows and the elevation of the first vertex is kept), and a list with fewer than three vertices, an odd number of numbers or a non-number is refused on creation and on replacing.",
    [("c1", "geometry of @polys@ polygons, open and closed", "lwpoly_geometry"), ("c2", "replacing coordinates and the closed flag", "lwpoly_closed_put"), ("c3", "bad lists and read-only members are refused and change nothing", "lwpoly_refused")],
    "bulge arcs, widths, elevation, vertex insertion and removal and the vendor program's results", "fam_censusthirtysix_tests.cpp: @polys@ polygons, @poly_puts@ replacement sequences, @poly_ref@ refused calls")
row("D8-AUTOCAD-CENSUS-0781", "ApiEllipse", "the ellipse automation object",
    API + " provides an ellipse object made by AddEllipse from a centre, a major axis vector and a radius ratio: Center, MajorAxis, MajorRadius (the vector length), MinorRadius (major times ratio), RadiusRatio, Area (pi times the two radii) and the full-ellipse angles 0 and 2 pi (or the stored start and end angles of a partial ellipse) are given for @ellipses@ ellipses, only Layer and Color can be written and every geometry write is refused with a cannot-be-changed message (current Dino 8 behaviour, not a file format rule; the refused calls change nothing), bad points and a non-number ratio are refused.",
    [("c1", "values of @ellipses@ ellipses", "ellipse_geometry"), ("c2", "layer and colour writes work, geometry writes and unknown members are refused", "ellipse_refused")],
    "partial ellipses, rotation of the axes by writing and the vendor program's results", "fam_censusthirtysix_tests.cpp: @ellipses@ ellipses, @ellipse_ref@ refused calls")
row("D8-AUTOCAD-CENSUS-0806", "ApiSpline", "the spline automation object",
    API + " gives a spline object (reached from an entity name) with Degree, NumberOfControlPoints and ControlPoints read from its data for @splines@ splines; only Layer and Color can be written and writes of the degree or the control points are refused with a cannot-be-changed message (current Dino 8 behaviour, not a file format rule; the refused calls change nothing), and radius or length properties are refused.",
    [("c1", "degree, count and control points of @splines@ splines", "spline_properties"), ("c2", "layer write works, geometry writes and unknown members are refused", "spline_refused")],
    "creating splines through the automation layer, fit points, knots, weights and the vendor program's results", "fam_censusthirtysix_tests.cpp: @splines@ splines and @spline_steps@ steps of write and refusal checks")
row("D8-AUTOCAD-CENSUS-0752", "ApiObject", "the database object base of the automation layer",
    API + " gives every drawing object an ObjectID (a whole number equal to its entity name and distinct for distinct objects), a Handle (read-only text from the drawing data), an identity that survives the round trip object to entity name and back, and Delete or Erase that removes it from the model space; any later use of a deleted object, including deleting it again, is refused with an erased message.",
    [("c1", "ids, handles and round trips of @objs@ objects of different kinds", "object_identity"), ("c2", "deleted objects refuse every further use", "object_erased")],
    "object names (class names), extension dictionaries, owner ids and the vendor program's results", "fam_censusthirtysix_tests.cpp: @objs@ objects and @erased_uses@ refused uses of an erased object")
row("D8-AUTOCAD-CENSUS-0753", "ApiEntity", "the graphical object base of the automation layer",
    API + " gives every graphical object a Layer (text, can be empty), a Color (a whole number, 256 until set) and the methods Copy (a new object with the same data and its own id, the original untouched), Update (asks the host to redraw the object once per call), Move (translation by the vector between two points), Rotate (turn about a base point in the XY plane, arcs also add the angle; angles that leave the range 0 up to 2 pi are not claimed) and ScaleEntity (scale about a base point by a positive factor, radii multiply, arc lengths follow); wrong types, a scale factor of zero or less, bad points, wrong argument counts and objects the methods do not support (ellipse, spline) are refused with a message and change nothing.",
    [("c1", "layer and colour of 6 object kinds: default colour, write, read back, wrong types refused", "entity_layer_color"), ("c2", "copy gives an independent object with the same data", "entity_copy"),
     ("c3", "move, rotate and scale of lines, circles, arcs, points and polylines against closed-form coordinates", "entity_transform"), ("c4", "unsupported objects, bad factors, bad points and argument counts are refused and change nothing", "entity_refused")],
    "colour by true colour or colour book, linetype scale, lineweight, visibility, mirror, array and offset methods and the vendor program's results", "fam_censusthirtysix_tests.cpp: layer and colour and copy cases over 6 kinds, @ent_lines@ transform sequences (line, circle, arc, point each) plus polylines, @ent_ref@ refused calls")

# ---------------------------------------------------------------- emit
def cname(name):
    return "FamCensusThirtySix" + name


outdir = os.path.join(ROOT, "dino8-kernel", "tests", "extra")
os.makedirs(os.path.join(outdir, "data"), exist_ok=True)
used = set()
for r in rows:
    for c in r["clauses"]:
        used.add(c[2])
data = ["// GENERATED by tools/xo/family_harness/gen_censusthirtysix.py - do not edit; regenerate with the script.",
        "// Script tables of the censusthirtysix family; every expected value was computed by the generator (closed-form mathematics and the definitions written there).",
        "#pragma once", "#ifdef DINO8_TEST_HAS_APP_DRAFTING", '#include "../fam_censusthirtysix_support.h"', "", "namespace fam_censusthirtysix {", ""]
for g in GROUPS:
    if g.name not in used:
        continue
    data.append("inline const Step k_%s_steps[] = {" % g.name)
    data.extend("    " + s + "," for s in g.steps)
    data.append("};")
    data.append("inline const Group k_%s = {\"%s\", k_%s_steps, sizeof k_%s_steps / sizeof k_%s_steps[0]};" % (g.name, g.name, g.name, g.name, g.name))
    data.append("")
data.append("}  // namespace fam_censusthirtysix")
data.append("#endif  // DINO8_TEST_HAS_APP_DRAFTING")
open(os.path.join(outdir, "data", "fam_censusthirtysix_data.h"), "w").write("\n".join(data) + "\n")
tests = ["// GENERATED by tools/xo/family_harness/gen_censusthirtysix.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs the script groups named in its clause list through fam_censusthirtysix_support.h.",
         "#ifdef DINO8_TEST_HAS_APP_DRAFTING", '#include "data/fam_censusthirtysix_data.h"', '#include "fam_censusthirtysix_support.h"', '#include "test_registry.h"', ""]
for r in rows:
    tests.append("D8_EXTRA_TEST(%s) {" % cname(r["name"]))
    for cid, text, gname in r["clauses"]:
        tests.append("  // clause: %s %s" % (r["id"], cid))
        tests.append("  fam_censusthirtysix::RunGroup(\"%s\", fam_censusthirtysix::k_%s);" % (r["id"], gname))
    tests.append("}")
    tests.append("")
tests.append("#endif  // DINO8_TEST_HAS_APP_DRAFTING")
open(os.path.join(outdir, "fam_censusthirtysix_tests.cpp"), "w").write("\n".join(tests) + "\n")
out = []
for k, r in enumerate(rows):
    test = "extra::" + cname(r["name"])
    out.append({"id": r["id"], "split_id": "D8-AUTOCAD-SPLITB-%d" % (9001 + k), "test": test, "program": "autocad", "op": r["op"], "statement": r["statement"],
                "corpus": r["corpus"], "tolerance": {"class": "EXACT" if r["id"] in ("D8-AUTOCAD-CENSUS-0643",) or "DIESEL" in r["op"] else "BEHAVIOURAL",
                                                      "threshold": "texts, whole numbers, truth values and messages compared exactly; real values within 1e-9 relative (a 0.1 percent error in a formula term fails)"},
                "clauses": [{"id": c[0], "text": c[1]} for c in r["clauses"]], "rest": r["rest"],
                "notes": "P2 census36 2026-12-30: test %s in dino8-kernel/tests/extra/fam_censusthirtysix_tests.cpp, script tables from tools/xo/family_harness/gen_censusthirtysix.py (oracle: that generator alone, closed-form mathematics and plain definitions); clauses %s all asserted; narrowed as in the statement, remainder in open row D8-AUTOCAD-SPLITB-%d" % (test, ", ".join(c[0] for c in r["clauses"]), 9001 + k)})
json.dump(out, open(os.path.join(ROOT, "tools", "xo", "family_harness", "censusthirtysix_rows.json"), "w"), indent=1)
print("rows %d groups used %d steps %d" % (len(rows), len(used), sum(len(g.steps) for g in GROUPS if g.name in used)))
