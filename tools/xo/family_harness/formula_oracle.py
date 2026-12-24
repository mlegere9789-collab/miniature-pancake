#!/usr/bin/env python3
"""Independent oracle for the parameter-formula family (lane formulas): a small evaluator for the formula language written from the
language definition in sq15_bim_formula.h (grammar, dimensions, function meanings), using only the Python standard library (math, decimal).
It shares no code with the C++ under test. Values are tuples:
    ('n', x, (l, r))  a number with the dimension exponent of length l (0..3) and the angle flag r (0/1)
    ('t', text)       a text
    ('b', flag)       a boolean
    ('u',)            an undefined value
An evaluation that the language refuses raises Err.
"""
import math
import re
from decimal import Decimal, getcontext

getcontext().prec = 600

N0, L1, L2, L3, ANG = (0, 0), (1, 0), (2, 0), (3, 0), (0, 1)
DIMNAME = {N0: 0, L1: 1, L2: 2, L3: 3, ANG: 4}  # the numbering of the C++ enum Dim
UNITS = {"mm": (0.001, L1), "cm": (0.01, L1), "m": (1.0, L1), "km": (1000.0, L1), "m2": (1.0, L2), "m3": (1.0, L3),
         "deg": (math.pi / 180.0, ANG), "rad": (1.0, ANG)}
PI = 3.14159265358979323846


class Err(Exception):
    pass


def lex(s):
    toks = []
    i = 0
    num = re.compile(r"(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][+-]?\d+)?")
    while i < len(s):
        c = s[i]
        if c in " \t\r\n":
            i += 1
            continue
        if c.isdigit() or (c == "." and i + 1 < len(s) and s[i + 1].isdigit()):
            m = num.match(s, i)
            txt = m.group(0)
            j = m.end()
            # an exponent mark that is not followed by digits is not part of the number
            u = j
            while u < len(s) and (s[u].isascii() and s[u].isalnum()):
                u += 1
            val = float(txt)
            dim = N0
            if u > j:
                unit = s[j:u]
                if unit not in UNITS:
                    raise Err("unit " + unit)
                sc, dim = UNITS[unit]
                val *= sc
            toks.append(("num", (val, dim)))
            i = u
            continue
        if c.isalpha() or c == "_":
            j = i
            while j < len(s) and (s[j].isalnum() or s[j] == "_"):
                j += 1
            toks.append(("id", s[i:j]))
            i = j
            continue
        if c == '"':
            j = i + 1
            out = ""
            while True:
                if j >= len(s):
                    raise Err("unterminated text")
                if s[j] == '"':
                    if j + 1 < len(s) and s[j + 1] == '"':
                        out += '"'
                        j += 2
                        continue
                    j += 1
                    break
                out += s[j]
                j += 1
            toks.append(("str", out))
            i = j
            continue
        two = s[i:i + 2]
        if two in ("<=", ">=", "<>"):
            toks.append(("op", two))
            i += 2
        elif c in "+-*/^(),<>=":
            toks.append(("op", c))
            i += 1
        else:
            raise Err("char " + c)
    toks.append(("end", None))
    return toks


class P:
    def __init__(self, toks):
        self.t = toks
        self.p = 0

    def peek(self):
        return self.t[self.p]

    def isop(self, *o):
        k, v = self.t[self.p]
        return k == "op" and v in o

    def parse(self):
        e = self.cmp()
        if self.peek()[0] != "end":
            raise Err("trailing")
        return e

    def cmp(self):
        a = self.add()
        while self.isop("<", "<=", ">", ">=", "=", "<>"):
            op = self.t[self.p][1]
            self.p += 1
            a = ("bin", op, a, self.add())
        return a

    def add(self):
        a = self.mul()
        while self.isop("+", "-"):
            op = self.t[self.p][1]
            self.p += 1
            a = ("bin", op, a, self.mul())
        return a

    def mul(self):
        a = self.unary()
        while self.isop("*", "/"):
            op = self.t[self.p][1]
            self.p += 1
            a = ("bin", op, a, self.unary())
        return a

    def unary(self):
        if self.isop("-", "+"):
            op = self.t[self.p][1]
            self.p += 1
            return ("un", op, self.unary())
        return self.power()

    def power(self):
        a = self.primary()
        if self.isop("^"):
            self.p += 1
            return ("bin", "^", a, self.unary())
        return a

    def primary(self):
        k, v = self.t[self.p]
        if k == "num":
            self.p += 1
            return ("num", v)
        if k == "str":
            self.p += 1
            return ("str", v)
        if k == "id":
            self.p += 1
            if self.isop("("):
                self.p += 1
                args = []
                if not self.isop(")"):
                    args.append(self.cmp())
                    while self.isop(","):
                        self.p += 1
                        args.append(self.cmp())
                if not self.isop(")"):
                    raise Err("call paren")
                self.p += 1
                return ("call", v, args)
            return ("var", v)
        if self.isop("("):
            self.p += 1
            e = self.cmp()
            if not self.isop(")"):
                raise Err("paren")
            self.p += 1
            return e
        raise Err("unexpected")


def parse_vars(spec):
    """'x=n:3;w=L:2.5;t=t:abc;b=b:1;u=u'"""
    out = {}
    if not spec:
        return out
    for item in spec.split(";"):
        name, rest = item.split("=", 1)
        if rest == "u":
            out[name] = ("u",)
            continue
        kind, val = rest.split(":", 1)
        if kind == "t":
            out[name] = ("t", val)
        elif kind == "b":
            out[name] = ("b", val == "1")
        else:
            out[name] = ("n", float(val), {"n": N0, "L": L1, "A": L2, "V": L3, "R": ANG}[kind])
    return out


def need_num(v):
    if v[0] != "n":
        raise Err("number required")
    return v


def need_bool(v):
    if v[0] != "b":
        raise Err("boolean required")
    return v[1]


def fin(x):
    if not math.isfinite(x):
        raise Err("not finite")
    return x


def ev(e, vars_):
    k = e[0]
    if k == "num":
        return ("n", e[1][0], e[1][1])
    if k == "str":
        return ("t", e[1])
    if k == "var":
        low = e[1].lower()
        if low == "pi":
            return ("n", PI, N0)
        if low == "true":
            return ("b", True)
        if low == "false":
            return ("b", False)
        if e[1] not in vars_:
            raise Err("unknown name")
        return vars_[e[1]]
    if k == "un":
        v = need_num(ev(e[2], vars_))
        return ("n", -v[1] if e[1] == "-" else v[1], v[2])
    if k == "bin":
        a = ev(e[2], vars_)
        b = ev(e[3], vars_)
        return binop(e[1], a, b)
    if k == "call":
        return call(e[1].lower(), e[2], vars_)
    raise Err("internal")


def is_len(d):
    return d[1] == 0 and d[0] >= 1


def binop(op, a, b):
    if op in ("+", "-"):
        need_num(a)
        need_num(b)
        if a[2] != b[2]:
            raise Err("dims")
        return ("n", fin(a[1] + b[1] if op == "+" else a[1] - b[1]), a[2])
    if op == "*":
        need_num(a)
        need_num(b)
        if a[2] == N0:
            d = b[2]
        elif b[2] == N0:
            d = a[2]
        elif is_len(a[2]) and is_len(b[2]) and a[2][0] + b[2][0] <= 3:
            d = (a[2][0] + b[2][0], 0)
        else:
            raise Err("cannot multiply")
        return ("n", fin(a[1] * b[1]), d)
    if op == "/":
        need_num(a)
        need_num(b)
        if b[1] == 0:
            raise Err("zero")
        if b[2] == N0:
            d = a[2]
        elif a[2] == b[2]:
            d = N0
        elif is_len(a[2]) and is_len(b[2]) and a[2][0] > b[2][0]:
            d = (a[2][0] - b[2][0], 0)
        else:
            raise Err("cannot divide")
        return ("n", fin(a[1] / b[1]), d)
    if op == "^":
        return power(a, b)
    return compare(op, a, b)


def power(a, b):
    need_num(a)
    need_num(b)
    if b[2] != N0:
        raise Err("exponent dim")
    d = N0
    if a[2] != N0:
        if b[1] == 1.0:
            d = a[2]
        elif a[2] == L1 and b[1] == 2.0:
            d = L2
        elif a[2] == L1 and b[1] == 3.0:
            d = L3
        else:
            raise Err("dimensioned power")
    try:
        r = math.pow(a[1], b[1])
    except (ValueError, OverflowError, ZeroDivisionError):
        raise Err("power")
    if not math.isfinite(r):
        raise Err("power inf")
    return ("n", r, d)


def compare(op, a, b):
    if a[0] == "u" or b[0] == "u":
        raise Err("undefined")
    if a[0] != b[0]:
        raise Err("kinds")
    if a[0] == "n":
        if a[2] != b[2]:
            raise Err("dims")
        x, y = a[1], b[1]
        return ("b", {"<": x < y, "<=": x <= y, ">": x > y, ">=": x >= y, "=": x == y, "<>": x != y}[op])
    if op not in ("=", "<>"):
        raise Err("only equality")
    same = a[1] == b[1]
    return ("b", same if op == "=" else not same)


def round_digits(x, d, mode):
    q = Decimal(x) * (Decimal(10) ** d)
    r = q.to_integral_value(rounding="ROUND_HALF_UP")  # half away from zero for Decimal's ROUND_HALF_UP
    if abs(q - r) <= Decimal(1e-9) * max(Decimal(1), abs(q)):  # the bound is the double 1e-9 and it is inclusive
        q = r
    if mode == 0:
        t = q.to_integral_value(rounding="ROUND_HALF_UP")
    elif mode == 1:
        t = q.to_integral_value(rounding="ROUND_CEILING") if q >= 0 else q.to_integral_value(rounding="ROUND_FLOOR")
    else:
        t = q.to_integral_value(rounding="ROUND_DOWN")
    return float(t / (Decimal(10) ** d))


def call(f, args, vars_):
    if f == "if":
        if len(args) != 3:
            raise Err("argc")
        return ev(args[1], vars_) if need_bool(ev(args[0], vars_)) else ev(args[2], vars_)
    a = [ev(x, vars_) for x in args]
    n = len(a)

    def argc(lo, hi):
        if n < lo or n > hi:
            raise Err("argc")

    if f in ("sin", "cos", "tan"):
        argc(1, 1)
        v = need_num(a[0])
        if v[2] not in (N0, ANG):
            raise Err("angle required")
        return ("n", fin({"sin": math.sin, "cos": math.cos, "tan": math.tan}[f](v[1])), N0)
    if f in ("asin", "acos", "atan"):
        argc(1, 1)
        v = need_num(a[0])
        if v[2] != N0:
            raise Err("plain number")
        if f != "atan" and not (-1.0 <= v[1] <= 1.0):
            raise Err("domain")
        return ("n", {"asin": math.asin, "acos": math.acos, "atan": math.atan}[f](v[1]), ANG)
    if f == "sqrt":
        argc(1, 1)
        v = need_num(a[0])
        if v[1] < 0:
            raise Err("negative")
        if v[2] == N0:
            return ("n", math.sqrt(v[1]), N0)
        if v[2] == L2:
            return ("n", math.sqrt(v[1]), L1)
        raise Err("dim")
    if f == "abs":
        argc(1, 1)
        v = need_num(a[0])
        return ("n", abs(v[1]), v[2])
    if f in ("exp", "ln", "log"):
        argc(1, 1)
        v = need_num(a[0])
        if v[2] != N0:
            raise Err("plain number")
        if f != "exp" and not v[1] > 0:
            raise Err("domain")
        try:
            r = {"exp": math.exp, "ln": math.log, "log": math.log10}[f](v[1])
        except OverflowError:
            raise Err("overflow")
        return ("n", fin(r), N0)
    if f in ("pow", "power"):
        argc(2, 2)
        return power(a[0], a[1])
    if f in ("round", "roundup", "rounddown"):
        argc(1, 2)
        v = need_num(a[0])
        d = 0
        if n == 2:
            w = need_num(a[1])
            if w[2] != N0 or w[1] != math.floor(w[1]) or abs(w[1]) > 15:
                raise Err("decimals")
            d = int(w[1])
        return ("n", fin(round_digits(v[1], d, {"round": 0, "roundup": 1, "rounddown": 2}[f])), v[2])
    if f in ("and", "or"):
        argc(1, 10 ** 6)
        bs = [need_bool(x) for x in a]
        return ("b", all(bs) if f == "and" else any(bs))
    if f == "not":
        argc(1, 1)
        return ("b", not need_bool(a[0]))
    raise Err("unknown function")


def evaluate(expr, vars_spec=""):
    """returns ('e',) for a refusal, else the value tuple"""
    try:
        tree = P(lex(expr)).parse()
        return ev(tree, parse_vars(vars_spec))
    except Err:
        return ("e",)
