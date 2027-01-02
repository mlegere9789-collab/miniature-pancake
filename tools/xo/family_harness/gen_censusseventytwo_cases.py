"""Case builders of the census72 family: every case is run through the oracle models in gen_censusseventytwo_models.py, which hold the
expected result; the C++ side only receives the table."""
import math

import gen_censusseventytwo_models as M

CASES = {"story": [], "calc": [], "attr": [], "prop": [], "sched": [], "table": [], "imp": []}


# ------------------------------------------------------------------------------------------------ stories
def story(row, clause, label, steps):
    m = M.StoryModel()
    out = []
    for cmd, arg in steps:
        tok = ""
        if cmd == "S":
            ok, tok = m.set([(n, float(e)) for n, e in arg])
            o = m.state()
            a = [x for pair in arg for x in pair]
        elif cmd == "N":
            ok, tok = m.nxt(); o = m.state(); a = []
        elif cmd == "P":
            ok, tok = m.prev(); o = m.state(); a = []
        elif cmd == "L":
            ok, tok = m.select(arg); o = m.state(); a = [arg]
        elif cmd == "U":
            ok, _ = m.undo(); o = m.state(); a = []
        elif cmd == "R":
            ok, _ = m.redo(); o = m.state(); a = []
        elif cmd == "V":
            ok = True; o = m.save(); a = []
        elif cmd == "D":
            bad = m.load(arg); ok = bad == 0; o = "%d\n%s" % (bad, m.state()); a = [arg]
        else:
            ok = True; o = m.state(); a = []
        out.append({"cmd": cmd, "a": a, "ok": ok, "out": o, "msg": tok})
    CASES["story"].append({"row": row, "clause": clause, "label": label, "steps": out})


A3 = [("Second", "6.5"), ("Ground", "0"), ("Roof", "10"), ("First", "3")]
BIG = [("S%03d" % i, str(i * 3)) for i in range(200)]


def story_rows(R):
    def nav(row, fwd):
        go = [("L", "Roof")] if fwd == "P" else []
        c2 = [("N", None)] * 5 if fwd == "N" else [("P", None), ("P", None), ("N", None), ("N", None), ("N", None)] + [("P", None)] * 5
        return [
            (row, "c1", "ascending walk" if fwd == "N" else "descending walk", [("Z", None), ("S", A3)] + go + [(fwd, None)] * 3),
            (row, "c2", "end of the table", [("S", A3)] + c2),
            (row, "c2", "one story only", [(fwd, None), (fwd, None)]),
            (row, "c3", "not an undoable change", [("S", A3)] + go + [(fwd, None), (fwd, None), ("U", None), ("R", None), ("U", None), ("U", None)]),
            (row, "c3", "undo and redo restore the active story of their moment",
             [("S", A3), ("L", "Roof"), ("S", A3 + [("Attic", "20")]), ("L", "Attic"), ("U", None), ("L", "Ground"), ("R", None), ("L", "First"), ("U", None), ("N", None), ("P", None), ("R", None), ("U", None), ("U", None), ("R", None), ("R", None)]),
            (row, "c4", "select then move", [("S", A3), ("N", None), ("N", None), ("L", "ground"), (fwd, None), ("L", "second"), (fwd, None), ("L", " First "), (fwd, None), ("L", "Nowhere"), (fwd, None), ("L", ""), ("L", "Firs")]),
            (row, "c5", "set keeps the active name", [("S", A3), ("N", None), ("N", None), ("S", A3 + [("Attic", "20")]), (fwd, None), ("S", [("Ground", "0"), ("First", "3")]), (fwd, None)]),
            (row, "c5", "set keeps the active name, case", [("S", A3), ("L", "Roof"), ("S", [("roof", "10"), ("Ground", "0")]), ("Z", None), ("S", [("ROOF", "11"), ("Ground", "0")]), ("Z", None)]),
        ]
    for c in nav("D8-ARCHICAD-CENSUS-0024", "N"): story(*c)
    for c in nav("D8-ARCHICAD-CENSUS-0025", "P"): story(*c)
    r = "D8-ARCHICAD-CENSUS-0534"
    story(r, "c1", "default table", [("Z", None)])
    story(r, "c2", "ascending order and heights", [("S", [("Top", "12.25"), ("Basement", "-3"), ("Ground", "0"), ("Mezz", "1.5")]), ("Z", None)])
    story(r, "c2", "single story height", [("S", [("Only", "-7.125")]), ("Z", None)])
    story(r, "c3", "after undo and redo", [("S", A3), ("S", [("A", "1"), ("B", "2.5")]), ("U", None), ("U", None), ("U", None), ("R", None), ("R", None), ("R", None)])
    story(r, "c4", "saved text", [("V", None), ("S", A3), ("V", None), ("L", "Roof"), ("V", None), ("S", [("a b", "-1.5"), ("C", "1e3")]), ("V", None)])
    saved = "active=Roof\nstory=Ground|0\nstory=First|3\nstory=Second|6.5\nstory=Roof|10\n"
    story(r, "c4", "load of a saved text", [("S", [("x", "1"), ("y", "2")]), ("D", saved), ("U", None), ("V", None)])
    story(r, "c5", "load: lines not applied", [("D", "junk\nstory=A\nstory=A|x\nstory=B|1\nactive=B\nstory=C|2.5\n")])
    story(r, "c5", "load: refused set falls back", [("D", "story=A|1\nstory=a|2\n")])
    story(r, "c5", "load: elevation not finite", [("D", "story=A|nan\nstory=B|3\n")])
    story(r, "c5", "load: unknown active name", [("D", "active=Zed\nstory=A|1\nstory=B|2\n")])
    story(r, "c5", "load: last active wins, blank lines", [("D", "\nactive=A\n\nstory=A|1\nstory=B|2\nactive=B\n")])
    story(r, "c5", "load: no final newline", [("D", "active=B\nstory=A|1\nstory=B|2")])
    story(r, "c5", "load: unknown line holding a bar", [("D", "junk|3\nstory=A|1\n")])
    story(r, "c5", "load clears the redo list", [("S", A3), ("U", None), ("D", "story=A|1\n"), ("R", None)])
    story(r, "c5", "load: refused set resets the active story", [("S", A3), ("N", None), ("D", "story=A|1\nstory=a|2\n")])
    story(r, "c5", "load: no active line resets the active story", [("S", A3), ("N", None), ("N", None), ("D", "story=A|1\nstory=B|2\n")])
    story(r, "c5", "load: last line of one character", [("D", "story=A|1\nx")])
    story(r, "c5", "load: empty text", [("S", A3), ("D", "")])
    story(r, "c5", "load: story line without bar", [("D", "story=A1\nstory=B|2\n")])
    story(r, "c5", "load: elevation trailing text", [("D", "story=A|1x\nstory=B|2\n")])
    story(r, "c5", "load: empty number", [("D", "story=A|\nstory=B|2\n")])
    story(r, "c5", "load: names with spaces and signs", [("D", "active=a b\nstory=a b|+1.5\nstory=C|-2\n")])
    r = "D8-ARCHICAD-CENSUS-0535"
    story(r, "c1", "sorted and trimmed", [("S", A3), ("S", [(" Upper ", "2"), ("\tLower", "-2")]), ("Z", None)])
    story(r, "c1", "minus zero", [("S", [("A", "-0"), ("B", "1")]), ("Z", None)])
    story(r, "c1", "two hundred stories", [("S", BIG), ("Z", None)])
    story(r, "c1", "stable names kept as typed", [("S", [("Ground", "0"), ("ground floor", "3")]), ("Z", None)])
    for lab, items in [("empty list", []), ("empty name", [("", "1")]), ("blank name", [("  ", "1")]), ("name with bar", [("a|b", "1")]),
                       ("name with equals", [("a=b", "1")]), ("name with semicolon", [("a;b", "1")]), ("name with comma", [("a,b", "1")]),
                       ("name with control", [("a\x01b", "1")]), ("name 64 bytes", [("n" * 64, "1")]), ("name 64 bytes multibyte", [("\u00e9" * 32, "1")]), ("name 63 bytes multibyte", [("\u00e9" * 31 + "a", "1")]), ("name 63 bytes", [("n" * 63, "1")]),
                       ("duplicate name letters", [("Aa", "1"), ("aA", "2")]), ("duplicate name blanks", [("Aa", "1"), (" Aa ", "2")]),
                       ("same elevation", [("A", "1"), ("B", "1")]), ("same elevation minus zero", [("A", "0"), ("B", "-0")]),
                       ("elevation nan", [("A", "nan")]), ("elevation inf", [("A", "inf")]), ("elevation minus inf", [("A", "-inf")]),
                       ("elevation 100000", [("A", "100000")]), ("elevation just above", [("A", "100000.001")]),
                       ("elevation minus 100000", [("A", "-100000")]), ("elevation just below", [("A", "-100000.001")]),
                       ("201 stories", [("S%03d" % i, str(i)) for i in range(201)]), ("second story refused", [("A", "1"), ("B", "nan")]),
                       ("first bad name before bad elevation", [("", "nan"), ("B", "1")])]:
        story(r, "c2" if lab not in ("name 63 bytes", "name 63 bytes multibyte", "elevation 100000", "elevation minus 100000") else "c3", lab, [("S", A3), ("S", items), ("Z", None), ("U", None)])
    story(r, "c3", "bounds on both sides", [("S", [("lo", "-100000"), ("hi", "100000")]), ("Z", None)])
    story(r, "c4", "undo and redo", [("S", A3), ("S", [("A", "1")]), ("S", [("A", "1"), ("B", "2")]), ("U", None), ("U", None), ("U", None), ("U", None), ("R", None), ("R", None), ("R", None), ("R", None)])
    story(r, "c4", "unchanged set adds no entry", [("S", A3), ("S", A3), ("S", list(reversed(A3))), ("Z", None), ("U", None), ("U", None)])
    story(r, "c4", "case change is a change", [("S", [("Ground", "0")]), ("S", [("ground", "0")]), ("Z", None), ("U", None)])
    story(r, "c4", "new set after undo clears redo", [("S", A3), ("U", None), ("S", [("Z", "1")]), ("R", None), ("Z", None)])
    story(r, "c4", "refused set leaves lists", [("S", A3), ("U", None), ("S", []), ("Z", None), ("R", None)])
    story(r, "c5", "save and load round trip", [("S", A3), ("L", "First"), ("V", None), ("D", "active=First\nstory=Ground|0\nstory=First|3\nstory=Second|6.5\nstory=Roof|10\n"), ("V", None)])


# ------------------------------------------------------------------------------------------------ calc
def calc(row, clause, label, op, args):
    f = {"offset": lambda a: M.c_offset(a[0], float(a[1])),
         "wallh": lambda a: M.c_wallh(a[0], float(a[1]), a[2], float(a[3])),
         "wallu": lambda a: M.c_wallu(a[0], float(a[1]), float(a[2])),
         "sill": lambda a: M.c_sill(a[0], float(a[1]), float(a[2]), float(a[3])),
         "paste": lambda a: M.c_paste(a[0], float(a[1]), a[2:]),
         "plan": lambda a: M.c_plan(a[0], float(a[1])),
         "space": lambda a: M.c_space(float(a[0]), a[1], float(a[2]), a[3], float(a[4]))}[op]
    ok, tok, out = f(args)
    CASES["calc"].append({"row": row, "clause": clause, "label": label, "op": op, "args": args, "ok": ok, "out": out, "msg": tok})
    if not ok:  # the same refusal is also offered to the clause that pins the untouched result
        CASES["calc"].append({"row": row, "clause": "c3", "label": label, "op": op, "args": args, "ok": ok, "out": out, "msg": tok})


def calc_rows():
    P = "D8-REVIT-CENSUS-"
    for lvl, e in [("Ground", "0"), ("first", "0"), (" SECOND ", "0"), ("Roof", "0"), ("Basement", "0"), ("\tFirst\t", "-0.5")]:
        calc(P + "0052", "c1", "base on " + lvl.strip(), "offset", [lvl, e])
    for lvl in ["", "Gro", "Ground2", "Level 1", "Ground First", "Roo f"]:
        calc(P + "0052", "c2", "unknown level " + repr(lvl), "offset", [lvl, "0"])
    for off in ["0", "0.25", "-0.25", "2.75", "-10", "100000", "-100000", "1e-3"]:
        calc(P + "0068", "c1", "offset " + off, "offset", ["First", off])
    for off in ["100000.5", "-100000.5", "nan", "inf", "-inf", "1e6"]:
        calc(P + "0068", "c2", "offset refused " + off, "offset", ["First", off])
    # top constraint
    for a in [("Ground", "0", "First", "0"), ("Ground", "0.5", "Roof", "-1"), ("Basement", "0", "Roof", "0"), ("first", "0", "SECOND", "0.25"),
              ("Ground", "0", "First", "-2.999"), ("Roof", "-6", "Roof", "0"), ("Ground", "-1", "Ground", "0.001")]:
        calc(P + "0053", "c1", "wall between " + "/".join(a), "wallh", list(a))
    for a in [("Ground", "0", "Ground", "0"), ("First", "0", "Ground", "0"), ("Ground", "0", "First", "-3"), ("Ground", "0", "First", "-3.001"),
              ("Ground", "0", "Nowhere", "0"), ("Nowhere", "0", "First", "0"), ("Ground", "nan", "First", "0"), ("Ground", "0", "First", "inf"),
              ("Ground", "100001", "Roof", "0"), ("Ground", "0", "Roof", "-100001")]:
        calc(P + "0053", "c2", "refused " + "/".join(a), "wallh", list(a))
    # unconnected height
    for a in [("Ground", "0", "2.8"), ("Second", "0.5", "3"), ("Basement", "-1", "1e-3"), ("First", "0", "100000"), ("roof", "0", "0.5")]:
        calc(P + "0056", "c1", "wall of height " + a[2], "wallu", list(a))
    for a in [("Ground", "0", "0"), ("Ground", "0", "-1"), ("Ground", "0", "100000.5"), ("Ground", "0", "nan"), ("Ground", "0", "inf"),
              ("Nowhere", "0", "3"), ("Ground", "nan", "3"), ("Ground", "100001", "3")]:
        calc(P + "0056", "c2", "refused " + "/".join(a), "wallu", list(a))
    # sill
    for a in [("Ground", "0.9", "1.2", "3"), ("Ground", "0", "1", "3"), ("First", "0.9", "2.1", "3"), ("second", "1.8", "1.2", "3"), ("Basement", "0.5", "0.5", "1")]:
        calc(P + "0076", "c1", "sill " + "/".join(a), "sill", list(a))
    for a in [("Ground", "-0.001", "1", "3"), ("Ground", "0.9", "2.2", "3"), ("Ground", "1.8", "1.2000001", "3"), ("Ground", "0.9", "0", "3"),
              ("Ground", "0.9", "-1", "3"), ("Nowhere", "0.9", "1", "3"), ("Ground", "nan", "1", "3"), ("Ground", "0.9", "nan", "3"),
              ("Ground", "0.9", "1", "nan"), ("Ground", "inf", "1", "inf"), ("Ground", "0.9", "inf", "inf")]:
        calc(P + "0076", "c2", "sill refused " + "/".join(a), "sill", list(a))
    # paste aligned
    for a in [("Ground", "1.5", "First", "Second"), ("First", "3", "Ground"), ("first", "4.25", "ROOF", " ground "), ("Ground", "0", "Basement", "Roof"), ("Roof", "9", "Second")]:
        calc(P + "0858", "c1", "paste " + "/".join(a), "paste", list(a))
    for a in [("Nowhere", "1", "First"), ("Ground", "nan", "First"), ("Ground", "1"), ("Ground", "1", "Nowhere"), ("Ground", "1", "First", "first"),
              ("Ground", "1", "First", "Nowhere"), ("Ground", "inf", "First")]:
        calc(P + "0858", "c2", "paste refused " + "/".join(a), "paste", list(a))
    # plan cut plane
    for a in [("Ground", "1.2"), ("First", "0"), ("Roof", "5"), ("Ground", "2.999"), ("Basement", "2.5"), ("second", "3.4"), ("Roof", "100"), ("Second", "0.5")]:
        calc(P + "0784", "c1", "plan " + "/".join(a), "plan", list(a))
    for a in [("Ground", "3"), ("Ground", "3.2"), ("Basement", "3"), ("Second", "3.5"), ("Ground", "-0.1"), ("Ground", "nan"), ("Ground", "inf"), ("Nowhere", "1"), ("Roof", "-1"), ("Roof", "nan")]:
        calc(P + "0784", "c2", "plan refused " + "/".join(a), "plan", list(a))
    # space volume
    for a in [("12.5", "Ground", "0", "First", "0"), ("20", "Ground", "0.1", "First", "-0.1"), ("1", "Basement", "0", "Roof", "0"), ("7.25", "First", "0", "Second", "0"), ("100", "Ground", "0", "Roof", "-3")]:
        calc(P + "0300", "c1", "space " + "/".join(a), "space", list(a))
    for a in [("0", "Ground", "0", "First", "0"), ("-1", "Ground", "0", "First", "0"), ("nan", "Ground", "0", "First", "0"), ("inf", "Ground", "0", "First", "0"),
              ("5", "First", "0", "Ground", "0"), ("5", "Ground", "0", "Ground", "0"), ("5", "Nowhere", "0", "First", "0"), ("5", "Ground", "0", "Nowhere", "0"),
              ("5", "Ground", "nan", "First", "0"), ("5", "Ground", "0", "First", "inf")]:
        calc(P + "0300", "c2", "space refused " + "/".join(a), "space", list(a))


# ------------------------------------------------------------------------------------------------ attributes
class AttrSim:
    """runs steps through the oracle AttrModel; a step is (cmd, args)"""

    def __init__(self, row, clause, label):
        self.row, self.clause, self.label = row, clause, label
        self.m = M.AttrModel()
        self.steps = []

    def add(self, cmd, *a):
        m = self.m
        tok = ""
        ok = True
        out = ""
        if cmd == "C":  # kind, name, [(f, v)...], [(mat, th)...]
            kind, name, fields, skins = a
            ok, tok, out = m.create(kind, name, fields, skins)
            args = [kind, name] + [x for fv in fields for x in fv] + ["--"] + [x for s in skins for x in s]
        elif cmd == "F":
            ok, tok = m.setfield(*a); args = list(a)
        elif cmd == "G":
            ok, tok, out = m.describe(a[0], a[1]); args = [a[0], str(a[1])]
        elif cmd == "T":
            ok, tok, out = m.listing(a[0]); args = [a[0]]
        elif cmd == "N":
            ok = True; out = str(len(m.d.get(a[0], []))); args = [a[0]]
        elif cmd == "V":
            out = m.save(); args = []
        elif cmd == "D":
            bad = m.load(a[0]); ok = bad == 0; out = str(bad); args = [a[0]]
        elif cmd == "U":
            ok = m.undo(); out = m.depth(); args = []
        elif cmd == "R":
            ok = m.redo(); out = m.depth(); args = []
        else:  # H: depth
            out = m.depth(); args = []
        self.steps.append({"cmd": cmd, "a": args, "ok": ok, "out": out, "msg": tok})
        return self

    def done(self):
        CASES["attr"].append({"row": self.row, "clause": self.clause, "label": self.label, "steps": self.steps})


def probes(spec):
    """(accepted texts, refused texts) around the bounds of one field, chosen from the spec table"""
    key, kd, df, par = spec
    if kd == "b":
        return ["true", "FALSE", " On ", "off", "1", "0", "\tTrue"], ["", "yes", "2", "tru", "truee", "-1", "no"]
    if kd == "c":
        w = par
        return [w[0], w[-1].upper(), " " + w[1] + " "], ["", w[0] + "x", w[0][:-1] if len(w[0]) > 1 else "zz", "none", w[0] + " " + w[1]]
    if kd == "i":
        lo, hi = par
        # wrap-around digit strings above the upper bound (2^64 plus a bound, 2^63 + 1, 2^65 + 1): every value above hi is refused
        wrap = [str(b) for b in (2 ** 64 + lo, 2 ** 64 + (lo + hi) // 2, 2 ** 64 + hi, 2 ** 63 + 1, 2 ** 65 + 1) if b > hi]
        return [str(lo), str(hi), "+%d" % hi, ("00%d" % lo if lo >= 0 else "-00%d" % -lo), str((lo + hi) // 2)], [str(lo - 1), str(hi + 1), "", "1.5", "1e1", "abc", "- 3", "%d0" % hi, "99999999999999999999", "x5", "%dx" % lo] + wrap
    if kd == "r":
        lo, hi, ex = par
        acc = [g for g in [("%g" % hi), ("%g" % (hi / 2)), "%g" % (lo + (hi - lo) / 4), "+%g" % (hi / 4), " %g " % (hi / 8), "%ge0" % (hi / 4)]]
        if not ex:
            acc.append("%g" % lo)
        else:
            acc.append("%g" % (lo + hi * 0.001))
        if ex or lo > 0:
            pass
        refuse = ["%g" % (hi * 1.001), "%g" % (hi + 1), "", "abc", "1.2.3", ".", "1e", "nan", "inf", "-inf", "1,5", "%gx" % (hi / 2), "x1", "1e0x", "1e999"]
        refuse.append("%g" % (lo - 0.001 * (hi - lo)))
        if ex:
            refuse.append("%g" % lo)
        # nearest doubles around each bound, printed with repr (17 significant digits) so each text parses to exactly that double; the model compares the parsed value to the bounds
        # exactly, so the neighbour inside a bound is accepted and the neighbour outside is refused, and an excluded lower bound itself is refused; a bound of 0 also gets the smallest
        # positive double and 1e-300, a bound away from 0 also gets offsets of 5e-13 of its magnitude on both sides
        edge = [lo, hi, math.nextafter(lo, -math.inf), math.nextafter(lo, math.inf), math.nextafter(hi, math.inf), math.nextafter(hi, -math.inf), lo * (1 - 5e-13), hi * (1 + 5e-13)]
        for b in (lo, hi):
            if b == 0:
                edge += [5e-324, -5e-324, 1e-300, -1e-300]
            else:
                edge += [b - 5e-13 * abs(b), b + 5e-13 * abs(b)]
        for v in edge:
            t = repr(v)
            if t in acc or t in refuse:
                continue
            (acc if M.canon(key, "r", par, t)[0] else refuse).append(t)
        return acc, refuse
    if kd == "k":
        return ["#a1b2c3", "A1B2C3", " #00ff7f ", "000000", "#FFFFFF"], ["", "#12345", "#1234567", "12345g", "#GGGGGG", "##123456", "12 3456"]
    mx, allow = par
    acc = ["X", " padded ", "m" * mx, "a b"]
    refuse = ["m" * (mx + 1), "tab\there", "bell\x07", "del\x7f"]
    if allow:
        acc.append("")
    else:
        refuse.append("")
        refuse.append("   ")
    return acc, refuse


def attr_kind_cases(row, kind, clauses=("c1", "c2", "c3", "c4", "c5", "c6")):
    specs = M.KIND[kind]
    pre = lambda s: s  # composites need building materials first
    def start(clause, label):
        s = AttrSim(row, clause, label)
        if kind == "composite":
            s.add("C", "building_material", "Brick", [("density", "1900")], [])
            s.add("C", "building_material", "Wool", [("category", "insulation")], [])
        return s
    skin_set = [("brick", "1.25"), ("Wool", "0.75")] if kind == "composite" else []
    if "c1" in clauses:
        s = start("c1", "defaults and index order")
        s.add("C", kind, "First", [], skin_set).add("G", kind, 1).add("C", kind, "Second", [], skin_set).add("G", kind, 2).add("N", kind).add("T", kind)
        if kind == "composite":
            s.add("C", kind, "Thick", [], [("Brick", "10"), ("Brick", "0.0001"), ("Wool", "3.5")]).add("G", kind, 3)
        s.done()
    if "c2" in clauses:
        for key, kd, df, par in specs:
            acc, _ = probes((key, kd, df, par))
            s = start("c2", "accepted texts of " + key)
            for i, t in enumerate(acc):
                s.add("C", kind, "acc%d" % i, [(key, t)], skin_set).add("G", kind, (len(s.m.d[kind])))
            s.done()
        if not specs:
            s = start("c2", "skins accepted")
            for i, sk in enumerate([[("Brick", "10")], [("brick", "0.0001")], [("Wool", "1e-1"), ("WOOL", "2")], [("Brick", " 0.5 ")], [("Brick", "1")] * 24]):
                s.add("C", kind, "acc%d" % i, [], sk).add("G", kind, len(s.m.d[kind]))
            s.done()
    if "c3" in clauses:
        for key, kd, df, par in specs:
            _, ref = probes((key, kd, df, par))
            s = start("c3", "refused texts of " + key)
            s.add("C", kind, "base", [], skin_set)
            for i, t in enumerate(ref):
                s.add("C", kind, "bad%d" % i, [(key, t)], skin_set).add("N", kind).add("V").add("F", kind, "base", key, t).add("G", kind, 1)
            s.done()
        s = start("c3", "unknown and partial")
        s.add("C", kind, "base", [], skin_set)
        first = specs[0][0] if specs else None
        s.add("C", kind, "x1", [("nosuch", "1")], skin_set).add("C", kind, "x2", ([(first, "1")] if first else []) + [("nosuch", "1")], skin_set)
        s.add("C", kind, "x3", [("Name", "1")], skin_set)
        if len(specs) > 1:
            s.add("C", kind, "x4", [(specs[0][0], probes(specs[0])[0][0]), (specs[1][0], probes(specs[1])[1][0])], skin_set)
            s.add("C", kind, "x5", [(specs[1][0], probes(specs[1])[1][0]), (specs[0][0], probes(specs[0])[0][0])], skin_set)
        s.add("C", kind, "x6", [], [("Brick", "1")] if kind != "composite" else [])
        s.add("N", kind).add("V").add("F", kind, "nobody", "x", "1").add("F", kind, "base", "nosuch", "1").add("F", "nosuch", "base", "x", "1").add("G", kind, 0).add("G", kind, 2).add("G", "nosuch", 1)
        if kind == "composite":
            for lab, sk in [("no skins", []), ("25 skins", [("Brick", "1")] * 25), ("unknown material", [("Zinc", "1")]), ("thickness 0", [("Brick", "0")]),
                            ("thickness over", [("Brick", "10.001")]), ("thickness text", [("Brick", "x")]), ("second skin bad", [("Brick", "1"), ("Zinc", "1")]),
                            ("empty material", [("", "1")]), ("material name of a layer kind", [("Brick ", "1"), ("Wool", "")])]:
                s.add("C", kind, "skin " + lab, [], sk).add("N", kind)
        s.done()
    if "c4" in clauses:
        s = start("c4", "index range")
        s.add("G", kind, 0).add("G", kind, 1)
        s.add("C", kind, "One", [], skin_set).add("G", kind, 0).add("G", kind, 1).add("G", kind, 2).add("G", kind, -1).add("G", kind, 100)
        s.add("C", kind, "Two", [], skin_set).add("G", kind, 2).add("G", kind, 3).add("N", "nosuch").add("G", "nosuch", 1).add("G", "", 1).add("G", kind.upper(), 1)
        s.done()
    if "c5" in clauses:
        s = start("c5", "save and load")
        for i in range(3):
            fl = [(k, probes((k, kd, df, par))[0][min(i, len(probes((k, kd, df, par))[0]) - 1)]) for k, kd, df, par in specs]
            s.add("C", kind, "rec %d" % i, fl, skin_set)
        saved = s.m.save()
        s.add("V").add("U").add("D", saved).add("H").add("R").add("V").add("G", kind, 1).add("G", kind, 3).add("U").add("H")
        s.add("D", saved.rstrip("\n")).add("N", kind).add("V")
        s.add("D", saved + "x").add("N", kind)
        junk = saved + "nosuchkind|a||\nonlyone\n" + kind + "|dup|" + "|\n" + kind + "|DUP|" + "|\n" + kind + "|bad;name||\n"
        s.add("D", junk).add("N", kind).add("V")
        s.add("D", "").add("N", kind)
        s.done()
    if "c6" in clauses and specs:
        s = start("c6", "field change, undo and redo")
        s.add("C", kind, "Rec", [], skin_set)
        for key, kd, df, par in specs:
            acc, _ = probes((key, kd, df, par))
            alt = [t for t in acc if M.canon(key, kd, par, t)[1] != df][0]
            s.add("F", kind, " rec ", key, alt).add("G", kind, 1).add("H").add("F", kind, "REC", key, alt).add("H").add("U").add("G", kind, 1).add("R").add("G", kind, 1)
        s.add("U").add("U").add("H").add("F", kind, "Rec", specs[0][0], probes(specs[0])[1][0]).add("H").add("R").add("H")
        k0, kd0, df0, par0 = specs[0]
        a0, _ = probes(specs[0])
        alt = [t for t in a0 if M.canon(k0, kd0, par0, t)[1] != df0][0]
        s.add("F", kind, "Rec", k0, alt).add("F", kind, "Rec", k0, df0).add("U").add("F", kind, "Rec", k0, df0).add("R").add("H")
        s.done()


def attr_create_cases(row, kind):
    specs = M.KIND[kind]
    skin = [("Brick", "0.2")] if kind == "composite" else []
    def start(clause, label):
        s = AttrSim(row, clause, label)
        if kind == "composite":
            s.add("C", "building_material", "Brick", [], [])
        return s
    s = start("c1", "indices follow the count")
    for i, n in enumerate(["Alpha", "Beta", "Gamma"]):
        s.add("C", kind, n, [], skin).add("N", kind)
    s.add("T", kind).add("T", "nosuch").add("V")
    if kind != "layer":
        s.add("C", "layer", "Alpha", [], []).add("T", "layer").add("T", kind)
    s.done()
    s = start("c2", "names")
    for lab, n in [("trimmed", "  Wall  "), ("duplicate letters", "WALL"), ("duplicate trimmed", " wall"), ("empty", ""), ("blank", "   "), ("63 bytes", "n" * 63), ("64 bytes", "n" * 64),
                   ("bar", "a|b"), ("equals", "a=b"), ("semicolon", "a;b"), ("comma", "a,b"), ("control", "a\x01b"), ("delete", "a\x7fb"), ("tab inside", "a\tb"), ("spaces inside", "a b c")]:
        s.add("C", kind, n, [], skin).add("N", kind)
    s.add("T", kind).add("V").done()
    s = start("c3", "fields at creation")
    if specs:
        key, kd, df, par = specs[-1]
        acc, ref = probes(specs[-1])
        s.add("C", kind, "ok", [(key, acc[0])], skin).add("G", kind, len(s.m.d[kind]))
        s.add("C", kind, "bad", [(key, ref[0])], skin).add("N", kind)
        s.add("C", kind, "two", [(specs[0][0], probes(specs[0])[0][0]), (key, acc[0])], skin).add("G", kind, len(s.m.d[kind]))
        s.add("C", kind, "unknown", [("nosuch", "1")], skin).add("C", kind, "partial", [(specs[0][0], probes(specs[0])[0][0]), ("nosuch", "1")], skin).add("N", kind).add("V")
    else:
        for lab, sk in [("no skins", []), ("unknown material", [("Zinc", "1")]), ("thin", [("Brick", "0")]), ("thick", [("Brick", "10.5")]), ("24", [("Brick", "0.5")] * 24), ("25", [("Brick", "0.5")] * 25)]:
            s.add("C", kind, lab, [], sk).add("N", kind)
        s.add("C", kind, "plain", [], skin).add("G", kind, len(s.m.d[kind])).add("V")
    s.done()
    s = start("c4", "undo and redo of creation")
    s.add("U").add("C", kind, "One", [], skin).add("C", kind, "Two", [], skin).add("U").add("N", kind).add("T", kind).add("U").add("U").add("N", kind).add("R").add("N", kind)
    s.add("C", kind, "Three", [], skin).add("R").add("H").add("U").add("C", kind, "Two", [], skin).add("G", kind, 1 + (0 if kind != "composite" else 0)).add("H")
    s.done()
    s = start("c5", "load counts the lines refused")
    s.add("C", kind, "Keep", [], skin).add("V")
    saved = s.m.save()
    s.add("D", saved + "\n" + kind + "|X|" + ("nosuch=1" if specs else "") + "|\nbroken line\n").add("N", kind).add("T", kind).add("D", saved).add("G", kind, 1).add("U")
    s.done()


def attr_generic_cases(row, mode):
    """mode 'get' (read each kind by index) or 'create' (create in each kind)"""
    s = AttrSim(row, "c1", "every kind")
    for kind, specs in M.KINDS:
        if kind == "composite":
            s.add("C", "building_material", "Brick", [], [])
        sk = [("brick", "0.25")] if kind == "composite" else []
        fl = [(specs[0][0], probes(specs[0])[0][0])] if specs else []
        s.add("C", kind, "one", fl, sk).add("C", kind, "two", [], sk).add("G", kind, 1).add("G", kind, 2).add("T", kind).add("N", kind)
    s.done()
    s = AttrSim(row, "c2", "refusals")
    s.add("C", "nosuch", "a", [], []).add("C", "", "a", [], []).add("C", "Layer", "a", [], []).add("G", "nosuch", 1).add("G", "layer", 1).add("G", "layer", 0)
    s.add("C", "layer", "a", [], []).add("G", "layer", 2).add("C", "layer", "a", [], []).add("C", "fill", "a", [], []).add("N", "fill").add("T", "fill")
    s.add("V").add("U").add("U").add("U").add("R").add("R").add("R").done()
    s = AttrSim(row, "c3", "undo and redo across kinds")
    s.add("C", "layer", "a", [], []).add("C", "fill", "b", [], []).add("C", "line", "c", [], []).add("U").add("N", "line").add("N", "fill").add("U").add("N", "fill").add("G", "fill", 1).add("G", "layer", 1).add("R").add("R").add("N", "line").add("G", "line", 1).add("H")
    s.done()


def attr_list_cases(row):
    s = AttrSim(row, "c1", "lists in index order")
    for kind, specs in M.KINDS:
        if kind == "composite":
            s.add("C", "building_material", "Brick", [], [])
        s.add("T", kind)
        for n in ("b", "A", "c"):
            s.add("C", kind, n, [], [("Brick", "1")] if kind == "composite" else [])
        s.add("T", kind)
    s.done()
    s = AttrSim(row, "c2", "unknown kinds")
    for k in ("", "nosuch", "Layer", "layers", " layer", "layer "):
        s.add("T", k)
    s.add("C", "layer", "a", [], []).add("T", "layer").add("T", "Layer").done()
    s = AttrSim(row, "c3", "kinds are independent and survive load")
    s.add("C", "layer", "x", [], []).add("C", "layer", "y", [], []).add("C", "fill", "x", [], []).add("T", "layer").add("T", "fill").add("T", "line")
    saved = s.m.save()
    s.add("D", saved).add("T", "layer").add("T", "fill").add("U").add("D", "").add("T", "layer").done()


# ------------------------------------------------------------------------------------------------ properties
class PropSim:
    def __init__(self, row, clause, label):
        self.row, self.clause, self.label = row, clause, label
        self.m = M.PropModel()
        self.steps = []

    def add(self, cmd, *a):
        m = self.m
        tok = ""
        ok = True
        out = ""
        if cmd == "D":
            ok, tok = m.define(a[0], a[1] == "multi", list(a[2])); args = [a[0], a[1]] + list(a[2])
        elif cmd == "S":
            ok, tok = m.setv(*a); args = list(a)
        elif cmd == "G":
            ok, tok, out = m.getv(*a); args = list(a)
        else:
            ok, tok, out = m.describe(a[0]); args = list(a)
        self.steps.append({"cmd": cmd, "a": args, "ok": ok, "out": out, "msg": tok})
        return self

    def done(self):
        CASES["prop"].append({"row": self.row, "clause": self.clause, "label": self.label, "steps": self.steps})


def prop_rows():
    P = "D8-ARCHICAD-CENSUS-"
    OPTS = ["Red", "Green", "Blue"]
    r = P + "0582"
    s = PropSim(r, "c3", "one pick")
    s.add("D", "Colour", "single", OPTS)
    for t in ["Red", "green", " BLUE ", "\tred"]:
        s.add("S", "w1", "colour", t).add("G", "w1", "Colour")
    s.add("S", "w2", "COLOUR", "Green").add("G", "w2", "colour").add("G", "w1", "colour").add("G", "w3", "colour").done()
    s = PropSim(r, "c3", "refused picks")
    s.add("D", "Colour", "single", OPTS).add("S", "w1", "colour", "Green")
    for t in ["", "  ", "Yellow", "Red,Green", "Gree", "Greens", "Red,", ",Red", "Red Green"]:
        s.add("S", "w1", "colour", t).add("G", "w1", "colour")
    s.add("S", "w1", "other", "Red").add("S", "", "colour", "Red").add("S", "a|b", "colour", "Red").add("G", "w1", "other").done()
    s = PropSim(r, "c3", "options with commas in other properties")
    s.add("D", "Size", "single", ["S", "M", "L"]).add("D", "Colour", "single", OPTS)
    s.add("S", "w1", "Size", "m").add("S", "w1", "Colour", "blue").add("G", "w1", "Size").add("G", "w1", "Colour").add("S", "w1", "Size", "Blue").add("G", "w1", "Size").done()
    r = P + "0582"
    s = PropSim(r, "c3", "several picks in option order")
    s.add("D", "Tags", "multi", ["a", "b", "c", "d"])
    for t in ["a", "c, a", " d , b,c", "A,B,C,D", "d,c,b,a", ""]:
        s.add("S", "w1", "tags", t).add("G", "w1", "Tags")
    s.add("S", "w2", "Tags", "b").add("G", "w1", "Tags").add("G", "w2", "Tags").add("G", "w9", "Tags").done()
    s = PropSim(r, "c3", "refused picks")
    s.add("D", "Tags", "multi", ["a", "b", "c"]).add("S", "w1", "tags", "a,b")
    for t in ["a,a", "A, a", "a,x", "x", "a,,b", "a,", ",a", " , ", "a b", "a;b"]:
        s.add("S", "w1", "tags", t).add("G", "w1", "tags")
    s.done()
    s = PropSim(r, "c3", "a single and a multiple property side by side")
    s.add("D", "One", "single", ["a", "b"]).add("D", "Many", "multi", ["a", "b"])
    s.add("S", "w", "One", "a").add("S", "w", "Many", "b,a").add("G", "w", "One").add("G", "w", "Many").add("S", "w", "One", "a,b").add("S", "w", "Many", "").add("G", "w", "One").add("G", "w", "Many").done()
    r = P + "0581"
    s = PropSim(r, "c1", "definition read back")
    s.add("D", " Colour ", "single", ["Red", " Green ", "Blue"]).add("E", "colour").add("E", " COLOUR ").add("D", "Tags", "multi", ["z", "y"]).add("E", "Tags").add("E", "Colour").done()
    s = PropSim(r, "c2", "refused definitions")
    s.add("D", "Colour", "single", ["Red"])
    for lab, n, k, o in [("same name", "Colour", "multi", ["a"]), ("same name letters", "COLOUR", "single", ["a"]), ("empty name", "", "single", ["a"]), ("bad name", "a|b", "single", ["a"]),
                         ("no options", "N1", "single", []), ("65 options", "N2", "multi", ["o%d" % i for i in range(65)]), ("64 options", "N3", "multi", ["o%d" % i for i in range(64)]),
                         ("option twice", "N4", "single", ["a", "A"]), ("option twice blanks", "N5", "single", ["a", " a "]), ("empty option", "N6", "single", ["a", ""]),
                         ("option with comma", "N7", "multi", ["a,b"]), ("option too long", "N8", "single", ["o" * 64]), ("option 63", "N9", "single", ["o" * 63])]:
        s.add("D", n, k, o).add("E", n)
    s.done()
    s = PropSim(r, "c3", "unknown property")
    s.add("E", "nothing").add("E", "").add("D", "Colour", "single", ["Red"]).add("E", "Colou").add("E", "Colours").done()
    r = P + "0582"
    s = PropSim(r, "c1", "value of a property on an element")
    s.add("D", "Colour", "single", OPTS).add("D", "Tags", "multi", ["a", "b"]).add("G", "w1", "Colour").add("G", "w1", "Tags")
    s.add("S", "w1", "Colour", "red").add("S", "w1", "Tags", "b,a").add("G", "w1", "Colour").add("G", "w1", "Tags").add("G", " w1 ", "colour").add("G", "W1", "Colour").add("S", "w1", "Colour", "bogus").add("G", "w1", "Colour").done()
    s = PropSim(r, "c2", "refusals")
    s.add("D", "Colour", "single", OPTS)
    for e, p in [("", "Colour"), ("  ", "Colour"), ("a|b", "Colour"), ("w1", "Nothing"), ("w1", ""), ("a" * 64, "Colour"), ("a" * 63, "Colour")]:
        s.add("G", e, p)
    s.done()


# ------------------------------------------------------------------------------------------------ schedules
def sched(row, clause, label, kind, els):
    """els: list of tuples as the oracle takes them; the C++ side gets every field as text"""
    f = {"wall": M.s_wall, "open": M.s_open, "zone": lambda e: M.s_poly(e, False), "slab": lambda e: M.s_poly(e, True), "col": M.s_col, "beam": M.s_beam}[kind]
    ok, tok, out = f(els)
    def txt(x):
        if isinstance(x, float):
            return repr(x)
        if isinstance(x, list):
            return ",".join(("%s %s" % (repr(float(p[0])), repr(float(p[1]))) if isinstance(p, tuple) else repr(float(p))) for p in x)
        return str(x)
    CASES["sched"].append({"row": row, "clause": clause, "label": label, "kind": kind, "els": [[txt(x) for x in e] for e in els], "ok": ok, "out": out, "msg": tok})


def sched_rows():
    P = "D8-ARCHICAD-CENSUS-"
    r = P + "0692"
    sched(r, "c1", "two walls sorted by id", "wall", [("w2", 4.0, 2.5, 0.2, [1.5, 0.5]), ("w1", 10.0, 3.0, 0.3, [])])
    sched(r, "c1", "one wall with many openings", "wall", [("Wall A", 7.25, 2.8, 0.15, [1.89, 2.1, 0.0])])
    sched(r, "c1", "ids order by bytes", "wall", [("b", 1.0, 1.0, 1.0, []), ("B", 2.0, 1.0, 1.0, []), ("a", 3.0, 1.0, 1.0, []), ("10", 1.0, 2.0, 1.0, []), ("9", 1.0, 3.0, 1.0, [])])
    sched(r, "c4", "no walls", "wall", [])
    sched(r, "c1", "ids differing in letter case order by bytes", "wall", [("b", 1.0, 1.0, 1.0, []), ("A", 2.0, 1.0, 1.0, []), ("C", 3.0, 1.0, 1.0, [])])
    sched(r, "c3", "openings fill the face", "wall", [("w", 2.0, 3.0, 0.1, [2.0, 4.0])])
    sched(r, "c3", "openings just over", "wall", [("w", 2.0, 3.0, 0.1, [2.0, 4.001])])
    sched(r, "c3", "dimension limit", "wall", [("w", 1000000.0, 1000000.0, 1000000.0, [])])
    sched(r, "c3", "dimension over limit", "wall", [("w", 1000000.5, 1.0, 1.0, [])])
    sched(r, "c3", "tiny dimensions", "wall", [("w", 1e-9, 1e-9, 1e-9, [])])
    for lab, e in [("zero length", ("w", 0.0, 1.0, 1.0, [])), ("negative height", ("w", 1.0, -1.0, 1.0, [])), ("zero thickness", ("w", 1.0, 1.0, 0.0, [])),
                   ("nan length", ("w", float("nan"), 1.0, 1.0, [])), ("inf thickness", ("w", 1.0, 1.0, float("inf"), [])), ("negative opening", ("w", 1.0, 1.0, 1.0, [-0.1])),
                   ("nan opening", ("w", 1.0, 1.0, 1.0, [float("nan")])), ("empty id", ("", 1.0, 1.0, 1.0, [])), ("id with bar", ("a|b", 1.0, 1.0, 1.0, []))]:
        sched(r, "c2", lab, "wall", [("ok", 1.0, 1.0, 1.0, []), e])
    sched(r, "c2", "same id twice", "wall", [("w", 1.0, 1.0, 1.0, []), ("W", 1.0, 1.0, 1.0, [])])
    r = P + "0691"
    sched(r, "c1", "doors and windows", "open", [("w1", "window", 1.2, 1.5, 3), ("d1", "door", 0.9, 2.1, 1), ("d2", "Door", 1.8, 2.1, 2)])
    sched(r, "c1", "windows only", "open", [("a", " WINDOW ", 0.6, 0.6, 999)])
    sched(r, "c4", "nothing listed", "open", [])
    sched(r, "c1", "ids differing in letter case order by bytes", "open", [("b", "door", 1.0, 1.0, 1), ("A", "window", 2.0, 1.0, 2), ("C", "door", 3.0, 1.0, 3)])
    sched(r, "c3", "count limits", "open", [("a", "door", 1.0, 1.0, 1), ("b", "door", 1.0, 1.0, 999)])
    for lab, e in [("count 0", ("b", "door", 1.0, 1.0, 0)), ("count 1000", ("b", "door", 1.0, 1.0, 1000)), ("count negative", ("b", "door", 1.0, 1.0, -1)),
                   ("type gate", ("b", "gate", 1.0, 1.0, 1)), ("empty type", ("b", "", 1.0, 1.0, 1)), ("zero width", ("b", "door", 0.0, 1.0, 1)), ("negative height", ("b", "door", 1.0, -1.0, 1)),
                   ("nan width", ("b", "door", float("nan"), 1.0, 1)), ("width over limit", ("b", "door", 1000000.5, 1.0, 1)), ("bad id", ("b;", "door", 1.0, 1.0, 1))]:
        sched(r, "c2", lab, "open", [("a", "door", 1.0, 1.0, 1), e])
    sched(r, "c2", "same id twice", "open", [("A", "door", 1.0, 1.0, 1), ("a", "window", 1.0, 1.0, 1)])
    r = P + "0693"
    sq = [(0.0, 0.0), (4.0, 0.0), (4.0, 3.0), (0.0, 3.0)]
    sched(r, "c1", "rectangle both orientations", "zone", [("z2", sq, 2.5), ("z1", list(reversed(sq)), 3.0)])
    sched(r, "c1", "triangle", "zone", [("t", [(0.0, 0.0), (3.0, 0.0), (0.0, 4.0)], 2.4)])
    sched(r, "c1", "L shape", "zone", [("L", [(0.0, 0.0), (6.0, 0.0), (6.0, 2.0), (2.0, 2.0), (2.0, 5.0), (0.0, 5.0)], 2.7)])
    sched(r, "c1", "far from the origin", "zone", [("far", [(1000.5, 2000.25), (1004.5, 2000.25), (1004.5, 2003.25), (1000.5, 2003.25)], 3.0)])
    sched(r, "c1", "concave with a dent", "zone", [("c", [(0.0, 0.0), (5.0, 0.0), (5.0, 5.0), (3.0, 5.0), (3.0, 2.0), (2.0, 2.0), (2.0, 5.0), (0.0, 5.0)], 1.5)])
    sched(r, "c4", "no zones", "zone", [])
    sched(r, "c1", "ids differing in letter case order by bytes", "zone", [("b", sq, 2.0), ("A", [(0.0, 0.0), (3.0, 0.0), (0.0, 4.0)], 3.0), ("C", sq, 1.0)])
    sched(r, "c3", "height at the limit", "zone", [("a", sq, 1000000.0)])
    sched(r, "c3", "height over the limit", "zone", [("a", sq, 1000000.5)])
    sched(r, "c3", "vertex at the limit", "zone", [("a", [(0.0, 0.0), (1000000.0, 0.0), (0.0, 1000000.0)], 1.0)])
    sched(r, "c3", "vertex over the limit", "zone", [("a", [(0.0, 0.0), (1000000.5, 0.0), (0.0, 1.0)], 1.0)])
    sched(r, "c3", "negative vertex over the limit", "zone", [("a", [(0.0, 0.0), (1.0, 0.0), (0.0, -1000000.5)], 1.0)])
    sched(r, "c3", "200 vertices", "zone", [("a", [(float(i), float((i * i) % 7) + 100.0 * i) for i in range(200)], 1.0)])
    sched(r, "c3", "201 vertices", "zone", [("a", [(float(i), float((i * i) % 7) + 100.0 * i) for i in range(201)], 1.0)])
    for lab, e in [("two vertices", ("b", [(0.0, 0.0), (1.0, 1.0)], 1.0)), ("collinear", ("b", [(0.0, 0.0), (1.0, 1.0), (2.0, 2.0)], 1.0)),
                   ("nan vertex", ("b", [(0.0, 0.0), (float("nan"), 1.0), (2.0, 5.0)], 1.0)), ("zero height", ("b", sq, 0.0)),
                   ("negative height", ("b", sq, -1.0)), ("bad id", ("", sq, 1.0))]:
        sched(r, "c2", lab, "zone", [("a", sq, 1.0), e])
    r = P + "0696"
    sched(r, "c1", "slabs", "slab", [("s2", sq, 0.25), ("s1", [(0.0, 0.0), (10.0, 0.0), (10.0, 6.5), (0.0, 6.5)], 0.3)])
    sched(r, "c1", "triangle slab", "slab", [("t", [(0.0, 0.0), (6.0, 0.0), (0.0, 8.0)], 0.18)])
    sched(r, "c4", "no slabs", "slab", [])
    sched(r, "c1", "ids differing in letter case order by bytes", "slab", [("b", sq, 0.2), ("A", [(0.0, 0.0), (3.0, 0.0), (0.0, 4.0)], 0.3), ("C", sq, 0.1)])
    sched(r, "c3", "thickness limits", "slab", [("a", sq, 1000000.0), ("b", sq, 1e-6)])
    for lab, e in [("thickness over", ("b", sq, 1000000.5)), ("thickness zero", ("b", sq, 0.0)), ("collinear", ("b", [(0.0, 0.0), (1.0, 0.0), (3.0, 0.0)], 1.0)),
                   ("too few vertices", ("b", [(0.0, 0.0), (1.0, 0.0)], 1.0)), ("inf thickness", ("b", sq, float("inf")))]:
        sched(r, "c2", lab, "slab", [("a", sq, 1.0), e])
    sched(r, "c2", "same id twice", "slab", [("a", sq, 1.0), ("A", sq, 1.0)])
    r = P + "0694"
    sched(r, "c1", "rect and round", "col", [("c2", "round", 0.4, 0.0, 3.0), ("c1", "rect", 0.3, 0.5, 2.8), ("c3", " Round ", 1.0, 0.0, 1.0)])
    sched(r, "c4", "no columns", "col", [])
    sched(r, "c1", "ids differing in letter case order by bytes", "col", [("b", "rect", 0.3, 0.5, 2.8), ("A", "round", 0.4, 0.0, 3.0), ("C", "rect", 0.2, 0.2, 2.0)])
    sched(r, "c3", "limits", "col", [("a", "rect", 1000000.0, 1.0, 1000000.0), ("b", "round", 1e-3, 0.0, 1e-3)])
    for lab, e in [("round with second size", ("b", "round", 0.4, 0.1, 3.0)), ("rect without depth", ("b", "rect", 0.4, 0.0, 3.0)), ("zero height", ("b", "rect", 0.4, 0.4, 0.0)),
                   ("shape oval", ("b", "oval", 0.4, 0.4, 3.0)), ("empty shape", ("b", "", 0.4, 0.4, 3.0)), ("zero diameter", ("b", "round", 0.0, 0.0, 3.0)),
                   ("nan width", ("b", "rect", float("nan"), 0.4, 3.0)), ("width over", ("b", "rect", 1000000.5, 0.4, 3.0)), ("height over", ("b", "round", 0.4, 0.0, 1000000.5)),
                   ("negative depth", ("b", "rect", 0.4, -0.4, 3.0))]:
        sched(r, "c2", lab, "col", [("a", "rect", 0.3, 0.3, 3.0), e])
    sched(r, "c2", "same id twice", "col", [("a", "rect", 0.3, 0.3, 3.0), ("A", "rect", 0.3, 0.3, 3.0)])
    r = P + "0695"
    sched(r, "c1", "beams", "beam", [("b2", [0.0, 0.0, 3.0, 4.0, 0.0, 3.0], 0.2, 0.4), ("b1", [0.0, 0.0, 0.0, 3.0, 4.0, 12.0], 0.3, 0.3)])
    sched(r, "c1", "negative direction and far point", "beam", [("b", [10.0, -5.0, 2.5, -2.0, -5.0, 2.5], 0.25, 0.5)])
    sched(r, "c1", "all coordinates differ", "beam", [("b", [1.0, 2.0, 3.0, 4.0, 6.0, 15.0], 0.5, 0.25), ("a", [-1.0, 2.0, -3.0, 3.0, -1.0, 9.0], 0.1, 0.2)])
    sched(r, "c4", "no beams", "beam", [])
    sched(r, "c1", "ids differing in letter case order by bytes", "beam", [("b", [0.0, 0.0, 0.0, 3.0, 4.0, 0.0], 0.2, 0.4), ("A", [0.0, 0.0, 0.0, 0.0, 0.0, 2.0], 0.3, 0.3), ("C", [1.0, 1.0, 1.0, 1.0, 1.0, 5.0], 0.1, 0.1)])
    sched(r, "c3", "limits", "beam", [("a", [-1000000.0, 0.0, 0.0, 1000000.0, 0.0, 0.0], 1000000.0, 1e-3)])
    for lab, e in [("zero length", ("b", [1.0, 1.0, 1.0, 1.0, 1.0, 1.0], 0.2, 0.2)), ("end over limit", ("b", [0.0, 0.0, 0.0, 1000000.5, 0.0, 0.0], 0.2, 0.2)),
                   ("z over limit", ("b", [0.0, 0.0, -1000000.5, 0.0, 0.0, 0.0], 0.2, 0.2)), ("nan coordinate", ("b", [0.0, float("nan"), 0.0, 1.0, 0.0, 0.0], 0.2, 0.2)),
                   ("zero width", ("b", [0.0, 0.0, 0.0, 1.0, 0.0, 0.0], 0.0, 0.2)), ("negative depth", ("b", [0.0, 0.0, 0.0, 1.0, 0.0, 0.0], 0.2, -0.2)),
                   ("depth over", ("b", [0.0, 0.0, 0.0, 1.0, 0.0, 0.0], 0.2, 1000000.5))]:
        sched(r, "c2", lab, "beam", [("a", [0.0, 0.0, 0.0, 1.0, 0.0, 0.0], 0.2, 0.2), e])
    sched(r, "c2", "same id twice", "beam", [("a", [0.0, 0.0, 0.0, 1.0, 0.0, 0.0], 0.2, 0.2), (" A", [0.0, 0.0, 0.0, 1.0, 0.0, 0.0], 0.2, 0.2)])


# ------------------------------------------------------------------------------------------------ export and import
def table(row, clause, label, name, head, rows, totals):
    CASES["table"].append({"row": row, "clause": clause, "label": label, "name": name, "head": head, "rows": rows, "totals": totals,
                           "csv": M.to_csv(head, rows, totals), "xml": M.to_xml(name, head, rows, totals), "html": M.to_html(name, head, rows, totals)})


def export_rows():
    P = "D8-ARCHICAD-CENSUS-"
    ok, tok, d = M.s_wall([("w2", 4.0, 2.5, 0.2, [1.5, 0.5]), ("w1", 10.0, 3.0, 0.3, [])])
    lines = d.split("\n")
    head = lines[1][2:].split("|")
    rows = [l[2:].split("|") for l in lines if l.startswith("R|")]
    totals = [l[2:].split("|") for l in lines if l.startswith("T|")]
    for r in (P + "0249", P + "0250", P + "0251"):
        table(r, "c1", "a wall schedule", "Wall Schedule", head, rows, totals)
        table(r, "c1", "one cell", "S", ["a"], [["1"]], [])
        table(r, "c2", "special characters", "T <&> \"q\" 'a'", ["id", "note, with comma", "q\"uote"], [["a,b", "say \"hi\"", "line\nbreak"], ["<tag>&amp;", "it's", "x\r\ny"], ["plain", "", " lead and trail "]], [["TOTAL", "5", "'"]])
        table(r, "c2", "lone CR and apostrophes in the header", "H'n", ["it's", "a<b&c", "q\"x\"", "'"], [["one\rtwo", "a'b", ">", "&"], ["\r", "", "x", "'"]], [["tot'al", "\r", "", "<"]])
        table(r, "c2", "header with a lone CR", "Hcr", ["a\rb", "c"], [["1", "2"]], [])
        table(r, "c3", "no total rows", "No totals", ["a", "b"], [["1", "2"], ["3", "4"]], [])
        table(r, "c3", "no rows, only totals", "Only totals", ["a", "b"], [], [["T", "9"]])
        table(r, "c3", "header only", "Empty", ["a", "b", "c"], [], [])
        table(r, "c3", "empty cells", "Empty cells", ["a", "b"], [["", ""], ["x", ""]], [["", "z"]])
        table(r, "c4", "non-ascii text", "Caf\u00e9", ["\u00e9"], [["\u00fc\u00df"]], [])
    # more cells than head or fewer: xml only walks the shared length; keep rows as long as the head for csv/html equality
    table(P + "0250", "c4", "unequal row lengths", "Ragged", ["a", "b"], [["1", "2", "3"], ["4"]], [["t"]])


def import_case(row, clause, label, text, token=None):
    ok, tok, out = M.import_csv(text)
    if not ok and token:
        tok = token  # the position of a bad quote is stated by hand: python's reader does not report it
    CASES["imp"].append({"row": row, "clause": clause, "label": label, "text": text, "ok": ok, "out": out, "msg": tok})


def import_rows():
    r = "D8-ARCHICAD-CENSUS-0343"
    ok, tok, d = M.s_poly([("z", [(0.0, 0.0), (4.0, 0.0), (4.0, 3.0), (0.0, 3.0)], 2.5)], False)
    lines = d.split("\n")
    head, rows, totals = lines[1][2:].split("|"), [l[2:].split("|") for l in lines if l.startswith("R|")], [l[2:].split("|") for l in lines if l.startswith("T|")]
    import_case(r, "c1", "an exported schedule", M.to_csv(head, rows, totals))
    import_case(r, "c1", "plain text with LF", "a,b,c\n1,2,3\n4,5,6\n")
    import_case(r, "c1", "single column", "h\nx\ny\n")
    import_case(r, "c1", "header only", "a,b\r\n")
    import_case(r, "c2", "quoted fields", 'id,note\r\n"a,b","say ""hi"""\r\n"multi\r\nline",x\r\n')
    import_case(r, "c2", "quoted header", '"a b","c,d"\n1,2\n')
    import_case(r, "c2", "quoted empty field", 'a,b\n"",x\n')
    import_case(r, "c2", "quote inside an unquoted field", 'a,b\nx"y,z\n')
    import_case(r, "c2", "quoted field with LF inside", 'a\n"l1\nl2"\n')
    import_case(r, "c3", "no final newline", "a,b\n1,2")
    import_case(r, "c3", "blank lines skipped", "a,b\n\n1,2\n\n\n3,4\n")
    import_case(r, "c3", "empty fields", "a,b,c\n,,\n1,,3\n")
    import_case(r, "c3", "trailing comma gives an empty field", "a,b,\n1,2,\n")
    import_case(r, "c3", "spaces kept", " a , b \n 1 , 2 \n")
    import_case(r, "c3", "empty quoted last line", 'a\n""')
    import_case(r, "c4", "empty text", "")
    import_case(r, "c4", "only blank lines", "\n\n")
    import_case(r, "c4", "short record", "a,b,c\n1,2\n")
    import_case(r, "c4", "long record", "a,b\n1,2,3\n")
    import_case(r, "c4", "unclosed quote", 'a,b\n"1,2\n', "not closed")
    import_case(r, "c4", "text after closing quote", 'a,b\n"1"x,2\n', "in line 2")
    import_case(r, "c4", "text after closing quote after a quoted line break", 'a,b\n"x\ny",1\n"z"w,2\n', "in line 4")
    import_case(r, "c4", "text after closing quote after blank lines", 'a,b\n\n\n1,"2"x\n', "in line 4")
    import_case(r, "c4", "text after closing quote after CR LF ends", 'a,b\r\n1,2\r\n"3"x,4\r\n', "in line 3")
    import_case(r, "c4", "text after closing quote in the header", '"a"b,c\n', "in line 1")
    import_case(r, "c3", "doubled quote as the very last characters", 'a\n"x"""')
    import_case(r, "c4", "doubled quote then end of text", 'a\n"x""', "not closed")
    import_case(r, "c3", "leading CR LF", "\r\na,b\r\n1,2\r\n")
    import_case(r, "c3", "single column without final newline", "h\nx")
    import_case(r, "c3", "several records, last without newline", "a,b\n1,2\n3,4")
    import_case(r, "c3", "quoted field then end of text", 'a,b\n1,"2"')
    import_case(r, "c4", "doubled quote at the end", 'a\n"x"""\n')
    import_case(r, "c4", "third record wrong", "a,b\n1,2\n3\n")
