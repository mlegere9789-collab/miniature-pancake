#!/usr/bin/env python3
"""Generates dino8-kernel/tests/extra/data/fam_bimarch2_data.h: the case tables of the bimarch2 batch.

Every expected value is computed HERE, outside the C++ under test, by a different route than the implementation: closed forms (similar
triangles, inradius formulas, complex-number rotation), inverse construction (points made from a chosen centre, radius and angles),
integer-millimetre arithmetic and piecewise integration.  Layouts of the `in` and `want` vectors are documented per table; the C++ test
decodes them in the same order.  Python 3.9, standard library only."""
import math
import os
import random

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
OUT = os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_bimarch2_data.h")
rnd = random.Random(30210)


def rad(deg):
    return deg * math.pi / 180.0  # same operation order as the code under test



def fmt(v):
    if isinstance(v, bool):
        return "1.0" if v else "0.0"
    r = repr(float(v))
    return r


from decimal import Decimal, getcontext
getcontext().prec = 60
DPI = Decimal("3.14159265358979323846264338327950288419716939937510582097494459")


def dsincos(deg):
    """sine and cosine of an angle given in degrees (an exact binary double), 60-digit Taylor series: an oracle independent of any libm"""
    x = Decimal(float(deg)) * DPI / 180
    sn, cs, term, k = Decimal(0), Decimal(0), Decimal(1), 0
    while abs(term) > Decimal(10) ** -58 or k < 4:
        if k % 2 == 0:
            cs += term if (k // 2) % 2 == 0 else -term
        else:
            sn += term if (k // 2) % 2 == 0 else -term
        k += 1
        term = term * x / k
    return sn, cs


def dtan(deg):
    sn, cs = dsincos(deg)
    return sn / cs


class Table:
    def __init__(self, name, doc):
        self.name, self.doc, self.cases = name, doc, []

    def add(self, label, inp, want):
        self.cases.append((label, [float(x) for x in inp], [float(x) for x in want]))

    def emit(self):
        o = ["// %s" % self.doc, "inline const std::vector<Case>& %s() {" % self.name, "  static const std::vector<Case> v = {"]
        for lab, i, w in self.cases:
            o.append('    {"%s", {%s}, {%s}},' % (lab, ", ".join(fmt(x) for x in i), ", ".join(fmt(x) for x in w)))
        o.append("  };")
        o.append("  return v;")
        o.append("}")
        return "\n".join(o)


tables = []
from fractions import Fraction


def T(name, doc):
    t = Table(name, doc)
    tables.append(t)
    return t


# ------------------------------------------------------------------------------------------------------ wall links (TOOLBOX-0100)
# in: home, bottom_off, top_kind(0 story,1 fixed), linked_story, top_off, fixed_h   want: ok, bottom, top, height
t = T("WallLinkCases", "in: home, bottom_off, top_kind(0 story link, 1 fixed), linked story elevation, top_off, fixed_h; want: ok, bottom, top, height")


def wall_link(home, bo, kind, nxt, to, fh):
    bottom = home + bo
    top = (nxt + to) if kind == 0 else bottom + fh
    if kind == 1 and not fh > 0:
        return [0, 0, 0, 0]
    if not top > bottom:
        return [0, 0, 0, 0]
    return [1, bottom, top, top - bottom]


for lab, a in [("story 0 to 3", (0, 0, 0, 3.0, 0, 0)), ("next story raised by 0.5", (0, 0, 0, 3.5, 0, 0)),
               ("fixed 3 with next 3.5", (0, 0, 1, 3.5, 0, 3.0)), ("fixed 3 with next 3.0", (0, 0, 1, 3.0, 0, 3.0)),
               ("home 3 bottom -0.2 top +0.3", (3.0, -0.2, 0, 6.0, 0.3, 0)), ("bottom offset 0.5 fixed 2.5", (3.0, 0.5, 1, 9.0, 0.1, 2.5)),
               ("top equals bottom refused", (0, 0.5, 0, 0.5, 0, 0)), ("top below bottom refused", (0, 0.5, 0, 0.1, 0, 0)),
               ("top just above bottom", (0, 0.5, 0, 0.5001, 0, 0)), ("fixed height zero refused", (0, 0, 1, 3, 0, 0.0)),
               ("fixed height negative refused", (0, 0, 1, 3, 0, -1.0)), ("fixed tiny", (2.0, 0.25, 1, 0, 0, 0.001)),
               ("negative home story", (-3.0, 0, 0, 0.0, 0.2, 0))]:
    t.add(lab, a, wall_link(*a))

# ------------------------------------------------------------------------------------------------------ opening placement (TOOLBOX-0054)
# in: L, t, core_skin, base, top, story, w, h, given(0 sill,1 header), ref(0 base,1 top,2 story), value, anchor(0 left,1 centre,2 right), station,
#     reveal_from(0 face,1 core), reveal      want: ok, sill, header, left, right, frame_depth
t = T("OpeningCases", "in: L, t, core_skin, base, top, story, w, h, given(0 sill,1 header), ref(0 base,1 top,2 story), value, anchor(0 left,1 centre,2 right), station, reveal_from(0 face,1 core), reveal; want: ok, sill, header, left, right, frame_depth")


def opening(L, th, cs, base, top, story, w, h, given, ref, val, anchor, st, rf, rv):
    if not (L > 0 and th > 0 and w > 0 and h > 0) or cs < 0 or cs > th or rv < 0:
        return [0] * 6
    z = {0: base + val, 1: top - val, 2: story + val}[ref]
    sill, head = (z, z + h) if given == 0 else (z - h, z)
    if sill < base or head > top:
        return [0] * 6
    left = {0: st, 1: st - w / 2.0, 2: st - w}[anchor]
    right = left + w
    if left < 0 or right > L:
        return [0] * 6
    depth = (cs if rf == 1 else 0.0) + rv
    if depth > th:
        return [0] * 6
    return [1, sill, head, left, right, depth]


base_args = dict(L=6.0, th=0.4, cs=0.1, base=3.0, top=6.0, story=3.0, w=1.0, h=2.0)
cases = [
    ("sill 0.9 from base, left jamb at 1", dict(given=0, ref=0, val=0.9, anchor=0, st=1.0, rf=0, rv=0.1), dict(h=1.2)),
    ("header 2.1 from base, centre at 3", dict(given=1, ref=0, val=2.1, anchor=1, st=3.0, rf=0, rv=0.0), {}),
    ("sill from wall top downwards", dict(given=0, ref=1, val=2.5, anchor=2, st=2.0, rf=0, rv=0.05), dict(h=1.0)),
    ("header from wall top downwards", dict(given=1, ref=1, val=0.2, anchor=0, st=0.5, rf=1, rv=0.1), {}),
    ("sill from story 3.5 above", dict(given=0, ref=2, val=0.0, anchor=1, st=5.5, rf=1, rv=0.0), dict(story=3.5, h=1.5)),
    ("story below the wall base", dict(given=0, ref=2, val=1.2, anchor=0, st=1.0, rf=0, rv=0.0), dict(story=2.0, h=1.2)),
    ("sill exactly at wall base", dict(given=0, ref=0, val=0.0, anchor=0, st=0.0, rf=0, rv=0.0), dict(h=1.0)),
    ("sill just below wall base refused", dict(given=0, ref=2, val=-0.0001, anchor=0, st=1.0, rf=0, rv=0.0), dict(h=1.0)),
    ("header exactly at wall top", dict(given=1, ref=0, val=3.0, anchor=0, st=1.0, rf=0, rv=0.0), {}),
    ("header just above wall top refused", dict(given=1, ref=0, val=3.0001, anchor=0, st=1.0, rf=0, rv=0.0), {}),
    ("right jamb at wall end", dict(given=0, ref=0, val=0.5, anchor=2, st=6.0, rf=0, rv=0.0), dict(h=1.0)),
    ("right jamb beyond wall end refused", dict(given=0, ref=0, val=0.5, anchor=2, st=6.0001, rf=0, rv=0.0), dict(h=1.0)),
    ("left jamb before wall start refused", dict(given=0, ref=0, val=0.5, anchor=0, st=-0.0001, rf=0, rv=0.0), dict(h=1.0)),
    ("centre anchor reaching the start", dict(given=0, ref=0, val=0.5, anchor=1, st=0.5, rf=0, rv=0.0), dict(h=1.0)),
    ("centre anchor past the start refused", dict(given=0, ref=0, val=0.5, anchor=1, st=0.4999, rf=0, rv=0.0), dict(h=1.0)),
    ("reveal from core at wall thickness", dict(given=0, ref=0, val=0.5, anchor=0, st=1.0, rf=1, rv=0.3), dict(h=1.0)),
    ("reveal from core beyond thickness refused", dict(given=0, ref=0, val=0.5, anchor=0, st=1.0, rf=1, rv=0.3001), dict(h=1.0)),
    ("reveal from face at wall thickness", dict(given=0, ref=0, val=0.5, anchor=0, st=1.0, rf=0, rv=0.4), dict(h=1.0)),
    ("reveal from face beyond thickness refused", dict(given=0, ref=0, val=0.5, anchor=0, st=1.0, rf=0, rv=0.4001), dict(h=1.0)),
    ("negative reveal refused", dict(given=0, ref=0, val=0.5, anchor=0, st=1.0, rf=0, rv=-0.01), dict(h=1.0)),
    ("core skin larger than wall refused", dict(given=0, ref=0, val=0.5, anchor=0, st=1.0, rf=0, rv=0.0), dict(h=1.0, cs=0.5)),
    ("core skin equal to wall thickness", dict(given=0, ref=0, val=0.5, anchor=0, st=1.0, rf=1, rv=0.0), dict(h=1.0, cs=0.4)),
    ("zero width refused", dict(given=0, ref=0, val=0.5, anchor=0, st=1.0, rf=0, rv=0.0), dict(h=1.0, w=0.0)),
    ("zero height refused", dict(given=0, ref=0, val=0.5, anchor=0, st=1.0, rf=0, rv=0.0), dict(h=0.0)),
    ("zero wall length refused", dict(given=0, ref=0, val=0.5, anchor=0, st=0.0, rf=0, rv=0.0), dict(h=1.0, L=0.0)),
    ("zero thickness refused", dict(given=0, ref=0, val=0.5, anchor=0, st=1.0, rf=0, rv=0.0), dict(h=1.0, th=0.0)),
]
for lab, v, ov in cases:
    a = dict(base_args)
    a.update(ov)
    a.update(v)
    arr = [a[k] for k in ("L", "th", "cs", "base", "top", "story", "w", "h", "given", "ref", "val", "anchor", "st", "rf", "rv")]
    t.add(lab, arr, opening(*arr))
for lab, v, ov in [
        ("zero thickness with no skin and no reveal refused", dict(given=0, ref=0, val=0.5, anchor=0, st=1.0, rf=1, rv=0.0), dict(h=1.0, th=0.0, cs=0.0)),
        ("negative core skin refused", dict(given=0, ref=0, val=0.5, anchor=0, st=1.0, rf=1, rv=0.0), dict(h=1.0, cs=-0.05)),
        ("no core skin, reveal from the core", dict(given=0, ref=0, val=0.5, anchor=0, st=1.0, rf=1, rv=0.2), dict(h=1.0, cs=0.0)),
        ("thin wall with a thin reveal", dict(given=0, ref=0, val=0.5, anchor=0, st=1.0, rf=0, rv=0.005), dict(h=1.0, th=0.01, cs=0.0)),
        ("small opening of 0.5 by 0.5", dict(given=0, ref=0, val=0.5, anchor=1, st=1.0, rf=0, rv=0.0), dict(h=0.5, w=0.5)),
        ("short wall of 0.8 with a 0.8 opening", dict(given=0, ref=0, val=0.5, anchor=0, st=0.0, rf=0, rv=0.0), dict(h=1.0, w=0.8, L=0.8)),
        ("short wall of 0.8 with a 0.9 opening refused", dict(given=0, ref=0, val=0.5, anchor=0, st=0.0, rf=0, rv=0.0), dict(h=1.0, w=0.9, L=0.8))]:
    a = dict(base_args)
    a.update(ov)
    a.update(v)
    arr = [a[k] for k in ("L", "th", "cs", "base", "top", "story", "w", "h", "given", "ref", "val", "anchor", "st", "rf", "rv")]
    t.add(lab, arr, opening(*arr))

# ------------------------------------------------------------------------------------------------------ column veneer (TOOLBOX-0015)
# in: core_w, core_d, veneer, height   want: ok, ow, od, core_area, veneer_area, gross_area, core_vol, veneer_vol
t = T("ColumnVeneerCases", "in: core_w, core_d, veneer, height; want: ok, outer_w, outer_d, core_area, veneer_area, gross_area, core_vol, veneer_vol")
for lab, a in [("core 0.3 veneer 0.05", (0.3, 0.3, 0.05, 3.0)), ("rectangular core", (0.4, 0.25, 0.04, 2.8)), ("no veneer", (0.5, 0.5, 0.0, 3.0)),
               ("thick veneer", (0.2, 0.6, 0.15, 4.0)), ("zero core width refused", (0.0, 0.3, 0.05, 3.0)), ("zero core depth refused", (0.3, 0.0, 0.05, 3.0)),
               ("negative veneer refused", (0.3, 0.3, -0.01, 3.0)), ("zero height refused", (0.3, 0.3, 0.05, 0.0)), ("low column of 0.5", (0.3, 0.2, 0.05, 0.5))]:
    cw, cd, v, h = a
    if cw > 0 and cd > 0 and v >= 0 and h > 0:
        ow, od = cw + 2 * v, cd + 2 * v
        want = [1, ow, od, cw * cd, ow * od - cw * cd, ow * od, cw * cd * h, (ow * od - cw * cd) * h]
    else:
        want = [0] * 8
    t.add(lab, a, want)
# in: ow, od, col, row, rot, rx, ry   want: ok, x, y   (complex rotation)
t = T("ColumnCentreCases", "in: outer_w, outer_d, column(0..2), row(0..2), rotation_deg, ref_x, ref_y; want: ok, x, y")
for ow, od in [(0.4, 0.4), (0.5, 0.3)]:
    for col in range(3):
        for row in range(3):
            for rot in (0.0, 30.0, 90.0, -45.0):
                rx, ry = 10.0 + col, -4.0 + row
                local = complex((col - 1) * ow / 2.0, (row - 1) * od / 2.0)
                c = complex(rx, ry) - local * complex(math.cos(math.radians(rot)), math.sin(math.radians(rot)))
                if rot == -45.0 and (col, row) not in ((0, 0), (2, 1), (1, 2), (0, 2), (1, 1), (2, 0)):
                    continue
                t.add("%gx%g point %d,%d rot %g" % (ow, od, col, row, rot), (ow, od, col, row, rot, rx, ry), [1, c.real, c.imag])
for lab, a in [("column 3 refused", (0.4, 0.4, 3, 0, 0, 0, 0)), ("column -1 refused", (0.4, 0.4, -1, 0, 0, 0, 0)), ("row 3 refused", (0.4, 0.4, 0, 3, 0, 0, 0)),
               ("row -1 refused", (0.4, 0.4, 0, -1, 0, 0, 0)), ("zero width refused", (0.0, 0.4, 1, 1, 0, 0, 0)), ("zero depth refused", (0.4, 0.0, 1, 1, 0, 0, 0))]:
    t.add(lab, a, [0, 0, 0])

# ------------------------------------------------------------------------------------------------------ wall reference line (TOOLBOX-0012)
# in: core_first, core_last, line(0..5), offset, skins...   want: ok, outside, inside, core_out, core_in, thickness
t = T("WallRefCases", "in: core_first, core_last, line(0 outside,1 centre,2 inside,3 core outside,4 core centre,5 core inside), offset, skins...; want: ok, outside_face, inside_face, core_outside, core_inside, thickness")


def wall_ref(cf, cl, line, off, skins):
    if not skins or any(s <= 0 for s in skins):
        return [0] * 6
    pos = [0.0]
    for s in skins:
        pos.append(pos[-1] + s)  # positions of the interfaces measured from the outside face
    tt = pos[-1]
    if cf >= 0:
        if cl < cf or cl >= len(skins):
            return [0] * 6
        c0, c1 = pos[cf], pos[cl + 1]
    else:
        if line >= 3:
            return [0] * 6
        c0, c1 = 0.0, tt
    a = [0.0, tt / 2.0, tt, c0, (c0 + c1) / 2.0, c1][line]
    return [1, off - a, off - a + tt, off - a + c0, off - a + c1, tt]


skins3 = [0.02, 0.2, 0.08]
for lab, cf, cl, line, off, sk in [
        ("single skin outside", -1, -1, 0, 0.0, [0.3]), ("single skin centre", -1, -1, 1, 0.0, [0.3]), ("single skin inside", -1, -1, 2, 0.0, [0.3]),
        ("offset 0.1 moves the body", -1, -1, 0, 0.1, [0.3]), ("negative offset", -1, -1, 1, -0.25, [0.3]),
        ("composite core outside", 1, 1, 3, 0.0, skins3), ("composite core centre", 1, 1, 4, 0.05, skins3), ("composite core inside", 1, 1, 5, -0.05, skins3),
        ("composite outside", 1, 1, 0, 0.0, skins3), ("composite centre", 1, 1, 1, 0.0, skins3), ("composite inside offset", 1, 1, 2, 0.1, skins3),
        ("two-skin core", 1, 2, 4, 0.0, [0.05, 0.1, 0.15, 0.07]), ("core first skin", 0, 0, 5, 0.0, skins3), ("core last skin", 2, 2, 3, 0.0, skins3),
        ("core line without core refused", -1, -1, 3, 0.0, skins3), ("core centre without core refused", -1, -1, 4, 0.0, skins3), ("core inside without core refused", -1, -1, 5, 0.0, skins3),
        ("core order refused", 2, 1, 4, 0.0, skins3), ("core past last skin refused", 1, 3, 4, 0.0, skins3), ("zero skin refused", -1, -1, 0, 0.0, [0.1, 0.0]),
        ("negative skin refused", -1, -1, 0, 0.0, [0.1, -0.1]), ("no skins refused", -1, -1, 0, 0.0, [])]:
    t.add(lab, [cf, cl, line, off] + sk, wall_ref(cf, cl, line, off, sk))

# ------------------------------------------------------------------------------------------------------ slab stack (TOOLBOX-0025)
# in: core_first, core_last, plane(0 top,1 bottom,2 core top,3 core bottom), elevation, skins...
# want: ok, thickness, top, bottom, core_top, core_bottom, then skin tops and skin bottoms interleaved (top0, bottom0, top1, bottom1 ...)
t = T("SlabStackCases", "in: core_first, core_last, plane(0 top,1 bottom,2 core top,3 core bottom), elevation, skins top to bottom; want: ok, thickness, top, bottom, core_top, core_bottom, then (skin top, skin bottom) per skin")


def slab(cf, cl, plane, elev, skins):
    if not skins or any(s <= 0 for s in skins):
        return [0]
    cum = [0.0]
    for s in skins:
        cum.append(cum[-1] + s)  # depths below the top surface
    tt = cum[-1]
    if cf >= 0:
        if cl < cf or cl >= len(skins):
            return [0]
        d0, d1 = cum[cf], cum[cl + 1]
    else:
        if plane >= 2:
            return [0]
        d0, d1 = 0.0, tt
    depth = [0.0, tt, d0, d1][plane]
    top = elev + depth
    out = [1, tt, top, top - tt, top - d0, top - d1]
    for k in range(len(skins)):
        out += [top - cum[k], top - cum[k + 1]]
    return out


skins4 = [0.01, 0.05, 0.2, 0.04]
for lab, cf, cl, plane, elev, sk in [
        ("single 0.3 top at 3.0", -1, -1, 0, 3.0, [0.3]), ("single 0.3 bottom at 3.0", -1, -1, 1, 3.0, [0.3]),
        ("composite top", 2, 2, 0, 0.0, skins4), ("composite bottom", 2, 2, 1, 0.0, skins4), ("composite core top at 2.5", 2, 2, 2, 2.5, skins4),
        ("composite core bottom at 2.5", 2, 2, 3, 2.5, skins4), ("core of two skins core bottom", 1, 2, 3, 1.0, skins4), ("core of two skins core top", 1, 2, 2, 1.0, skins4),
        ("core first skin only", 0, 0, 3, 3.0, skins4), ("core last skin only", 3, 3, 2, 3.0, skins4), ("negative elevation", -1, -1, 1, -1.25, [0.1, 0.2]),
        ("core plane without core refused", -1, -1, 2, 0.0, skins4), ("core bottom without core refused", -1, -1, 3, 0.0, skins4), ("core order refused", 2, 1, 0, 0.0, skins4),
        ("core past last skin refused", 1, 4, 0, 0.0, skins4), ("zero skin refused", -1, -1, 0, 0.0, [0.1, 0.0]), ("negative skin refused", -1, -1, 1, 0.0, [0.1, -0.05]),
        ("no skins refused", -1, -1, 0, 0.0, [])]:
    t.add(lab, [cf, cl, plane, elev] + sk, slab(cf, cl, plane, elev, sk))

# ------------------------------------------------------------------------------------------------------ slab reference change (TOOLBOX-0133)
# in: core_first, core_last, from, elevation, to, how(0 move,1 keep), skins...   want: ok, new_ref_elev, top, bottom, core_top, core_bottom
t = T("SlabChangeCases", "in: core_first, core_last, from plane, elevation, to plane, how(0 move,1 keep), skins top to bottom; want: ok, new reference elevation, top, bottom, core_top, core_bottom")


def slab_change(cf, cl, fr, elev, to, how, skins):
    old = slab(cf, cl, fr, elev, skins)
    new = slab(cf, cl, to, elev, skins)
    if old[0] == 0 or new[0] == 0:
        return [0] * 6
    if how == 0:
        return [1, elev] + new[2:6]
    # keep: the body of the old stack; the new plane's elevation read off it
    tt, top, bot, ct, cb = old[1], old[2], old[3], old[4], old[5]
    ne = [top, bot, ct, cb][to]
    return [1, ne, top, bot, ct, cb]


for lab, cf, cl, fr, elev, to, how, sk in [
        ("top 3.0 to bottom, slab moves", -1, -1, 0, 3.0, 1, 0, [0.3]), ("top 3.0 to bottom, slab kept", -1, -1, 0, 3.0, 1, 1, [0.3]),
        ("bottom to top, moves", -1, -1, 1, 3.0, 0, 0, [0.3]), ("bottom to top, kept", -1, -1, 1, 3.0, 0, 1, [0.3]),
        ("composite top to core top, moves", 2, 2, 0, 3.0, 2, 0, skins4), ("composite top to core top, kept", 2, 2, 0, 3.0, 2, 1, skins4),
        ("composite core bottom to top, kept", 2, 2, 3, 1.0, 0, 1, skins4), ("composite core bottom to bottom, moves", 2, 2, 3, 1.0, 1, 0, skins4),
        ("keep, core first skin, to core top", 0, 0, 0, 3.0, 2, 1, skins4), ("keep, core first skin, to core bottom", 0, 0, 1, 3.0, 3, 1, skins4),
        ("keep, target core plane without a core refused", -1, -1, 0, 3.0, 2, 1, skins4), ("keep, target core bottom without a core refused", -1, -1, 1, 3.0, 3, 1, skins4),
        ("same plane moves nothing", 2, 2, 2, 1.5, 2, 0, skins4), ("same plane kept", 2, 2, 2, 1.5, 2, 1, skins4),
        ("target core plane without core refused", -1, -1, 0, 3.0, 2, 0, skins4), ("source core plane without core refused", -1, -1, 3, 3.0, 0, 1, skins4),
        ("invalid skin refused", -1, -1, 0, 3.0, 1, 0, [0.3, 0.0])]:
    t.add(lab, [cf, cl, fr, elev, to, how] + sk, slab_change(cf, cl, fr, elev, to, how, sk))

# ------------------------------------------------------------------------------------------------------ double slant (TOOLBOX-0007)
# in: L, h, tb, a_out, a_in   want: ok, top_t, area, volume, converges, apex, perp_bottom
t = T("DoubleSlantCases", "in: length, height, bottom plan thickness, outside tilt deg, inside tilt deg; want: ok, top thickness, section area, volume, converges, apex height, bottom thickness at right angles to the outside face")


def dslant(L, h, tb, ao, ai):
    if not (L > 0 and h > 0 and tb > 0 and -90 < ao < 90 and -90 < ai < 90):
        return [0] * 7
    to, ti = math.tan(rad(ao)), math.tan(rad(ai))
    # section polygon (outside bottom, inside bottom, inside top, outside top) by the shoelace formula
    pts = [(0.0, 0.0), (tb, 0.0), (tb + h * ti, h), (h * to, h)]
    top = tb + h * (ti - to)
    if top < 0:
        return [0] * 7
    area = abs(sum(pts[i][0] * pts[(i + 1) % 4][1] - pts[(i + 1) % 4][0] * pts[i][1] for i in range(4))) / 2.0
    if to > ti:
        conv, apex = 1, tb / (to - ti)
    else:
        conv, apex = 0, 0.0
    return [1, top, area, L * area, conv, apex, tb * math.cos(math.radians(ao))]


for lab, a in [("parallel faces tilted 10 degrees", (5.0, 3.0, 0.3, 10.0, 10.0)), ("vertical both", (4.0, 2.5, 0.2, 0.0, 0.0)),
               ("converging toward the top", (6.0, 3.0, 0.4, 5.0, -5.0)), ("diverging toward the top", (6.0, 3.0, 0.4, -5.0, 5.0)),
               ("outside tilted only", (5.0, 3.0, 0.3, 20.0, 0.0)), ("inside tilted only", (5.0, 3.0, 0.3, 0.0, -20.0)),
               ("faces nearly meeting at the top", (3.0, 2.0, 0.3, 0.0, -math.degrees(math.atan(0.1499)))), ("faces crossing just below the top refused", (3.0, 2.0, 0.3, 0.0, -math.degrees(math.atan(0.1501)))), ("faces crossing below the top refused", (3.0, 2.0, 0.3, 0.0, -30.0)),
               ("tilt of 90 refused", (3.0, 2.0, 0.3, 90.0, 0.0)), ("tilt of -90 refused", (3.0, 2.0, 0.3, 0.0, -90.0)),
               ("zero length refused", (0.0, 2.0, 0.3, 0.0, 0.0)), ("zero height refused", (3.0, 0.0, 0.3, 0.0, 0.0)), ("zero thickness refused", (3.0, 2.0, 0.0, 0.0, 0.0)),
               ("steep tilts", (2.0, 1.0, 0.5, 60.0, 60.0)), ("negative outside tilt", (2.0, 1.0, 0.5, -30.0, -30.0)),
               ("outside tilt of -90 refused", (3.0, 2.0, 0.3, -90.0, 0.0)), ("inside tilt of 90 refused", (3.0, 2.0, 0.3, 0.0, 90.0)),
               ("outside tilt of 89.9", (3.0, 2.0, 0.3, 89.9, 89.9)), ("outside tilt of -89.9", (3.0, 2.0, 0.3, -89.9, 0.0)), ("inside tilt of 89.9", (3.0, 2.0, 0.3, 0.0, 89.9)),
               ("inside tilt of -89.9 refused", (3.0, 2.0, 0.3, 0.0, -89.9)), ("outside tilt of 100 refused", (3.0, 2.0, 0.3, 100.0, 0.0)), ("inside tilt of 100 refused", (3.0, 2.0, 0.3, -85.0, 100.0)),
               ("outside tilt of -100 refused", (3.0, 2.0, 0.3, -100.0, 85.0)), ("inside tilt of -100 refused", (3.0, 2.0, 0.3, -85.0, -100.0)),
               ("short wall of 0.5", (0.5, 2.0, 0.3, 5.0, 5.0)), ("low wall of 0.5", (3.0, 0.5, 0.3, 5.0, 5.0))]:
    t.add(lab, a, dslant(*a))
# faces meeting at the top: margin cases a tiny angle either side of the meeting tilt (atan(tb/h) = 14.0362434679... degrees), expected values from a 60-digit series,
# so no case depends on the last bit of a library tangent
tb_, h_ = 0.5, 2.0
ang_m = math.degrees(math.atan(tb_ / h_))
for lab, da in (("faces meeting at the top, tilt 1e-6 degrees short of meeting", -1e-6), ("faces crossing the top by a tilt 1e-6 degrees past meeting refused", 1e-6)):
    aa = ang_m + da
    to_d = dtan(aa)
    top_d = Decimal(tb_) + Decimal(h_) * (Decimal(0) - to_d)
    if top_d < 0:
        t.add(lab, (3.0, h_, tb_, aa, 0.0), [0] * 7)
    else:
        area_d = Decimal(h_) * (Decimal(tb_) + top_d) / 2
        sn, cs = dsincos(aa)
        t.add(lab, (3.0, h_, tb_, aa, 0.0), [1, float(top_d), float(area_d), float(3 * area_d), 1, float(Decimal(tb_) / to_d), float(Decimal(tb_) * cs)])
# existing single slant (SlantedWall): in: L, h, angle, layers...   want: ok, top_offset, slant_height, face_area, volume, plan_width, layer_volumes..., layer_plan_widths...
t = T("SingleSlantCases", "in: length, height, angle deg, layer thicknesses measured at right angles; want: ok, top offset, slant height, face area, volume, plan width, layer volumes, layer plan widths")


def sslant(L, h, ang, layers):
    if not (L > 0 and h > 0) or not (0 <= ang < 90) or not layers or any(x <= 0 for x in layers):
        return [0]
    ca = math.cos(math.radians(ang))
    slant = h / ca
    fa = L * slant
    lv = [fa * x for x in layers]
    lw = [x / ca for x in layers]
    return [1, h * math.tan(math.radians(ang)), slant, fa, sum(lv), sum(lw)] + lv + lw


for lab, L, h, ang, ly in [("10 degrees one layer", 5.0, 3.0, 10.0, [0.3]), ("zero angle", 4.0, 2.5, 0.0, [0.1, 0.2]), ("30 degrees three layers", 6.0, 3.0, 30.0, [0.05, 0.2, 0.02]),
                           ("60 degrees", 2.0, 1.0, 60.0, [0.3]), ("89 degrees", 2.0, 1.0, 89.0, [0.1]), ("90 refused", 2.0, 1.0, 90.0, [0.3]), ("negative angle refused", 2.0, 1.0, -1.0, [0.3]),
                           ("no layer refused", 2.0, 1.0, 10.0, []), ("zero layer refused", 2.0, 1.0, 10.0, [0.3, 0.0]), ("zero length refused", 0.0, 1.0, 10.0, [0.3]),
                           ("zero height refused", 2.0, 0.0, 10.0, [0.3]), ("short wall of 0.5", 0.5, 1.0, 10.0, [0.3]), ("low wall of 0.5", 2.0, 0.5, 10.0, [0.3]),
                           ("small angle of 0.5", 2.0, 1.0, 0.5, [0.3]), ("angle of 89.5", 2.0, 1.0, 89.5, [0.3])]:
    t.add(lab, [L, h, ang] + ly, sslant(L, h, ang, ly))

# ------------------------------------------------------------------------------------------------------ pattern division (TOOLBOX-0046)
# in: length, mode(0 fixed,1 best,2 count), value, origin, infill(0 end,1 start,2 split)   want: ok, modules, cells...  (integer millimetres)
t = T("DivideCases", "in: length, mode(0 fixed size,1 best division,2 count), value, origin, infill(0 at end,1 at start,2 split); want: ok, modules, cells")


def divide(L, mode, val, org, inf):
    """exact rational arithmetic on the decimal inputs, with the stated tolerance 1e-9 on a whole ratio and on a remainder"""
    tol = Fraction(1, 10 ** 9)
    Lf, vf, of = Fraction(repr(L)), Fraction(repr(val)), Fraction(repr(org))
    if not (Lf > 0 and vf > 0 and of >= 0 and of < Lf):
        return [0]
    span = Lf - of
    if mode == 2:
        n = int(math.floor(vf + Fraction(1, 2)))
        if n < 1 or abs(vf - n) > tol:
            return [0]
        mod = span / n
    elif mode == 1:
        n = max(1, int(math.floor(span / vf + Fraction(1, 2))))
        mod = span / n
    else:
        n = int(math.floor(span / vf + tol))
        mod = vf
    rem = span - n * mod
    if rem < tol:
        rem = Fraction(0)
    cells = []
    if of > 0:
        cells.append(of)
    if rem > 0 and inf == 1:
        cells.append(rem)
    if rem > 0 and inf == 2:
        cells.append(rem / 2)
    cells += [mod] * n
    if rem > 0 and inf == 0:
        cells.append(rem)
    if rem > 0 and inf == 2:
        cells.append(rem / 2)
    return [1, n] + [float(c) for c in cells]


for lab, a in [("6 m by 1.5 m module", (6.0, 0, 1.5, 0.0, 0)), ("6.4 m by 1.5 m remainder at the end", (6.4, 0, 1.5, 0.0, 0)),
               ("6.4 m by 1.5 m remainder at the start", (6.4, 0, 1.5, 0.0, 1)), ("6.4 m by 1.5 m remainder split", (6.4, 0, 1.5, 0.0, 2)),
               ("0.3 by 0.1 module float noise", (0.3, 0, 0.1, 0.0, 0)), ("module longer than the length", (1.0, 0, 1.5, 0.0, 0)), ("module longer, remainder at start", (1.0, 0, 1.5, 0.0, 1)),
               ("fixed with origin", (6.0, 0, 1.0, 0.5, 0)), ("fixed with origin and split", (6.0, 0, 1.0, 0.5, 2)),
               ("best division rounds up", (6.0, 1, 1.4, 0.0, 0)), ("best division rounds down", (6.0, 1, 1.6, 0.0, 0)), ("best division half rounds up", (6.0, 1, 2.4, 0.0, 0)),
               ("best division of a short length", (0.4, 1, 1.0, 0.0, 0)), ("best division with origin", (7.0, 1, 1.5, 1.0, 0)),
               ("count of 3", (6.0, 2, 3.0, 0.0, 0)), ("count of 1", (6.0, 2, 1.0, 0.0, 0)), ("count with origin", (6.0, 2, 4.0, 2.0, 1)),
               ("count not an integer refused", (6.0, 2, 2.5, 0.0, 0)), ("count of 0 refused", (6.0, 2, 0.0, 0.0, 0)), ("count of 2.0000000001 accepted", (6.0, 2, 2.0000000001, 0.0, 0)),
               ("origin at the end refused", (6.0, 0, 1.0, 6.0, 0)), ("origin just before the end", (6.0, 0, 1.0, 5.999, 0)), ("negative origin refused", (6.0, 0, 1.0, -0.1, 0)),
               ("zero length refused", (0.0, 0, 1.0, 0.0, 0)), ("zero value refused", (6.0, 0, 0.0, 0.0, 0)), ("negative value refused", (6.0, 1, -1.0, 0.0, 0)),
               ("6 m by 1.5 m module with the remainder split", (6.0, 0, 1.5, 0.0, 2)), ("ratio 5e-7 below a whole number", (2.9999995, 0, 1.0, 0.0, 0)),
               ("remainder of 5e-10 is dropped", (3.0000000005, 0, 1.0, 0.0, 0)), ("remainder of 5e-10 after modules of 2 is dropped", (6.0000000005, 0, 2.0, 0.0, 0)), ("remainder of 2e-9 is kept", (3.000000002, 0, 1.0, 0.0, 0)),
               ("remainder of exactly 1e-9 is kept", (1e-9, 0, 1.0, 0.0, 0)), ("count of 2.0000005 refused", (6.0, 2, 2.0000005, 0.0, 0)),
               ("count of 1e-10 refused", (6.0, 2, 1e-10, 0.0, 0)), ("count of 2.9999999999 accepted", (6.0, 2, 2.9999999999, 0.0, 0)),
               ("best division of a short length", (0.2, 1, 1.0, 0.0, 0)), ("best division just above half", (1.0, 1, 1.9, 0.0, 0)),
               ("fixed size exactly one module", (1.5, 0, 1.5, 0.0, 1)), ("count with origin and split", (6.0, 2, 3.0, 0.9, 2)),
               ("fixed ratio 3 - 5e-10 counts as whole", (2.9999999995, 0, 1.0, 0.0, 0)), ("fixed ratio 3 - 2e-9 is not whole", (2.999999998, 0, 1.0, 0.0, 0)),
               ("fixed ratio 3 - 5e-10 counts as whole, remainder at the start", (2.9999999995, 0, 1.0, 0.0, 1)), ("fixed ratio 3 - 2e-9 is not whole, remainder at the start", (2.999999998, 0, 1.0, 0.0, 1)),
               ("fixed ratio 4 - 5e-10 with a module of 2", (7.999999999, 0, 2.0, 0.0, 0)), ("fixed ratio 4 - 2e-9 with a module of 2", (7.999999996, 0, 2.0, 0.0, 0)),
               ("fixed ratio 3 - 5e-10 with an origin", (3.9999999995, 0, 1.0, 1.0, 0)), ("fixed ratio 3 - 2e-9 with an origin", (3.999999998, 0, 1.0, 1.0, 0)),
               ("count of 2 + 5e-10 accepted", (6.0, 2, 2.0000000005, 0.0, 0)), ("count of 2 - 5e-10 accepted", (6.0, 2, 1.9999999995, 0.0, 0)),
               ("count of 2 + 2e-9 refused", (6.0, 2, 2.000000002, 0.0, 0)), ("count of 2 - 2e-9 refused", (6.0, 2, 1.999999998, 0.0, 0))]:
    t.add(lab, a, divide(*a))

# ------------------------------------------------------------------------------------------------------ grid intersections (TOOLBOX-0016)
# in: ox, oy, rot, nx, ny, xs..., ys...   want: ok, cols, rows, points x, y ...
t = T("GridCases", "in: origin x, origin y, rotation deg, nx, ny, x spacings, y spacings; want: ok, columns, rows, then x, y of every intersection row by row")


def grid(ox, oy, rot, xs, ys):
    if any(s <= 0 for s in xs) or any(s <= 0 for s in ys):
        return [0]
    X = [0.0]
    for s in xs:
        X.append(X[-1] + s)
    Y = [0.0]
    for s in ys:
        Y.append(Y[-1] + s)
    w = complex(math.cos(math.radians(rot)), math.sin(math.radians(rot)))
    out = [1, len(X), len(Y)]
    for y in Y:
        for x in X:
            p = complex(ox, oy) + complex(x, y) * w
            out += [p.real, p.imag]
    return out


for lab, ox, oy, rot, xs, ys in [("3 by 3 lines of 4 m", 0.0, 0.0, 0.0, [4.0, 4.0], [4.0, 4.0]), ("uneven spacings", 1.0, 2.0, 0.0, [3.0, 4.5, 6.0], [5.0]),
                                 ("turned 30 degrees", 2.0, -1.0, 30.0, [3.0, 3.0], [4.0, 2.0]), ("turned 90 degrees", 0.0, 0.0, 90.0, [1.0, 2.0], [3.0]),
                                 ("no spacings gives the origin", 5.0, 6.0, 15.0, [], []), ("one direction only", 0.0, 0.0, 0.0, [2.0, 2.0, 2.0], []),
                                 ("negative rotation", 0.0, 0.0, -20.0, [2.0], [2.0, 3.0]), ("zero spacing refused", 0.0, 0.0, 0.0, [2.0, 0.0], [1.0]),
                                 ("negative spacing refused", 0.0, 0.0, 0.0, [2.0], [-1.0, 1.0]), ("zero y spacing refused", 0.0, 0.0, 0.0, [2.0], [1.0, 0.0]),
                                 ("short spacings", 1.0, 1.0, 0.0, [0.5], [0.5, 0.25])]:
    t.add(lab, [ox, oy, rot, len(xs), len(ys)] + xs + ys, grid(ox, oy, rot, xs, ys))

# ------------------------------------------------------------------------------------------------------ zones (TOOLBOX-0060)
# in: mode(0 ref line,1 inner face), height, reductions, n, x0, y0, ..., t0, ..., t(n-1)    want: ok, area, volume, net


def zone_case(label, mode, height, red, pts, ts, area_inner, area_ref):
    area = area_inner if mode == 1 else area_ref
    if area is None or red > area + 1e-15 or not height > 0 or red < 0:
        want = [0, 0, 0, 0]
    else:
        want = [1, area, area * height, area - red]
    return (label, [mode, height, red, len(pts)] + [c for p in pts for c in p] + ts, want)


t = T("ZoneCases", "in: mode(0 reference lines,1 inner faces), height, reductions, n, vertex x y ..., wall thickness per edge ...; want: ok, area, volume, net area")
cases = []
# rectangle 5 x 4, walls 0.3 thick all round: inner faces 4.7 x 3.7
rect = [(0.0, 0.0), (5.0, 0.0), (5.0, 4.0), (0.0, 4.0)]
cases.append(zone_case("rectangle 5 by 4 reference lines", 0, 3.0, 0.0, rect, [0.3] * 4, 4.7 * 3.7, 20.0))
cases.append(zone_case("rectangle 5 by 4 inner faces", 1, 3.0, 0.0, rect, [0.3] * 4, 4.7 * 3.7, 20.0))
# per-edge thickness: bottom 0.2, right 0.3, top 0.4, left 0.1 -> width 5 - (0.3+0.1)/2, height 4 - (0.2+0.4)/2
cases.append(zone_case("rectangle with different walls", 1, 2.5, 0.0, rect, [0.2, 0.3, 0.4, 0.1], (5 - 0.2) * (4 - 0.3), 20.0))
rect_cw = [(0.0, 0.0), (0.0, 4.0), (5.0, 4.0), (5.0, 0.0)]  # edges: left, top, right, bottom
cases.append(zone_case("clockwise rectangle with different walls", 1, 2.5, 0.0, rect_cw, [0.1, 0.4, 0.3, 0.2], (5 - 0.2) * (4 - 0.3), 20.0))
cases.append(zone_case("clockwise rectangle reference lines", 0, 2.5, 0.0, rect_cw, [0.1, 0.4, 0.3, 0.2], 0, 20.0))
cases.append(zone_case("reductions", 1, 3.0, 1.5, rect, [0.3] * 4, 4.7 * 3.7, 20.0))
cases.append(zone_case("reductions equal to the area", 0, 3.0, 20.0, rect, [0.3] * 4, 0, 20.0))
cases.append(zone_case("reductions beyond the area refused", 0, 3.0, 20.1, rect, [0.3] * 4, 0, 20.0))
cases.append(zone_case("wall thickness ignored for reference lines", 0, 3.0, 0.0, rect, [0.5, 0.1, 0.9, 0.2], 0, 20.0))
# right triangle 3-4-5: inset by d is similar with inradius rho = 1 -> A (1 - d/rho)^2
tri = [(0.0, 0.0), (4.0, 0.0), (0.0, 3.0)]
cases.append(zone_case("3-4-5 triangle inner faces", 1, 2.6, 0.0, tri, [0.4] * 3, 6.0 * (1 - 0.2 / 1.0) ** 2, 6.0))
tri_cw = [(0.0, 0.0), (0.0, 3.0), (4.0, 0.0)]
cases.append(zone_case("clockwise triangle inner faces", 1, 2.6, 0.5, tri_cw, [0.4] * 3, 6.0 * (1 - 0.2 / 1.0) ** 2, 6.0))
cases.append(zone_case("triangle walls beyond the inradius refused", 1, 2.6, 0.0, tri, [2.4] * 3, None, 6.0))
# regular polygons of circumradius R: inset gives inradius r - d
for nn, R, th in [(5, 3.0, 0.4), (6, 2.0, 0.2), (8, 4.0, 0.5), (3, 2.0, 0.3)]:
    pts = [(R * math.cos(2 * math.pi * k / nn), R * math.sin(2 * math.pi * k / nn)) for k in range(nn)]
    r = R * math.cos(math.pi / nn)
    a_ref = nn * r * r * math.tan(math.pi / nn)
    r2 = r - th / 2.0
    a_in = nn * r2 * r2 * math.tan(math.pi / nn)
    cases.append(zone_case("regular %d-gon inner faces" % nn, 1, 2.7, 0.0, pts, [th] * nn, a_in, a_ref))
    cases.append(zone_case("regular %d-gon reference lines" % nn, 0, 2.7, 0.0, pts, [th] * nn, a_in, a_ref))
cases.append(("too few vertices refused", [0, 3.0, 0.0, 2, 0, 0, 1, 0, 0.1, 0.1], [0, 0, 0, 0]))
cases.append(zone_case("zero height refused", 0, 0.0, 0.0, rect, [0.3] * 4, 0, 20.0))
cases.append(zone_case("negative reductions refused", 0, 3.0, -1.0, rect, [0.3] * 4, 0, 20.0))
cases.append(("negative thickness refused", [1, 3.0, 0.0, 4, 0, 0, 5, 0, 5, 4, 0, 4, 0.3, -0.3, 0.3, 0.3], [0, 0, 0, 0]))
cases.append(("collinear ring refused", [0, 3.0, 0.0, 3, 0, 0, 1, 0, 2, 0, 0.1, 0.1, 0.1], [0, 0, 0, 0]))


def inset_area(pts, ts):
    """area of the polygon whose edge lines are moved inwards by ts[i]/2 (vertices from the intersections of consecutive shifted lines)"""
    n = len(pts)
    sgn = 1.0 if sum(pts[i][0] * pts[(i + 1) % n][1] - pts[(i + 1) % n][0] * pts[i][1] for i in range(n)) > 0 else -1.0
    lines = []
    for i in range(n):
        (x0, y0), (x1, y1) = pts[i], pts[(i + 1) % n]
        ex, ey = x1 - x0, y1 - y0
        ln = math.hypot(ex, ey)
        nx, ny = -sgn * ey / ln, sgn * ex / ln  # inward normal
        d = ts[i] / 2.0
        lines.append((x0 + d * nx, y0 + d * ny, ex, ey))
    v = []
    for i in range(n):
        px, py, ex, ey = lines[i - 1]
        qx, qy, fx, fy = lines[i]
        den = ex * fy - ey * fx
        u = ((qx - px) * fy - (qy - py) * fx) / den
        v.append((px + u * ex, py + u * ey))
    return abs(sum(v[i][0] * v[(i + 1) % n][1] - v[(i + 1) % n][0] * v[i][1] for i in range(n))) / 2.0


def shoelace(p):
    return abs(sum(p[i][0] * p[(i + 1) % len(p)][1] - p[(i + 1) % len(p)][0] * p[i][1] for i in range(len(p)))) / 2.0


for lab, pts, ts, h in [
        ("clockwise triangle with different walls", [(0.0, 0.0), (0.0, 3.0), (4.0, 0.0)], [0.2, 0.5, 0.3], 2.7),
        ("counter-clockwise triangle with different walls", [(0.0, 0.0), (4.0, 0.0), (0.0, 3.0)], [0.2, 0.5, 0.3], 2.7),
        ("counter-clockwise pentagon with different walls", [(0.0, 0.0), (6.0, 0.0), (7.0, 3.0), (3.0, 5.5), (-1.0, 3.0)], [0.2, 0.3, 0.25, 0.4, 0.35], 3.1),
        ("clockwise pentagon with different walls", [(0.0, 0.0), (-1.0, 3.0), (3.0, 5.5), (7.0, 3.0), (6.0, 0.0)], [0.35, 0.4, 0.25, 0.3, 0.2], 3.1),
        ("clockwise hexagon with different walls", [(2.0, 0.0), (0.0, 1.5), (0.0, 4.0), (2.0, 5.5), (4.5, 4.0), (4.5, 1.5)], [0.1, 0.2, 0.3, 0.4, 0.5, 0.6], 2.5),
        ("trapezoid with different walls", [(0.0, 0.0), (8.0, 0.0), (6.0, 4.0), (2.0, 4.0)], [0.3, 0.2, 0.4, 0.2], 2.8),
        ("rectangle 1 by 2 with an edge of length 1", [(0.0, 0.0), (1.0, 0.0), (1.0, 2.0), (0.0, 2.0)], [0.2, 0.2, 0.2, 0.2], 2.5),
        ("small ring of 0.8 by 0.5", [(0.0, 0.0), (0.8, 0.0), (0.8, 0.5), (0.0, 0.5)], [0.1, 0.1, 0.1, 0.1], 2.5),
        ("small clockwise ring of 0.8 by 0.5", [(0.0, 0.0), (0.0, 0.5), (0.8, 0.5), (0.8, 0.0)], [0.1, 0.2, 0.1, 0.2], 2.5)]:
    cases.append(zone_case(lab + " inner faces", 1, h, 0.0, pts, ts, inset_area(pts, ts), shoelace(pts)))
    cases.append(zone_case(lab + " reference lines", 0, h, 0.0, pts, ts, inset_area(pts, ts), shoelace(pts)))
cases.append(zone_case("zero thickness walls inner faces", 1, 3.0, 0.0, rect, [0.0] * 4, 20.0, 20.0))
cases.append(zone_case("low zone of 0.5", 0, 0.5, 0.0, rect, [0.3] * 4, 0, 20.0))
cases.append(zone_case("rectangle 2 by 4 with walls as thick as it is wide leaves no area", 1, 3.0, 0.0, [(0.0, 0.0), (2.0, 0.0), (2.0, 4.0), (0.0, 4.0)], [2.0] * 4, None, 8.0))
cases.append(("ring with a repeated vertex refused", [0, 3.0, 0.0, 5, 0, 0, 0, 0, 5, 0, 5, 4, 0, 4, 0.3, 0.3, 0.3, 0.3, 0.3], [0, 0, 0, 0]))
for lab, i, w in cases:
    t.add(lab, i, w)
# zero-height / negative reductions / nonzero area expectations for the refusal cases above that built with area 0: want already [0,...] via area None/0 handled
# note: zone_case with area_inner None and mode 1 yields refusal; with reductions 20.0 for reference gives net 0

# ------------------------------------------------------------------------------------------------------ arc through three points (TOOLBOX-0004)
# in: x1,y1,x2,y2,x3,y3, offsets...   want: ok, cx, cy, r, sweep, ccw, length, skin lengths...
t = T("ArcCases", "in: three points x y, then skin offsets from the reference arc; want: ok, centre x, centre y, radius, swept angle in radians, counter-clockwise flag, arc length, skin arc lengths")


def arc_case(label, cx, cy, r, a1, a2, a3, ccw, offs):
    """points built from a chosen circle: angles in degrees measured along the travel direction"""
    sgn = 1 if ccw else -1
    pts = []
    for a in (a1, a2, a3):
        ang = math.radians(sgn * a)
        pts += [cx + r * math.cos(ang), cy + r * math.sin(ang)]
    sweep = math.radians(a3 - a1)  # a1 < a2 < a3 measured along travel
    if any(r + o <= 0 for o in offs):
        t.add(label, pts + list(offs), [0])
        return
    t.add(label, pts + list(offs), [1, cx, cy, r, sweep, 1 if ccw else 0, r * sweep] + [(r + o) * sweep for o in offs])


arc_case("quarter turn radius 5", 0.0, 0.0, 5.0, 0.0, 45.0, 90.0, True, [])
arc_case("quarter turn clockwise", 0.0, 0.0, 5.0, 0.0, 45.0, 90.0, False, [])
arc_case("three quarters turn", 1.0, -2.0, 3.0, 10.0, 150.0, 280.0, True, [0.5, -0.5])
arc_case("three quarters turn clockwise", 1.0, -2.0, 3.0, 10.0, 150.0, 280.0, False, [0.5, -0.5])
arc_case("arc of a large circle", -3.0, 4.0, 40.0, 100.0, 130.0, 160.0, True, [0.3])
arc_case("half turn", 2.0, 2.0, 1.5, 0.0, 90.0, 180.0, True, [-0.25, 0.25])
arc_case("skins to the radius", 0.0, 0.0, 2.0, 30.0, 60.0, 120.0, True, [-1.999])
arc_case("skin just beyond the centre refused", 0.0, 0.0, 2.0, 30.0, 60.0, 120.0, True, [-2.0001])
arc_case("skin beyond the centre refused", 0.0, 0.0, 2.0, 30.0, 60.0, 120.0, True, [-2.5])
for ang0 in (78.0, 0.0, 30.0, 45.0, 120.0, 150.0, 228.0, 300.0, 345.0):
    arc_case("rotated half turn at %g degrees" % ang0, 2.0, 1.0, 5.0, ang0, ang0 + 50.0, ang0 + 180.0, True, [0.5])
    arc_case("rotated half turn clockwise at %g degrees" % ang0, 2.0, 1.0, 5.0, ang0, ang0 + 130.0, ang0 + 180.0, False, [-0.5])
arc_case("half turn with the second point beside the diameter end", 2.0, 1.0, 5.0, 78.0, 130.0, 258.0, True, [])
t.add("collinear points refused", [0, 0, 1, 1, 2, 2], [0])
t.add("repeated point refused", [0, 0, 0, 0, 1, 1], [0])
t.add("collinear on the axis refused", [0, 0, 3, 0, 7, 0], [0])

arc_case("counter-clockwise across the 180 degree branch cut", 0.0, 0.0, 3.0, 150.0, 200.0, 250.0, True, [0.25])
arc_case("clockwise across the 180 degree branch cut", 2.0, -1.0, 2.5, 170.0, 200.0, 250.0, False, [-0.25])
arc_case("small radius counter-clockwise", 0.5, 0.5, 0.2, 10.0, 50.0, 100.0, True, [0.05])
arc_case("half turn with the chord rounding above the diameter", 0.0, -1.0, 1.1, 60.0, 150.0, 240.0, True, [])
arc_case("small radius major arc", 0.0, 0.0, 0.2, 20.0, 150.0, 320.0, True, [0.01])
arc_case("counter-clockwise past 360 degrees", 0.0, 0.0, 4.0, 300.0, 330.0, 420.0, True, [])
arc_case("clockwise three quarters", 1.0, 1.0, 2.0, 20.0, 200.0, 330.0, False, [0.1])
arc_case("counter-clockwise third quadrant start", -2.0, -3.0, 1.5, 200.0, 230.0, 260.0, True, [])
t.add("skin reaching the centre exactly refused", [5, 0, 0, 5, -5, 0, -5.0], [0])
t.add("skin one unit from the centre", [5, 0, 0, 5, -5, 0, -4.0], [1, 0.0, 0.0, 5.0, math.pi, 1, 5 * math.pi, 1 * math.pi])
from decimal import Decimal, getcontext
getcontext().prec = 60
for e, accept in [(1e-9, True), (5e-11, True), (1e-12, False)]:
    if not accept:
        t.add("nearly collinear with bulge %g refused" % e, [0, 0, 10, e, 20, 0], [0])
        continue
    De = Decimal(e)
    cy = (De * De - 100) / (2 * De)
    r = (100 + cy * cy).sqrt()
    x = 10 / r
    sweep = 2 * (x + x ** 3 / 6 + 3 * x ** 5 / 40)  # asin series, x < 1e-9
    t.add("nearly collinear with bulge %g" % e, [0, 0, 10, e, 20, 0], [1, 10.0, float(cy), float(r), float(sweep), 0, float(r * sweep)])

# ------------------------------------------------------------------------------------------------------ beam holes (TOOLBOX-0019)
# in: L, b, d, nholes, (shape(0 rect,1 circle), station, from_top, a, b)*   want: ok, gross, hole volume, net
t = T("BeamHoleCases", "in: length, width, depth, hole count, then per hole (shape 0 rectangle 1 circle, station, from top, size a, size b); want: ok, gross volume, hole volume, net volume")


def beam(L, b, d, holes):
    if not (L > 0 and b > 0 and d > 0):
        return [0]
    iv = []
    hv = 0.0
    for sh, st, ft, a, c in holes:
        v = a if sh == 1 else c
        if not (a > 0 and v > 0):
            return [0]
        lo, hi = st - a / 2.0, st + a / 2.0
        if lo < 0 or hi > L or ft < 0 or ft + v > d:
            return [0]
        for (l2, h2) in iv:
            if lo < h2 and l2 < hi:
                return [0]
        iv.append((lo, hi))
        hv += (math.pi * a * a / 4.0 if sh == 1 else a * c) * b
    return [1, L * b * d, hv, L * b * d - hv]


def add_beam(lab, L, b, d, holes):
    t.add(lab, [L, b, d, len(holes)] + [x for h in holes for x in h], beam(L, b, d, holes))


add_beam("no holes", 4.0, 0.3, 0.5, [])
add_beam("round hole 0.1 in a 0.3 beam", 4.0, 0.3, 0.5, [(1, 2.0, 0.1, 0.1, 0)])
add_beam("rectangular hole", 4.0, 0.25, 0.6, [(0, 1.0, 0.2, 0.3, 0.15)])
add_beam("two holes", 6.0, 0.3, 0.5, [(1, 1.0, 0.1, 0.2, 0), (0, 3.0, 0.15, 0.4, 0.2)])
add_beam("holes touching along the beam", 6.0, 0.3, 0.5, [(0, 1.0, 0.1, 1.0, 0.2), (0, 2.0, 0.1, 1.0, 0.2)])
add_beam("holes overlapping along the beam refused", 6.0, 0.3, 0.5, [(0, 1.0, 0.1, 1.0, 0.2), (0, 1.999, 0.1, 1.0, 0.2)])
add_beam("hole at the beam start", 6.0, 0.3, 0.5, [(0, 0.5, 0.1, 1.0, 0.2)])
add_beam("hole past the beam start refused", 6.0, 0.3, 0.5, [(0, 0.4999, 0.1, 1.0, 0.2)])
add_beam("hole at the beam end", 6.0, 0.3, 0.5, [(0, 5.5, 0.1, 1.0, 0.2)])
add_beam("hole past the beam end refused", 6.0, 0.3, 0.5, [(0, 5.5001, 0.1, 1.0, 0.2)])
add_beam("hole starting at the top surface", 6.0, 0.3, 0.5, [(1, 3.0, 0.0, 0.2, 0)])
add_beam("hole above the top surface refused", 6.0, 0.3, 0.5, [(1, 3.0, -0.001, 0.2, 0)])
add_beam("hole ending at the bottom surface", 6.0, 0.3, 0.5, [(1, 3.0, 0.3, 0.2, 0)])
add_beam("hole below the bottom surface refused", 6.0, 0.3, 0.5, [(1, 3.0, 0.3001, 0.2, 0)])
add_beam("zero size hole refused", 6.0, 0.3, 0.5, [(0, 3.0, 0.1, 0.0, 0.1)])
add_beam("zero height rectangle refused", 6.0, 0.3, 0.5, [(0, 3.0, 0.1, 0.2, 0.0)])
add_beam("zero length beam refused", 0.0, 0.3, 0.5, [])
add_beam("zero width refused", 6.0, 0.0, 0.5, [])
add_beam("zero depth refused", 6.0, 0.3, 0.0, [])
add_beam("short beam of 0.5", 0.5, 0.3, 0.5, [])
add_beam("short beam with a hole", 0.5, 0.3, 0.5, [(1, 0.25, 0.1, 0.2, 0)])
add_beam("holes overlapping along the beam at different heights refused", 6.0, 0.3, 0.5, [(0, 1.0, 0.05, 1.0, 0.1), (0, 1.5, 0.35, 1.0, 0.1)])
add_beam("holes at different heights touching along the beam", 6.0, 0.3, 0.5, [(0, 1.0, 0.05, 1.0, 0.1), (0, 2.0, 0.35, 1.0, 0.1)])
add_beam("holes touching in reverse order", 6.0, 0.3, 0.5, [(0, 2.0, 0.1, 1.0, 0.2), (0, 1.0, 0.1, 1.0, 0.2)])
add_beam("holes overlapping in reverse order refused", 6.0, 0.3, 0.5, [(0, 2.0, 0.1, 1.0, 0.2), (0, 1.001, 0.1, 1.0, 0.2)])

# ------------------------------------------------------------------------------------------------------ roof profile (TOOLBOX-0029)
# in: home, pivot_off, pitch0, d, nupper, (elevation, pitch)*   want: profile_ok, evaluated_ok, z
t = T("RoofProfileCases", "in: home story elevation, pivot offset, first pitch deg, distance d from the pivot line, level count, then (elevation, pitch deg) per level; want: profile ok, evaluated ok, roof elevation")


def roof(home, off, p0, d, ups):
    pivot = home + off
    if not (0 <= p0 < 90):
        return [0, 0, 0]
    prev = pivot
    for e, p in ups:
        if not (e > prev) or not (0 <= p < 90):
            return [0, 0, 0]
        prev = e
    if d < 0:
        return [1, 0, 0]
    # explicit segment list: (distance where the segment starts, elevation there, slope)
    segs = [(0.0, pivot, math.tan(math.radians(p0)))]
    for e, p in ups:
        d0, z0, s0 = segs[-1]
        if s0 <= 0:
            segs.append((float("inf"), e, math.tan(math.radians(p))))
        else:
            segs.append((d0 + (e - z0) / s0, e, math.tan(math.radians(p))))
    z = None
    for d0, z0, s0 in reversed(segs):
        if d >= d0:
            z = z0 + (d - d0) * s0
            break
    return [1, 1, z]


def add_roof(lab, home, off, p0, d, ups):
    t.add(lab, [home, off, p0, d, len(ups)] + [x for u in ups for x in u], roof(home, off, p0, d, ups))


add_roof("single plane 30 degrees at 2", 3.0, 0.0, 30.0, 2.0, [])
add_roof("pivot raised by 0.5", 3.0, 0.5, 30.0, 2.0, [])
add_roof("pivot lowered", 3.0, -0.4, 30.0, 2.0, [])
add_roof("flat roof", 3.0, 0.0, 0.0, 5.0, [])
add_roof("on the pivot line", 3.0, 0.0, 45.0, 0.0, [])
add_roof("mansard below the level", 3.0, 0.0, 70.0, 1.0, [(6.0, 30.0)])
add_roof("mansard exactly at the level", 3.0, 0.0, 45.0, 3.0, [(6.0, 20.0)])
add_roof("mansard above the level", 3.0, 0.0, 45.0, 5.0, [(6.0, 20.0)])
add_roof("three levels", 0.0, 3.0, 60.0, 4.0, [(5.0, 30.0), (6.0, 10.0)])
add_roof("three levels far out", 0.0, 3.0, 60.0, 40.0, [(5.0, 30.0), (6.0, 10.0)])
add_roof("level with a flat segment", 0.0, 0.0, 45.0, 6.0, [(2.0, 0.0), (3.0, 45.0)])
add_roof("flat first segment never reaches the level", 0.0, 0.0, 0.0, 6.0, [(1.0, 45.0)])
add_roof("level at the pivot refused", 3.0, 0.0, 30.0, 1.0, [(3.0, 20.0)])
add_roof("level below the pivot refused", 3.0, 0.0, 30.0, 1.0, [(2.0, 20.0)])
add_roof("levels not rising refused", 3.0, 0.0, 30.0, 1.0, [(5.0, 20.0), (4.0, 10.0)])
add_roof("pitch of 90 refused", 3.0, 0.0, 90.0, 1.0, [])
add_roof("level pitch of 90 refused", 3.0, 0.0, 30.0, 1.0, [(5.0, 90.0)])
add_roof("negative pitch refused", 3.0, 0.0, -1.0, 1.0, [])
add_roof("negative level pitch refused", 3.0, 0.0, 30.0, 1.0, [(5.0, -1.0)])
add_roof("negative distance", 3.0, 0.0, 30.0, -0.5, [])
add_roof("pitch of 89.5", 3.0, 0.0, 89.5, 0.01, [])
add_roof("level pitch of 89.5", 3.0, 0.0, 45.0, 4.0, [(4.0, 89.5)])
add_roof("distance beyond the level of a steep upper plane", 3.0, 0.0, 45.0, 1.5, [(4.0, 89.5)])

# ------------------------------------------------------------------------------------------------------ roof level lines (TOOLBOX-0136)
# in: pivot, pitch, thickness, bottom(0/1), h, extent, omit(0/1)   want: ok, exists, distance
t = T("LevelLineCases", "in: pivot elevation, pitch deg, thickness at right angles, surface(0 top,1 bottom), line elevation, horizontal extent of the plane, omit outside(0/1); want: ok, exists, distance from the pivot line")


def level_line(piv, pitch, th, bot, h, ext, omit):
    if not (0 < pitch < 90) or th < 0 or not ext > 0:
        return [0, 0, 0]
    tn = math.tan(math.radians(pitch))
    shift = th / math.cos(math.radians(pitch)) if bot else 0.0
    d = (h - piv + shift) / tn
    ex = 0 if (omit and (d < 0 or d > ext)) else 1
    return [1, ex, d]


for lab, a in [("30 degrees pivot 3 line at 4", (3.0, 30.0, 0.0, 0, 4.0, 10.0, 0)), ("45 degrees line at the pivot", (3.0, 45.0, 0.0, 0, 3.0, 10.0, 0)),
               ("bottom surface of a 0.2 roof", (3.0, 30.0, 0.2, 1, 4.0, 10.0, 0)), ("top surface ignores the thickness", (3.0, 30.0, 0.2, 0, 4.0, 10.0, 0)),
               ("line below the pivot kept", (3.0, 30.0, 0.0, 0, 2.0, 10.0, 0)), ("line below the pivot omitted", (3.0, 30.0, 0.0, 0, 2.0, 10.0, 1)),
               ("line beyond the extent kept", (3.0, 30.0, 0.0, 0, 8.0, 5.0, 0)), ("line beyond the extent omitted", (3.0, 30.0, 0.0, 0, 8.0, 5.0, 1)),
               ("line just beyond the extent", (3.0, 45.0, 0.0, 0, 8.0001, 5.0, 1)),
               ("line exactly at the pivot omit option", (3.0, 45.0, 0.0, 0, 3.0, 5.0, 1)), ("bottom line becomes reachable", (3.0, 45.0, 0.5, 1, 3.0, 5.0, 1)),
               ("flat roof refused", (3.0, 0.0, 0.0, 0, 4.0, 5.0, 0)), ("vertical refused", (3.0, 90.0, 0.0, 0, 4.0, 5.0, 0)),
               ("negative thickness refused", (3.0, 30.0, -0.1, 1, 4.0, 5.0, 0)), ("zero extent refused", (3.0, 30.0, 0.1, 1, 4.0, 0.0, 0)),
               ("steep roof", (0.0, 80.0, 0.3, 1, 10.0, 5.0, 1)), ("pitch of 0.5 degrees", (3.0, 0.5, 0.0, 0, 3.01, 5.0, 0)),
               ("pitch of 89.5 degrees", (3.0, 89.5, 0.0, 0, 10.0, 5.0, 0)), ("extent of 0.5", (3.0, 30.0, 0.0, 0, 3.1, 0.5, 1)), ("extent of 0.5 with the line beyond", (3.0, 30.0, 0.0, 0, 3.4, 0.5, 1))]:
    t.add(lab, a, level_line(*a))
for bot in (0, 1):
    # margin cases around the distance of the line from the pivot line, computed with a 60-digit series (a tangent of exactly 45 degrees is not available in doubles)
    sn, cs = dsincos(45.0)
    d_true = (Decimal(8.0) - Decimal(3.0) + (Decimal(0.3) / cs if bot else Decimal(0))) / (sn / cs)
    for lab, f, ex in (("extent 1e-9 above the line distance", Decimal(1) + Decimal("1e-9"), 1), ("extent 1e-9 below the line distance", Decimal(1) - Decimal("1e-9"), 0)):
        ext = float(d_true * f)
        t.add("%s %s" % (lab, "bottom" if bot else "top"), (3.0, 45.0, 0.3, bot, 8.0, ext, 1), [1, ex, float(d_true)])

# ------------------------------------------------------------------------------------------------------ adjust to slabs (TOOLBOX-0134)
# in: base, top, adjust_top, adjust_base, above_plane, below_plane, sill, header   want: ok, base, top, sill_from_base, header_below_top
t = T("AdjustCases", "in: base, top, adjust top(0/1), adjust base(0/1), plane of the slab above, plane of the slab below, sill, header (absolute), opening present(0/1); want: ok, base, top, sill above the base, header below the top")


def adjust(base, top, at, ab, above, below, sill, head, op=1):
    nb = below if ab else base
    nt = above if at else top
    if not nt > nb:
        return [0] * 5
    if op and (sill < nb or head > nt or not head > sill):
        return [0] * 5
    return [1, nb, nt, sill - nb if op else 0.0, nt - head if op else 0.0]


for lab, a in [("top to a slab bottom at 3.1", (0.0, 3.0, 1, 0, 3.1, -0.3, 0.9, 2.1)), ("base to a slab top below", (0.0, 3.0, 0, 1, 3.1, -0.3, 0.9, 2.1)),
               ("base moves up to 0.2", (0.0, 3.0, 0, 1, 3.1, 0.2, 0.9, 2.1)), ("both", (0.0, 3.0, 1, 1, 2.8, 0.1, 0.9, 2.1)),
               ("neither", (0.0, 3.0, 0, 0, 2.8, 0.1, 0.9, 2.1)), ("sill exactly at the new base", (0.0, 3.0, 0, 1, 3.1, 0.9, 0.9, 2.1)),
               ("sill below the new base refused", (0.0, 3.0, 0, 1, 3.1, 0.9001, 0.9, 2.1)), ("header exactly at the new top", (0.0, 3.0, 1, 0, 2.1, 0.0, 0.9, 2.1)),
               ("header above the new top refused", (0.0, 3.0, 1, 0, 2.0999, 0.0, 0.9, 2.1)), ("top equal to base refused", (0.0, 3.0, 1, 0, 0.0, 0.0, 0.0, 0.0)),
               ("top below base refused", (0.0, 3.0, 1, 0, -1.0, 0.0, -0.5, -0.2)), ("header equal to sill refused", (0.0, 3.0, 0, 0, 3.0, 0.0, 1.0, 1.0)),
               ("header below sill refused", (0.0, 3.0, 0, 0, 3.0, 0.0, 1.0, 0.5)), ("opening kept in a lowered top", (0.0, 3.0, 1, 0, 3.3, 0.0, 1.0, 2.0))]:
    t.add(lab, a + (1,), adjust(*a))
for lab, a in [("no opening, member kept", (0.0, 3.0, 0, 0, 2.8, 0.1, 0.0, 0.0)), ("no opening, top moved up", (0.0, 3.0, 1, 0, 3.4, 0.1, 0.0, 0.0)),
               ("no opening, base moved down", (0.0, 3.0, 0, 1, 2.8, -0.3, 0.0, 0.0)), ("no opening, both moved", (0.0, 3.0, 1, 1, 2.8, 0.1, 0.0, 0.0)),
               ("no opening ignores a stray sill and header", (0.0, 3.0, 1, 0, 3.3, 0.0, 99.0, -5.0)),
               ("no opening, new top equal to base refused", (0.0, 3.0, 1, 0, 0.0, 0.0, 0.0, 0.0)), ("no opening, new top below base refused", (0.0, 3.0, 1, 0, -1.0, 0.0, 0.0, 0.0)),
               ("no opening, new top just above base", (0.0, 3.0, 1, 0, 0.0001, 0.0, 0.0, 0.0)), ("no opening, new top just below base refused", (0.0, 3.0, 1, 0, -0.0001, 0.0, 0.0, 0.0)),
               ("no opening, base raised to the top refused", (0.0, 3.0, 0, 1, 2.8, 3.0, 0.0, 0.0)), ("no opening, base raised past the top refused", (0.0, 3.0, 0, 1, 2.8, 3.5, 0.0, 0.0)),
               ("no opening, both moved to the same elevation refused", (0.0, 3.0, 1, 1, 1.5, 1.5, 0.0, 0.0)), ("no opening, member already inverted refused", (3.0, 0.0, 0, 0, 2.8, 0.1, 0.0, 0.0))]:
    t.add(lab, a + (0,), adjust(*a, op=0))

# ------------------------------------------------------------------------------------------------------ distribute (EDIT-0008)
# in: axis(0 X,1 Y,2 diagonal), anchor(0 low,1 centre,2 high), n, boxes (minx,miny,maxx,maxy)*   want: ok, (dx,dy)*
t = T("DistributeCases", "in: axis(0 X,1 Y,2 diagonal), anchor(0 low corner,1 centre,2 high corner), count, boxes min x, min y, max x, max y; want: ok, then dx, dy of every box in the order given")


def anchor(b, k):
    mnx, mny, mxx, mxy = b
    return [(mnx, mny), ((mnx + mxx) / 2.0, (mny + mxy) / 2.0), (mxx, mxy)][k]


def distribute(axis, k, boxes):
    n = len(boxes)
    if n < 2:
        return [0]
    a = [anchor(b, k) for b in boxes]
    key = (lambda i: (a[i][1], i)) if axis == 1 else (lambda i: (a[i][0], i))
    order = sorted(range(n), key=key)
    lo, hi = a[order[0]], a[order[-1]]
    mv = [(0.0, 0.0)] * n
    for pos in range(1, n - 1):
        i = order[pos]
        u = pos / (n - 1)
        tx, ty = lo[0] + u * (hi[0] - lo[0]), lo[1] + u * (hi[1] - lo[1])
        mv[i] = (tx - a[i][0] if axis in (0, 2) else 0.0, ty - a[i][1] if axis in (1, 2) else 0.0)
    return [1] + [c for m in mv for c in m]


def add_dist(lab, axis, k, boxes):
    t.add(lab, [axis, k, len(boxes)] + [c for b in boxes for c in b], distribute(axis, k, boxes))


cols = [(0, 0, 1, 1), (1.3, 0, 2.3, 1), (5.2, 0, 6.2, 1), (6.1, 0, 7.1, 1), (7, 0, 8, 1)]
add_dist("5 columns between 0 and 8 with gaps of 2", 0, 0, [(0, 0, 1, 1), (1, 0, 2, 1), (5, 0, 6, 1), (6, 0, 7, 1), (8, 0, 9, 1)])
add_dist("5 columns along X by low corners", 0, 0, cols)
add_dist("5 columns along X by centres", 0, 1, cols)
add_dist("5 columns along X by high edges", 0, 2, cols)
add_dist("shuffled order along X", 0, 1, [cols[3], cols[0], cols[4], cols[2], cols[1]])
add_dist("along Y by centres", 1, 1, [(0, 0, 1, 2), (3, 1.0, 4, 2.0), (2, 5, 3, 7), (0, 9, 2, 10)])
add_dist("along Y by high edges", 1, 2, [(0, 0, 1, 2), (3, 0.5, 4, 2.0), (2, 5, 3, 7), (0, 9, 2, 10)])
add_dist("diagonal by centres", 2, 1, [(0, 0, 1, 1), (3, 0, 4, 1), (2, 5, 3, 6), (8, 12, 9, 13)])
add_dist("diagonal by low corners reorders by x", 2, 0, [(8, 12, 9, 13), (3, 0, 4, 1), (0, 0, 1, 1), (2, 5, 3, 6)])
add_dist("two boxes stay", 0, 1, [(0, 0, 1, 1), (5, 5, 6, 6)])
add_dist("three boxes middle to the middle", 0, 0, [(0, 0, 1, 1), (1, 0, 2, 1), (10, 0, 11, 1)])
add_dist("equal anchors keep input order", 0, 0, [(0, 0, 1, 1), (0, 5, 1, 6), (0, 9, 1, 10), (6, 0, 7, 1)])
ties = [(0, 0, 1, 1)] + [(5, 0.5 * j, 6, 0.5 * j + 1) for j in range(20)] + [(10, 0, 11, 1)]
add_dist("22 boxes, twenty with equal anchors keep input order", 0, 0, ties)
add_dist("22 boxes, twenty with equal centres keep input order", 0, 1, ties)
add_dist("22 boxes, twenty with equal anchors along the diagonal keep input order", 2, 0, ties)
add_dist("22 boxes along Y, twenty with equal anchors keep input order", 1, 0, [(0.5 * j, 5, 0.5 * j + 1, 6) for j in range(20)] + [(0, 0, 1, 1), (0, 10, 1, 11)])
ties2 = [(7, 0.25 * j, 8, 0.25 * j + 1) for j in range(30)] + [(0, 0, 1, 1), (9, 0, 10, 1), (3, 0, 4, 1)]
add_dist("33 boxes, thirty with equal anchors keep input order", 0, 0, ties2)
add_dist("coordinates near 1e5 leave the outermost boxes exactly in place along X", 0, 0, [(2.981925295367546, 0, 3.981925295367546, 1), (50000.5, 0, 50001.5, 1), (100000.42165951901, 0, 100001.42165951901, 1)])
add_dist("coordinates near 1e5 leave the outermost boxes exactly in place along Y", 1, 0, [(0, 2.981925295367546, 1, 3.981925295367546), (0, 50000.5, 1, 50001.5), (0, 100000.42165951901, 1, 100001.42165951901)])
add_dist("coordinates near 1e5 with four boxes along the diagonal", 2, 0, [(2.981925295367546, 2.981925295367546, 3.0, 3.0), (30000.25, 40000.5, 30001, 40001), (60000.125, 70000.75, 60001, 70001), (100000.42165951901, 100000.42165951901, 100001, 100001)])
add_dist("a single box refused", 0, 1, [(0, 0, 1, 1)])
add_dist("no boxes refused", 0, 1, [])

# ------------------------------------------------------------------------------------------------------ align (EDIT-0009)
# in: side(0 left,1 right,2 bottom,3 top,4 centre x,5 centre y), n, boxes   want: ok, (dx,dy)*
t = T("AlignCases", "in: side(0 left,1 right,2 bottom,3 top,4 centre line x,5 centre line y), count, boxes min x, min y, max x, max y; want: ok, then dx, dy of every box")


def align(side, boxes):
    if len(boxes) < 2:
        return [0]
    lo_x, hi_x = min(b[0] for b in boxes), max(b[2] for b in boxes)
    lo_y, hi_y = min(b[1] for b in boxes), max(b[3] for b in boxes)
    out = [1]
    for b in boxes:
        dx = dy = 0.0
        if side == 0:
            dx = lo_x - b[0]
        elif side == 1:
            dx = hi_x - b[2]
        elif side == 2:
            dy = lo_y - b[1]
        elif side == 3:
            dy = hi_y - b[3]
        elif side == 4:
            dx = (lo_x + hi_x) / 2.0 - (b[0] + b[2]) / 2.0
        else:
            dy = (lo_y + hi_y) / 2.0 - (b[1] + b[3]) / 2.0
        out += [dx, dy]
    return out


four = [(2.0, 1.0, 3.0, 2.5), (-1.0, 4.0, 1.0, 5.0), (5.0, -2.0, 8.0, 0.0), (0.5, 0.5, 1.5, 1.5)]
for s, nm in enumerate(["left", "right", "bottom", "top", "centre line x", "centre line y"]):
    t.add("align 4 objects " + nm, [s, 4] + [c for b in four for c in b], align(s, four))
t.add("two boxes left", [0, 2, 0, 0, 1, 1, 3, 3, 4, 4], align(0, [(0, 0, 1, 1), (3, 3, 4, 4)]))
t.add("single box refused", [0, 1, 0, 0, 1, 1], [0])
t.add("no boxes refused", [3, 0], [0])

# ------------------------------------------------------------------------------------------------------ fitting loss (SYS-0060)
# in: rho, flow, area, k...   want: ok, v, q, total, losses...
t = T("FittingLossCases", "in: density, flow, area, loss coefficients; want: ok, velocity, dynamic pressure, total loss, loss per fitting")


def loss(rho, q, a, ks):
    if not (rho > 0 and a > 0) or q < 0 or any(k < 0 for k in ks):
        return [0]
    v = q / a
    dp = 0.5 * rho * v * v
    return [1, v, dp, sum(k * dp for k in ks)] + [k * dp for k in ks]


for lab, a in [("elbow K 0.3 in air", (1.2, 0.5, 0.0625, [0.3])), ("two fittings", (1.2, 0.4, 0.05, [0.3, 0.9])), ("water in a pipe", (998.0, 0.002, 0.00196, [0.5, 1.5, 0.2])),
               ("no fittings", (1.2, 0.5, 0.0625, [])), ("zero flow", (1.2, 0.0, 0.0625, [0.3])), ("zero coefficient", (1.2, 0.5, 0.0625, [0.0, 0.3])),
               ("zero density refused", (0.0, 0.5, 0.0625, [0.3])), ("negative density refused", (-1.2, 0.5, 0.0625, [0.3])), ("zero area refused", (1.2, 0.5, 0.0, [0.3])),
               ("negative flow refused", (1.2, -0.5, 0.0625, [0.3])), ("negative coefficient refused", (1.2, 0.5, 0.0625, [0.3, -0.1])), ("light gas of density 0.5", (0.5, 0.3, 0.04, [0.2, 0.7])), ("very light gas of density 0.0001", (0.0001, 3.0, 0.5, [1.0]))]:
    t.add(lab, [a[0], a[1], a[2]] + a[3], loss(*a))

# ------------------------------------------------------------------------------------------------------ emit
head = """// GENERATED by tools/xo/family_harness/gen_bimarch2.py - do not edit; regenerate with the script.
// Tables of the bimarch2 batch: inputs and expected values computed outside the C++ (see the generator header).
#pragma once
#include <string>
#include <vector>
namespace fam_bimarch2 {
struct Case {
  const char* label;
  std::vector<double> in, want;
};
"""
body = "\n".join(tb.emit() for tb in tables)
with open(OUT, "w", encoding="utf-8", newline="\n") as f:
    f.write(head + body + "\n}  // namespace fam_bimarch2\n")
import json
json.dump({tb.name: len(tb.cases) for tb in tables}, open(os.path.join(ROOT, "tools", "xo", "family_harness", "bimarch2_counts.json"), "w"), indent=1)
print("tables %d, cases %d" % (len(tables), sum(len(x.cases) for x in tables)))
