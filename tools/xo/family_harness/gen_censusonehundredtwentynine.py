#!/usr/bin/env python3
"""Oracle generator of the census129 family (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censusonehundredtwentynine_data.h, dino8-kernel/tests/extra/fam_censusonehundredtwentynine_tests.cpp and
tools/xo/family_harness/censusonehundredtwentynine_rows.json. `--check` fails when a committed output differs.

Every expected value is computed here with no call into the repository: calendar arithmetic by day counting, exact fractions for the thermal
and elastic formulas, plain coordinate lists for polygons and panels, the 400-year Gregorian cycle for the date conversion, vector algebra for the goals.
The specification (names, ranges, defaults, messages) is this table's own choice and is no statement about any other program.
"""
import datetime
import json
import math
import os
import sys
from fractions import Fraction

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
INF = float("inf")
NAN = float("nan")
NS = "fam_censusonehundredtwentynine"
PFX = "FamCensusOneHundredTwentyNine"


def d(v):
    if v != v:
        return "std::numeric_limits<double>::quiet_NaN()"
    if v == INF:
        return "std::numeric_limits<double>::infinity()"
    if v == -INF:
        return "(-std::numeric_limits<double>::infinity())"
    return repr(float(v))


def dl(xs):
    return "{" + ", ".join(d(x) for x in xs) + "}"


def q(s):
    out = ""
    for ch in s.encode("utf-8"):
        if 32 <= ch < 127 and chr(ch) not in '"\\?':
            out += chr(ch)
        else:
            out += "\\%03o" % ch
    return '"' + out + '"'


class Row:
    def __init__(self, rid, key, test, adapter, name, clauses, tol_class, tol_threshold, rest, statement, kind="num"):
        self.rid, self.key, self.test, self.adapter, self.name = rid, key, test, adapter, name
        self.clauses = clauses  # list of (cid, text)
        self.tol_class, self.tol_threshold, self.rest, self.statement = tol_class, tol_threshold, rest, statement
        self.cases = []
        self.kind = kind
        self.override = {}
        self.area = None

    def add(self, clause, label, inp, want=None, err="", tol=1e-12):
        assert clause in [c for c, _ in self.clauses], (self.rid, clause)
        if err:
            assert want is None
        else:
            assert want is not None, label
        self.cases.append((clause, label, list(inp), err, list(want or []), tol))

    def text(self, clause, label, word, want=None, err=""):
        self.cases.append((clause, label, word, err, want, 0))

    def count(self, clause):
        return sum(1 for c in self.cases if c[0] == clause)


ROWS = []


def close_tol(vals, rel=1e-13, floor=1e-12):
    m = max([abs(v) for v in vals if v == v and abs(v) != INF] + [0.0])
    return max(floor, rel * m)


# ======================================================================== 0184 analysis period
MDAYS = [31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31]
STEPS_OK = [1, 2, 3, 4, 5, 6, 10, 12, 15, 20, 30, 60]


def period_oracle(sm, sd, sh, em, ed, eh, ts):
    if ed == 0:
        ed = MDAYS[em - 1]
    a = datetime.date(2001, sm, sd)
    b = datetime.date(2001 if (em, ed) >= (sm, sd) else 2002, em, ed)
    days = (b - a).days + 1
    hrs, h = 0, sh
    while True:
        hrs += 1
        if h == eh:
            break
        h = (h + 1) % 24
    return days * hrs * ts


r = Row("D8-GH-CENSUS-0184", "period", "AnalysisPeriod", "AdPeriod", "LB Analysis Period",
        [("c1", "the default period is the whole 365-day year, every hour, one step per hour: 8760 steps, and each value may be changed alone, the end day defaulting to the last day of the end month"),
         ("c2", "the step count is days times hours of the daily window times steps per hour, for periods inside a year and for one-day and one-hour periods"),
         ("c3", "an end day before the start day wraps over the year end and an end hour before the start hour wraps over midnight"),
         ("c4", "a month outside 1 to 12, a day outside the month (no 29 February), an hour outside 0 to 23 or an unlisted timestep is refused with a message naming the value"),
         ("c5", "every whole number from -1 to 61 that is in the timestep list is accepted and every one outside it is refused"),
         ("c6", "the declared list of timestep choices is exactly 1, 2, 3, 4, 5, 6, 10, 12, 15, 20, 30, 60")],
        "EXACT", "step counts, choice list and messages equal exactly",
        "the component's own ports (time zone, leap-year flag, the list of hours of the year behind the period) and its behaviour in the reference application's own calendar",
        "Dino 8 provides LB Analysis Period (Plugin Ladybug > Weather and Sun): an analysis period is given by start month, start day, start hour, end month, end day, end hour and timesteps per hour in a 365-day year; with nothing given it is the whole year, hours 0 to 23, one step per hour (8760 steps), each value may be changed alone and an end day of 0 or none means the last day of the end month; the step count is the number of days, counted inclusively, times the number of hours of the daily window times the timesteps, where an end day before the start day wraps over the end of the year and an end hour before the start hour wraps over midnight; a month outside 1 to 12, a day outside its month (there is no 29 February), an hour outside 0 to 23 or a timestep other than 1, 2, 3, 4, 5, 6, 10, 12, 15, 20, 30 or 60 is refused with a message that names the value and leaves the result unchanged.")
r.add("c1", "nothing given", [], [8760])
r.add("c1", "all seven given as the defaults", [1, 1, 0, 12, 31, 23, 1], [8760])
r.add("c1", "only the start month given", [3], [period_oracle(3, 1, 0, 12, 0, 23, 1)])
r.add("c1", "start month and day given", [3, 15], [period_oracle(3, 15, 0, 12, 0, 23, 1)])
r.add("c1", "start hour given", [1, 1, 6], [period_oracle(1, 1, 6, 12, 0, 23, 1)])
r.add("c1", "end month given, end day defaults to its last day", [1, 1, 0, 6], [period_oracle(1, 1, 0, 6, 30, 23, 1)])
r.add("c1", "end month February, end day defaults to 28", [1, 1, 0, 2], [period_oracle(1, 1, 0, 2, 28, 23, 1)])
r.add("c1", "end day 0 means the last day", [1, 1, 0, 4, 0], [period_oracle(1, 1, 0, 4, 30, 23, 1)])
r.add("c1", "end hour given", [1, 1, 0, 12, 0, 11], [period_oracle(1, 1, 0, 12, 31, 11, 1)])
r.add("c1", "timestep given", [1, 1, 0, 12, 0, 23, 4], [8760 * 4])
for m in range(12):
    r.add("c2", "whole month %d" % (m + 1), [m + 1, 1, 0, m + 1, MDAYS[m], 23, 1], [MDAYS[m] * 24])
    r.add("c2", "end day default for month %d" % (m + 1), [m + 1, 1, 0, m + 1], [MDAYS[m] * 24])
    r.add("c2", "last day of month %d alone" % (m + 1), [m + 1, MDAYS[m], 0, m + 1, MDAYS[m], 23, 1], [24])
r.add("c2", "a single day", [5, 17, 0, 5, 17, 23, 1], [24])
r.add("c2", "a single hour of a single day", [5, 17, 9, 5, 17, 9, 1], [1])
r.add("c2", "a single hour with six steps", [5, 17, 9, 5, 17, 9, 6], [6])
r.add("c2", "two hours ten days", [2, 1, 8, 2, 10, 9, 1], [period_oracle(2, 1, 8, 2, 10, 9, 1)])
r.add("c2", "office hours across months", [3, 5, 9, 10, 20, 17, 2], [period_oracle(3, 5, 9, 10, 20, 17, 2)])
for ts in STEPS_OK:
    r.add("c2", "steps per hour %d" % ts, [6, 1, 0, 8, 31, 23, ts], [period_oracle(6, 1, 0, 8, 31, 23, ts)])
r.add("c2", "first day to first day of the next month", [1, 1, 0, 2, 1, 23, 1], [period_oracle(1, 1, 0, 2, 1, 23, 1)])
r.add("c2", "Feb 28 to Mar 1", [2, 28, 0, 3, 1, 23, 1], [period_oracle(2, 28, 0, 3, 1, 23, 1)])
r.add("c3", "end day before start day wraps the year", [12, 25, 0, 1, 5, 23, 1], [period_oracle(12, 25, 0, 1, 5, 23, 1)])
r.add("c3", "end month before start month wraps the year", [11, 1, 0, 2, 0, 23, 1], [period_oracle(11, 1, 0, 2, 28, 23, 1)])
r.add("c3", "end day one before start day is nearly the whole year", [6, 10, 0, 6, 9, 23, 1], [period_oracle(6, 10, 0, 6, 9, 23, 1)])
r.add("c3", "Jan 1 start with Dec 31 end is the whole year", [1, 1, 0, 12, 31, 23, 1], [8760])
r.add("c3", "same day with a wrapped hour window is one day", [4, 4, 22, 4, 4, 5, 1], [period_oracle(4, 4, 22, 4, 4, 5, 1)])
r.add("c3", "end hour before start hour wraps midnight", [1, 1, 22, 1, 3, 5, 1], [period_oracle(1, 1, 22, 1, 3, 5, 1)])
r.add("c3", "end hour one before start hour is a full day", [1, 1, 7, 1, 1, 6, 1], [24])
r.add("c3", "start hour 23 end hour 0", [1, 1, 23, 1, 2, 0, 3], [period_oracle(1, 1, 23, 1, 2, 0, 3)])
r.add("c3", "both wraps", [12, 30, 20, 1, 2, 4, 2], [period_oracle(12, 30, 20, 1, 2, 4, 2)])
MSG = {"sm": "start month must be 1 to 12", "em": "end month must be 1 to 12", "sd": "start day must be 1 to the length of the start month",
       "ed": "end day must be 1 to the length of the end month", "sh": "start hour must be 0 to 23", "eh": "end hour must be 0 to 23",
       "ts": "timestep must be one of 1, 2, 3, 4, 5, 6, 10, 12, 15, 20, 30, 60"}
for bad in (0, 13, -1, 100):
    r.add("c4", "start month %d" % bad, [bad, 1, 0, 12, 31, 23, 1], err=MSG["sm"])
    r.add("c4", "end month %d" % bad, [1, 1, 0, bad, 31, 23, 1], err=MSG["em"])
for m in range(12):
    r.add("c4", "start day past month %d" % (m + 1), [m + 1, MDAYS[m] + 1, 0, 12, 31, 23, 1], err=MSG["sd"])
    r.add("c4", "end day past month %d" % (m + 1), [1, 1, 0, m + 1, MDAYS[m] + 1, 23, 1], err=MSG["ed"])
    r.add("c4", "last day of month %d accepted as start" % (m + 1), [m + 1, MDAYS[m], 0, 12, 31, 23, 1], [period_oracle(m + 1, MDAYS[m], 0, 12, 31, 23, 1)])
    r.add("c4", "last day of month %d accepted as end" % (m + 1), [1, 1, 0, m + 1, MDAYS[m], 23, 1], [period_oracle(1, 1, 0, m + 1, MDAYS[m], 23, 1)])
r.add("c4", "start day 0", [5, 0, 0, 12, 31, 23, 1], err=MSG["sd"])
r.add("c4", "start day negative", [5, -3, 0, 12, 31, 23, 1], err=MSG["sd"])
r.add("c4", "end day negative", [5, 1, 0, 6, -1, 23, 1], err=MSG["ed"])
r.add("c4", "start hour -1", [1, 1, -1, 12, 31, 23, 1], err=MSG["sh"])
r.add("c4", "start hour 24", [1, 1, 24, 12, 31, 23, 1], err=MSG["sh"])
r.add("c4", "end hour -1", [1, 1, 0, 12, 31, -1, 1], err=MSG["eh"])
r.add("c4", "end hour 24", [1, 1, 0, 12, 31, 24, 1], err=MSG["eh"])
r.add("c4", "start hour 23 accepted", [1, 1, 23, 12, 31, 23, 1], [period_oracle(1, 1, 23, 12, 31, 23, 1)])
r.add("c4", "both month and hour bad names the month first", [13, 1, 24, 12, 31, 23, 1], err=MSG["sm"])
r.add("c4", "bad start day and bad hour names the day first", [2, 30, 24, 12, 31, 23, 1], err=MSG["sd"])
r.add("c4", "bad start hour and bad timestep names the hour first", [1, 1, 24, 12, 31, 23, 7], err=MSG["sh"])
r.add("c4", "bad end hour and bad timestep names the hour first", [1, 1, 0, 12, 31, 24, 7], err=MSG["eh"])
for t in (0, 7, 61, -1):
    r.add("c4", "timestep %d" % t, [1, 1, 0, 12, 31, 23, t], err=MSG["ts"])
r.add("c6", "the choice list", [], STEPS_OK)
for t in range(-1, 62):
    if t not in STEPS_OK:
        r.add("c5", "timestep %d refused" % t, [1, 1, 0, 1, 1, 0, t], err=MSG["ts"])
    else:
        r.add("c5", "timestep %d accepted" % t, [1, 1, 0, 1, 1, 0, t], [t])
ROWS.append(r)

# ======================================================================== 0003 Julian to Gregorian
def jul_ord(y, m, dd):
    leap = y % 4 == 0
    ml = [31, 29 if leap else 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31]
    return 365 * (y - 1) + (y - 1) // 4 + sum(ml[:m - 1]) + dd


def greg_from_ord(n):  # n = 1 is 0001-01-01; 400-year cycle arithmetic, valid for n >= -400000 too
    n0 = n - 1
    c400, rem = divmod(n0, 146097)
    c100, rem = divmod(rem, 36524)
    if c100 == 4:
        c100, rem = 3, rem + 36524
    c4, rem = divmod(rem, 1461)
    c1, rem = divmod(rem, 365)
    if c1 == 4:
        c1, rem = 3, rem + 365
    y = 400 * c400 + 100 * c100 + 4 * c4 + c1 + 1
    leap = (y % 4 == 0 and y % 100 != 0) or y % 400 == 0
    ml = [31, 29 if leap else 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31]
    m = 0
    while rem >= ml[m]:
        rem -= ml[m]
        m += 1
    return [y, m + 1, rem + 1]


def j2g(y, m, dd):
    g = greg_from_ord(jul_ord(y, m, dd) - 2)
    if 2 <= y and jul_ord(y, m, dd) - 2 >= 1 and y < 9900:
        assert g == [datetime.date.fromordinal(jul_ord(y, m, dd) - 2).year, datetime.date.fromordinal(jul_ord(y, m, dd) - 2).month, datetime.date.fromordinal(jul_ord(y, m, dd) - 2).day]
    return g


r = Row("D8-GH-CENSUS-0003", "julian", "ExoticDate", "AdJulian", "Construct Exotic Date",
        [("c1", "a Julian calendar year, month and day gives the proleptic Gregorian date of the same day"),
         ("c2", "Julian leap days follow the every-fourth-year rule with no century exception, so 29 February exists in the years 100, 1900 and 2100"),
         ("c3", "a year outside 1 to 9999, a month outside 1 to 12 or a day outside the month is refused with a message naming the value"),
         ("c4", "the Julian dates of 28 February and 1 March of every Gregorian century year 100 to 9900, of 29 February of each 400th one and of 1 January and 31 December of every 300th year give back exactly those Gregorian dates")],
        "EXACT", "year, month and day equal exactly",
        "the other calendars of the component (Hebrew, Islamic, Persian and so on), dates before year 1 or after year 9999, and the component's own port types",
        "Dino 8 provides Construct Exotic Date (Maths > Time) restricted to the Julian calendar: a Julian year (1 to 9999), month and day give the proleptic Gregorian year, month and day of the same day; Julian years divisible by 4 have 29 February with no century exception; a year, month or day outside its range is refused with a message that names the value and leaves the result unchanged.")
cases = [(1, 1, 1), (1, 1, 2), (1, 1, 3), (1, 12, 31), (1, 2, 28), (2, 1, 1), (4, 2, 29), (4, 3, 1), (100, 2, 28), (100, 3, 1), (325, 5, 20), (1000, 6, 15),
         (1582, 10, 4), (1582, 10, 5), (1700, 2, 18), (1752, 9, 2), (1900, 2, 28), (1900, 3, 1), (1999, 12, 19), (2000, 1, 1), (2000, 2, 29), (2024, 12, 19),
         (2100, 2, 28), (2100, 3, 1), (2500, 7, 7), (3000, 1, 1), (5000, 5, 5), (9000, 2, 29), (9999, 1, 1), (9999, 12, 31), (9998, 12, 31)]
for y, m, dd in cases:
    r.add("c1", "julian %d-%02d-%02d" % (y, m, dd), [y, m, dd], j2g(y, m, dd), tol=0)
for y in (4, 8, 100, 200, 1900, 2100, 9996):
    r.add("c2", "29 February %d exists" % y, [y, 2, 29], j2g(y, 2, 29), tol=0)
    r.add("c2", "1 March %d follows" % y, [y, 3, 1], j2g(y, 3, 1), tol=0)
for y in (1, 2, 3, 5, 99, 101, 1901, 2001, 9999):
    r.add("c3", "29 February %d refused" % y, [y, 2, 29], err="day must be 1 to the length of the month")
MSGJ = {"y": "year must be 1 to 9999", "m": "month must be 1 to 12", "d": "day must be 1 to the length of the month"}
r.add("c3", "year 0", [0, 1, 1], err=MSGJ["y"])
r.add("c3", "year -5", [-5, 1, 1], err=MSGJ["y"])
r.add("c3", "year 10000", [10000, 1, 1], err=MSGJ["y"])
r.add("c3", "month 0", [2000, 0, 1], err=MSGJ["m"])
r.add("c3", "month 13", [2000, 13, 1], err=MSGJ["m"])
r.add("c3", "day 0", [2000, 1, 0], err=MSGJ["d"])
r.add("c3", "day 32", [2000, 1, 32], err=MSGJ["d"])
for m in range(12):
    ln = MDAYS[m] + (1 if m == 1 else 0)
    r.add("c3", "day %d of month %d refused in a leap year" % (ln + 1, m + 1), [2000, m + 1, ln + 1], err=MSGJ["d"])
    r.add("c3", "day %d of month %d accepted in a leap year" % (ln, m + 1), [2000, m + 1, ln], j2g(2000, m + 1, ln), tol=0)
def jul_from_ord(jo):
    y = 1 + (jo - 1) * 4 // 1461
    while jul_ord(y, 1, 1) > jo:
        y -= 1
    while jul_ord(y + 1, 1, 1) <= jo:
        y += 1
    ml = [31, 29 if y % 4 == 0 else 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31]
    rem, m = jo - jul_ord(y, 1, 1), 0
    while rem >= ml[m]:
        rem -= ml[m]
        m += 1
    return [y, m + 1, rem + 1]


for gy in range(100, 9901, 100):
    for gm, gd in ((2, 28), (3, 1)):
        jd = jul_from_ord(datetime.date(gy, gm, gd).toordinal() + 2)
        assert jul_ord(*jd) - 2 == datetime.date(gy, gm, gd).toordinal()
        r.add("c4", "julian date of gregorian %d-%02d-%02d" % (gy, gm, gd), jd, [gy, gm, gd], tol=0)
    if gy % 400 == 0:
        jd = jul_from_ord(datetime.date(gy, 2, 29).toordinal() + 2)
        r.add("c4", "julian date of gregorian %d-02-29" % gy, jd, [gy, 2, 29], tol=0)
for gy in range(300, 9901, 300):
    for gm, gd in ((1, 1), (12, 31)):
        jd = jul_from_ord(datetime.date(gy, gm, gd).toordinal() + 2)
        r.add("c4", "julian date of gregorian %d-%02d-%02d" % (gy, gm, gd), jd, [gy, gm, gd], tol=0)
r.add("c3", "bad year named before bad month", [0, 13, 40], err=MSGJ["y"])
r.add("c3", "bad month named before bad day", [2000, 13, 40], err=MSGJ["m"])
for y, m, dd in [(50, 6, 1), (99, 12, 31), (100, 3, 1), (199, 12, 31), (200, 3, 1), (300, 3, 1), (700, 3, 1), (1500, 3, 1), (1700, 3, 1), (1800, 3, 1), (1900, 3, 1), (2100, 3, 1)]:
    g = j2g(y, m, dd)
    r.add("c4", "gap at julian %d-%02d-%02d" % (y, m, dd), [y, m, dd], g, tol=0)
ROWS.append(r)

# ======================================================================== 0163 elastic constants
def frac(x):
    return Fraction(repr(x))


def elastic(E, nu):
    E, nu = frac(E), frac(nu)
    return [float(E / (2 * (1 + nu))), float(E / (3 * (1 - 2 * nu))), float(E * nu / ((1 + nu) * (1 - 2 * nu)))]


r = Row("D8-GH-CENSUS-0163", "elastic", "MaterialProperties", "AdElastic", "Material Properties (Karamba3D)",
        [("c1", "the shear modulus is E/(2(1+nu)), the bulk modulus E/(3(1-2nu)) and the first Lame constant E nu/((1+nu)(1-2nu))"),
         ("c2", "Poisson's ratio 0 is accepted and gives shear E/2, bulk E/3 and Lame 0; values just below 0.5 are accepted"),
         ("c3", "Young's modulus not above 0 or not finite, and Poisson's ratio below 0, at or above 0.5 or not finite, are refused with a message naming the value")],
        "TOLERANCE", "each constant within a relative 1e-13 of the exact fraction (1e-6 for Poisson's ratio within 1e-3 of 0.5, where 1-2nu cancels)",
        "the component's own ports (density, yield strength, shear modulus inputs, family and name), anisotropic and unit-dependent behaviour, and the reference application's material library",
        "Dino 8 provides Material Properties (Karamba3D) in the isotropic case: from Young's modulus E (above 0) and Poisson's ratio nu (at least 0 and below 0.5) it gives the shear modulus E/(2(1+nu)), the bulk modulus E/(3(1-2nu)) and the first Lame constant E nu/((1+nu)(1-2nu)); an E not above 0 or not finite, or a nu outside the range or not finite, is refused with a message that names the value and leaves the result unchanged.")
for E, nu in [(210e9, 0.3), (70e9, 0.33), (1.0, 0.25), (3e9, 0.4), (1e-12, 0.1), (200e9, 0.2999), (1e15, 0.45), (5.5, 0.05)]:
    w = elastic(E, nu)
    r.add("c1", "E %g nu %g" % (E, nu), [E, nu], w, tol=-1e-13)
for nu in (0.0, 0.4999, 0.49999999):
    r.add("c2", "nu %g" % nu, [100.0, nu], elastic(100.0, nu), tol=-1e-13 if nu < 0.1 else -1e-6)
MSGE = {"E": "Young's modulus must be a number above 0", "nu": "Poisson's ratio must be at least 0 and below 0.5"}
for E in (0.0, -1.0, INF, NAN, -INF):
    r.add("c3", "E %s" % E, [E, 0.3], err=MSGE["E"])
for nu in (-1e-9, -0.5, 0.5, 0.6, 1.0, INF, NAN, -INF):
    r.add("c3", "nu %s" % nu, [100.0, nu], err=MSGE["nu"])
r.add("c3", "both bad names E first", [-1.0, 0.7], err=MSGE["E"])
ROWS.append(r)

# ======================================================================== 0205 opaque material
def layer(t, k, rho, c):
    t, k, rho, c = frac(t), frac(k), frac(rho), frac(c)
    return [float(t / k), float(rho * t), float(rho * c * t)]


r = Row("D8-GH-CENSUS-0205", "layer", "OpaqueMaterial", "AdLayer", "HB Opaque Material",
        [("c1", "the thermal resistance is thickness divided by conductivity (m2 K/W)"),
         ("c2", "the mass per area is density times thickness and the heat capacity per area is density times specific heat times thickness"),
         ("c3", "a thickness, conductivity, density or specific heat that is not above 0 or not finite is refused with a message naming the quantity"),
         ("c4", "the roughness is exactly one of the lower-case words rough, medium, smooth (list pinned), gives index 0, 1, 2, and every other text (case changes, padding with blank, tab, CR, FF, NUL or 0xA0, empty, near misses) is refused")],
        "TOLERANCE", "values within a relative 1e-13 of the exact fraction; words and messages equal exactly",
        "the material's other fields (emissivities, absorptances, the reference application's roughness list and default), units other than metres and kilograms, and library materials",
        "Dino 8 provides HB Opaque Material (Plugin Honeybee > Model) in a minimal thermal form: from a thickness in metres, a conductivity in W/(m K), a density in kg/m3 and a specific heat in J/(kg K), all above 0, it gives the resistance thickness/conductivity, the mass per area density times thickness and the heat capacity per area density times specific heat times thickness; a non-positive or non-finite value is refused with a message naming the quantity; the roughness is one of the words rough, medium, smooth, written exactly in lower case (every other text, including padded, differently cased or empty text, is refused with a message listing the words), and the result is left unchanged on refusal.")
for t, k, rho, c in [(0.2, 0.8, 1800.0, 840.0), (0.1, 0.04, 30.0, 1400.0), (0.012, 0.16, 800.0, 1090.0), (1.0, 1.0, 1.0, 1.0), (0.3, 1.4, 2300.0, 880.0), (1e-3, 200.0, 2700.0, 900.0), (25.0, 0.02, 10.0, 1500.0)]:
    r.add("c1", "t %g k %g" % (t, k), [t, k, rho, c], layer(t, k, rho, c), tol=-1e-13)
    r.add("c2", "rho %g c %g t %g" % (rho, c, t), [t, k, rho, c], layer(t, k, rho, c), tol=-1e-13)
MSGL = {"t": "thickness must be a number above 0", "k": "conductivity must be a number above 0", "r": "density must be a number above 0", "c": "specific heat must be a number above 0"}
for bad in (0.0, -0.1, INF, NAN):
    r.add("c3", "thickness %s" % bad, [bad, 1.0, 1.0, 1.0], err=MSGL["t"])
    r.add("c3", "conductivity %s" % bad, [1.0, bad, 1.0, 1.0], err=MSGL["k"])
    r.add("c3", "density %s" % bad, [1.0, 1.0, bad, 1.0], err=MSGL["r"])
    r.add("c3", "specific heat %s" % bad, [1.0, 1.0, 1.0, bad], err=MSGL["c"])
r.add("c3", "thickness and conductivity both bad names thickness", [0.0, 0.0, 0.0, 0.0], err=MSGL["t"])
r.add("c3", "conductivity and density both bad names conductivity", [1.0, 0.0, 0.0, 0.0], err=MSGL["k"])
r.add("c3", "density and specific heat both bad names density", [1.0, 1.0, 0.0, 0.0], err=MSGL["r"])
r.add("c3", "tiny positive values accepted", [1e-300, 1.0, 1.0, 1.0], layer(1e-300, 1.0, 1.0, 1.0), tol=-1e-13)
r.word_cases = []
WORDS = ["rough", "medium", "smooth"]
MSGR = "roughness must be one of rough, medium, smooth"
for i, w in enumerate(WORDS):
    r.text("c4", "word " + w, w, want=i)
for w in ["Rough", "MEDIUM", "Smooth", "roug", "roughh", "rough ", " rough", "\trough", "rough\t", "rough\r", "rough\x0c", "rough\x00", "\xa0rough", "rough\xa0", "",
          " ", "medium\n", "smoothh", "smoot", "very rough", "rough,medium", "0", "1", "rough\x00medium", "\x1fsmooth", "smooth\x1f", "medum", "mediun"]:
    r.text("c4", "refused " + repr(w), w, err=MSGR)
ROWS.append(r)

# ======================================================================== 0203 opaque construction
def assembly(layers, rsi, rso):
    tot = frac(rsi) + frac(rso) + sum(frac(x) for x in layers)
    return [float(tot), float(1 / tot)]


r = Row("D8-GH-CENSUS-0203", "assembly", "OpaqueConstruction", "AdAssembly", "HB Opaque Construction",
        [("c1", "the total resistance is the sum of the layer resistances plus the inside and outside film resistances, and the transmittance is its reciprocal"),
         ("c2", "the film resistances default to 0.13 inside and 0.04 outside (m2 K/W) and either may be 0 or changed alone"),
         ("c3", "no layers, a layer resistance not above 0 or not finite, or a film resistance below 0 or not finite is refused with a message naming the quantity")],
        "TOLERANCE", "total and transmittance within a relative 1e-13 of the exact fraction; messages equal exactly",
        "the component's own name and material inputs, layer ordering conventions, and surface films derived from surface orientation",
        "Dino 8 provides HB Opaque Construction (Plugin Honeybee > Model) in a minimal thermal form: from a list of layer resistances in m2 K/W (each above 0) and the inside and outside film resistances (default 0.13 and 0.04, each 0 or more) it gives the total resistance, the sum of all of them, and the transmittance, its reciprocal; an empty list, a non-positive or non-finite layer, or a negative or non-finite film is refused with a message naming the quantity and the result is left unchanged.")
# in = [rsi, rso, layers...] with NAN meaning "default"; adapter maps first two values
for layers in ([1.0], [0.25, 0.5, 2.0], [0.0625, 3.0, 0.125, 0.5], [1e-3, 1e-3], [10.0, 20.0, 30.0, 40.0, 50.0]):
    r.add("c1", "layers %s with films 0.2 and 0.05" % layers, [0.2, 0.05] + layers, assembly(layers, 0.2, 0.05), tol=-1e-13)
    r.add("c2", "layers %s with default films" % layers, [NAN, NAN] + layers, assembly(layers, 0.13, 0.04), tol=-1e-13)
r.add("c2", "inside film 0 alone", [0.0, NAN, 1.0, 2.0], assembly([1.0, 2.0], 0.0, 0.04), tol=-1e-13)
r.add("c2", "outside film 0 alone", [NAN, 0.0, 1.0, 2.0], assembly([1.0, 2.0], 0.13, 0.0), tol=-1e-13)
r.add("c2", "both films 0", [0.0, 0.0, 0.5], assembly([0.5], 0.0, 0.0), tol=-1e-13)
r.add("c2", "inside film changed alone", [0.5, NAN, 1.0], assembly([1.0], 0.5, 0.04), tol=-1e-13)
r.add("c2", "outside film changed alone", [NAN, 0.5, 1.0], assembly([1.0], 0.13, 0.5), tol=-1e-13)
MSGA = {"n": "at least one layer is needed", "i": "inside film resistance must be 0 or more", "o": "outside film resistance must be 0 or more", "l": "every layer resistance must be a number above 0"}
r.add("c3", "no layers", [0.1, 0.1], err=MSGA["n"])
r.add("c3", "no layers with defaults", [NAN, NAN], err=MSGA["n"])
for bad in (-0.001, -1.0, INF, -INF):
    r.add("c3", "inside film %s" % bad, [bad, 0.1, 1.0], err=MSGA["i"])
    r.add("c3", "outside film %s" % bad, [0.1, bad, 1.0], err=MSGA["o"])
for bad in (0.0, -1.0, INF, NAN):
    r.add("c3", "second layer %s" % bad, [0.1, 0.1, 1.0, bad], err=MSGA["l"])
    r.add("c3", "first layer %s" % bad, [0.1, 0.1, bad, 1.0], err=MSGA["l"])
r.add("c3", "bad inside film named before bad layer", [-1.0, 0.1, 0.0], err=MSGA["i"])
r.add("c3", "bad outside film named before bad layer", [0.1, -1.0, 0.0], err=MSGA["o"])
r.add("c3", "empty layers named before bad film", [-1.0, -1.0], err=MSGA["n"])
ROWS.append(r)

# ======================================================================== 0169 temperature load
def thermal(E, A, a, dT):
    return [float(frac(a) * frac(dT)), float(-frac(E) * frac(A) * frac(a) * frac(dT))]


r = Row("D8-GH-CENSUS-0169", "thermal", "TemperatureLoad", "AdThermal", "Temperature Load (Karamba3D)",
        [("c1", "the free thermal strain is alpha times the temperature change and the axial force of a bar held at both ends is minus E A alpha dT (tension positive)"),
         ("c2", "a zero temperature change or a zero expansion coefficient gives zero strain and zero force, a cooling gives tension and a negative coefficient reverses the signs"),
         ("c3", "Young's modulus or area not above 0 or not finite, and a non-finite coefficient or temperature change, are refused with a message naming the quantity")],
        "TOLERANCE", "strain and force within a relative 1e-13 of the exact fraction (absolute 1e-12 for zero)",
        "the component's own ports (element selection, load case, local or global axis), shells and beams under a gradient, and the reference application's sign conventions",
        "Dino 8 provides Temperature Load (Karamba3D) for one bar held at both ends: from Young's modulus E (above 0), the area A (above 0), the expansion coefficient alpha and the temperature change dT (both finite, either sign) it gives the free strain alpha dT and the axial force -E A alpha dT, tension positive; a non-positive or non-finite E or A, or a non-finite alpha or dT, is refused with a message naming the quantity and the result is left unchanged.")
for E, A, a, dT in [(210e9, 0.01, 12e-6, 40.0), (70e9, 0.002, 23e-6, 15.5), (1.0, 1.0, 1.0, 1.0), (30e9, 0.25, 1e-5, 0.5), (2e11, 1e-4, 1.2e-5, 100.0)]:
    r.add("c1", "E %g A %g alpha %g dT %g" % (E, A, a, dT), [E, A, a, dT], thermal(E, A, a, dT), tol=-1e-13)
r.add("c2", "zero temperature change", [210e9, 0.01, 12e-6, 0.0], [0.0, 0.0])
r.add("c2", "zero coefficient", [210e9, 0.01, 0.0, 40.0], [0.0, 0.0])
r.add("c2", "cooling gives tension", [210e9, 0.01, 12e-6, -40.0], thermal(210e9, 0.01, 12e-6, -40.0), tol=-1e-13)
r.add("c2", "negative coefficient reverses", [210e9, 0.01, -12e-6, 40.0], thermal(210e9, 0.01, -12e-6, 40.0), tol=-1e-13)
MSGT = {"E": "Young's modulus must be a number above 0", "A": "area must be a number above 0", "a": "expansion coefficient must be a finite number", "t": "temperature change must be a finite number"}
for bad in (0.0, -1.0, INF, NAN):
    r.add("c3", "E %s" % bad, [bad, 1.0, 1.0, 1.0], err=MSGT["E"])
    r.add("c3", "A %s" % bad, [1.0, bad, 1.0, 1.0], err=MSGT["A"])
for bad in (INF, -INF, NAN):
    r.add("c3", "alpha %s" % bad, [1.0, 1.0, bad, 1.0], err=MSGT["a"])
    r.add("c3", "dT %s" % bad, [1.0, 1.0, 1.0, bad], err=MSGT["t"])
r.add("c3", "E and A both bad names E", [0.0, 0.0, 1.0, 1.0], err=MSGT["E"])
r.add("c3", "A and alpha both bad names A", [1.0, 0.0, INF, 1.0], err=MSGT["A"])
r.add("c3", "alpha and dT both bad names alpha", [1.0, 1.0, INF, INF], err=MSGT["a"])
ROWS.append(r)

# ======================================================================== 0190 point grid
def grid(nx, ny, sx, sy, off):
    out = []
    for j in range(ny):
        for i in range(nx):
            out += [(i + 0.5) * sx, (j + 0.5) * sy, off]
    return out


r = Row("D8-GH-CENSUS-0190", "grid", "PointGrid", "AdGrid", "LB Generate Point Grid",
        [("c1", "a grid of nx by ny cells gives nx*ny points at the cell centres ((i+1/2) sx, (j+1/2) sy), rows by y then x, at height equal to the offset"),
         ("c2", "one cell gives the single point (sx/2, sy/2, offset) and the largest accepted grid, 100 by 100, gives 10000 points"),
         ("c3", "a cell count outside 1 to 100, a cell size not above 0 or not finite, or a non-finite offset is refused with a message naming the value")],
        "TOLERANCE", "coordinates within an absolute 1e-12 (relative 1e-13 for the large grid); counts and messages exactly",
        "placing the grid on an arbitrary surface or mesh (normals, trimming, the reference application's point selection) and the component's own ports",
        "Dino 8 provides LB Generate Point Grid (Plugin Ladybug > Weather and Sun) on a flat rectangle: nx by ny cells (each count 1 to 100) of size sx by sy (each above 0) give the nx*ny cell centres ((i+1/2)sx, (j+1/2)sy, offset), listed row by row in rising y and then rising x; a count outside 1 to 100, a size not above 0 or not finite, or a non-finite offset is refused with a message naming the value and the result is left unchanged.")
for nx, ny, sx, sy, off in [(3, 2, 1.0, 2.0, 0.0), (2, 2, 0.5, 0.25, 0.1), (5, 1, 3.0, 1.0, -2.5), (1, 4, 2.0, 0.5, 1.0), (4, 3, 0.1, 0.3, 0.0), (7, 7, 1.5, 1.5, 0.75)]:
    r.add("c1", "%d by %d cells of %g by %g offset %g" % (nx, ny, sx, sy, off), [nx, ny, sx, sy, off], grid(nx, ny, sx, sy, off), tol=1e-12)
r.add("c2", "one cell", [1, 1, 4.0, 6.0, 3.0], [2.0, 3.0, 3.0])
big = grid(100, 100, 0.37, 0.53, 0.2)
r.add("c2", "100 by 100", [100, 100, 0.37, 0.53, 0.2], big, tol=1e-11)
MSGG = {"x": "cell count in x must be 1 to 100", "y": "cell count in y must be 1 to 100", "sx": "cell size in x must be a number above 0", "sy": "cell size in y must be a number above 0", "o": "offset must be a finite number"}
for bad in (0, -1, 101, 1000):
    r.add("c3", "nx %d" % bad, [bad, 2, 1.0, 1.0, 0.0], err=MSGG["x"])
    r.add("c3", "ny %d" % bad, [2, bad, 1.0, 1.0, 0.0], err=MSGG["y"])
for bad in (0.0, -0.5, INF, NAN):
    r.add("c3", "sx %s" % bad, [2, 2, bad, 1.0, 0.0], err=MSGG["sx"])
    r.add("c3", "sy %s" % bad, [2, 2, 1.0, bad, 0.0], err=MSGG["sy"])
for bad in (INF, -INF, NAN):
    r.add("c3", "offset %s" % bad, [2, 2, 1.0, 1.0, bad], err=MSGG["o"])
r.add("c3", "nx and ny both bad names x", [0, 0, 1.0, 1.0, 0.0], err=MSGG["x"])
r.add("c3", "ny and sx both bad names ny", [2, 0, 0.0, 1.0, 0.0], err=MSGG["y"])
r.add("c3", "sx and sy both bad names sx", [2, 2, 0.0, 0.0, 0.0], err=MSGG["sx"])
r.add("c3", "sy and offset both bad names sy", [2, 2, 1.0, 0.0, INF], err=MSGG["sy"])
ROWS.append(r)

# ======================================================================== 0185 legend breaks
def breaks(lo, hi, n):
    return [lo + (hi - lo) * i / n for i in range(n + 1)]


r = Row("D8-GH-CENSUS-0185", "legend", "LegendParameters", "AdLegend", "LB Legend Parameters",
        [("c1", "low, high and a segment count n give n+1 equally spaced break values from low to high, ends exactly low and high"),
         ("c2", "with no count, or count 0, the default of 10 segments is used; counts 1 and 256 are accepted"),
         ("c3", "low not below high, a non-finite bound or a count outside 1 to 256 is refused with a message naming the value")],
        "TOLERANCE", "break values within a relative 1e-13 (absolute 1e-12 near zero); messages equal exactly",
        "colour sets, legend position and text settings, the reference application's default count and number formatting, and ordering of reversed ranges",
        "Dino 8 provides LB Legend Parameters (Plugin Ladybug > Weather and Sun) for the numeric part of a legend: from a low, a high above it and a segment count (default 10 when none or 0 is given, at least 1 and at most 256) it gives the count plus one equally spaced break values from low to high; a low not below the high, a non-finite bound or a count outside 1 to 256 is refused with a message naming the value and the result is left unchanged.")
for lo, hi, n in [(0.0, 100.0, 4), (-10.0, 10.0, 8), (0.5, 0.75, 5), (1e3, 1e6, 3), (-5.0, -1.0, 2), (0.0, 1.0, 7), (-1e-3, 1e-3, 10)]:
    b = breaks(lo, hi, n)
    r.add("c1", "%g to %g in %d" % (lo, hi, n), [lo, hi, n], b, tol=close_tol(b))
r.add("c2", "default count", [0.0, 100.0], breaks(0.0, 100.0, 10), tol=1e-12)
r.add("c2", "count 0 means the default", [0.0, 100.0, 0], breaks(0.0, 100.0, 10), tol=1e-12)
r.add("c2", "default count negative range", [-3.0, 7.0], breaks(-3.0, 7.0, 10), tol=1e-12)
r.add("c2", "one segment", [2.0, 3.0, 1], [2.0, 3.0])
b = breaks(0.0, 256.0, 256)
r.add("c2", "256 segments", [0.0, 256.0, 256], b, tol=1e-12)
MSGB = {"f": "low and high must be finite numbers", "o": "low must be below high", "n": "segments must be 1 to 256"}
r.add("c3", "low equals high", [1.0, 1.0, 4], err=MSGB["o"])
r.add("c3", "low above high", [2.0, 1.0, 4], err=MSGB["o"])
r.add("c3", "high just above low accepted", [1.0, 1.0000000001, 2], breaks(1.0, 1.0000000001, 2), tol=1e-12)
for bad in (INF, -INF, NAN):
    r.add("c3", "low %s" % bad, [bad, 5.0, 4], err=MSGB["f"])
    r.add("c3", "high %s" % bad, [0.0, bad, 4], err=MSGB["f"])
for bad in (-1, 257, 1000):
    r.add("c3", "count %d" % bad, [0.0, 1.0, bad], err=MSGB["n"])
r.add("c3", "bad bound named before bad order", [INF, -INF, 4], err=MSGB["f"])
r.add("c3", "bad order named before bad count", [2.0, 1.0, 300], err=MSGB["o"])
ROWS.append(r)

# ======================================================================== 0189 average blocks
def blocks(v, b):
    b = len(v) if b == 0 else b
    return [sum(v[i:i + b]) / b for i in range(0, len(v), b)]


r = Row("D8-GH-CENSUS-0189", "average", "AverageData", "AdAverage", "LB Average Data",
        [("c1", "the values are cut into consecutive runs of the block length and each run gives its plain mean, in order"),
         ("c2", "block 0 or no block means one run over all values; a block equal to the count gives that one mean; a block of 1 returns the values"),
         ("c3", "an empty list, a negative block or a count that is not a multiple of the block is refused with a message naming the problem")],
        "TOLERANCE", "means within an absolute 1e-12; messages equal exactly",
        "the reference application's data-collection types (header, period, unit), monthly and daily grouping by calendar, and missing values",
        "Dino 8 provides LB Average Data (Plugin Ladybug > Weather and Sun) for a plain list of numbers: the values are cut into consecutive runs of the given block length (0 or none means one run over all of them) and each run gives its mean, in order; an empty list, a negative block or a count that is not a multiple of the block is refused with a message naming the problem and the result is left unchanged.")
# in = [block, values...]
for v, b in [([1.0, 2.0, 3.0, 4.0, 5.0, 6.0], 2), ([1.0, 2.0, 3.0, 4.0, 5.0, 6.0], 3), ([10.0, -10.0, 7.5, 2.5], 2), ([0.5] * 8, 4), ([3.0, 9.0, 27.0, 81.0, 1.0, 0.0, 5.0, 2.0, 4.0], 3),
             ([float(i * i) for i in range(24)], 24), ([float(i * i) for i in range(48)], 24)]:
    r.add("c1", "%d values in blocks of %d" % (len(v), b), [b] + v, blocks(v, b), tol=1e-12)
v = [4.0, 8.0, 15.0, 16.0, 23.0, 42.0]
r.add("c2", "block 0", [0] + v, blocks(v, 0), tol=1e-12)
r.add("c2", "block equal to the count", [6] + v, blocks(v, 6), tol=1e-12)
r.add("c2", "block 1", [1] + v, v)
r.add("c2", "a single value", [0, 7.5], [7.5])
MSGV = {"e": "at least one value is needed", "n": "block must be 0 or more", "m": "the number of values must be a multiple of the block"}
r.add("c3", "empty", [0], err=MSGV["e"])
r.add("c3", "empty with a block", [3], err=MSGV["e"])
r.add("c3", "negative block", [-1, 1.0, 2.0], err=MSGV["n"])
r.add("c3", "five values in blocks of two", [2, 1.0, 2.0, 3.0, 4.0, 5.0], err=MSGV["m"])
r.add("c3", "block larger than the count", [4, 1.0, 2.0, 3.0], err=MSGV["m"])
r.add("c3", "count one above a multiple", [3, 1.0, 2.0, 3.0, 4.0], err=MSGV["m"])
r.add("c3", "count one below a multiple accepted as block 1", [1, 1.0, 2.0, 3.0], [1.0, 2.0, 3.0])
r.add("c3", "empty named before negative block", [-2], err=MSGV["e"])
ROWS.append(r)

# ======================================================================== polygon subdivision (0232, 0231, 0233)
def P(flat, i):
    return [flat[3 * i], flat[3 * i + 1], flat[3 * i + 2]]


def mid(a, b):
    return [(a[k] + b[k]) / 2 for k in range(3)]


def cen(ps):
    return [sum(p[k] for p in ps) / len(ps) for k in range(3)]


def flat(ps):
    return [c for p in ps for c in p]


def enc(faces):
    out = []
    for f in faces:
        out.append(float(len(f) // 3))
        out += f
    return out


def area_vec(flatpoly):  # Newell vector magnitude / 2
    n = len(flatpoly) // 3
    sx = sy = sz = 0.0
    for i in range(n):
        a, b = P(flatpoly, i), P(flatpoly, (i + 1) % n)
        sx += (a[1] - b[1]) * (a[2] + b[2])
        sy += (a[2] - b[2]) * (a[0] + b[0])
        sz += (a[0] - b[0]) * (a[1] + b[1])
    return 0.5 * math.sqrt(sx * sx + sy * sy + sz * sz)


def split_tri(t):
    V = [P(t, i) for i in range(3)]
    g = cen(V)
    return [flat([V[i], V[(i + 1) % 3], g]) for i in range(3)]


def split_quad(t):
    V = [P(t, i) for i in range(4)]
    c = cen(V)
    M = [mid(V[i], V[(i + 1) % 4]) for i in range(4)]
    return [flat([V[i], M[i], c, M[(i + 3) % 4]]) for i in range(4)]


def midedge_tri(t):
    V = [P(t, i) for i in range(3)]
    M = [mid(V[i], V[(i + 1) % 3]) for i in range(3)]
    return [flat([V[i], M[i], M[(i + 2) % 3]]) for i in range(3)] + [flat(M)]


def poly_row(rid, key, test, adapter, name, cname, fn, polys, ncorners, word, statement, faces_per, shape_words):
    msg_size = "a triangle needs 9 numbers" if ncorners == 3 else "a quad needs 12 numbers"
    r = Row(rid, key, test, adapter, name,
            [("c1", "a " + word + " gives " + faces_per + ", each a flat list of corner coordinates in the stated order, with the new corners at the stated means"),
             ("c2", "the areas of the new faces add up to the area of the original polygon for flat and for tilted polygons, and a polygon listed from its next corner gives the faces of that start"),
             ("c3", "a list of the wrong length, a non-finite coordinate, or two neighbouring corners (the last with the first) at the same place is refused with a message, while neighbouring corners that differ in the x, the y or the z coordinate alone are accepted")],
            "TOLERANCE", "coordinates within an absolute 1e-12 (scaled by 1e-13 of the largest coordinate); area sums within a relative 1e-12; messages equal exactly",
            "the mesh types of the reference application (vertex welding, normals, colours, n-gon input, whole-mesh input and boundary handling) and its face and vertex ordering",
            statement)
    for lab, poly in polys:
        faces = fn(poly)
        r.add("c1", lab, poly, enc(faces), tol=close_tol(poly + [c for f in faces for c in f]))
    for lab, poly in polys[:4]:
        shifted = poly[3:] + poly[:3]
        r.add("c2", "area of " + lab, poly, enc(fn(poly)), tol=close_tol(poly + [c for f in fn(poly) for c in f]))
        r.add("c2", "area of " + lab + " started at the next corner", shifted, enc(fn(shifted)), tol=close_tol(poly))
    for lab, poly in [("too few numbers", polys[0][1][:-1]), ("too many numbers", polys[0][1] + [0.0]), ("empty", [])]:
        r.add("c3", lab, poly, err=msg_size)
    bad = list(polys[0][1]); bad[4] = INF
    r.add("c3", "an infinite coordinate", bad, err="corner coordinates must be finite numbers")
    bad = list(polys[0][1]); bad[0] = NAN
    r.add("c3", "a not-a-number coordinate", bad, err="corner coordinates must be finite numbers")
    for i in range(ncorners):
        bad = list(polys[0][1])
        j = (i + 1) % ncorners
        bad[3 * j:3 * j + 3] = bad[3 * i:3 * i + 3]
        r.add("c3", "corners %d and %d the same" % (i, j), bad, err="neighbouring corners must differ")
    for axis, an in enumerate("xyz"):
        for i in range(ncorners):
            j = (i + 1) % ncorners
            alone = list(polys[0][1])
            alone[3 * j:3 * j + 3] = alone[3 * i:3 * i + 3]
            alone[3 * j + axis] += 2.5
            faces = fn(alone)
            r.add("c3", "corners %d and %d differ in %s alone" % (i, j, an), alone, enc(faces), tol=close_tol(alone + [c for f in faces for c in f]))
    return r


tri1 = [0.0, 0.0, 0.0, 6.0, 0.0, 0.0, 0.0, 3.0, 0.0]
tri2 = [1.0, 1.0, 1.0, 4.0, 2.0, 5.0, -2.0, 7.0, 3.0]
tri3 = [10.0, -4.0, 2.5, 13.0, -4.0, 2.5, 11.5, 0.5, 9.0]
tri4 = [0.0, 0.0, 0.0, 1e-3, 0.0, 0.0, 0.0, 1e-3, 0.0]
tri5 = [100.0, 200.0, 300.0, 103.0, 204.0, 300.0, 98.0, 207.0, 300.0]
quad1 = [0.0, 0.0, 0.0, 4.0, 0.0, 0.0, 4.0, 2.0, 0.0, 0.0, 2.0, 0.0]
quad2 = [1.0, 1.0, 0.0, 5.0, 1.0, 2.0, 6.0, 4.0, 5.0, 2.0, 4.0, 3.0]
quad3 = [-3.0, -1.0, 2.0, 2.0, -2.0, 2.0, 3.0, 3.0, 2.0, -2.0, 4.0, 2.0]
quad4 = [0.0, 0.0, 0.0, 1.0, 0.0, 1.0, 1.0, 1.0, 1.0, 0.0, 1.0, 0.0]
quad5 = [0.0, 0.0, 0.0, 10.0, 0.0, 0.0, 7.0, 5.0, 0.0, 1.0, 5.0, 0.0]
T = [("right triangle in the plane z=0", tri1), ("tilted scalene triangle", tri2), ("triangle at height 2.5", tri3), ("tiny triangle", tri4), ("offset triangle", tri5)]
Q = [("rectangle 4 by 2", quad1), ("tilted parallelogram", quad2), ("quad at height 2", quad3), ("tilted unit square", quad4), ("trapezoid", quad5)]
ROWS.append(poly_row("D8-GH-CENSUS-0232", "splittri", "SplitTriangle", "AdSplitTri", "Weaverbird's Split Triangle", "SplitTriangle", split_tri, T, 3, "triangle split at its centroid",
                     "Dino 8 provides Weaverbird's Split Triangle (Plugin Weaverbird > Subdivision) for one triangle: the triangle with corners V0, V1, V2 is cut at its centroid G (the mean of the corners) into the three triangles (V0,V1,G), (V1,V2,G), (V2,V0,G), in that order, each a flat list of corner coordinates; the three areas add up to the original area; a list of other than 9 numbers, a non-finite coordinate or two neighbouring corners at one place is refused with a message and the result is left unchanged.", "three triangles (Vi, Vi+1, centroid)", None))
ROWS.append(poly_row("D8-GH-CENSUS-0231", "splitquad", "SplitQuad", "AdSplitQuad", "Weaverbird's Split Quad", "SplitQuad", split_quad, Q, 4, "quad split through its edge midpoints and centre",
                     "Dino 8 provides Weaverbird's Split Quad (Plugin Weaverbird > Subdivision) for one quad: the quad with corners V0 to V3 and edge midpoints M0 (of V0,V1) to M3 (of V3,V0) and centre C (the mean of the corners) is cut into the four quads (Vi, Mi, C, M(i-1)), in the order i = 0 to 3, each a flat list of corner coordinates; the four areas add up to the original area for flat and for tilted planar quads; a list of other than 12 numbers, a non-finite coordinate or two neighbouring corners at one place is refused with a message and the result is left unchanged.", "four quads (Vi, midpoint i, centre, midpoint i-1)", None))
ROWS.append(poly_row("D8-GH-CENSUS-0233", "midedge", "MidEdgeSubdivision", "AdMidEdge", "Weaverbird's Midedge Subdivision", "MidEdgeTriangle", midedge_tri, T, 3, "triangle cut along its midpoint triangle",
                     "Dino 8 provides Weaverbird's Midedge Subdivision (Plugin Weaverbird > Subdivision) for one triangle: with corners V0, V1, V2 and edge midpoints M0 (of V0,V1), M1 (of V1,V2), M2 (of V2,V0) it gives the four triangles (V0,M0,M2), (V1,M1,M0), (V2,M2,M1) and then (M0,M1,M2), each a flat list of corner coordinates; the four areas add up to the original area; a list of other than 9 numbers, a non-finite coordinate or two neighbouring corners at one place is refused with a message and the result is left unchanged.", "four triangles (three corner triangles, then the middle one)", None))

# ======================================================================== panels (0216, 0217, 0218, 0223)
def xs(w, n):
    return [w * i / n for i in range(n + 1)]


def quad_panels(w, h, nu, nv):
    X, Y = xs(w, nu), xs(h, nv)
    return [[X[i], Y[j], 0, X[i + 1], Y[j], 0, X[i + 1], Y[j + 1], 0, X[i], Y[j + 1], 0] for j in range(nv) for i in range(nu)]


def tri_panels(w, h, nu, nv):
    X, Y = xs(w, nu), xs(h, nv)
    out = []
    for j in range(nv):
        for i in range(nu):
            out.append([X[i], Y[j], 0, X[i + 1], Y[j], 0, X[i + 1], Y[j + 1], 0])
            out.append([X[i], Y[j], 0, X[i + 1], Y[j + 1], 0, X[i], Y[j + 1], 0])
    return out


def diamond_panels(w, h, nu, nv):
    X, Y = xs(w, nu), xs(h, nv)
    out = []
    for j in range(nv):
        for i in range(nu):
            xm, ym = (X[i] + X[i + 1]) / 2, (Y[j] + Y[j + 1]) / 2
            out.append([xm, Y[j], 0, X[i + 1], ym, 0, xm, Y[j + 1], 0, X[i], ym, 0])
    return out


def stag_panels(w, h, nu, nv):
    X, Y = xs(w, nu), xs(h, nv)
    out = []
    for j in range(nv):
        if j % 2 == 0:
            edges = X
        else:
            edges = [0.0] + [(X[i] + X[i + 1]) / 2 for i in range(nu)] + [w]
        for i in range(len(edges) - 1):
            out.append([edges[i], Y[j], 0, edges[i + 1], Y[j], 0, edges[i + 1], Y[j + 1], 0, edges[i], Y[j + 1], 0])
    return out


PANEL_CASES = [(4.0, 3.0, 2, 3), (10.0, 10.0, 5, 5), (1.0, 1.0, 1, 1), (7.5, 2.5, 3, 1), (2.0, 9.0, 1, 4), (3.3, 1.7, 6, 5), (100.0, 40.0, 10, 4), (0.5, 0.25, 2, 2)]
PANEL_BAD = {"w": "width must be a number above 0", "h": "height must be a number above 0", "u": "cell count in u must be 1 to 100", "v": "cell count in v must be 1 to 100"}


def panel_row(rid, key, test, adapter, name, fn, count_word, area_word, statement, note_word):
    r = Row(rid, key, test, adapter, name,
            [("c1", note_word + " for an accepted rectangle, each panel a flat list of corner coordinates in the stated order, rows by v then u, in the plane z=0"),
             ("c2", "the number of panels is " + count_word + " and the panel areas add up to " + area_word + " of the rectangle"),
             ("c3", "a width or height not above 0 or not finite, or a cell count outside 1 to 100, is refused with a message naming the value, and 1 and 100 are accepted")],
            "TOLERANCE", "coordinates within an absolute 1e-12 (scaled by 1e-13 of the largest coordinate); counts, area sums within a relative 1e-12; messages equal exactly",
            "panelling an arbitrary surface (trimmed, curved, with its own parameter domain), the reference application's panel ordering and its extra options",
            statement)
    for (w, h, nu, nv) in PANEL_CASES:
        faces = fn(w, h, nu, nv)
        r.add("c1", "%g by %g, %d by %d cells" % (w, h, nu, nv), [w, h, nu, nv], enc(faces), tol=close_tol([w, h]))
    for (w, h, nu, nv) in [(4.0, 3.0, 2, 3), (3.3, 1.7, 6, 5), (100.0, 40.0, 10, 4), (1.0, 1.0, 1, 1), (7.5, 2.5, 3, 1)]:
        r.add("c2", "count and area for %g by %g, %d by %d cells" % (w, h, nu, nv), [w, h, nu, nv], enc(fn(w, h, nu, nv)), tol=close_tol([w, h]))
    r.add("c3", "100 by 100 cells accepted", [10.0, 10.0, 100, 100], enc(fn(10.0, 10.0, 100, 100)), tol=1e-11)
    r.add("c3", "1 by 1 cell accepted", [10.0, 10.0, 1, 1], enc(fn(10.0, 10.0, 1, 1)), tol=1e-11)
    for bad in (0.0, -1.0, INF, NAN):
        r.add("c3", "width %s" % bad, [bad, 1.0, 2, 2], err=PANEL_BAD["w"])
        r.add("c3", "height %s" % bad, [1.0, bad, 2, 2], err=PANEL_BAD["h"])
    for bad in (0, -1, 101):
        r.add("c3", "u count %d" % bad, [1.0, 1.0, bad, 2], err=PANEL_BAD["u"])
        r.add("c3", "v count %d" % bad, [1.0, 1.0, 2, bad], err=PANEL_BAD["v"])
    r.add("c3", "width and height bad names width", [0.0, 0.0, 0, 0], err=PANEL_BAD["w"])
    r.add("c3", "height and count bad names height", [1.0, 0.0, 0, 0], err=PANEL_BAD["h"])
    r.add("c3", "u and v counts bad names u", [1.0, 1.0, 0, 0], err=PANEL_BAD["u"])
    return r


ROWS.append(panel_row("D8-GH-CENSUS-0216", "quadpanels", "QuadPanels", "AdQuadPanels", "Quad Panels", quad_panels, "nu times nv", "the whole area",
                      "Dino 8 provides Quad Panels (Plugin LunchBox > Panels) on a flat rectangle of width w and height h (both above 0) with nu by nv cells (each 1 to 100): it gives the nu*nv rectangular panels, each a flat list of its four corners counter-clockwise from the lower left, rows by rising y and then rising x, in the plane z=0; the panel areas add up to w*h; a width or height not above 0 or not finite, or a count outside 1 to 100, is refused with a message naming the value and the result is left unchanged.",
                      "the quad panels are the grid cells"))
ROWS.append(panel_row("D8-GH-CENSUS-0218", "tripanels", "TrianglePanels", "AdTriPanels", "Triangle Panels", tri_panels, "2 nu nv", "the whole area",
                      "Dino 8 provides Triangle Panels (Plugin LunchBox > Panels) on a flat rectangle of width w and height h (both above 0) with nu by nv cells (each 1 to 100): every cell is cut along its rising diagonal into two triangles, first the lower right one (lower left, lower right, upper right corner) and then the upper left one (lower left, upper right, upper left corner), giving 2*nu*nv triangles listed cell by cell with rows by rising y and then rising x, in the plane z=0; the triangle areas add up to w*h; a width or height not above 0 or not finite, or a count outside 1 to 100, is refused with a message naming the value and the result is left unchanged.",
                      "each cell gives its lower right then its upper left triangle"))
ROWS.append(panel_row("D8-GH-CENSUS-0217", "diamondpanels", "DiamondPanels", "AdDiamondPanels", "Diamond Panels", diamond_panels, "nu times nv", "half the area",
                      "Dino 8 provides Diamond Panels (Plugin LunchBox > Panels) on a flat rectangle of width w and height h (both above 0) with nu by nv cells (each 1 to 100): each cell gives the diamond through the midpoints of its four sides, listed bottom, right, top, left, rows by rising y and then rising x, in the plane z=0; the nu*nv diamond areas add up to w*h/2; a width or height not above 0 or not finite, or a count outside 1 to 100, is refused with a message naming the value and the result is left unchanged.",
                      "each cell gives the diamond on its side midpoints"))
ROWS.append(panel_row("D8-GH-CENSUS-0223", "staggered", "StaggeredPanels", "AdStaggeredPanels", "Staggered Quad Panels", stag_panels, "nu per even row and nu+1 per odd row (counting rows from 0)", "the whole area",
                      "Dino 8 provides Staggered Quad Panels (Plugin LunchBox > Panels) on a flat rectangle of width w and height h (both above 0) with nu by nv cells (each 1 to 100): rows from the bottom (row 0) alternate between nu full-width panels and, in every odd row, a brick offset of half a cell, which gives a half-width panel at each end and nu-1 full panels between them (nu+1 panels); each panel is a flat list of its four corners counter-clockwise from the lower left, in the plane z=0; the areas add up to w*h; a width or height not above 0 or not finite, or a count outside 1 to 100, is refused with a message naming the value and the result is left unchanged.",
                      "the even rows are plain cells and the odd rows start and end with half panels"))

# ======================================================================== goals (0133, 0143, 0144)
def sub(a, b):
    return [a[k] - b[k] for k in range(3)]


def norm(a):
    return math.sqrt(sum(x * x for x in a))


def pt(p):  # length-prefixed point in an input list
    return [float(len(p))] + list(p)


def length_goal(p0, p1, target, s):
    dv = sub(p1, p0)
    L = norm(dv)
    mv = [0.5 * (L - target) * dv[k] / L for k in range(3)]
    return mv + [-x for x in mv] + [s]


MSGP = {1: "the first point", 2: "the second point"}
r = Row("D8-GH-CENSUS-0133", "lengthgoal", "LengthLine", "AdLengthGoal", "Length (Line) (Kangaroo2)",
        [("c1", "each end moves along the line by half of the difference between the current length and the target, towards each other when too long and apart when too short, and the weight is the strength"),
         ("c2", "a line already at the target length gives zero moves, a target of 0 closes the line to its middle point, and moves are independent of the line's position and direction"),
         ("c3", "a point without 3 finite numbers, a target below 0 or not finite, a strength not above 0 or not finite, or two coincident points is refused with a message naming the value")],
        "TOLERANCE", "moves within an absolute 1e-12 (relative 1e-13 of the largest); messages equal exactly",
        "the reference application's solver loop, the weighting of goals against one another, its particle indexing and the component's own ports",
        "Dino 8 provides Length (Line) (Kangaroo2) as the closed-form move of a length goal: for a line from p0 to p1 of current length L, a target length T (0 or more) and a strength s (above 0) the end p0 moves by (L-T)/2 along the unit vector from p0 to p1, p1 moves by the opposite vector, and the weight is s; so a too long line shortens and a too short one lengthens, a line already at T does not move; a point without three finite coordinates, a negative or non-finite target, a non-positive or non-finite strength, or two coincident points is refused with a message naming the value and the result is left unchanged.")
for p0, p1, T_, s in [([0.0, 0.0, 0.0], [10.0, 0.0, 0.0], 6.0, 1.0), ([1.0, 2.0, 3.0], [4.0, 6.0, 15.0], 20.0, 2.5), ([-5.0, 0.0, 2.0], [-5.0, 0.0, 8.0], 1.0, 0.5),
                      ([0.0, 0.0, 0.0], [3.0, 4.0, 0.0], 2.0, 1.0), ([1.0, 1.0, 1.0], [2.0, 2.0, 2.0], 5.0, 100.0), ([100.0, 100.0, 100.0], [100.0, 100.0, 100.5], 0.25, 1e-3)]:
    r.add("c1", "%s to %s target %g" % (p0, p1, T_), pt(p0) + pt(p1) + [T_, s], length_goal(p0, p1, T_, s), tol=1e-12)
r.add("c2", "already at the target", pt([0.0, 0.0, 0.0]) + pt([3.0, 4.0, 0.0]) + [5.0, 1.0], [0.0] * 6 + [1.0])
r.add("c2", "target 0 closes the line", pt([0.0, 0.0, 0.0]) + pt([2.0, 4.0, 4.0]) + [0.0, 1.0], length_goal([0.0, 0.0, 0.0], [2.0, 4.0, 4.0], 0.0, 1.0), tol=1e-12)
r.add("c2", "reversed line gives swapped moves", pt([2.0, 4.0, 4.0]) + pt([0.0, 0.0, 0.0]) + [3.0, 1.0], length_goal([2.0, 4.0, 4.0], [0.0, 0.0, 0.0], 3.0, 1.0), tol=1e-12)
r.add("c2", "a shifted copy moves the same", pt([1000.0, 2000.0, 3000.0]) + pt([1002.0, 2004.0, 3004.0]) + [3.0, 1.0], length_goal([1000.0, 2000.0, 3000.0], [1002.0, 2004.0, 3004.0], 3.0, 1.0), tol=1e-10)
for n in (0, 2, 4):
    r.add("c3", "first point of %d numbers" % n, pt([0.5] * n) + pt([1.0, 0.0, 0.0]) + [1.0, 1.0], err=MSGP[1] + " needs 3 numbers")
    r.add("c3", "second point of %d numbers" % n, pt([0.0, 0.0, 0.0]) + pt([0.5] * n) + [1.0, 1.0], err=MSGP[2] + " needs 3 numbers")
r.add("c3", "first point infinite", pt([INF, 0.0, 0.0]) + pt([1.0, 0.0, 0.0]) + [1.0, 1.0], err=MSGP[1] + " must be finite numbers")
r.add("c3", "second point not a number", pt([0.0, 0.0, 0.0]) + pt([0.0, NAN, 0.0]) + [1.0, 1.0], err=MSGP[2] + " must be finite numbers")
for bad in (-1e-9, -1.0, INF, NAN):
    r.add("c3", "target %s" % bad, pt([0.0, 0.0, 0.0]) + pt([1.0, 0.0, 0.0]) + [bad, 1.0], err="target length must be 0 or more")
for bad in (0.0, -1.0, INF, NAN):
    r.add("c3", "strength %s" % bad, pt([0.0, 0.0, 0.0]) + pt([1.0, 0.0, 0.0]) + [1.0, bad], err="strength must be a number above 0")
r.add("c3", "coincident points", pt([1.0, 2.0, 3.0]) + pt([1.0, 2.0, 3.0]) + [1.0, 1.0], err="the two points coincide")
r.add("c3", "bad first point named before bad second", pt([0.0]) + pt([0.0]) + [-1.0, 0.0], err=MSGP[1] + " needs 3 numbers")
r.add("c3", "bad target named before bad strength", pt([0.0, 0.0, 0.0]) + pt([1.0, 0.0, 0.0]) + [-1.0, 0.0], err="target length must be 0 or more")
r.add("c3", "bad strength named before coincident", pt([1.0, 0.0, 0.0]) + pt([1.0, 0.0, 0.0]) + [1.0, 0.0], err="strength must be a number above 0")
ROWS.append(r)


def spring(a0, a1, q0, q1, k):
    rest = norm(sub(a1, a0))
    dv = sub(q1, q0)
    L = norm(dv)
    ext = L - rest
    f = [k * ext * dv[i] / L for i in range(3)]
    return f + [-x for x in f] + [0.5 * k * ext * ext]


r = Row("D8-GH-CENSUS-0143", "spring", "SpringFromLine", "AdSpring", "Spring From Line (Kangaroo2)",
        [("c1", "the force on the first current point is k (L - L0) along the unit vector towards the second, the force on the second is the opposite vector, and the energy is k (L - L0)^2 / 2, where L0 is the length of the source line and L the current distance"),
         ("c2", "a current distance equal to the rest length gives zero force and zero energy, a compressed spring pushes the points apart, and doubling the stiffness doubles the force and the energy"),
         ("c3", "a point without 3 finite numbers, a stiffness not above 0 or not finite, a source line of no length or two coincident current points is refused with a message naming the value")],
        "TOLERANCE", "forces and energy within an absolute 1e-12 (relative 1e-13 of the largest); messages equal exactly",
        "the reference application's solver loop and unit conversions, the component's own ports (line lists, rest-length factors) and its particle indexing",
        "Dino 8 provides Spring From Line (Kangaroo2) as the closed-form linear spring law of one spring: the rest length L0 is the length of the source line a0-a1 (above 0), the current points are q0 and q1 at distance L (above 0) and the stiffness is k (above 0); the force on q0 is k(L-L0) times the unit vector from q0 to q1, the force on q1 is its negative, and the stored energy is k(L-L0)^2/2; a point without three finite coordinates, a non-positive or non-finite stiffness, a source line of zero length or coincident current points is refused with a message naming the value and the result is left unchanged.")
for a0, a1, q0, q1, k in [([0.0, 0.0, 0.0], [1.0, 0.0, 0.0], [0.0, 0.0, 0.0], [3.0, 0.0, 0.0], 2.0), ([0.0, 0.0, 0.0], [3.0, 4.0, 0.0], [1.0, 1.0, 1.0], [1.0, 1.0, 8.0], 0.5),
                          ([1.0, 2.0, 3.0], [1.0, 2.0, 13.0], [-1.0, -1.0, -1.0], [2.0, 3.0, 11.0], 10.0), ([0.0, 0.0, 0.0], [10.0, 0.0, 0.0], [0.0, 0.0, 0.0], [1.0, 1.0, 1.0], 3.0),
                          ([5.0, 5.0, 5.0], [5.0, 6.0, 5.0], [0.0, 0.0, 0.0], [0.0, 0.0, 1e-3], 1e3)]:
    r.add("c1", "rest %g current %g k %g" % (norm(sub(a1, a0)), norm(sub(q1, q0)), k), pt(a0) + pt(a1) + pt(q0) + pt(q1) + [k], spring(a0, a1, q0, q1, k), tol=close_tol(spring(a0, a1, q0, q1, k), 1e-12))
r.add("c2", "at rest length", pt([0.0, 0.0, 0.0]) + pt([3.0, 4.0, 0.0]) + pt([1.0, 0.0, 0.0]) + pt([1.0, 0.0, 5.0]) + [4.0], [0.0] * 7)
sc = spring([0.0, 0.0, 0.0], [4.0, 0.0, 0.0], [0.0, 0.0, 0.0], [1.0, 0.0, 0.0], 2.0)
r.add("c2", "compressed spring", pt([0.0, 0.0, 0.0]) + pt([4.0, 0.0, 0.0]) + pt([0.0, 0.0, 0.0]) + pt([1.0, 0.0, 0.0]) + [2.0], sc)
sc2 = spring([0.0, 0.0, 0.0], [4.0, 0.0, 0.0], [0.0, 0.0, 0.0], [1.0, 0.0, 0.0], 4.0)
r.add("c2", "double stiffness", pt([0.0, 0.0, 0.0]) + pt([4.0, 0.0, 0.0]) + pt([0.0, 0.0, 0.0]) + pt([1.0, 0.0, 0.0]) + [4.0], sc2)
for n in (0, 2, 4):
    r.add("c3", "source line end a0 of %d numbers" % n, pt([0.5] * n) + pt([1.0, 0.0, 0.0]) + pt([0.0, 0.0, 0.0]) + pt([1.0, 0.0, 0.0]) + [1.0], err="the first line end needs 3 numbers")
r.add("c3", "source line end a1 of 2 numbers", pt([0.0, 0.0, 0.0]) + pt([1.0, 0.0]) + pt([0.0, 0.0, 0.0]) + pt([1.0, 0.0, 0.0]) + [1.0], err="the second line end needs 3 numbers")
r.add("c3", "current point q0 of 2 numbers", pt([0.0, 0.0, 0.0]) + pt([1.0, 0.0, 0.0]) + pt([0.0, 0.0]) + pt([1.0, 0.0, 0.0]) + [1.0], err="the first current point needs 3 numbers")
r.add("c3", "current point q1 of 4 numbers", pt([0.0, 0.0, 0.0]) + pt([1.0, 0.0, 0.0]) + pt([0.0, 0.0, 0.0]) + pt([1.0, 0.0, 0.0, 0.0]) + [1.0], err="the second current point needs 3 numbers")
r.add("c3", "a0 infinite", pt([INF, 0.0, 0.0]) + pt([1.0, 0.0, 0.0]) + pt([0.0, 0.0, 0.0]) + pt([1.0, 0.0, 0.0]) + [1.0], err="the first line end must be finite numbers")
r.add("c3", "q1 not a number", pt([0.0, 0.0, 0.0]) + pt([1.0, 0.0, 0.0]) + pt([0.0, 0.0, 0.0]) + pt([NAN, 0.0, 0.0]) + [1.0], err="the second current point must be finite numbers")
for bad in (0.0, -1.0, INF, NAN):
    r.add("c3", "stiffness %s" % bad, pt([0.0, 0.0, 0.0]) + pt([1.0, 0.0, 0.0]) + pt([0.0, 0.0, 0.0]) + pt([2.0, 0.0, 0.0]) + [bad], err="stiffness must be a number above 0")
r.add("c3", "source line without length", pt([1.0, 1.0, 1.0]) + pt([1.0, 1.0, 1.0]) + pt([0.0, 0.0, 0.0]) + pt([2.0, 0.0, 0.0]) + [1.0], err="the line has no length")
r.add("c3", "coincident current points", pt([0.0, 0.0, 0.0]) + pt([1.0, 0.0, 0.0]) + pt([3.0, 3.0, 3.0]) + pt([3.0, 3.0, 3.0]) + [1.0], err="the two current points coincide")
r.add("c3", "bad stiffness named before zero line", pt([1.0, 1.0, 1.0]) + pt([1.0, 1.0, 1.0]) + pt([0.0, 0.0, 0.0]) + pt([2.0, 0.0, 0.0]) + [0.0], err="stiffness must be a number above 0")
r.add("c3", "zero line named before coincident points", pt([1.0, 1.0, 1.0]) + pt([1.0, 1.0, 1.0]) + pt([3.0, 0.0, 0.0]) + pt([3.0, 0.0, 0.0]) + [1.0], err="the line has no length")
ROWS.append(r)


def unary(dv, m):
    L = norm(dv)
    return [m * dv[k] / L for k in range(3)]


r = Row("D8-GH-CENSUS-0144", "unary", "UnaryForce", "AdUnary", "Unary Force (Kangaroo2)",
        [("c1", "the force is the magnitude times the unit vector of the direction, so its length is the absolute magnitude and it does not depend on the length of the direction"),
         ("c2", "a negative magnitude reverses the force and magnitude 0 gives the zero vector"),
         ("c3", "a direction without 3 finite numbers or of zero length, or a non-finite magnitude, is refused with a message naming the value")],
        "TOLERANCE", "components within an absolute 1e-12 (relative 1e-13 of the largest); messages equal exactly",
        "the reference application's solver loop, its per-particle lists, weights and the component's own ports",
        "Dino 8 provides Unary Force (Kangaroo2) as the closed-form force of one goal: the direction (three finite numbers, not all zero) and a finite magnitude give the vector magnitude times the direction divided by its length, so a negative magnitude reverses it, magnitude 0 gives zero and the length of the direction does not matter; a direction of other than three finite numbers or of zero length, or a non-finite magnitude, is refused with a message naming the value and the result is left unchanged.")
for dv, m in [([0.0, 0.0, 1.0], 9.81), ([3.0, 4.0, 0.0], 10.0), ([1.0, 1.0, 1.0], 1.0), ([-2.0, 0.5, 7.0], 3.5), ([1e-5, 0.0, 0.0], 100.0), ([1e5, 2e5, -2e5], 0.25)]:
    r.add("c1", "direction %s magnitude %g" % (dv, m), pt(dv) + [m], unary(dv, m), tol=close_tol(unary(dv, m)))
r.add("c1", "direction length does not matter", pt([0.0, 0.0, 50.0]) + [2.0], [0.0, 0.0, 2.0])
r.add("c2", "negative magnitude", pt([3.0, 4.0, 0.0]) + [-10.0], unary([3.0, 4.0, 0.0], -10.0), tol=1e-12)
r.add("c2", "zero magnitude", pt([3.0, 4.0, 0.0]) + [0.0], [0.0, 0.0, 0.0])
for n in (0, 2, 4):
    r.add("c3", "direction of %d numbers" % n, pt([1.0] * n) + [1.0], err="the direction needs 3 numbers")
r.add("c3", "direction infinite", pt([INF, 0.0, 0.0]) + [1.0], err="the direction must be finite numbers")
r.add("c3", "direction not a number", pt([0.0, NAN, 0.0]) + [1.0], err="the direction must be finite numbers")
r.add("c3", "zero direction", pt([0.0, 0.0, 0.0]) + [1.0], err="the direction must not be zero")
for bad in (INF, -INF, NAN):
    r.add("c3", "magnitude %s" % bad, pt([1.0, 0.0, 0.0]) + [bad], err="magnitude must be a finite number")
r.add("c3", "bad direction named before bad magnitude", pt([0.0, 0.0]) + [INF], err="the direction needs 3 numbers")
r.add("c3", "bad magnitude named before zero direction", pt([0.0, 0.0, 0.0]) + [INF], err="magnitude must be a finite number")
ROWS.append(r)

# ======================================================================== emit
AREA = {"splittri": "kPolygon", "splitquad": "kPolygon", "midedge": "kPolygon", "quadpanels": "kQuad", "tripanels": "kTriangle", "diamondpanels": "kDiamond", "staggered": "kStaggered"}
OVERRIDE = {"period": {"c6": "AdChoices"}}
SPLIT_BASE = 6050
DATE = "2027-01-01"


def case_lit(c):
    clause, label, inp, err, want, tol = c
    return "{%s, %s, %s, %s, %s, %s}" % (q(label), q(clause), dl(inp), q(err), dl(want), d(tol))


def text_lit(c):
    clause, label, word, err, want, _ = c
    raw = word.encode("utf-8") if isinstance(word, str) else word
    return "{%s, %s, std::string(%s, %d), %s, %d}" % (q(label), q(clause), q(word), len(word.encode("utf-8")), q(err), -1 if err else want)


def build():
    data = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredtwentynine.py - do not edit; regenerate with the script.",
            "// Case tables of the census129 family. Every expected value comes from the Python oracles named in the generator.",
            "#pragma once", "", "#include <limits>", "#include <string>", "#include <vector>", "", '#include "../fam_censusonehundredtwentynine_types.h"', "", "namespace %s {" % NS, ""]
    tests = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredtwentynine.py - do not edit; regenerate with the script.",
             "// One registered test per Register row; each runs only its own row's cases from data/fam_censusonehundredtwentynine_data.h through fam_censusonehundredtwentynine_support.h.",
             '#include "data/fam_censusonehundredtwentynine_data.h"', '#include "fam_censusonehundredtwentynine_support.h"', '#include "test_registry.h"', ""]
    rows = []
    for idx, r in enumerate(ROWS):
        num = [c for c in r.cases if not isinstance(c[2], str)]
        txt = [c for c in r.cases if isinstance(c[2], str)]
        data.append("inline const std::vector<Case> k_%s = {" % r.key)
        for c in num:
            data.append("    " + case_lit(c) + ",")
        data.append("};")
        if txt:
            data.append("inline const std::vector<TextCase> k_%s_words = {" % r.key)
            for c in txt:
                data.append("    " + text_lit(c) + ",")
            data.append("};")
            data.append("inline const std::vector<std::string> k_%s_list = {%s};" % (r.key, ", ".join(q(w) for w in WORDS)))
        data.append("")
        tests.append("D8_EXTRA_TEST(%s%s) {" % (PFX, r.test))
        for cid, _ in r.clauses:
            tests.append("  // clause: %s %s" % (r.rid, cid))
            ad = OVERRIDE.get(r.key, {}).get(cid, r.adapter)
            if txt and cid == "c4":
                tests.append('  %s::RunWords("%s", %s::k_%s_words, "%s");' % (NS, r.rid, NS, r.key, cid))
                tests.append('  %s::CheckWordList("%s", %s::k_%s_list);' % (NS, r.rid, NS, r.key))
            else:
                area = ""
                if r.key in AREA and cid == "c2":
                    area = ", %s::AreaMode::%s" % (NS, AREA[r.key])
                tests.append('  %s::RunCases("%s", %s::k_%s, "%s", %s::%s%s);' % (NS, r.rid, NS, r.key, cid, NS, ad, area))
        tests.append("}")
        tests.append("")
        counts = ", ".join("%s %d" % (cid, r.count(cid)) for cid, _ in r.clauses)
        total = len(r.cases)
        refusals = sum(1 for c in r.cases if c[3])
        corpus = "fam_censusonehundredtwentynine_tests.cpp with data/fam_censusonehundredtwentynine_data.h (gen_censusonehundredtwentynine.py): %d cases (%s), of which %d refusals with an exact message and an unchanged result; expected values from an independent Python oracle" % (total, counts, refusals)
        clauses = [{"id": cid, "text": t} for cid, t in r.clauses]
        split_id = "D8-GH-SPLITB-%04d" % (SPLIT_BASE + idx)
        note = "P2 census129 %s: test %s in dino8-kernel/tests/extra/fam_censusonehundredtwentynine_tests.cpp, tables from tools/xo/family_harness/gen_censusonehundredtwentynine.py (oracle: Python: calendar and day counting, exact fractions, coordinate lists, vector algebra); narrowed to the clauses %s; this model's own definition, no equality with any other program claimed; remainder in open row %s" % (
            DATE, "extra::" + PFX + r.test, "; ".join("%s: %s" % (cid, t) for cid, t in r.clauses), split_id)
        rows.append({"id": r.rid, "program": "grasshopper", "test": "extra::" + PFX + r.test, "op": r.name, "clauses": clauses, "corpus": corpus,
                     "tolerance": {"class": r.tol_class, "threshold": r.tol_threshold}, "statement": r.statement, "rest": r.rest, "split_id": split_id, "notes": note})
        data.append("")
    data.append("}  // namespace %s" % NS)
    return "\n".join(data) + "\n", "\n".join(tests), rows


def main():
    data, tests, rows = build()
    outs = {os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusonehundredtwentynine_data.h"): data,
            os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusonehundredtwentynine_tests.cpp"): tests,
            os.path.join(ROOT, "tools", "xo", "family_harness", "censusonehundredtwentynine_rows.json"): json.dumps(rows, indent=1, sort_keys=True, ensure_ascii=False) + "\n"}
    check = "--check" in sys.argv
    for p, t in outs.items():
        if check:
            if not os.path.exists(p) or open(p, encoding="utf-8").read() != t:
                print("DIFFERS", p)
                sys.exit(1)
        else:
            os.makedirs(os.path.dirname(p), exist_ok=True)
            with open(p, "w", encoding="utf-8", newline="\n") as f:
                f.write(t)
    print("rows %d, cases %d" % (len(ROWS), sum(len(r.cases) for r in ROWS)))


main()
