#!/usr/bin/env python3
"""Oracle generator of the census127 family (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censusonehundredtwentyseven_data.h, dino8-kernel/tests/extra/fam_censusonehundredtwentyseven_tests.cpp and
tools/xo/family_harness/censusonehundredtwentyseven_rows.json. `--check` fails when a committed output differs.

Oracles (all outside the C++ under test): exact Fraction arithmetic for the unit conversions (factors written as exact rationals from the metre, the pound
mass and the standard gravity) and for the polygon area and the segment tests; math-module closed forms for the humidity, wind chill, heat index, solar
declination and day length, local map coordinates and the daylight statistics; statistics.fsum and list slicing for the sums and the grouping; Python's
modulo for the bearing wrap.
The spec table SPEC below holds, in my own words, the names, types, ranges and defaults of every function as Dino 8 defines them.
"""
import json
import math
import os
import random
import statistics
import sys
from fractions import Fraction as F

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
NS = "fam_censusonehundredtwentyseven"
INF = float("inf")
NAN = float("nan")
RNG = random.Random(127)


def d(v):
    return repr(float(v))


def q(s):
    out = []
    for ch in s.encode("latin-1"):
        c = chr(ch)
        if ch in (34, 92, 63) or ch < 32 or ch > 126:
            out.append("\\%03o" % ch)
        else:
            out.append(c)
    lit = '"' + "".join(out) + '"'
    return "std::string(%s, %d)" % (lit, len(s)) if "\x00" in s else lit


def lst(xs):
    return "{" + ", ".join(q(x) for x in xs) + "}"


def nums(xs):
    return lst(d(x) for x in xs)


def b(x):
    return "true" if x else "false"


OUT = {}
GROUPS = {}


def case(table, label, clause, ins=(), in2=(), in3=(), refuse=False, want=(), want2=(), tol=0.0):
    GROUPS.setdefault(table, set()).add(clause)
    OUT.setdefault(table, ("Case", []))[1].append(
        "{%s, %s, %s, %s, %s, %s, %s, %s, %s}" % (q(label), q(clause), lst(ins), lst(in2), lst(in3), b(refuse), lst(want), lst(want2), d(tol)))


def S(*xs):
    return [x if isinstance(x, str) else d(x) for x in xs]


# ------------------------------------------------------------------ 6811 unit conversion
# exact factors to the base unit (metre, square metre, newton, pascal) as rationals
INCH = F(254, 10000)
FOOT = 12 * INCH
LBM = F(45359237, 100000000)
GN = F(980665, 100000)
LBF = LBM * GN
KGF = GN
PSI = LBF / (INCH * INCH)
UNITS = {
    0: [("mm", F(1, 1000)), ("cm", F(1, 100)), ("m", F(1)), ("km", F(1000)), ("in", INCH), ("ft", FOOT), ("yd", 3 * FOOT), ("mi", 5280 * FOOT)],
    1: [("mm2", F(1, 10**6)), ("cm2", F(1, 10**4)), ("m2", F(1)), ("ha", F(10**4)), ("in2", INCH * INCH), ("ft2", FOOT * FOOT), ("ac", 43560 * FOOT * FOOT)],
    2: [("N", F(1)), ("kN", F(1000)), ("kgf", KGF), ("lbf", LBF)],
    3: [("Pa", F(1)), ("kPa", F(1000)), ("MPa", F(10**6)), ("GPa", F(10**9)), ("psi", PSI), ("ksi", 1000 * PSI), ("kgf/cm2", KGF / F(1, 10**4))],
}
RELT = -1e-12
for cat in range(4):
    case("k_unitnames", "names of category %d" % cat, "c1", S(str(cat)), want=[n for n, _ in UNITS[cat]])
for cat in (-1, 4, 5, 100):
    case("k_unitnames", "no category %d" % cat, "c1", S(str(cat)), want=[])
VALUES = [F(1), F(35, 10), F(-2), F(125, 1000), F(0)]
for cat in range(4):
    for (na, fa) in UNITS[cat]:
        for (nb, fb) in UNITS[cat]:
            for v in VALUES[:3] if cat else VALUES:
                case("k_units", "%s to %s of %s" % (na, nb, float(v)), "c2", S(float(v), na, nb), want=S(float(v * fa / fb)), tol=RELT)
for cat in range(4):
    for (na, fa) in UNITS[cat]:
        case("k_units", "%s to itself keeps the number" % na, "c3", S(1234.5678, na, na), want=S(1234.5678), tol=RELT)
        for (nb, fb) in UNITS[cat]:
            # there and back
            mid = float(F(7.25) * fa / fb)
            case("k_units", "%s to %s and back" % (na, nb), "c3", S(mid, nb, na), want=S(7.25), tol=RELT)
case("k_units", "zero of every kind", "c3", S(0.0, "psi", "Pa"), want=S(0.0))
case("k_units", "negative zero", "c3", S(-0.0, "m", "mm"), want=S(-0.0))
for lab, v, a_, b_ in [("unknown from", 1.0, "metre", "m"), ("unknown to", 1.0, "m", "metre"), ("both unknown", 1.0, "x", "y"), ("empty from", 1.0, "", "m"), ("empty to", 1.0, "m", ""),
                       ("length to area", 1.0, "m", "m2"), ("area to length", 1.0, "m2", "m"), ("force to stress", 1.0, "N", "Pa"), ("stress to force", 1.0, "Pa", "N"),
                       ("length to force", 1.0, "m", "N"), ("length to stress", 1.0, "m", "Pa"), ("area to stress", 1.0, "m2", "Pa"),
                       ("upper case length", 1.0, "M", "m"), ("mixed case milli", 1.0, "Mm", "m"), ("upper case inch", 1.0, "IN", "m"), ("lower case newton", 1.0, "n", "N"), ("bar is not declared", 1.0, "bar", "Pa"), ("nautical mile is not declared", 1.0, "nmi", "m"),
                       ("lower case pascal", 1.0, "pa", "Pa"), ("mega versus milli", 1.0, "MPA", "Pa"), ("tab padded", 1.0, "m\t", "m"), ("tab leading", 1.0, "\tm", "m"),
                       ("space padded", 1.0, "m ", "m"), ("space leading", 1.0, " m", "m"), ("carriage return", 1.0, "m\r", "m"), ("form feed", 1.0, "m", "\fm"),
                       ("line feed", 1.0, "m\n", "m"), ("nul inside", 1.0, "m\x00", "m"), ("nul only", 1.0, "\x00", "m"), ("no break space", 1.0, "m\xa0", "m"), ("vertical tab", 1.0, "m", "m\x0b"),
                       ("control 0x1f", 1.0, "m\x1f", "m"), ("area name with caret", 1.0, "m^2", "m2"), ("slash form of stress", 1.0, "kgf/cm^2", "Pa")]:
    case("k_units", lab, "c4", S(v, a_, b_), refuse=True)
for lab, v in [("not a number", NAN), ("infinite", INF), ("minus infinite", -INF)]:
    case("k_units", lab, "c4", S(v, "m", "mm"), refuse=True)
case("k_units", "overflow to infinity is refused", "c4", S(1e308, "km", "mm"), refuse=True)
case("k_units", "largest that still fits", "c4", S(1e300, "km", "m"), want=S(1e303), tol=RELT)


# ------------------------------------------------------------------ 5011 humidity
def pws(t):
    return 610.94 * math.exp(17.625 * t / (243.04 + t))


def hum(t, rh, p):
    sat = pws(t)
    pv = sat * rh / 100.0
    w = 0.621945 * pv / (p - pv)
    return [sat, pv, w, 1.006 * t + w * (2501 + 1.86 * t)]


def dew(t, rh):
    pv = pws(t) * rh / 100.0
    lg = math.log(pv / 610.94)
    return 243.04 * lg / (17.625 - lg)


for t in (-40, -20, -5, 0, 10, 20, 25, 30, 40, 60):
    for rh in (0, 1, 25, 50, 75, 100):
        for p in (101325, 90000, 120000):
            case("k_humid", "T %g rh %g p %g" % (t, rh, p), "c1", S(float(t), float(rh), float(p)), want=S(*hum(t, rh, p)), tol=RELT)
for t in (-40, -10, 0, 15, 22.5, 35, 60):
    for rh in (0.5, 10, 33.3, 50, 80, 100):
        case("k_dew", "T %g rh %g" % (t, rh), "c2", S(float(t), float(rh)), want=S(dew(t, rh)), tol=1e-9)
for t in (-40, -10, 0, 20, 60):
    case("k_dew", "full saturation gives the dry bulb at %g" % t, "c3", S(float(t), 100.0), want=S(float(t)), tol=1e-9)


def rh_dp(t, td):
    return 100.0 * math.exp(17.625 * td / (243.04 + td)) / math.exp(17.625 * t / (243.04 + t))


for t in (-40, -10, 0, 20, 35, 60):
    for off in (0, 1, 5, 20, 45):
        td = t - off
        if td >= -80:
            case("k_rhdew", "T %g dew %g" % (t, td), "c3", S(float(t), float(td)), want=S(rh_dp(t, td)), tol=-1e-10)
for t, rh in ((20, 50), (-10, 30), (35, 90), (0, 7.5)):
    td = dew(t, rh)
    case("k_rhdew", "round trip from rh %g at %g" % (rh, t), "c3", S(float(t), float(td)), want=S(float(rh)), tol=-1e-9)
for lab, a_ in [("T below range", S(-40.0000001, 50.0, 101325.0)), ("T above range", S(60.0000001, 50.0, 101325.0)), ("T not a number", S(NAN, 50.0, 101325.0)), ("T infinite", S(INF, 50.0, 101325.0)),
                ("rh below", S(20.0, -0.0001, 101325.0)), ("rh above", S(20.0, 100.0001, 101325.0)), ("rh not a number", S(20.0, NAN, 101325.0)), ("rh infinite", S(20.0, INF, 101325.0)),
                ("pressure negative", S(20.0, 50.0, -1.0)), ("pressure above range", S(20.0, 50.0, 120001.0)), ("pressure not a number", S(20.0, 50.0, NAN)),
                ("pressure below the vapour pressure", S(20.0, 100.0, 2000.0)), ("pressure zero", S(20.0, 50.0, 0.0)), ("pressure infinite", S(20.0, 50.0, INF))]:
    case("k_humid", lab, "c4", a_, refuse=True)
case("k_humid", "pressure just above the vapour pressure", "c4", S(20.0, 100.0, 2400.0), want=S(*hum(20.0, 100.0, 2400.0)), tol=RELT)
case("k_humid", "dry air at a tiny pressure", "c4", S(20.0, 0.0, 0.5), want=S(*hum(20.0, 0.0, 0.5)), tol=RELT)
case("k_humid", "dry air at zero pressure is refused", "c4", S(20.0, 0.0, 0.0), refuse=True)
case("k_humid", "pressure at the top of the range", "c4", S(20.0, 100.0, 120000.0), want=S(*hum(20.0, 100.0, 120000.0)), tol=RELT)
case("k_humid", "lowest dry bulb accepted", "c4", S(-40.0, 0.0, 101325.0), want=S(*hum(-40.0, 0.0, 101325.0)), tol=RELT)
case("k_humid", "highest dry bulb accepted", "c4", S(60.0, 100.0, 120000.0), want=S(*hum(60.0, 100.0, 120000.0)), tol=RELT)
for lab, a_ in [("dew: T below range", S(-40.01, 50.0)), ("dew: T above range", S(60.01, 50.0)), ("dew: zero humidity", S(20.0, 0.0)), ("dew: negative humidity", S(20.0, -1.0)),
                ("dew: humidity above 100", S(20.0, 100.01)), ("dew: humidity not a number", S(20.0, NAN)), ("dew: T not a number", S(NAN, 50.0)), ("dew: humidity infinite", S(20.0, INF))]:
    case("k_dew", lab, "c4", a_, refuse=True)
case("k_dew", "dew: tiny positive humidity", "c4", S(20.0, 1e-6), want=S(dew(20.0, 1e-6)), tol=1e-9)
for lab, a_ in [("dew: humidity 100.001", S(20.0, 100.001)), ("dew: humidity 100.00001", S(20.0, 100.00001)), ("dew: T 60.001", S(60.001, 50.0)), ("dew: T -40.001", S(-40.001, 50.0))]:
    case("k_dew", lab, "c4", a_, refuse=True)
for lab, a_ in [("rh-from-dew: dew just above the dry bulb 0.001", S(20.0, 20.001)), ("rh-from-dew: dew just above the dry bulb 1e-9", S(20.0, 20.000000001)), ("rh-from-dew: T 60.001", S(60.001, 20.0)),
                ("rh-from-dew: T -40.001", S(-40.001, -50.0)), ("rh-from-dew: dew -80.001", S(20.0, -80.001)), ("rh-from-dew: dew above dry bulb at the top of the range", S(60.0, 60.001))]:
    case("k_rhdew", lab, "c4", a_, refuse=True)
case("k_rhdew", "rh-from-dew: dew at the top of the range", "c4", S(60.0, 60.0), want=S(100.0), tol=-1e-12)
for lab, a_ in [("rh-from-dew: dew above the dry bulb", S(20.0, 20.01)), ("rh-from-dew: dew below range", S(20.0, -80.01)), ("rh-from-dew: T above range", S(60.01, 20.0)),
                ("rh-from-dew: T below range", S(-40.01, -50.0)), ("rh-from-dew: dew not a number", S(20.0, NAN)), ("rh-from-dew: T not a number", S(NAN, 10.0)), ("rh-from-dew: dew infinite", S(20.0, -INF))]:
    case("k_rhdew", lab, "c4", a_, refuse=True)
case("k_rhdew", "rh-from-dew: lowest dew point", "c4", S(-40.0, -80.0), want=S(rh_dp(-40.0, -80.0)), tol=-1e-10)
case("k_rhdew", "rh-from-dew: dew equals dry bulb", "c4", S(20.0, 20.0), want=S(100.0), tol=-1e-12)


# ------------------------------------------------------------------ 5049 wind chill and heat index
def chill(t, v):
    return 13.12 + 0.6215 * t - 11.37 * v ** 0.16 + 0.3965 * t * v ** 0.16


for t in (-50, -40, -25, -10, -1, 0, 5, 10):
    for v in (4.8, 5, 10, 20, 40, 80, 120, 200):
        case("k_chill", "T %g wind %g" % (t, v), "c1", S(float(t), float(v)), want=S(chill(t, v)), tol=1e-9)
for lab, a_ in [("T above 10", S(10.0001, 20.0)), ("T below -50", S(-50.0001, 20.0)), ("wind below 4.8", S(0.0, 4.7999)), ("wind above 200", S(0.0, 200.0001)), ("wind zero", S(0.0, 0.0)),
                ("T not a number", S(NAN, 20.0)), ("wind not a number", S(0.0, NAN)), ("wind infinite", S(0.0, INF)), ("T minus infinite", S(-INF, 20.0))]:
    case("k_chill", lab, "c2", a_, refuse=True)


def heat(c, rh):
    t = c * 9 / 5 + 32
    f = (-42.379 + 2.04901523 * t + 10.14333127 * rh - 0.22475541 * t * rh - 6.83783e-3 * t * t - 5.481717e-2 * rh * rh + 1.22874e-3 * t * t * rh + 8.5282e-4 * t * rh * rh
         - 1.99e-6 * t * t * rh * rh)
    return (f - 32) * 5 / 9


for c in (26.7, 28, 30, 32, 35, 38, 40, 45, 50, 60):
    for rh in (40, 45, 50, 60, 70, 85, 100):
        case("k_heat", "T %g rh %g" % (c, rh), "c3", S(float(c), float(rh)), want=S(heat(c, rh)), tol=1e-9)
for lab, a_ in [("just below 80 F", S(26.6, 60.0)), ("one step below 26.7", S(math.nextafter(26.7, 0.0), 60.0)), ("cool air", S(10.0, 60.0)), ("humidity just below 40", S(35.0, 39.99)), ("humidity above 100", S(35.0, 100.01)),
                ("T above 60", S(60.01, 60.0)), ("T not a number", S(NAN, 60.0)), ("humidity not a number", S(35.0, NAN)), ("T infinite", S(INF, 60.0)), ("humidity zero", S(35.0, 0.0)),
                ("T very low", S(-300.0, 60.0))]:
    case("k_heat", lab, "c4", a_, refuse=True)
case("k_heat", "humidity exactly 40", "c4", S(35.0, 40.0), want=S(heat(35.0, 40)), tol=1e-9)
case("k_heat", "T exactly 26.7", "c4", S(26.7, 40.0), want=S(heat(26.7, 40)), tol=1e-9)
case("k_heat", "T exactly 60", "c4", S(60.0, 100.0), want=S(heat(60.0, 100)), tol=1e-9)


# ------------------------------------------------------------------ 5012 day length
def sun(lat, n, dep):
    dec = 23.45 * math.sin(math.radians(360.0 * (284 + n) / 365.0))
    phi, dl = math.radians(lat), math.radians(dec)
    cosh = (-math.sin(math.radians(dep)) - math.sin(phi) * math.sin(dl)) / (math.cos(phi) * math.cos(dl))
    noon = 90 - abs(lat - dec)
    if cosh >= 1:
        return [dec, 0.0, 12.0, 12.0, noon, 2]
    if cosh <= -1:
        return [dec, 24.0, 0.0, 24.0, noon, 1]
    h0 = math.degrees(math.acos(cosh)) / 15.0
    return [dec, 2 * h0, 12 - h0, 12 + h0, noon, 0]


SUNTOL = 1e-9
for lat in (-60, -35, -10, 0, 12.5, 35, 52, 64, 80):
    for n in (1, 21, 80, 100, 172, 200, 264, 355, 365):
        for dep in (0.0, 0.833):
            r = sun(lat, n, dep)
            case("k_sun", "lat %g day %d depression %g" % (lat, n, dep), "c1", S(float(lat), str(n), dep), want=S(*r[:5]) + [str(r[5])], tol=SUNTOL)
for dep in (0.0, 0.5, 6.0, 12.0, 18.0):
    for lat in (0, 45, 60):
        r = sun(lat, 172, dep)
        case("k_sun", "depression %g lat %g" % (dep, lat), "c2", S(float(lat), "172", dep), want=S(*r[:5]) + [str(r[5])], tol=SUNTOL)
for lat, n, dep in [(80, 172, 0.0), (85, 150, 0.0), (89.9, 172, 0.0), (-80, 355, 0.0), (-80, 172, 0.0), (80, 355, 0.0), (70, 172, 0.0), (-70, 355, 0.0), (66, 355, 18.0), (75, 172, 18.0), (60, 172, 18.0)]:
    r = sun(lat, n, dep)
    case("k_sun", "lat %g day %d depression %g (state %d)" % (lat, n, dep, r[5]), "c3", S(float(lat), str(n), dep), want=S(*r[:5]) + [str(r[5])], tol=SUNTOL)
for lat, n in ((0, 100), (35, 100), (-35, 100), (52, 172)):
    r = sun(lat, n, 0.0)
    case("k_sun", "noon altitude lat %g day %d" % (lat, n), "c4", S(float(lat), str(n), 0.0), want=S(*r[:5]) + [str(r[5])], tol=SUNTOL)
for lab, a_ in [("latitude above 89.9", S(89.9001, "100", 0.0)), ("latitude below -89.9", S(-89.9001, "100", 0.0)), ("day 0", S(10.0, "0", 0.0)), ("day 366", S(10.0, "366", 0.0)),
                ("negative day", S(10.0, "-1", 0.0)), ("depression below 0", S(10.0, "100", -0.0001)), ("depression above 18", S(10.0, "100", 18.0001)), ("latitude not a number", S(NAN, "100", 0.0)),
                ("depression not a number", S(10.0, "100", NAN)), ("latitude infinite", S(INF, "100", 0.0)), ("depression infinite", S(10.0, "100", INF))]:
    case("k_sun", lab, "c5", a_, refuse=True)
for lab, a_ in [("latitude 89.9", S(89.9, "172", 0.0)), ("latitude -89.9", S(-89.9, "172", 0.0)), ("day 1", S(10.0, "1", 0.0)), ("day 365", S(10.0, "365", 18.0))]:
    r = sun(*[float(a_[0]), int(a_[1]), float(a_[2])])
    case("k_sun", "edge accepted: " + lab, "c5", a_, want=S(*r[:5]) + [str(r[5])], tol=SUNTOL)


# ------------------------------------------------------------------ 5045 true north
for m in (0, 0.5, 45, 90, 180, 270, 359.5, 359.9):
    for dc in (-180, -90, -12.25, -0.5, 0, 0.5, 7.75, 15, 90, 180):
        case("k_bearing", "magnetic %g declination %g" % (m, dc), "c1", S(float(m), float(dc)), want=S((m + dc) % 360.0), tol=1e-9)
        case("k_backbearing", "true %g declination %g" % (m, dc), "c2", S(float(m), float(dc)), want=S((m - dc) % 360.0), tol=1e-9)
for m in (0, 33.3, 200, 359):
    for dc in (-11.5, 4.25, 17):
        back = (m + dc) % 360.0
        case("k_backbearing", "round trip %g %g" % (m, dc), "c3", S(back, float(dc)), want=S(float(m)), tol=1e-9)
for lab, a_ in [("magnetic 360", S(360.0, 0.0)), ("magnetic negative", S(-0.0001, 0.0)), ("magnetic not a number", S(NAN, 0.0)), ("declination above 180", S(10.0, 180.0001)),
                ("declination below -180", S(10.0, -180.0001)), ("declination not a number", S(10.0, NAN)), ("magnetic infinite", S(INF, 0.0)), ("declination infinite", S(10.0, -INF))]:
    case("k_bearing", lab, "c4", a_, refuse=True)
    case("k_backbearing", lab, "c4", a_, refuse=True)
case("k_bearing", "largest accepted magnetic bearing", "c4", S(359.9999, 0.0), want=S(359.9999), tol=1e-9)
case("k_bearing", "declination exactly 180", "c4", S(10.0, 180.0), want=S(190.0), tol=1e-9)
case("k_bearing", "declination exactly -180", "c4", S(10.0, -180.0), want=S(190.0), tol=1e-9)
# a tiny negative sum must not come out as 360: the result stays below 360, expected values written out (not from the modulo operator)
for lab, m_, dc_ in [("0.3 and minus 0.30000000000000004", 0.3, -0.30000000000000004), ("zero and minus 1e-20", 0.0, -1e-20), ("1 and minus 1.0000000000000002", 1.0, -1.0000000000000002)]:
    case("k_bearing", "sum just below zero: " + lab, "c1", S(m_, dc_), want=S(0.0), tol=1e-9)
    case("k_backbearing", "difference just below zero: " + lab, "c2", S(m_, -dc_), want=S(0.0), tol=1e-9)
case("k_bearing", "sum exactly zero from negative declination", "c1", S(0.5, -0.5), want=S(0.0), tol=1e-9)
case("k_bearing", "sum one tenth below zero", "c1", S(0.0, -0.1), want=S(359.9), tol=1e-9)
case("k_backbearing", "difference one tenth below zero", "c2", S(0.0, 0.1), want=S(359.9), tol=1e-9)

# ------------------------------------------------------------------ 7610 local coordinates
A_E, E2_E = 6378137.0, 0.00669437999014


def radii(lat0):
    s2 = math.sin(math.radians(lat0)) ** 2
    return A_E * (1 - E2_E) / (1 - E2_E * s2) ** 1.5, A_E / math.sqrt(1 - E2_E * s2)


def tolon(x, y, lo0, la0):
    m, n = radii(la0)
    return [lo0 + math.degrees(x / (n * math.cos(math.radians(la0)))), la0 + math.degrees(y / m)]


def tolocal(lo, la, lo0, la0):
    m, n = radii(la0)
    return [math.radians(lo - lo0) * n * math.cos(math.radians(la0)), math.radians(la - la0) * m]


ANCH = [(0.0, 0.0), (10.0, 50.0), (-73.98, 40.75), (151.2, -33.87), (-179.5, 0.0), (179.5, 10.0), (0.0, 80.0), (0.0, -80.0), (24.0, 65.0)]
for lo0, la0 in ANCH:
    for x, y in ((0, 0), (1000, 0), (0, 1000), (-2500, 4000), (100, -100), (50000, 20000), (-99999, 99999), (0.5, 0.25)):
        r = tolon(x, y, lo0, la0)
        if -180 <= r[0] <= 180 and -90 <= r[1] <= 90:
            case("k_lonlat", "anchor %g %g offset %g %g" % (lo0, la0, x, y), "c1", S(float(x), float(y), lo0, la0), want=S(*r), tol=1e-10)
for lo0, la0 in ANCH:
    for dlo, dla in ((0, 0), (0.01, 0), (0, 0.01), (-0.02, 0.03), (0.3, -0.2)):
        lo, la = lo0 + dlo, la0 + dla
        r = tolocal(lo, la, lo0, la0)
        if -180 <= lo <= 180 and -90 <= la <= 90 and abs(r[0]) <= 100000 and abs(r[1]) <= 100000:
            case("k_local", "anchor %g %g offset %g %g degrees" % (lo0, la0, dlo, dla), "c2", S(lo, la, lo0, la0), want=S(*r), tol=1e-7)
for lo0, la0 in ANCH[:6]:
    x, y = 1234.5, -4321.25
    r = tolon(x, y, lo0, la0)
    if -180 <= r[0] <= 180:
        case("k_local", "round trip anchor %g %g" % (lo0, la0), "c3", S(r[0], r[1], lo0, la0), want=S(x, y), tol=1e-6)
for lab, a_ in [("x too large", S(100000.01, 0.0, 0.0, 0.0)), ("x too small", S(-100000.01, 0.0, 0.0, 0.0)), ("y too large", S(0.0, 100000.01, 0.0, 0.0)), ("y too small", S(0.0, -100000.01, 0.0, 0.0)),
                ("anchor longitude above", S(0.0, 0.0, 180.01, 0.0)), ("anchor longitude below", S(0.0, 0.0, -180.01, 0.0)), ("anchor latitude above 80", S(0.0, 0.0, 0.0, 80.01)),
                ("anchor latitude below -80", S(0.0, 0.0, 0.0, -80.01)), ("x not a number", S(NAN, 0.0, 0.0, 0.0)), ("y not a number", S(0.0, NAN, 0.0, 0.0)),
                ("anchor not a number", S(0.0, 0.0, NAN, 0.0)), ("anchor latitude not a number", S(0.0, 0.0, 0.0, NAN)), ("x infinite", S(INF, 0.0, 0.0, 0.0)),
                ("pushed past the antimeridian", S(100000.0, 0.0, 179.99, 0.0)), ("pushed past the west edge", S(-100000.0, 0.0, -179.99, 0.0)), ("north offset from latitude 80 stays below the pole", S(0.0, 100000.0, 0.0, 80.0))]:
    ok_ = lab.startswith("north offset")
    case("k_lonlat", lab, "c4", a_, refuse=not ok_, want=S(*tolon(0.0, 100000.0, 0.0, 80.0)) if ok_ else (), tol=1e-10)
for lab, a_ in [("anchor longitude just above 180, result inside", S(-100000.0, 0.0, 180.5, 0.0)), ("anchor longitude just below -180, result inside", S(100000.0, 0.0, -180.5, 0.0)),
                ("anchor latitude just above 80, result inside", S(0.0, -100000.0, 0.0, 80.5)), ("anchor latitude just below -80, result inside", S(0.0, 100000.0, 0.0, -80.5)),
                ("result longitude just above 180", S(1000.0, 0.0, 179.999, 0.0)), ("result longitude just below -180", S(-1000.0, 0.0, -179.999, 0.0))]:
    case("k_lonlat", lab, "c4", a_, refuse=True)
case("k_lonlat", "result longitude exactly 180", "c4", S(0.0, 0.0, 180.0, 0.0), want=S(180.0, 0.0), tol=1e-10)
case("k_lonlat", "result longitude exactly -180", "c4", S(0.0, 0.0, -180.0, 0.0), want=S(-180.0, 0.0), tol=1e-10)
case("k_lonlat", "largest offset accepted", "c4", S(100000.0, -100000.0, 0.0, 0.0), want=S(*tolon(100000.0, -100000.0, 0.0, 0.0)), tol=1e-10)
case("k_lonlat", "anchor latitude exactly 80", "c4", S(10.0, 10.0, 0.0, 80.0), want=S(*tolon(10.0, 10.0, 0.0, 80.0)), tol=1e-10)
case("k_lonlat", "anchor latitude exactly -80", "c4", S(10.0, 10.0, 0.0, -80.0), want=S(*tolon(10.0, 10.0, 0.0, -80.0)), tol=1e-10)
for lab, a_ in [("longitude just above 180", S(180.01, 0.0, 180.0, 0.0)), ("longitude just below -180", S(-180.01, 0.0, -180.0, 0.0)), ("anchor latitude just above 80", S(0.0, 80.5, 0.0, 80.5)),
                ("anchor latitude just below -80", S(0.0, -80.5, 0.0, -80.5)), ("anchor longitude just above 180", S(180.5, 0.0, 180.5, 0.0)), ("anchor longitude just below -180", S(-180.5, 0.0, -180.5, 0.0)),
                ("longitude above 180", S(180.01, 0.0, 179.0, 0.0)), ("longitude below -180", S(-180.01, 0.0, -179.0, 0.0)), ("latitude above 90", S(0.0, 90.01, 0.0, 80.0)),
                ("latitude below -90", S(0.0, -90.01, 0.0, -80.0)), ("offset beyond 100 km east", S(1.5, 0.0, 0.0, 0.0)), ("offset beyond 100 km north", S(0.0, 1.0, 0.0, 0.0)),
                ("offset beyond 100 km south", S(0.0, -1.0, 0.0, 0.0)), ("offset beyond 100 km west", S(-1.5, 0.0, 0.0, 0.0)), ("anchor latitude above 80", S(0.0, 0.0, 0.0, 80.5)),
                ("anchor longitude above 180", S(0.0, 0.0, 181.0, 0.0)), ("longitude not a number", S(NAN, 0.0, 0.0, 0.0)), ("latitude not a number", S(0.0, NAN, 0.0, 0.0)),
                ("anchor latitude below -80", S(0.0, 0.0, 0.0, -81.0)), ("anchor longitude below -180", S(0.0, 0.0, -181.0, 0.0)), ("latitude infinite", S(0.0, INF, 0.0, 0.0))]:
    case("k_local", lab, "c4", a_, refuse=True)
r = tolocal(0.8, 0.0, 0.0, 0.0)
case("k_local", "anchor longitude just above 180 with an inside longitude", "c4", S(180.0, 0.0, 180.5, 0.0), refuse=True)
case("k_local", "anchor longitude just below -180 with an inside longitude", "c4", S(-180.0, 0.0, -180.5, 0.0), refuse=True)
case("k_local", "longitude exactly 180", "c4", S(180.0, 0.0, 180.0, 0.0), want=S(0.0, 0.0), tol=1e-7)
case("k_local", "longitude exactly -180", "c4", S(-180.0, 0.0, -180.0, 0.0), want=S(0.0, 0.0), tol=1e-7)
case("k_local", "anchor latitude exactly 80", "c4", S(0.0, 80.0, 0.0, 80.0), want=S(0.0, 0.0), tol=1e-7)
case("k_local", "anchor latitude exactly -80", "c4", S(0.0, -80.0, 0.0, -80.0), want=S(0.0, 0.0), tol=1e-7)
case("k_local", "latitude beyond the pole is refused by the offset limit", "c4", S(0.0, 91.0, 0.0, 80.0), refuse=True)
case("k_local", "offset just inside 100 km east", "c4", S(0.89, 0.0, 0.0, 0.0), want=S(*tolocal(0.89, 0.0, 0.0, 0.0)), tol=1e-7)
case("k_local", "offset just inside 100 km north", "c4", S(0.0, 0.89, 0.0, 0.0), want=S(*tolocal(0.0, 0.89, 0.0, 0.0)), tol=1e-7)
case("k_local", "offset just inside 100 km south", "c4", S(0.0, -0.89, 0.0, 0.0), want=S(*tolocal(0.0, -0.89, 0.0, 0.0)), tol=1e-7)
case("k_local", "offset just inside 100 km west", "c4", S(-0.89, 0.0, 0.0, 0.0), want=S(*tolocal(-0.89, 0.0, 0.0, 0.0)), tol=1e-7)
# offsets a hair beyond and a hair inside the 100000 m limit, found from the closed-form radii at anchor (0, 0)
_m0, _n0 = radii(0.0)
_deg_x = lambda metres: math.degrees(metres / _n0)
_deg_y = lambda metres: math.degrees(metres / _m0)
for metres in (100000.5, 100001.0, 100000.001):
    dx_, dy_ = _deg_x(metres), _deg_y(metres)
    assert tolocal(dx_, 0.0, 0.0, 0.0)[0] > 100000 and tolocal(0.0, dy_, 0.0, 0.0)[1] > 100000
    case("k_local", "east offset %g m" % metres, "c4", S(dx_, 0.0, 0.0, 0.0), refuse=True)
    case("k_local", "west offset %g m" % metres, "c4", S(-dx_, 0.0, 0.0, 0.0), refuse=True)
    case("k_local", "north offset %g m" % metres, "c4", S(0.0, dy_, 0.0, 0.0), refuse=True)
    case("k_local", "south offset %g m" % metres, "c4", S(0.0, -dy_, 0.0, 0.0), refuse=True)
for metres in (99999.5, 99999.999):
    dx_, dy_ = _deg_x(metres), _deg_y(metres)
    assert tolocal(dx_, 0.0, 0.0, 0.0)[0] < 100000 and tolocal(0.0, dy_, 0.0, 0.0)[1] < 100000
    case("k_local", "east offset %g m" % metres, "c4", S(dx_, 0.0, 0.0, 0.0), want=S(*tolocal(dx_, 0.0, 0.0, 0.0)), tol=1e-7)
    case("k_local", "north offset %g m" % metres, "c4", S(0.0, dy_, 0.0, 0.0), want=S(*tolocal(0.0, dy_, 0.0, 0.0)), tol=1e-7)
    case("k_local", "west offset %g m" % metres, "c4", S(-dx_, 0.0, 0.0, 0.0), want=S(*tolocal(-dx_, 0.0, 0.0, 0.0)), tol=1e-7)
    case("k_local", "south offset %g m" % metres, "c4", S(0.0, -dy_, 0.0, 0.0), want=S(*tolocal(0.0, -dy_, 0.0, 0.0)), tol=1e-7)
for la0_ in (80.00001, 80.05, -80.00001, -80.05):
    case("k_local", "anchor latitude %g" % la0_, "c4", S(0.0, la0_, 0.0, la0_), refuse=True)
    case("k_lonlat", "anchor latitude %g" % la0_, "c4", S(0.0, 0.0, 0.0, la0_), refuse=True)
for lo0_ in (180.00001, -180.00001):
    case("k_lonlat", "anchor longitude %g" % lo0_, "c4", S(0.0, 0.0, lo0_, 0.0), refuse=True)
for sgn_ in (1.0, -1.0):
    case("k_lonlat", "east-west offset 100000.001 m", "c4", S(sgn_ * 100000.001, 0.0, 0.0, 0.0), refuse=True)
    case("k_lonlat", "north-south offset 100000.001 m", "c4", S(0.0, sgn_ * 100000.001, 0.0, 0.0), refuse=True)


# ------------------------------------------------------------------ 5353 occupant load
def occ(pp, area, w, lat, rad, sch):
    people = pp * area * sch
    tot = people * w
    lt = tot * lat
    sens = tot - lt
    rd = sens * rad
    return [people, tot, lt, sens, rd, sens - rd]


for pp, area, w, lat, rad, sch in [(0.05, 100, 120, 0.3, 0.3, 1), (0.1, 250, 100, 0.5, 0.25, 0.5), (0.2, 40, 130, 0.0, 0.0, 1), (0.02, 1000, 90, 1.0, 1.0, 0.25), (1, 10, 100, 0.4, 0.6, 0.0),
                                   (20, 1e6, 1000, 1.0, 1.0, 1.0), (0.0, 50, 120, 0.3, 0.3, 1.0), (0.07, 333.3, 117.5, 0.37, 0.52, 0.85), (0.5, 0.0, 100, 0.3, 0.3, 1.0), (0.3, 12.5, 0.0, 0.3, 0.3, 1.0)]:
    case("k_occ", "people %g/m2 area %g" % (pp, area), "c1", S(pp, area, w, lat, rad, sch), want=S(*occ(pp, area, w, lat, rad, sch)), tol=-1e-12)
for lat in (0.0, 0.25, 0.5, 0.75, 1.0):
    for rad in (0.0, 0.5, 1.0):
        case("k_occ", "latent %g radiant %g" % (lat, rad), "c2", S(0.1, 100.0, 120.0, lat, rad, 1.0), want=S(*occ(0.1, 100, 120, lat, rad, 1.0)), tol=-1e-12)
for sch in (0.0, 0.1, 0.5, 0.9, 1.0):
    case("k_occ", "schedule fraction %g" % sch, "c3", S(0.1, 100.0, 120.0, 0.3, 0.3, sch), want=S(*occ(0.1, 100, 120, 0.3, 0.3, sch)), tol=-1e-12)
for lab, a_ in [("people density negative", S(-0.001, 100.0, 120.0, 0.3, 0.3, 1.0)), ("people density above 20", S(20.001, 100.0, 120.0, 0.3, 0.3, 1.0)), ("area negative", S(0.1, -1.0, 120.0, 0.3, 0.3, 1.0)),
                ("area above a million", S(0.1, 1000000.5, 120.0, 0.3, 0.3, 1.0)), ("watts negative", S(0.1, 100.0, -0.5, 0.3, 0.3, 1.0)), ("watts above 1000", S(0.1, 100.0, 1000.5, 0.3, 0.3, 1.0)),
                ("latent below 0", S(0.1, 100.0, 120.0, -0.001, 0.3, 1.0)), ("latent above 1", S(0.1, 100.0, 120.0, 1.001, 0.3, 1.0)), ("radiant below 0", S(0.1, 100.0, 120.0, 0.3, -0.001, 1.0)),
                ("radiant above 1", S(0.1, 100.0, 120.0, 0.3, 1.001, 1.0)), ("schedule below 0", S(0.1, 100.0, 120.0, 0.3, 0.3, -0.001)), ("schedule above 1", S(0.1, 100.0, 120.0, 0.3, 0.3, 1.001)),
                ("density not a number", S(NAN, 100.0, 120.0, 0.3, 0.3, 1.0)), ("area not a number", S(0.1, NAN, 120.0, 0.3, 0.3, 1.0)), ("watts not a number", S(0.1, 100.0, NAN, 0.3, 0.3, 1.0)),
                ("latent not a number", S(0.1, 100.0, 120.0, NAN, 0.3, 1.0)), ("radiant not a number", S(0.1, 100.0, 120.0, 0.3, NAN, 1.0)), ("schedule not a number", S(0.1, 100.0, 120.0, 0.3, 0.3, NAN)),
                ("area infinite", S(0.1, INF, 120.0, 0.3, 0.3, 1.0))]:
    case("k_occ", lab, "c4", a_, refuse=True)


# ------------------------------------------------------------------ 5354 outdoor air
def oa(pp, pa, pz, ach, people, area, vol, sch, mode):
    terms = [pp * people, pa * area, pz, ach * vol / 3600.0]
    return (sum(terms) if mode == "sum" else max(terms)) * sch


case("k_oamodes", "declared combination words", "c1", want=["sum", "max"])
OA_CASES = [(0.0025, 0.0003, 0.0, 0.0, 10, 100, 300, 1.0), (0.0035, 0.0006, 0.01, 0.5, 20, 200, 600, 1.0), (0.01, 0.0, 0.0, 0.0, 5, 50, 150, 0.5), (0.0, 0.0, 0.05, 0.0, 0, 0, 0, 1.0),
            (0.0, 0.0, 0.0, 6.0, 0, 100, 300, 0.2), (0.005, 0.001, 0.02, 2.0, 30, 400, 1200, 0.75), (1.0, 1.0, 1000.0, 100.0, 1e6, 1e6, 1e7, 1.0), (0.0, 0.0, 0.0, 0.0, 0, 0, 0, 1.0)]
for a_ in OA_CASES:
    for mode in ("sum", "max"):
        case("k_oa", "%s of %s" % (mode, a_[:4]), "c2", S(*a_) + [mode], want=S(oa(*a_, mode)), tol=-1e-12)
for mode in ("sum", "max"):
    for i in range(4):
        a_ = [0.0, 0.0, 0.0, 0.0, 10, 100, 360, 1.0]
        a_[i] = [0.003, 0.0004, 0.02, 1.5][i]
        case("k_oa", "%s with only term %d" % (mode, i), "c3", S(*a_) + [mode], want=S(oa(*a_, mode)), tol=-1e-12)
for lab, a_ in [("per person above 1", S(1.001, 0.0, 0.0, 0.0, 1, 1, 1, 1.0)), ("per person negative", S(-0.001, 0.0, 0.0, 0.0, 1, 1, 1, 1.0)), ("per area above 1", S(0.0, 1.001, 0.0, 0.0, 1, 1, 1, 1.0)),
                ("per area negative", S(0.0, -0.001, 0.0, 0.0, 1, 1, 1, 1.0)), ("per zone above 1000", S(0.0, 0.0, 1000.001, 0.0, 1, 1, 1, 1.0)), ("per zone negative", S(0.0, 0.0, -0.001, 0.0, 1, 1, 1, 1.0)),
                ("air changes above 100", S(0.0, 0.0, 0.0, 100.001, 1, 1, 1, 1.0)), ("air changes negative", S(0.0, 0.0, 0.0, -0.001, 1, 1, 1, 1.0)), ("people negative", S(0.0, 0.0, 0.0, 0.0, -1, 1, 1, 1.0)),
                ("people above a million", S(0.0, 0.0, 0.0, 0.0, 1000001, 1, 1, 1.0)), ("area negative", S(0.0, 0.0, 0.0, 0.0, 1, -1, 1, 1.0)), ("area above a million", S(0.0, 0.0, 0.0, 0.0, 1, 1000001, 1, 1.0)),
                ("volume negative", S(0.0, 0.0, 0.0, 0.0, 1, 1, -1, 1.0)), ("volume above ten million", S(0.0, 0.0, 0.0, 0.0, 1, 1, 10000001, 1.0)), ("schedule above 1", S(0.0, 0.0, 0.0, 0.0, 1, 1, 1, 1.001)),
                ("schedule negative", S(0.0, 0.0, 0.0, 0.0, 1, 1, 1, -0.001)), ("per person not a number", S(NAN, 0.0, 0.0, 0.0, 1, 1, 1, 1.0)), ("people infinite", S(0.0, 0.0, 0.0, 0.0, INF, 1, 1, 1.0)),
                ("schedule not a number", S(0.0, 0.0, 0.0, 0.0, 1, 1, 1, NAN)), ("volume not a number", S(0.0, 0.0, 0.0, 0.0, 1, 1, NAN, 1.0))]:
    case("k_oa", lab, "c4", a_ + ["sum"], refuse=True)
for mode in ("Sum", "SUM", "Max", "MAX", "maximum", "total", "", " sum", "sum ", "sum\t", "max\r", "max\f", "sum\n", "sum\x00", "max\xa0", "\x1fsum", "min", "avg", "sum\x0b"):
    case("k_oa", "mode word %r is refused" % mode, "c5", S(0.01, 0.0, 0.0, 0.0, 1, 1, 1, 1.0) + [mode], refuse=True)


# ------------------------------------------------------------------ 5396 opaque layers
for t, k, rho, cp in [(0.1, 1.0, 2000, 900), (0.2, 0.04, 30, 1400), (0.012, 0.16, 800, 1090), (0.003, 1.0, 2500, 840), (1.0, 500.0, 30000, 10000), (10.0, 0.001, 0.001, 0.001),
                      (0.05, 0.5, 1200, 1000), (0.33, 0.7, 1800, 840)]:
    case("k_mass", "t %g k %g rho %g cp %g" % (t, k, rho, cp), "c1", S(t, k, rho, cp), want=S(t / k, rho * cp * t), tol=-1e-12)
for lab, a_ in [("thickness zero", S(0.0, 1.0, 1.0, 1.0)), ("thickness negative", S(-0.1, 1.0, 1.0, 1.0)), ("thickness above 10", S(10.001, 1.0, 1.0, 1.0)), ("conductivity zero", S(0.1, 0.0, 1.0, 1.0)),
                ("conductivity above 500", S(0.1, 500.001, 1.0, 1.0)), ("density zero", S(0.1, 1.0, 0.0, 1.0)), ("density above 30000", S(0.1, 1.0, 30000.01, 1.0)), ("specific heat zero", S(0.1, 1.0, 1.0, 0.0)),
                ("specific heat above 10000", S(0.1, 1.0, 1.0, 10000.01)), ("thickness not a number", S(NAN, 1.0, 1.0, 1.0)), ("conductivity not a number", S(0.1, NAN, 1.0, 1.0)),
                ("density infinite", S(0.1, 1.0, INF, 1.0)), ("specific heat not a number", S(0.1, 1.0, 1.0, NAN)), ("conductivity negative", S(0.1, -1.0, 1.0, 1.0)), ("density negative", S(0.1, 1.0, -1.0, 1.0)),
                ("specific heat negative", S(0.1, 1.0, 1.0, -1.0))]:
    case("k_mass", lab, "c2", a_, refuse=True)
STACKS = [([0.1], [180000.0], 0.13, 0.04), ([0.05, 2.5, 0.1], [1000.0, 500.0, 1500.0], 0.13, 0.04), ([1e-3, 7.5], [0.0, 1.0e6], 0.0, 0.0), ([0.3, 0.3, 0.3, 0.3], [1.0, 2.0, 3.0, 4.0], 0.1, 0.2),
          ([1000.0], [1e9], 10.0, 10.0), ([0.2, 0.0001], [0.0, 1e9], 0.17, 0.04)]
for rs, cs, rsi, rse in STACKS:
    r = statistics.fsum([rsi, rse] + rs)
    case("k_stack", "%d layers" % len(rs), "c3", S(rsi, rse), S(*rs), S(*cs), want=S(r, 1.0 / r, statistics.fsum(cs)), tol=-1e-12)
for lab, a_, r_, c_ in [("no layers", S(0.1, 0.1), [], []), ("count mismatch", S(0.1, 0.1), S(0.5), S(1.0, 2.0)), ("zero resistance", S(0.1, 0.1), S(0.0), S(1.0)), ("resistance negative", S(0.1, 0.1), S(-0.5), S(1.0)),
                        ("resistance above 1000", S(0.1, 0.1), S(1000.001), S(1.0)), ("capacity negative", S(0.1, 0.1), S(0.5), S(-1.0)), ("capacity above 1e9", S(0.1, 0.1), S(0.5), S(1000000001.0)),
                        ("inside film negative", S(-0.001, 0.1), S(0.5), S(1.0)), ("outside film negative", S(0.1, -0.001), S(0.5), S(1.0)), ("inside film above 10", S(10.001, 0.1), S(0.5), S(1.0)),
                        ("outside film above 10", S(0.1, 10.001), S(0.5), S(1.0)), ("resistance not a number", S(0.1, 0.1), S(NAN), S(1.0)), ("capacity not a number", S(0.1, 0.1), S(0.5), S(NAN)),
                        ("film not a number", S(NAN, 0.1), S(0.5), S(1.0)), ("second layer bad", S(0.1, 0.1), S(0.5, -1.0), S(1.0, 1.0))]:
    case("k_stack", lab, "c4", a_, r_, c_, refuse=True)
case("k_stack", "largest accepted numbers", "c4", S(10.0, 10.0), S(1000.0), S(1e9), want=S(1020.0, 1.0 / 1020.0, 1e9), tol=-1e-12)
case("k_stack", "films of zero", "c4", S(0.0, 0.0), S(0.5), S(0.0), want=S(0.5, 2.0, 0.0), tol=-1e-12)
for lab, r_, c_ in [("more resistances than capacities", S(0.5, 0.25), S(1.0)), ("many more resistances than capacities", S(0.5, 0.25, 0.1, 0.2), S(1.0)), ("resistances but no capacities", S(0.5), []),
                    ("capacities but no resistances", [], S(1.0)), ("more capacities, three to two", S(0.5, 0.25), S(1.0, 2.0, 3.0))]:
    case("k_stack", lab, "c4", S(0.1, 0.1), r_, c_, refuse=True)


# ------------------------------------------------------------------ 5305 window for a glazing ratio
def wc(w, h, r):
    s = math.sqrt(r)
    return [w * s, h * s, (w - w * s) / 2, (h - h * s) / 2]


for w, h, r in [(10, 3, 0.4), (4, 2.5, 0.25), (1, 1, 0.95), (100, 20, 0.0625), (7.5, 3.2, 0.3), (0.5, 0.5, 0.01), (30, 3, 0.9), (2, 8, 0.5)]:
    case("k_wcentre", "wall %g by %g ratio %g" % (w, h, r), "c1", S(float(w), float(h), r), want=S(*wc(w, h, r)), tol=-1e-12)
for r in (0.05, 0.1, 0.2, 0.35, 0.5, 0.65, 0.8, 0.95):
    ww, wh, _, _ = wc(6.0, 3.0, r)
    case("k_wcentre", "area share of ratio %g" % r, "c2", S(6.0, 3.0, r), want=S(*wc(6.0, 3.0, r)), tol=-1e-12)
for lab, a_ in [("ratio zero", S(10.0, 3.0, 0.0)), ("ratio negative", S(10.0, 3.0, -0.1)), ("ratio above 0.95", S(10.0, 3.0, 0.9501)), ("width zero", S(0.0, 3.0, 0.4)), ("height zero", S(10.0, 0.0, 0.4)),
                ("width negative", S(-1.0, 3.0, 0.4)), ("height negative", S(10.0, -3.0, 0.4)), ("width above 10000", S(10000.01, 3.0, 0.4)), ("height above 10000", S(10.0, 10000.01, 0.4)),
                ("ratio not a number", S(10.0, 3.0, NAN)), ("width not a number", S(NAN, 3.0, 0.4)), ("height infinite", S(10.0, INF, 0.4))]:
    case("k_wcentre", lab, "c3", a_, refuse=True)
case("k_wcentre", "ratio exactly 0.95", "c3", S(10.0, 3.0, 0.95), want=S(*wc(10.0, 3.0, 0.95)), tol=-1e-12)
case("k_wcentre", "ratio just above 0.95 (1e-5)", "c3", S(10.0, 3.0, 0.95001), refuse=True)
case("k_wcentre", "ratio just above 0.95 (1e-9)", "c3", S(10.0, 3.0, 0.950000001), refuse=True)
case("k_wcentre", "largest wall", "c3", S(10000.0, 10000.0, 0.5), want=S(*wc(10000.0, 10000.0, 0.5)), tol=-1e-12)


def wb(w, h, r, sill, wh):
    ww = r * w * h / wh
    assert ww <= w and sill + wh <= h
    return [ww, wh, (w - ww) / 2, sill]


for w, h, r, sill, wh in [(10, 3, 0.3, 0.9, 1.2), (8, 2.5, 0.2, 0.0, 1.0), (6, 3, 0.5, 0.5, 2.0), (5, 3, 0.95, 0.0, 3.0), (20, 4, 0.1, 1.0, 0.5), (4, 3, 0.3, 0.9, 1.1), (3, 2, 0.25, 0.25, 0.75)]:
    case("k_wband", "wall %g by %g ratio %g sill %g height %g" % (w, h, r, sill, wh), "c4", S(float(w), float(h), r, sill, wh), want=S(*wb(w, h, r, sill, wh)), tol=-1e-12)
for lab, a_ in [("sill plus height above the wall", S(10.0, 3.0, 0.3, 2.0, 1.01)), ("band wider than the wall", S(10.0, 3.0, 0.9, 0.0, 1.0)), ("height zero", S(10.0, 3.0, 0.3, 0.0, 0.0)),
                ("height negative", S(10.0, 3.0, 0.3, 0.0, -1.0)), ("sill negative", S(10.0, 3.0, 0.3, -0.1, 1.0)), ("ratio zero", S(10.0, 3.0, 0.0, 0.0, 1.0)), ("ratio above 0.95", S(10.0, 3.0, 0.96, 0.0, 3.0)),
                ("sill not a number", S(10.0, 3.0, 0.3, NAN, 1.0)), ("height not a number", S(10.0, 3.0, 0.3, 0.0, NAN)), ("sill above 10000", S(10.0, 3.0, 0.3, 10000.5, 1.0)),
                ("height above 10000", S(10.0, 3.0, 0.3, 0.0, 10000.5)), ("wall width zero", S(0.0, 3.0, 0.3, 0.0, 1.0)), ("wall height zero", S(10.0, 0.0, 0.3, 0.0, 1.0)),
                ("wall width negative", S(-10.0, 3.0, 0.3, 0.0, 1.0)), ("wall height negative", S(10.0, -3.0, 0.3, 0.0, 1.0)), ("ratio negative", S(10.0, 3.0, -0.3, 0.0, 1.0))]:
    case("k_wband", lab, "c5", a_, refuse=True)
case("k_wband", "wall wider than 10000 is refused", "c5", S(10000.5, 3.0, 0.3, 0.0, 1.0), refuse=True)
case("k_wband", "wall taller than 10000 is refused", "c5", S(100.0, 10000.5, 0.1, 0.0, 3000.0), refuse=True)
case("k_wband", "wall exactly 10000 wide", "c5", S(10000.0, 3.0, 0.3, 0.0, 1.0), want=S(*wb(10000, 3, 0.3, 0.0, 1.0)), tol=-1e-12)
case("k_wband", "wall exactly 10000 tall", "c5", S(100.0, 10000.0, 0.1, 0.0, 3000.0), want=S(*wb(100, 10000, 0.1, 0.0, 3000.0)), tol=-1e-12)
case("k_wband", "window height exactly the wall height", "c5", S(10.0, 3.0, 0.3, 0.0, 3.0), want=S(*wb(10, 3, 0.3, 0.0, 3.0)), tol=-1e-12)
case("k_wband", "sill exactly the wall height is refused", "c5", S(10.0, 3.0, 0.3, 3.0, 0.5), refuse=True)
case("k_wband", "sill plus height exactly the wall height", "c5", S(10.0, 3.0, 0.3, 2.0, 1.0), want=S(*wb(10, 3, 0.3, 2.0, 1.0)), tol=-1e-12)
case("k_wband", "band exactly as wide as the wall", "c5", S(10.0, 3.0, 0.5, 0.0, 1.5), want=S(*wb(10, 3, 0.5, 0.0, 1.5)), tol=-1e-12)
case("k_wband", "band just narrower than the wall", "c5", S(10.0, 3.0, 0.5, 0.0, 1.6), want=S(*wb(10, 3, 0.5, 0.0, 1.6)), tol=-1e-12)
case("k_wband", "ratio exactly 0.95", "c5", S(10.0, 3.0, 0.95, 0.0, 3.0), want=S(*wb(10, 3, 0.95, 0.0, 3.0)), tol=-1e-12)
case("k_wband", "ratio just above 0.95 (0.951)", "c5", S(10.0, 3.0, 0.951, 0.0, 3.0), refuse=True)
case("k_wband", "ratio just above 0.95 (1e-5)", "c5", S(10.0, 3.0, 0.95001, 0.0, 3.0), refuse=True)
case("k_wband", "sill just below zero (0.001)", "c5", S(10.0, 3.0, 0.3, -0.001, 1.0), refuse=True)
case("k_wband", "sill just below zero (1e-9)", "c5", S(10.0, 3.0, 0.3, -1e-9, 1.0), refuse=True)
case("k_wband", "sill plus height above the wall by 1e-10", "c5", S(10.0, 3.0, 0.3, 2.0, 1.0000000001), refuse=True)
case("k_wband", "band wider than the wall by a hair", "c5", S(10.0, 3.0, 0.5, 0.0, 1.4999999999), refuse=True)
case("k_wband", "band wider than the wall by 1e-5 of the width", "c5", S(10.0, 3.0, 0.5, 0.0, 1.49999), refuse=True)


# ------------------------------------------------------------------ 8209 space from a boundary
def seg_touch(a, b_, c, d_):
    """closed segments share a point, exact rational arithmetic, by solving the parametric intersection instead of orientation signs"""
    ax, ay = a
    bx, by = b_
    cx, cy = c
    dx, dy = d_
    rx, ry = bx - ax, by - ay
    sx, sy = dx - cx, dy - cy
    den = rx * sy - ry * sx
    qx, qy = cx - ax, cy - ay
    if den != 0:
        t = F(qx * sy - qy * sx) / den
        u = F(qx * ry - qy * rx) / den
        return 0 <= t <= 1 and 0 <= u <= 1
    if qx * ry - qy * rx != 0:
        return False
    # parallel and on one line: compare the parameter intervals along r
    rr = rx * rx + ry * ry
    t0 = F(qx * rx + qy * ry, rr)
    t1 = t0 + F(sx * rx + sy * ry, rr)
    lo, hi = min(t0, t1), max(t0, t1)
    return hi >= 0 and lo <= 1


def space(pts, h):
    pts = [(F(x), F(y)) for x, y in pts]  # the doubles as exact rationals
    n = len(pts)
    if n < 3 or h <= 0 or h > 10000 or any(abs(c_) > 1e6 for pt in pts for c_ in pt):
        return None
    for i in range(n):
        if pts[i] == pts[(i + 1) % n]:
            return None
    for i in range(n):
        a, b_, c = pts[i], pts[(i + 1) % n], pts[(i + 2) % n]
        cr = (b_[0] - a[0]) * (c[1] - a[1]) - (b_[1] - a[1]) * (c[0] - a[0])
        dt = (b_[0] - a[0]) * (c[0] - b_[0]) + (b_[1] - a[1]) * (c[1] - b_[1])
        if cr == 0 and dt < 0:
            return None
    for i in range(n):
        for j in range(i + 2, n):
            if i == 0 and j == n - 1:
                continue
            if seg_touch(pts[i], pts[(i + 1) % n], pts[j], pts[(j + 1) % n]):
                return None
    twice = sum(pts[i][0] * pts[(i + 1) % n][1] - pts[(i + 1) % n][0] * pts[i][1] for i in range(n))
    area = abs(twice) / 2
    if area == 0:
        return None
    per = math.fsum(math.hypot(float(pts[(i + 1) % n][0] - pts[i][0]), float(pts[(i + 1) % n][1] - pts[i][1])) for i in range(n))
    return [float(area), per, float(area * F(h))]


def flat(pts):
    return [v for p in pts for v in p]


SPACES = [
    ("unit square", [(0, 0), (1, 0), (1, 1), (0, 1)], 3.0), ("rectangle clockwise", [(0, 0), (0, 4), (6, 4), (6, 0)], 2.5), ("triangle", [(0, 0), (4, 0), (0, 3)], 3.0),
    ("L shape", [(0, 0), (4, 0), (4, 2), (2, 2), (2, 5), (0, 5)], 2.7), ("concave arrow", [(0, 0), (4, 0), (2, 1), (4, 4), (0, 4)], 3.0), ("offset from the origin", [(100, 200), (110, 200), (110, 205), (100, 205)], 2.4),
    ("negative coordinates", [(-5, -5), (5, -5), (5, 5), (-5, 5)], 3.0), ("quarter-unit steps", [(0, 0), (0.25, 0), (0.25, 0.5), (0, 0.5)], 1.0), ("right triangle wide", [(0, 0), (1000, 0), (0, 1)], 1.0),
    ("U shape", [(0, 0), (6, 0), (6, 5), (4, 5), (4, 2), (2, 2), (2, 5), (0, 5)], 3.0), ("collinear extra corner", [(0, 0), (2, 0), (4, 0), (4, 3), (0, 3)], 3.0), ("star-like concave", [(0, 0), (3, 1), (6, 0), (5, 3), (6, 6), (3, 5), (0, 6), (1, 3)], 2.0),
    ("tall thin", [(0, 0), (0.5, 0), (0.5, 100), (0, 100)], 3.0), ("large", [(-1e5, -1e5), (1e5, -1e5), (1e5, 1e5), (-1e5, 1e5)], 3.0), ("nonconvex at corner zero", [(0, 0), (2, 1), (4, 0), (4, 4), (0, 4)], 3.0),
    ("pentagon", [(0, 0), (4, 0), (5, 3), (2, 5), (-1, 3)], 3.0)]
# a wedge whose non-adjacent edges have overlapping bounding boxes, do not touch, and whose lines cross the other edge: every start corner
WEDGE = [(0, 0), (10, 10), (0, 6), (2, 4), (0, 3)]
# notched polygons whose non-adjacent edges lie on one line but are disjoint: vertical, horizontal, diagonal
SPACES.append(("notch with two collinear vertical edges", [(0, 0), (4, 0), (4, 1), (3, 1), (3, 2), (4, 2), (4, 3), (0, 3)], 3.0))
SPACES.append(("notch with two collinear vertical edges on the left", [(0, 0), (4, 0), (4, 3), (0, 3), (0, 2), (1, 2), (1, 1), (0, 1)], 3.0))
SPACES.append(("notch with two collinear horizontal edges", [(0, 0), (1, 0), (1, 1), (2, 1), (2, 0), (3, 0), (3, 3), (0, 3)], 3.0))
SPACES.append(("two collinear diagonal edges", [(0, 0), (1, 1), (2, 0), (5, 0), (5, 5), (3, 3), (2, 4), (0, 3)], 3.0))
SPACES.append(("two collinear anti-diagonal edges", [(0, 0), (3, 0), (3, 3), (2, 2), (1, 3), (2, 4), (0, 4), (0, 3)], 3.0))
for k in range(len(WEDGE)):
    SPACES.append(("thin wedge starting at corner %d" % k, WEDGE[k:] + WEDGE[:k], 3.0))
for lab, pts, h in SPACES:
    r = space(pts, h)
    assert r is not None, lab
    case("k_space", lab, "c1", S(float(h)), S(*[float(v) for v in flat(pts)]), want=S(*r), tol=-1e-12)
    rev = list(reversed(pts))
    case("k_space", lab + " reversed", "c2", S(float(h)), S(*[float(v) for v in flat(rev)]), want=S(*space(rev, h)), tol=-1e-12)
    k = 1 % len(pts)
    rot = pts[k:] + pts[:k]
    case("k_space", lab + " starting elsewhere", "c2", S(float(h)), S(*[float(v) for v in flat(rot)]), want=S(*space(rot, h)), tol=-1e-12)
for lab, pts, h in SPACES:
    for (sx, sy, sc) in ((-37.0, 53.0, 1.0), (1000.0, -2000.0, 1.0), (0.0, 0.0, 0.01), (5.5, -7.25, 0.001)):
        pp = [(x * sc + sx, y * sc + sy) for x, y in pts]
        r = space(pp, h)
        assert r is not None, lab
        case("k_space", "%s moved by %g %g and scaled %g" % (lab, sx, sy, sc), "c1", S(float(h)), S(*[float(v) for v in flat(pp)]), want=S(*r), tol=-1e-12)
BAD = [
    ("bow tie", [(0, 0), (2, 2), (2, 0), (0, 2)], 3.0), ("two corners only", [(0, 0), (1, 1)], 3.0), ("one corner", [(0, 0)], 3.0), ("no corners", [], 3.0), ("collinear", [(0, 0), (1, 0), (2, 0)], 3.0),
    ("repeated corner", [(0, 0), (1, 0), (1, 0), (1, 1), (0, 1)], 3.0), ("closing corner repeated", [(0, 0), (1, 0), (1, 1), (0, 1), (0, 0)], 3.0), ("edge touches a corner", [(0, 0), (4, 0), (4, 4), (2, 0), (0, 4)], 3.0),
    ("corner touches an edge", [(0, 0), (4, 0), (4, 4), (2, 0), (2, 4)], 3.0), ("figure of eight", [(0, 0), (2, 0), (2, 2), (4, 2), (4, 4), (2, 4), (2, 2), (0, 2)], 3.0),
    ("spike back on itself", [(0, 0), (2, 0), (1, 0), (1, 1), (0, 1)], 3.0), ("crossing edges of a long polygon", [(0, 0), (4, 0), (4, 2), (1, 2), (1, -1), (3, -1), (3, 3), (0, 3)], 3.0),
    ("last edge crosses the first", [(0, 0), (4, 0), (4, 4), (2, 4), (2, -2)], 3.0), ("collinear overlapping non-adjacent edges", [(0, 0), (3, 0), (4, 3), (5, 0), (2, 0)], 3.0), ("height zero", [(0, 0), (1, 0), (1, 1), (0, 1)], 0.0), ("height negative", [(0, 0), (1, 0), (1, 1), (0, 1)], -1.0),
    ("corner beyond range", [(0, 0), (2e6, 0), (2e6, 1), (0, 1)], 3.0), ("height above range", [(0, 0), (1, 0), (1, 1), (0, 1)], 10000.5)]
# random integer polygons on a small grid: the oracle decides, so accepted and refused boundaries of every kind turn up
rng_s = random.Random(1270)
n_ok = n_bad = 0
while n_ok < 120 or n_bad < 160:
    n_pts = rng_s.randint(3, 7)
    pp = [(rng_s.randint(-4, 4), rng_s.randint(-4, 4)) for _ in range(n_pts)]
    r = space(pp, 2.0)
    if r is not None and n_ok < 120:
        n_ok += 1
        case("k_space", "random polygon %d (accepted)" % n_ok, "c1", S(2.0), S(*[float(v) for v in flat(pp)]), want=S(*r), tol=-1e-12)
    elif r is None and n_bad < 160:
        n_bad += 1
        case("k_space", "random polygon %d (refused)" % n_bad, "c3", S(2.0), S(*[float(v) for v in flat(pp)]), refuse=True)
BAD_MOVED = []
for lab, pts, h in BAD:
    if len(pts) >= 3 and h == 3.0 and "range" not in lab:
        for (sx, sy, sc) in ((-37.0, 53.0, 1.0), (0.0, 0.0, 0.01), (1000.0, -2000.0, 1.0)):
            BAD_MOVED.append(("%s moved by %g %g and scaled %g" % (lab, sx, sy, sc), [(x * sc + sx, y * sc + sy) for x, y in pts], h))
for lab, pts, h in BAD + BAD_MOVED:
    for rot in range(max(1, len(pts))):
        for rev in (False, True):
            q_ = pts[rot:] + pts[:rot]
            q_ = list(reversed(q_)) if rev else q_
            assert space(q_, h) is None, lab
            case("k_space", "%s (start %d%s)" % (lab, rot, ", reversed" if rev else ""), "c3", S(float(h)), S(*[float(v) for v in flat(q_)]), refuse=True)
for lab, inn, in2 in [("corner not a number", S(3.0), S(0.0, 0.0, NAN, 0.0, 1.0, 1.0)), ("corner infinite", S(3.0), S(0.0, 0.0, INF, 0.0, 1.0, 1.0)), ("height not a number", S(NAN), S(0.0, 0.0, 1.0, 0.0, 1.0, 1.0)),
                      ("height infinite", S(INF), S(0.0, 0.0, 1.0, 0.0, 1.0, 1.0)), ("y not a number", S(3.0), S(0.0, 0.0, 1.0, NAN, 1.0, 1.0))]:
    case("k_space", lab, "c3", inn, in2, refuse=True)
case("k_space", "corner exactly at the range limit", "c4", S(3.0), S(-1e6, -1e6, 1e6, -1e6, 1e6, 1e6), want=S(*space([(-1e6, -1e6), (1e6, -1e6), (1e6, 1e6)], 3.0)), tol=-1e-12)
case("k_space", "height exactly 10000", "c4", S(10000.0), S(0.0, 0.0, 1.0, 0.0, 1.0, 1.0, 0.0, 1.0), want=S(*space([(0, 0), (1, 0), (1, 1), (0, 1)], 10000.0)), tol=-1e-12)
case("k_space", "thin sliver", "c4", S(1.0), S(0.0, 0.0, 1000.0, 0.0, 500.0, 0.001), want=S(*space([(0, 0), (1000, 0), (500, 0.001)], 1.0)), tol=-1e-12)
case("k_space", "corner just past the range limit", "c3", S(3.0), S(-1e6, -1e6, 1000000.5, -1e6, 1e6, 1e6), refuse=True)
case("k_space", "corner just below the lower limit", "c3", S(3.0), S(-1000000.5, -1e6, 1e6, -1e6, 1e6, 1e6), refuse=True)
case("k_space", "y just past the range limit", "c3", S(3.0), S(0.0, 0.0, 1.0, 0.0, 1.0, 1000000.5), refuse=True)
case("k_space", "y just below the lower limit", "c3", S(3.0), S(0.0, -1000000.5, 1.0, 0.0, 1.0, 1.0), refuse=True)


# ------------------------------------------------------------------ 5544 daylight factor
def dfo(sens, sky, target):
    f = [100.0 * s / sky for s in sens]
    avg = sum(f) / len(f)
    if avg <= 0:
        return None
    return f, [avg, min(f), min(f) / avg, sum(1 for v in f if v >= target) / len(f)]


for sens, sky, tg in [([500, 300, 200, 100], 10000, 2.0), ([100], 10000, 1.0), ([1000, 1000], 10000, 10.0), ([0, 400, 800], 8000, 5.0), ([250, 500, 750, 1000, 1250], 12500, 5.0),
                      ([1e6, 0.5], 1e6, 100.0), ([123.4, 567.8, 90.1, 2345.6], 32000, 1.7), ([10] * 7, 1000, 1.0), ([3, 1, 2, 5, 4], 100, 4.0), ([200, 200, 200], 10000, 2.0)]:
    f, st = dfo(sens, sky, tg)
    case("k_df", "%d sensors sky %g target %g" % (len(sens), sky, tg), "c1", S(float(sky), float(tg)), S(*[float(v) for v in sens]), want=S(*st), want2=S(*f), tol=-1e-12)
for tg in (0.0, 0.5, 1.0, 1.5, 2.0, 2.5, 5.0, 10.0, 100.0):
    sens = [100.0, 200.0, 300.0, 400.0, 500.0]
    f, st = dfo(sens, 10000.0, tg)
    case("k_df", "target %g around the factors 1 to 5" % tg, "c2", S(10000.0, tg), S(*sens), want=S(*st), want2=S(*f), tol=-1e-12)
for lab, inn, in2 in [("no sensors", S(10000.0, 2.0), []), ("sky zero", S(0.0, 2.0), S(100.0)), ("sky negative", S(-1.0, 2.0), S(100.0)), ("sky above a million", S(1000001.0, 2.0), S(100.0)),
                      ("target negative", S(10000.0, -0.001), S(100.0)), ("target above 100", S(10000.0, 100.001), S(100.0)), ("sensor negative", S(10000.0, 2.0), S(100.0, -0.001)),
                      ("sensor above a million", S(10000.0, 2.0), S(100.0, 1000001.0)), ("all sensors dark", S(10000.0, 2.0), S(0.0, 0.0)), ("sky not a number", S(NAN, 2.0), S(100.0)),
                      ("sensor not a number", S(10000.0, 2.0), S(100.0, NAN)), ("target not a number", S(10000.0, NAN), S(100.0)), ("sensor infinite", S(10000.0, 2.0), S(INF)), ("sky infinite", S(INF, 2.0), S(100.0))]:
    case("k_df", lab, "c3", inn, in2, refuse=True)
case("k_df", "one dark sensor among others", "c3", S(10000.0, 0.0), S(0.0, 100.0), want=S(*dfo([0.0, 100.0], 10000.0, 0.0)[1]), want2=S(*dfo([0.0, 100.0], 10000.0, 0.0)[0]), tol=-1e-12)
case("k_df", "sky exactly a million", "c3", S(1000000.0, 100.0), S(1000000.0), want=S(*dfo([1e6], 1e6, 100.0)[1]), want2=S(*dfo([1e6], 1e6, 100.0)[0]), tol=-1e-12)
case("k_df", "sensor exactly a million", "c3", S(1000000.0, 100.0), S(1000000.0, 1.0), want=S(*dfo([1e6, 1.0], 1e6, 100.0)[1]), want2=S(*dfo([1e6, 1.0], 1e6, 100.0)[0]), tol=-1e-12)


# ------------------------------------------------------------------ 5330 spatial daylight autonomy
def sda(rows, areas, lux, share):
    h = len(rows[0])
    tot = math.fsum(areas)
    ok = math.fsum(a for r, a in zip(rows, areas) if sum(1 for e in r if e >= lux) >= share * h)
    return ok / tot


def sda_case(lab, cl, rows, areas, lux, share):
    case("k_sda", lab, cl, S(float(lux), share, str(len(rows[0]))), S(*[float(a) for a in areas]), S(*[float(e) for r in rows for e in r]), want=S(sda(rows, areas, lux, share)), tol=-1e-12)


sda_case("all pass", "c1", [[400, 500, 600, 700]] * 3, [1, 2, 3], 300, 0.5)
sda_case("none pass", "c1", [[100, 200, 100, 200]] * 3, [1, 2, 3], 300, 0.5)
sda_case("half by area", "c1", [[400, 500, 600, 700], [100, 100, 100, 100]], [5, 5], 300, 0.5)
sda_case("area weighted", "c1", [[400] * 4, [100] * 4, [400] * 4], [1.5, 6.0, 2.5], 300, 0.5)
sda_case("share as a fraction of hours exactly met", "c2", [[300, 300, 100, 100]], [1.0], 300, 0.5)
sda_case("one hour short of the share", "c2", [[300, 100, 100, 100]], [1.0], 300, 0.5)
sda_case("lux threshold met exactly counts", "c2", [[300.0, 299.999, 300.0001, 300.0]], [1.0], 300, 0.75)
sda_case("just below the lux threshold", "c2", [[299.9999] * 4], [1.0], 300, 0.25)
sda_case("share zero passes everything", "c2", [[0, 0, 0], [1, 1, 1]], [1.0, 1.0], 300, 0.0)
sda_case("share one needs every hour", "c2", [[400, 400, 400], [400, 400, 299]], [1.0, 1.0], 300, 1.0)
sda_case("share one quarter", "c2", [[400, 100, 100, 100, 100, 100, 100, 100], [100] * 8], [1.0, 3.0], 300, 0.25)
sda_case("single hour", "c3", [[500], [100], [300]], [1, 1, 1], 300, 0.5)
sda_case("many hours", "c3", [[(i * 37) % 1000 for i in range(200)], [(i * 53) % 1000 for i in range(200)]], [2.0, 3.0], 500, 0.5)
sda_case("zero lux target", "c3", [[0, 0], [0, 1]], [1.0, 1.0], 0, 1.0)
sda_case("fractional area", "c3", [[400, 400], [100, 100], [400, 400]], [0.1, 0.2, 0.3], 300, 0.5)
for lab, inn, in2, in3 in [("no sensors", S(300.0, 0.5, "1"), [], []), ("area count mismatch", S(300.0, 0.5, "2"), S(1.0), S(400.0, 400.0, 400.0, 400.0)), ("no hours", S(300.0, 0.5, "0"), S(1.0), []),
                           ("ragged rows", S(300.0, 0.5, "2"), S(1.0, 1.0), S(400.0, 400.0, 400.0)), ("area zero", S(300.0, 0.5, "1"), S(0.0), S(400.0)), ("area negative", S(300.0, 0.5, "1"), S(-1.0), S(400.0)),
                           ("share above 1", S(300.0, 1.001, "1"), S(1.0), S(400.0)), ("share negative", S(300.0, -0.001, "1"), S(1.0), S(400.0)), ("lux negative", S(-0.001, 0.5, "1"), S(1.0), S(400.0)),
                           ("lux above a million", S(1000001.0, 0.5, "1"), S(1.0), S(400.0)), ("illuminance negative", S(300.0, 0.5, "1"), S(1.0), S(-1.0)), ("illuminance above a million", S(300.0, 0.5, "1"), S(1.0), S(1000001.0)),
                           ("illuminance not a number", S(300.0, 0.5, "1"), S(1.0), S(NAN)), ("area not a number", S(300.0, 0.5, "1"), S(NAN), S(400.0)), ("share not a number", S(300.0, NAN, "1"), S(1.0), S(400.0)),
                           ("lux not a number", S(NAN, 0.5, "1"), S(1.0), S(400.0)), ("area above a million", S(300.0, 0.5, "1"), S(1000001.0), S(400.0)), ("area infinite", S(300.0, 0.5, "1"), S(INF), S(400.0))]:
    case("k_sda", lab, "c4", inn, in2, in3, refuse=True)
sda_case("lux exactly a million", "c4", [[1e6, 1e6]], [1.0], 1e6, 0.5)
# rows of unequal length: ins[3:] lists the lengths of the second and later rows (the first row has length ins[2])
for lab, lens, flatn, areas in [("second row longer than the first", (2, 3), 5, (1.0, 1.0)), ("second row shorter than the first", (3, 2), 5, (1.0, 1.0)), ("third row longer", (2, 2, 3), 7, (1.0, 1.0, 1.0)),
                                ("only the middle row differs", (2, 3, 2), 7, (1.0, 1.0, 1.0)), ("first row has one hour, second has two", (1, 2), 3, (1.0, 1.0))]:
    case("k_sda", lab, "c4", S(300.0, 0.5, str(lens[0])) + [str(x) for x in lens[1:]], S(*areas), S(*[400.0] * flatn), refuse=True)
case("k_sda", "more areas than sensor rows", "c4", S(300.0, 0.5, "1"), S(1.0, 1.0), S(400.0), refuse=True)
case("k_sda", "many more areas than sensor rows", "c4", S(300.0, 0.5, "2"), S(1.0, 1.0, 1.0), S(400.0, 400.0, 400.0, 400.0), refuse=True)
case("k_sda", "two rows, one area", "c4", S(300.0, 0.5, "2"), S(1.0), S(400.0, 400.0, 400.0, 400.0), refuse=True)
# the share times the hours is compared in double arithmetic: 0.07 * 100 is 7.000000000000001, so 7 passing hours do not meet it
assert 0.07 * 100 > 7 and 0.29 * 100 < 29 and 0.57 * 100 < 57
for share_, hrs_, npass_ in [(0.07, 100, 7), (0.07, 100, 6), (0.29, 100, 29), (0.29, 100, 28), (0.57, 100, 57), (0.57, 100, 56), (0.14, 50, 7), (0.7, 10, 7)]:
    row_ = [400.0] * npass_ + [100.0] * (hrs_ - npass_)
    sda_case("share %g of %d hours with %d passing" % (share_, hrs_, npass_), "c2", [row_, [100.0] * hrs_], [1.0, 1.0], 300, share_)
sda_case("area exactly a million", "c4", [[400], [100]], [1e6, 1.0], 300, 0.5)
sda_case("illuminance exactly a million", "c4", [[1e6]], [1.0], 300, 0.5)


# ------------------------------------------------------------------ 6302 objectives
case("k_objwords", "declared objective words", "c1", want=["minimise", "maximise", "target"])
for word in ("minimise", "maximise", "target"):
    for v in (0.0, 1.0, -1.0, 3.5, -7.25, 1e300, -1e-300):
        for tg in (0.0, 2.0, -2.0, 3.5):
            o = v if word == "minimise" else (-v if word == "maximise" else abs(v - tg))
            case("k_obj", "%s value %g target %g" % (word, v, tg), "c2" if word != "target" else "c3", S(word, v, tg), want=S(o), tol=-1e-12)
case("k_obj", "negative zero maximised", "c2", S("maximise", 0.0, 0.0), want=S(-0.0))
case("k_obj", "target above and below", "c3", S("target", 1.0, 3.0), want=S(2.0))
case("k_obj", "target below", "c3", S("target", 5.0, 3.0), want=S(2.0))
case("k_obj", "target hit gives zero", "c3", S("target", 3.0, 3.0), want=S(0.0))
for word in ("Minimise", "MINIMISE", "minimize", "min", "max", "maximize", "Maximise", "Target", "TARGET", "", " minimise", "minimise ", "minimise\t", "maximise\r", "target\f", "target\n", "min\x00imise",
             "maximise\x00", "\x1ftarget", "target\xa0", "minimise\x0b", "reach", "goal"):
    case("k_obj", "word %r is refused" % word, "c4", S(word, 1.0, 0.0), refuse=True)
for lab, v, tg in [("value not a number", NAN, 0.0), ("target not a number", 1.0, NAN), ("value infinite", INF, 0.0), ("target infinite", 1.0, INF), ("value minus infinite", -INF, 0.0)]:
    case("k_obj", lab, "c4", S("minimise", v, tg), refuse=True)
    case("k_obj", lab + " (target word)", "c4", S("target", v, tg), refuse=True)

# ------------------------------------------------------------------ 5008 grouped aggregation
case("k_aggwords", "declared aggregation words", "c1", want=["average", "total", "maximum", "minimum"])


def agg(vals, sizes, op):
    out, at = [], 0
    for g in sizes:
        blk = vals[at:at + g]
        at += g
        out.append({"average": math.fsum(blk) / g, "total": math.fsum(blk), "maximum": max(blk), "minimum": min(blk)}[op])
    return out


def agg_case(lab, cl, vals, sizes, op):
    case("k_agg", lab, cl, S(op), S(*[float(v) for v in vals]), [str(s) for s in sizes], want=S(*agg(vals, sizes, op)), tol=-1e-12)


HOURS = [round(RNG.uniform(-20, 40), 3) for _ in range(24 * 365)]
for op in ("average", "total", "maximum", "minimum"):
    agg_case("daily groups of a year, %s" % op, "c2", HOURS, [24] * 365, op)
    agg_case("monthly groups of a year, %s" % op, "c3", HOURS, [24 * m for m in (31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31)], op)
    agg_case("custom uneven groups, %s" % op, "c4", [3, 1, 4, 1, 5, 9, 2, 6, 5, 3], [1, 2, 3, 4], op)
    agg_case("one group of everything, %s" % op, "c4", [3, 1, 4, 1, 5], [5], op)
    agg_case("groups of one keep the values, %s" % op, "c4", [3, -1, 4, -1, 5], [1] * 5, op)
    agg_case("negative numbers, %s" % op, "c4", [-3, -1, -4, -1, -5, -9], [3, 3], op)
    agg_case("a single number, %s" % op, "c4", [2.5], [1], op)
    agg_case("equal numbers, %s" % op, "c4", [7.25] * 6, [2, 4], op)
    agg_case("extremes at group ends, %s" % op, "c4", [9, 1, 1, 9, 5, 0, 0, 5], [4, 4], op)
for lab, vals, sizes, op in [("sizes do not cover the values", [1.0, 2.0, 3.0], [1, 1], "total"), ("sizes exceed the values", [1.0, 2.0], [1, 2], "total"), ("empty sizes", [1.0], [], "total"),
                             ("empty values and sizes", [], [], "total"), ("zero size", [1.0, 2.0], [0, 2], "total"), ("negative size", [1.0, 2.0, 3.0], [-1, 4], "total"), ("value not a number", [1.0, NAN], [2], "total"),
                             ("value infinite", [1.0, INF], [2], "maximum"), ("value minus infinite", [-INF, 1.0], [2], "minimum"), ("empty values with a size", [], [1], "total")]:
    case("k_agg", lab, "c5", S(op), S(*[float(v) for v in vals]), [str(s) for s in sizes], refuse=True)
for op in ("Average", "AVERAGE", "mean", "median", "sum", "Total", "max", "min", "Maximum", "Minimum", "", " total", "total ", "total\t", "average\r", "maximum\f", "minimum\n", "total\x00", "average\x00x", "\x1ftotal", "maximum\xa0", "minimum\x0b"):
    case("k_agg", "word %r is refused" % op, "c5", S(op), S(1.0, 2.0), ["2"], refuse=True)

# ------------------------------------------------------------------ rows
ROWS = []
ROWS_SPEC = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "censusonehundredtwentyseven_spec.json"), encoding="utf-8"))


def build():
    data = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredtwentyseven.py - do not edit; regenerate with the script.",
            "// Case tables of the census127 family. Every expected value comes from the Python oracles named in the generator.",
            "#pragma once", "", "#include <vector>", "", '#include "../fam_censusonehundredtwentyseven_types.h"', "", "namespace %s {" % NS, ""]
    for tab, (ty, lines) in OUT.items():
        data.append("inline const std::vector<%s> %s = {" % (ty, tab))
        data += ["    " + ln + "," for ln in lines]
        data += ["};", ""]
    data.append("}  // namespace %s" % NS)
    tests = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredtwentyseven.py - do not edit; regenerate with the script.",
             "// One registered test per Register row; each runs only its own row's cases from data/fam_censusonehundredtwentyseven_data.h through fam_censusonehundredtwentyseven_support.h.",
             '#include "data/fam_censusonehundredtwentyseven_data.h"', '#include "fam_censusonehundredtwentyseven_support.h"', '#include "test_registry.h"', ""]
    rows = []
    for i, r in enumerate(ROWS_SPEC):
        tests.append("D8_EXTRA_TEST(%s) {" % r["test"])
        for grp in r["groups"]:
            for (fn, table) in r["checks"]:
                if grp in GROUPS[table]:
                    tests.append("  // clause: %s %s" % (r["id"], grp))
                    tests.append('  %s::%s("%s", %s::%s, "%s");' % (NS, fn, r["id"], NS, table, grp))
        tests += ["}", ""]
        cl = r["clauses"]
        names = "; ".join("%s: %s" % (g, cl[g]) for g in r["groups"])
        split_id = "D8-GH-SPLITB-%04d" % (SPLIT_BASE + i)
        rows.append({"id": r["id"], "test": "extra::" + r["test"], "op": r["op"], "split_id": split_id, "program": "grasshopper", "statement": r["statement"], "corpus": r["corpus"] + ": " + ", ".join("%d cases in %s" % (len(OUT[t][1]), t) for _, t in r["checks"]),
                     "tolerance": {"class": r["tclass"], "threshold": r["tol"]}, "rest": r["rest"], "clauses": [{"id": g, "text": cl[g]} for g in r["groups"]],
                     "notes": "P2 census127 2026-12-31: narrowed to the clauses %s; independent Python oracle in tools/xo/family_harness/gen_censusonehundredtwentyseven.py; remainder row %s." % (names, split_id)})
    return {"dino8-kernel/tests/extra/data/fam_censusonehundredtwentyseven_data.h": "\n".join(data) + "\n",
            "dino8-kernel/tests/extra/fam_censusonehundredtwentyseven_tests.cpp": "\n".join(tests),
            "tools/xo/family_harness/censusonehundredtwentyseven_rows.json": json.dumps(rows, indent=1, ensure_ascii=False, sort_keys=True) + "\n"}


SPLIT_BASE = 9461


def main():
    outs = build()
    bad = 0
    for rel, text in outs.items():
        path = os.path.join(ROOT, rel)
        if "--check" in sys.argv:
            if not os.path.exists(path) or open(path, encoding="utf-8").read() != text:
                print("DIFFERS:", rel)
                bad = 1
        else:
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, "w", encoding="utf-8", newline="\n") as f:
                f.write(text)
    print("check failed" if bad else "ok", {t: len(v[1]) for t, v in OUT.items()})
    return bad


sys.exit(main())
