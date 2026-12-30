#!/usr/bin/env python3
"""Oracle generator of the census-eleven revit family (lane census11): 11 Revit census rows of the bim-struct-mep factory (voltage drop of a circuit,
fixture units and pipe sizing, the slope of pipe runs, duct elevations, beam justification).

Every expected value is computed here in pure Python (Fraction arithmetic and the standard maths module, closed forms) and never by calling the C++
under test.  Outputs (byte-identical on every run):
  dino8-kernel/tests/extra/data/fam_census_eleven_revit_data.h   tables
  dino8-kernel/tests/extra/fam_census_eleven_revit_tests.cpp     one D8_EXTRA_TEST per Register row
  tools/xo/family_harness/census11_rows.json                     Register edits (statement, acceptance, notes, clauses, remainder text)
`--check` fails if a committed output differs.  python3.9, standard library only."""
import json
import math
import os
import sys
from fractions import Fraction

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
OUT_DATA = os.path.join(ROOT, "dino8-kernel/tests/extra/data/fam_census_eleven_revit_data.h")
OUT_TESTS = os.path.join(ROOT, "dino8-kernel/tests/extra/fam_census_eleven_revit_tests.cpp")
OUT_ROWS = os.path.join(ROOT, "tools/xo/family_harness/census11_rows.json")
NS = "fam_census_eleven_revit"
NAN = float("nan")
INF = float("inf")


def num(x):
    if isinstance(x, bool):
        return "1.0" if x else "0.0"
    if isinstance(x, int):
        return str(x) + ".0"
    if x != x:
        return "std::numeric_limits<double>::quiet_NaN()"
    if x == INF:
        return "std::numeric_limits<double>::infinity()"
    if x == -INF:
        return "-std::numeric_limits<double>::infinity()"
    return repr(float(x))


def vlist(xs):
    return "{" + ", ".join(num(x) for x in xs) + "}"


def cstr(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def fr(x):
    return Fraction(repr(float(x)))


# ------------------------------------------------------------------ oracles
def wire_oracle(cur, length, volts, phases, limit, rho, areas):
    """first area (ascending list) whose drop percent is at most the limit plus the documented 1e-12 percent slack; None when none"""
    k = math.sqrt(3.0) if phases == 3 else 2.0
    for i, a in enumerate(areas):
        drop = k * cur * (rho / a) * length
        pct = drop / volts * 100.0
        if pct <= limit + 1e-12:
            return [float(i), drop, pct]
    return None


def piece_flow(total, demand):
    """flow from fixture units: piecewise linear through the origin and the demand points, exact Fractions; None beyond the last point"""
    pts = [(Fraction(0), Fraction(0))] + [(fr(u), fr(f)) for u, f in demand]
    t = fr(total)
    if t <= 0:
        return Fraction(0)
    for (u0, f0), (u1, f1) in zip(pts, pts[1:]):
        if t <= u1:
            return f0 + (f1 - f0) * (t - u0) / (u1 - u0)
    return None


def pipe_pick(flow, vmax, diams):
    if not (flow >= 0) or not (vmax > 0):
        return -1
    for i, d in enumerate(diams):
        if d > 0 and 4.0 * flow / (math.pi * d * d) <= vmax:
            return i
    return -1


def min_slope(rules, d):
    for below, m in rules:
        if d < below:
            return m
    return -1.0


def drain_oracle(rules, d, length, zu, zd):
    if not (d > 0) or not (length > 0):
        return [0.0, 0.0, 0.0, 0.0]
    m = min_slope(rules, d)
    if m < 0:
        return [0.0, 0.0, m, 0.0]
    s = (zu - zd) / length
    return [1.0, s, m, 1.0 if s < m - 1e-9 else 0.0]


def tol_rel(want, rel=1e-10, floor=1e-12):
    return max(abs(want) * rel, floor)


# ------------------------------------------------------------------ table machinery
class Row:
    def __init__(self, rid, key, test, op, statement, rest, tol_class, tol_text, corpus_note):
        self.rid, self.key, self.test, self.op, self.statement, self.rest = rid, key, test, op, statement, rest
        self.tol_class, self.tol_text, self.corpus_note = tol_class, tol_text, corpus_note
        self.clauses = []  # (cid, text, checker, table_name, cases)

    def clause(self, text, checker, cases):
        cid = "c%d" % (len(self.clauses) + 1)
        self.clauses.append((cid, text, checker, "k_%s_%s" % (self.key, cid), cases))


ROWS = []


def new_row(*a):
    r = Row(*a)
    ROWS.append(r)
    return r


def case(label, inp, want, tol=1e-12):
    return (label, list(inp), None if want is None else list(want), tol)


# ------------------------------------------------------------------ row 0273 voltage drop
def build_wire():
    r = new_row(
        "D8-REVIT-CENSUS-0273", "voltagedrop", "extra::FamCensusElevenRevitVoltageDrop", "SizeWireByDrop",
        "Voltage drop of a circuit and the conductor chosen for it (kernel SizeWireByDrop): the drop is 2 I (rho / A) L volts on a single phase and sqrt(3) I (rho / A) L on three phases "
        "(I the current, rho the resistivity, A the conductor area, L the run length), shown in percent of the supply voltage; the conductor is the first area of the ascending list "
        "whose drop percent is at most the limit, a drop over the limit by 1e-12 percent or less still counting as within it, and the request is refused when no listed area (or no area at all) is enough.",
        "the choice of the supply voltage and phase count from a distribution system, resistivity of the conductor material, the circuit path length measured in the model, "
        "inductance and power factor at high currents, and the display of the drop on the circuit",
        "ABS", "ABS 1e-10 relative on the volts and percent (floor 1e-12), the chosen index exact", "conductor-size requests with the index, the drop and its percent from the closed form")
    areas = [1.5e-6, 2.5e-6, 4e-6, 6e-6, 10e-6, 16e-6, 25e-6]
    rho = 1.724e-8
    c1, c2, c3, c4, c5 = [], [], [], [], []
    # c1 single phase
    for cur, length, volts, limit in [(20, 50, 230, 3.0), (20, 50, 230, 2.0), (16, 30, 230, 3.0), (32, 80, 230, 4.0), (10, 100, 120, 5.0), (63, 20, 240, 1.0)]:
        w = wire_oracle(cur, length, volts, 1, limit, rho, areas)
        c1.append(case("single phase %gA %gm %gV limit %g" % (cur, length, volts, limit), [cur, length, volts, 1, limit, rho] + areas, None if w is None else [w[0], w[1], w[2]]))
    # c2 three phase
    for cur, length, volts, limit in [(20, 50, 400, 3.0), (32, 60, 400, 2.0), (16, 120, 415, 5.0), (50, 40, 400, 1.0), (10, 25, 380, 3.0)]:
        w = wire_oracle(cur, length, volts, 3, limit, rho, areas)
        c2.append(case("three phase %gA %gm %gV limit %g" % (cur, length, volts, limit), [cur, length, volts, 3, limit, rho] + areas, None if w is None else [w[0], w[1], w[2]]))
    # c3 the first sufficient area is taken, a loose limit takes the first, the last can be the one
    for limit in [100.0, 8.0, 3.0, 1.5, 0.9, 0.5]:
        w = wire_oracle(25, 45, 230, 1, limit, rho, areas)
        c3.append(case("25A 45m limit %g" % limit, [25, 45, 230, 1, limit, rho] + areas, None if w is None else [w[0], w[1], w[2]]))
    # c4 boundary at the limit: exactly representable run, drop 1 percent for area 2; limit just above / below and inside / outside the 1e-12 slack
    for lim, name in [(1.0, "limit equals the drop"), (1.0 + 1e-9, "limit 1e-9 above"), (1.0 - 5e-13, "limit 5e-13 below (inside the slack)"), (1.0 - 5e-12, "limit 5e-12 below (outside the slack)"),
                      (1.0 - 1e-9, "limit 1e-9 below"), (0.5, "limit half the drop"),
                      (1.0 - 1e-12, "limit exactly 1e-12 below (the slack makes the sum equal the drop)")]:
        ar = [1.0, 2.0, 4.0]
        w = wire_oracle(1, 1, 100, 1, lim, 1.0, ar)
        c4.append(case(name, [1, 1, 100, 1, lim, 1.0] + ar, None if w is None else [w[0], w[1], w[2]]))
    # three-phase boundary: the same exact run scaled by sqrt(3) cannot be exact; use a 0.1 percent step on both sides
    w0 = wire_oracle(20, 50, 400, 3, 100.0, rho, areas)
    for factor, name in [(1.001, "three phase limit 0.1 percent above the drop of area 0"), (0.999, "three phase limit 0.1 percent below the drop of area 0")]:
        lim = w0[2] * factor
        w = wire_oracle(20, 50, 400, 3, lim, rho, areas)
        c4.append(case(name, [20, 50, 400, 3, lim, rho] + areas, [w[0], w[1], w[2]]))
    # c5 refusals
    for name, args in [("no area is large enough", (200, 500, 230, 1, 3.0, rho, areas)), ("no area is large enough, three phase", (300, 400, 400, 3, 1.0, rho, areas)),
                       ("empty area list", (20, 50, 230, 1, 3.0, rho, [])), ("limit zero", (20, 50, 230, 1, 0.0, rho, areas))]:
        w = wire_oracle(*args)
        assert w is None
        c5.append(case(name, list(args[:6]) + list(args[6]), None))
    # each wanted triple gets a relative tolerance
    def fix(cases):
        out = []
        for lab, inp, want, _t in cases:
            out.append((lab, inp, want, tol_rel(max(abs(x) for x in want)) if want else 1e-12))
        return out
    r.clause("single phase: the drop volts 2 I (rho / A) L and its percent of the supply voltage for the chosen area (six requests)", "CheckWire", fix(c1))
    r.clause("three phase: the factor sqrt(3) in place of 2 for the volts and the percent (five requests)", "CheckWire", fix(c2))
    r.clause("the first area (ascending list) that meets the limit is chosen, from a loose limit to one that needs the last area", "CheckWire", fix(c3))
    r.clause("limit boundary: a limit equal to the drop, 1e-9 above and 1e-9 below it, exactly 1e-12 below it (the slack makes the sum equal the drop), 5e-13 below it (inside the 1e-12 percent slack) and 5e-12 below it (outside), and a 0.1 percent step on a three phase drop", "CheckWire", fix(c4))
    r.clause("refused: no listed area enough (single and three phase), an empty area list, a limit of zero", "CheckWire", fix(c5))


# ------------------------------------------------------------------ row 0249 fixture units
def build_fixture():
    r = new_row(
        "D8-REVIT-CENSUS-0249", "fixtureunits", "extra::FamCensusElevenRevitFixtureUnits", "FlowFromFixtureUnits and SelectPipeSizeForFlow",
        "Fixture units for sizing a pipe (kernel FlowFromFixtureUnits, SelectPipeSizeForFlow): the total is the sum over the fixture types of count times the unit value of the type (the first table entry of a name applies); "
        "the design flow is read from an ascending demand table by linear interpolation, from the origin (zero units, zero flow) to the first point, so zero units give zero flow and a point of the table returns its own flow; "
        "units beyond the last point, an unknown fixture, a negative count, an empty table and a table that does not rise strictly in units are refused; the pipe size is the first inside diameter of the given list "
        "whose mean velocity 4 Q / (pi d^2) is at most the limit, skipping non-positive diameters, and none (-1) when no listed diameter is large enough, for a negative flow or for a limit that is not positive.",
        "the fixture unit values and demand curves of any plumbing code, the entry of the unit value as a parameter of a fixture family, the colour and tag display, pipe friction and pressure loss "
        "and the choice of the pipe material and its size list",
        "ABS", "ABS 1e-12 on the units, 1e-10 relative on the flow (floor 1e-15), the diameter index and the accepted or refused answer exact",
        "flow requests from exact Fraction interpolation and pipe-size requests from the velocity formula")
    units = [("wc", 2.5), ("basin", 1.0), ("shower", 2.0), ("sink", 1.5)]
    demand = [(3.0, 0.2), (10.0, 0.5), (40.0, 1.1)]
    c1, c2, c3, c4, c5 = [], [], [], [], []

    def fixcase(label, fixtures, utable, dem):
        # an unknown name or a negative count refuses; a table that is not strictly ascending refuses
        names = {}
        for n, u in utable:
            names.setdefault(n, u)
        bad = any(c < 0 for _n, c in fixtures) or any(n not in names for n, _c in fixtures)
        okd = len(dem) > 0 and all(u > 0 and f >= 0 for u, f in dem) and all(b[0] > a[0] for a, b in zip(dem, dem[1:]))
        if bad or not okd:
            return (label, fixtures, utable, dem, None)
        total = sum(Fraction(c) * fr(names[n]) for n, c in fixtures)
        fl = piece_flow(float(total), dem) if total > 0 else Fraction(0)
        if fl is None:
            return (label, fixtures, utable, dem, None)
        return (label, fixtures, utable, dem, [float(total), float(fl)])

    c1 = [fixcase("2 wc 3 basin", [("wc", 2), ("basin", 3)], units, demand), fixcase("one of each", [("wc", 1), ("basin", 1), ("shower", 1), ("sink", 1)], units, demand),
          fixcase("9 shower", [("shower", 9)], units, demand), fixcase("zero count entry", [("wc", 0), ("sink", 4)], units, demand), fixcase("same name twice adds", [("sink", 2), ("sink", 3)], units, demand)]
    c2 = [fixcase("below the first point (2 units)", [("shower", 1)], units, demand), fixcase("at the first point (3 units)", [("basin", 3)], units, demand),
          fixcase("between the first and second (5 units)", [("wc", 2)], units, demand), fixcase("at the second point (10 units)", [("shower", 5)], units, demand),
          fixcase("between the second and third (25 units)", [("wc", 10)], units, demand), fixcase("at the last point (40 units)", [("basin", 40)], units, demand),
          fixcase("just inside the last point", [("basin", 39), ("sink", 0)], units, demand), fixcase("a tiny load (0.5 units)", [("basin", 1)], [("basin", 0.5)], demand),
          fixcase("a single point table", [("wc", 2)], units, [(8.0, 0.4)]),
          fixcase("a single point table, load exactly at the point", [("wc", 2)], units, [(5.0, 0.3)]), fixcase("a first point below one unit", [("basin", 1)], [("basin", 0.4)], [(0.8, 0.1), (3.0, 0.2)]),
          fixcase("a demand point of zero flow", [("basin", 2)], units, [(3.0, 0.0), (10.0, 0.5)]), fixcase("between a zero flow point and the next", [("wc", 2)], units, [(3.0, 0.0), (10.0, 0.5)])]
    c3 = [fixcase("no fixtures", [], units, demand), fixcase("all counts zero", [("wc", 0), ("basin", 0)], units, demand),
          fixcase("first entry of a duplicated name applies", [("wc", 2)], [("wc", 2.0), ("wc", 9.0)], demand)]
    c4 = [fixcase("beyond the last point", [("basin", 41)], units, demand), fixcase("just beyond the last point", [("basin", 40), ("sink", 1)], units, demand), fixcase("unknown fixture", [("urinal", 1)], units, demand),
          fixcase("negative count", [("wc", -1)], units, demand), fixcase("empty demand table", [("wc", 1)], units, []),
          fixcase("demand units not ascending", [("wc", 1)], units, [(10.0, 0.5), (3.0, 0.2)]), fixcase("demand units repeat", [("wc", 1)], units, [(3.0, 0.2), (3.0, 0.3)]),
          fixcase("first demand point at zero units", [("wc", 1)], units, [(0.0, 0.0), (3.0, 0.2)]), fixcase("negative demand flow", [("wc", 1)], units, [(3.0, -0.2)])]
    # c5 pipe size
    diams = [0.0127, 0.0191, 0.0254, 0.0381, 0.0508]
    pcases = []

    def pcase(label, flow, vmax, ds):
        return (label, [flow, vmax] + ds, [float(pipe_pick(flow, vmax, ds))], 0.0)
    pcases.append(pcase("small flow takes the first diameter", 1e-5, 2.0, diams))
    for i, d in enumerate(diams[:4]):
        q_in = 2.0 * math.pi * d * d / 4.0 * 0.9999  # velocity 0.01 percent under the limit
        q_out = 2.0 * math.pi * d * d / 4.0 * 1.0001  # 0.01 percent over
        pcases.append(pcase("flow 0.01 percent under the limit of diameter %d" % i, q_in, 2.0, diams))
        pcases.append(pcase("flow 0.01 percent over the limit of diameter %d" % i, q_out, 2.0, diams))
    pcases.append(pcase("flow too large for every diameter", 1.0, 2.0, diams))
    pcases.append(pcase("zero flow", 0.0, 2.0, diams))
    pcases.append(pcase("negative flow", -1e-3, 2.0, diams))
    pcases.append(pcase("non-positive limit", 1e-3, 0.0, diams))
    pcases.append(pcase("non-positive diameters skipped", 1e-4, 2.0, [0.0, -0.02, 0.0127, 0.0254]))
    pcases.append(pcase("empty size list", 1e-4, 2.0, []))
    pcases.append(pcase("a limit below 1 m/s", 4e-4, 0.8, diams))
    pcases.append(pcase("zero flow with a zero limit", 0.0, 0.0, diams))
    pcases.append(pcase("an unlimited velocity skips a zero diameter", 1e-3, INF, [0.0, 0.0254]))
    vt = 4.0 * 1e-3 / (math.pi * 0.0254 * 0.0254)
    pcases.append(pcase("velocity exactly equal to the limit", 1e-3, vt, [0.0127, 0.0254, 0.0381]))
    pcases.append(pcase("limit 1e-9 below the velocity", 1e-3, vt * (1 - 1e-9), [0.0127, 0.0254, 0.0381]))
    pcases.append(pcase("diameter order is the list order", 1.5e-3, 2.0, [0.0254, 0.0381, 0.0127]))

    def flow_cases(cs):
        out = []
        for lab, fx, ut, dem, want in cs:
            out.append((lab, fx, ut, dem, want, 1e-12 if want is None else max(1e-12, abs(want[1]) * 1e-10)))
        return out
    r.clause("the total units are the sum of count times unit value over the fixture types: five fixture mixes including a zero count and the same name given twice", "CheckFixtureFlow", flow_cases(c1))
    r.clause("the flow from the demand table: below the first point (through the origin), at every point, between points, just inside the last point, a tiny load and a one-point table", "CheckFixtureFlow", flow_cases(c2))
    r.clause("zero units (no fixtures, all counts zero) give zero flow; the first unit-table entry of a duplicated name applies", "CheckFixtureFlow", flow_cases(c3))
    r.clause("refused: units beyond the last point (41 units, and 40 units plus a sink), unknown fixture, negative count, empty table, descending or repeated or zero-first units, a negative flow", "CheckFixtureFlow", flow_cases(c4))
    r.clause("pipe size: the first listed inside diameter whose velocity 4 Q / (pi d^2) is at most the limit, with flows 0.01 percent either side of each limit, and the answers -1 for a flow no diameter carries, a negative flow, a limit of zero and an empty list; non-positive diameters are skipped, a limit below 1 m/s and one equal to the velocity are honoured", "CheckPipePick", pcases)


# ------------------------------------------------------------------ row 0235 change slope
def build_slope_check():
    r = new_row(
        "D8-REVIT-CENSUS-0235", "changeslope", "extra::FamCensusElevenRevitChangeSlope", "CheckDrainRun, MinimumDrainSlope, DrainViolations and SlopeList",
        "Changing the slope of a pipe run is judged by the fall per run (kernel CheckDrainRun, MinimumDrainSlope, DrainViolations, SlopeList): the slope of a run is its upstream elevation minus its downstream elevation over its plan length, "
        "falling runs positive and rising runs negative; the minimum fall for a diameter is that of the first rule of the list whose limit is above the diameter (a diameter equal to a limit takes the next rule), none when no rule applies "
        "(the run is then not judged and its minimum reads -1; a rule may have a minimum of 0); a run is a violation when its slope is below the minimum by more than 1e-9, so a slope of exactly the minimum or within 1e-9 under it is not; a diameter or plan length that is not positive is not judged; "
        "the list of violating runs holds the positions of the runs that are judged and violate; the project list of selectable slopes starts as {0}, stays ascending without duplicates (a value within 1e-12 of one present is a duplicate), "
        "refuses negative and non-finite values, never removes zero, and a slope is steep when its magnitude is above the limit (default 1).",
        "the project's own default rule table, applying a chosen slope to the connected elements, the slope annotation, the change of fittings and the undo step",
        "ABS", "ABS 1e-12 on the slope and the minimum, answers and positions exact", "run checks, minimum-slope lookups, violation lists and selectable-slope scenarios (model computed in Python)")
    rules = [(0.05, 0.02), (0.1, 0.01), (1e9, 0.005)]
    rflat = [x for p in rules for x in p]
    c1, c2, c3, c4, c5, c6 = [], [], [], [], [], []

    def run(label, d, L, zu, zd, rl=rules):
        o = drain_oracle(rl, d, L, zu, zd)
        return case(label, [d, L, zu, zd] + [x for p in rl for x in p], o, 1e-12)
    for lab, d, L, zu, zd in [("falling 20 m by 0.5 m", 0.04, 20.0, 10.5, 10.0), ("falling 4 m by 0.2 m", 0.04, 4.0, 3.2, 3.0), ("level run", 0.04, 8.0, 5.0, 5.0),
                              ("rising run", 0.04, 8.0, 5.0, 5.4), ("steep fall", 0.08, 2.0, 3.0, 1.0)]:
        c1.append(run(lab, d, L, zu, zd))
    for lab, d in [("diameter 0.049", 0.049), ("diameter 0.05 equals a limit", 0.05), ("diameter 0.0501", 0.0501), ("diameter 0.099", 0.099), ("diameter 0.1 equals a limit", 0.1),
                   ("diameter 0.2", 0.2), ("diameter 0.001", 0.001), ("diameter 1e8", 1e8)]:
        c2.append(run(lab, d, 10.0, 1.0, 0.0))
    # rule list without a catch-all: large diameters have no rule
    short = [(0.05, 0.02), (0.1, 0.01)]
    c2.append(run("no rule for a diameter above the list", 0.2, 10.0, 1.0, 0.0, short))
    c2.append(run("no rule for a diameter equal to the last limit", 0.1, 10.0, 1.0, 0.0, short))
    c2.append(run("empty rule list", 0.04, 10.0, 1.0, 0.0, []))
    flat0 = [(0.05, 0.0), (1e9, 0.01)]
    c2.append(run("a rule with minimum 0 judges a level run as fine", 0.03, 10.0, 2.0, 2.0, flat0))
    c2.append(run("a rule with minimum 0 still flags a rising run", 0.03, 10.0, 2.0, 2.1, flat0))
    c2.append(run("a rule with minimum 0 passes a falling run", 0.03, 10.0, 2.5, 2.0, flat0))
    # c3 violation boundary: minimum 0.02 for d 0.04, length 1
    for lab, drop in [("slope exactly the minimum", 0.02), ("slope 5e-10 under the minimum", 0.02 - 5e-10), ("slope 5e-9 under the minimum", 0.02 - 5e-9), ("slope 1e-9 over the minimum", 0.02 + 1e-9),
                      ("slope half the minimum", 0.01), ("slope zero", 0.0), ("slope 0.1 percent under the minimum", 0.02 * 0.999), ("slope 0.1 percent over the minimum", 0.02 * 1.001),
                      ("slope exactly 1e-9 under the minimum (strict boundary)", 0.02 - 1e-9)]:
        c3.append(run(lab, 0.04, 1.0, drop, 0.0))
    for lab, d, L in [("diameter zero", 0.0, 5.0), ("negative diameter", -0.05, 5.0), ("plan length zero", 0.04, 0.0), ("negative plan length", 0.04, -3.0)]:
        c3.append(run(lab, d, L, 1.0, 0.0))
    c3.append(run("diameter not a number", NAN, 5.0, 1.0, 0.0))
    # c4 minimum slope table
    for lab, d, rl in [("below the first limit", 0.01, rules), ("at the first limit", 0.05, rules), ("between", 0.07, rules), ("at the second limit", 0.1, rules), ("above the second", 0.15, rules),
                       ("above every limit", 0.5, short), ("at the last limit", 0.1, short), ("order of the list decides: the first rule wins", 0.04, [(0.1, 0.01), (0.05, 0.02)])]:
        pad = [x for p in rl for x in p]
        want = min_slope(rl, d)
        c4.append(case(lab, [d] + pad, [want], 1e-12))
    # c5 violation lists: in = rules (6) then runs (d, L, zu, zd)*; want = [count, indices...]
    def vio(label, runs, rl=rules):
        out = []
        for i, (d, L, zu, zd) in enumerate(runs):
            o = drain_oracle(rl, d, L, zu, zd)
            if o[0] == 1.0 and o[3] == 1.0:
                out.append(float(i))
        flat = [x for p in rl for x in p]
        inp = []
        for t in runs:
            inp += list(t)
        return case(label, [len(rl)] + flat + inp, [float(len(out))] + out, 0.0)
    c5.append(vio("none violates", [(0.04, 10, 1.0, 0.0), (0.08, 10, 0.5, 0.0), (0.2, 10, 0.1, 0.0)]))
    c5.append(vio("first and last violate", [(0.04, 10, 0.1, 0.0), (0.08, 10, 0.5, 0.0), (0.2, 10, 0.01, 0.0)]))
    c5.append(vio("a run that is not judged is skipped", [(0.0, 10, 0.0, 0.0), (0.04, 0, 0.0, 0.0), (0.04, 10, 0.0, 0.0), (0.04, 10, 1.0, 0.0)]))
    c5.append(vio("a rising run violates", [(0.04, 10, 0.0, 1.0)]))
    c5.append(vio("no runs", []))
    c5.append(vio("a diameter without a rule is skipped", [(0.2, 10, 0.0, 0.0), (0.04, 10, 0.0, 0.0)], short))
    # c6 selectable slopes: in = triples (op, a, b): op 0 Add(a), 1 Remove(a), 2 IsSteep(a, limit b) (b = 0 means default limit);  want = results then final list
    def scen(label, ops):
        TOL = Fraction(1e-12)
        fr = Fraction  # exact value of the double
        lst = [Fraction(0)]
        res = []
        for op, a, b in ops:
            if op == 0:
                if not math.isfinite(a) or a < 0 or any(abs(x - fr(a)) <= TOL for x in lst):
                    res.append(0.0)
                else:
                    lst.append(fr(a))
                    lst.sort()
                    res.append(1.0)
            elif op == 1:
                if abs(fr(a)) <= TOL:
                    res.append(0.0)
                else:
                    hit = [i for i, x in enumerate(lst) if abs(x - fr(a)) <= TOL] if math.isfinite(a) else []
                    if hit:
                        del lst[hit[0]]
                        res.append(1.0)
                    else:
                        res.append(0.0)
            else:
                lim = 1.0 if b == 0 else b
                res.append(1.0 if abs(a) > lim else 0.0)
        flat = []
        for t in ops:
            flat += list(t)
        return case(label, flat, res + [float(x) for x in lst], 1e-15)
    c6.append(scen("starts as zero, add in any order stays ascending", [(0, 0.02, 0), (0, 0.01, 0), (0, 0.005, 0), (0, 0.04, 0)]))
    c6.append(scen("duplicates and near duplicates", [(0, 0.01, 0), (0, 0.01, 0), (0, 0.01 + 5e-13, 0), (0, 0.01 + 5e-12, 0), (0, 0.0, 0), (0, 5e-13, 0), (0, 1e-12, 0), (0, 2e-12, 0)]))
    ua = 4951760157141523 * 2.0 ** -92   # a and b differ by exactly the double 1e-12
    ub = 9903520314283044 * 2.0 ** -92
    assert Fraction(ub) - Fraction(ua) == Fraction(1e-12)
    ub_out = ub + 2.0 ** -91             # one step further: the difference is just over 1e-12
    c6.append(scen("a difference of exactly 1e-12 is a duplicate; one step more is not", [(0, ua, 0), (0, ub, 0), (1, ub_out, 0), (1, ub, 0), (0, ua, 0), (0, ub_out, 0)]))
    c6.append(scen("removing a small slope does not remove zero", [(0, 5e-10, 0), (1, 1e-12, 0), (1, 5e-10, 0), (1, 0.0, 0)]))
    c6.append(scen("a removed value cannot be removed twice", [(0, 0.02, 0), (1, 0.02, 0), (1, 0.02, 0), (0, 0.03, 0), (1, 0.03, 0), (1, 0.03, 0)]))
    c6.append(scen("negative and non-finite values refused", [(0, -0.01, 0), (0, NAN, 0), (0, INF, 0), (0, -INF, 0), (0, 0.03, 0)]))
    c6.append(scen("remove: present, absent, zero, near present", [(0, 0.02, 0), (0, 0.04, 0), (1, 0.02, 0), (1, 0.02, 0), (1, 0.0, 0), (1, 0.04 + 5e-12, 0), (1, 0.04 + 5e-13, 0), (1, 5e-13, 0)]))
    c6.append(scen("steep: strictly above the limit, either sign", [(2, 1.0, 0), (2, 1.0001, 0), (2, -1.0001, 0), (2, 0.9999, 0), (2, -1.0, 0), (2, 0.0, 0), (2, 0.5, 0.4), (2, 0.4, 0.4), (2, -0.5, 0.4)]))
    c6.append(scen("removed values can be added again", [(0, 0.02, 0), (1, 0.02, 0), (0, 0.02, 0), (0, 0.01, 0), (1, 0.01, 0), (1, 0.01, 0)]))
    c6.append(scen("a long run of additions", [(0, 0.001 * k, 0) for k in range(10, 0, -1)] + [(1, 0.005, 0), (1, 0.011, 0)]))
    r.clause("the slope is (upstream - downstream) / plan length: falling positive, level zero, rising negative, steep fall", "CheckDrain", c1)
    r.clause("the minimum fall of the first rule whose limit is above the diameter (limits and neighbours both sides), no rule above the last limit or for an empty list (not judged, minimum -1), a rule with a minimum of 0", "CheckDrain", c2)
    r.clause("violation boundary: exactly the minimum, 5e-10 under it and exactly 1e-9 under it (a strict boundary) pass; 5e-9 under, half the minimum, zero, and 0.1 percent under it violate; 1e-9 and 0.1 percent over pass; refused: zero or negative diameter or length, a diameter that is not a number", "CheckDrain", c3)
    r.clause("MinimumDrainSlope: below, at and above the limits, none above the last limit (-1), and the first matching rule of the list order wins", "CheckMinSlope", c4)
    r.clause("DrainViolations: the positions of the judged violating runs in order; runs that are not judged are skipped; no runs give an empty list", "CheckDrainViolations", c5)
    r.clause("the list of selectable slopes: ascending without duplicates, 1e-12 duplicate margin on both sides, refused negative and non-finite values, zero never removed, removal and re-adding, steepness strictly above the limit for either sign with the default and an explicit limit", "CheckSlopeList", c6)


# ------------------------------------------------------------------ rows 0236 and 0237 slope up / down
def build_slope_dir():
    for rid, key, dname, dcode, sign, word in [("D8-REVIT-CENSUS-0236", "slopeup", "Up", 0, 1, "up"), ("D8-REVIT-CENSUS-0237", "slopedown", "Down", 1, -1, "down")]:
        r = new_row(
            rid, key, "extra::FamCensusElevenRevit" + ("SlopeUp" if sign > 0 else "SlopeDown"), "SlopeRun with the %s direction" % dname,
            "Sloping a pipe or duct run %s from its start (kernel SlopeRun, direction %s): the far end of a run of plan length L with slope s (a non-negative rise per unit length) ends at the start elevation %s s L, "
            "the signed slope reported is %ss, a slope of zero keeps the run level; a plan length that is not positive, a negative slope and a start, length or slope that is not finite are refused." % (word, dname, "plus" if sign > 0 else "minus", "" if sign > 0 else "minus "),
            "choosing the direction by the pointer, the connected fittings and their size change, the minimum-slope rules of the pipe type and the display of the slope value",
            "ABS", "ABS 1e-12 on the elevations and the signed slope", "run requests (closed form start +/- slope x length) and refusals")
        c1, c2, c3 = [], [], []
        for lab, z0, L, s in [("1 percent over 10 m", 3.0, 10.0, 0.01), ("2 percent over 7.5 m", -1.25, 7.5, 0.02), ("0.5 percent over 120 m", 12.0, 120.0, 0.005), ("steep 1.5 over 2 m", 0.0, 2.0, 1.5),
                              ("start below zero", -40.0, 3.0, 0.1), ("tiny slope", 1.0, 100.0, 1e-6), ("long run", 1000.0, 5000.0, 0.0025), ("slope 100 percent", 2.0, 1.0, 1.0)]:
            e = float(fr(z0) + sign * fr(s) * fr(L))
            c1.append(case(lab, [z0, L, s, dcode], [e, sign * s], 1e-12))
        for lab, z0, L in [("zero slope keeps a start at 4.0", 4.0, 10.0), ("zero slope keeps a start at -2.5", -2.5, 0.3), ("zero slope keeps a start at 0", 0.0, 99.0)]:
            c2.append(case(lab, [z0, L, 0.0, dcode], [z0, 0.0], 0.0))
        for lab, inp in [("zero plan length", [1.0, 0.0, 0.01, dcode]), ("negative plan length", [1.0, -5.0, 0.01, dcode]), ("negative slope", [1.0, 5.0, -0.01, dcode]),
                         ("slope not a number", [1.0, 5.0, NAN, dcode]), ("slope infinite", [1.0, 5.0, INF, dcode]), ("start not a number", [NAN, 5.0, 0.01, dcode]),
                         ("start infinite", [INF, 5.0, 0.01, dcode]), ("length infinite", [1.0, INF, 0.01, dcode]), ("length not a number", [1.0, NAN, 0.01, dcode])]:
            c3.append(case(lab, inp, None))
        r.clause("end elevation start %s slope x length and the signed slope %ss, eight runs from 2 m to 5 km and from 1e-6 to 100 percent" % ("+" if sign > 0 else "-", "" if sign > 0 else "-"), "CheckSlopeRun", c1)
        r.clause("a slope of zero keeps the run level at its start elevation", "CheckSlopeRun", c2)
        r.clause("refused: zero or negative plan length, negative slope, and a start, length or slope that is not a number or infinite", "CheckSlopeRun", c3)


# ------------------------------------------------------------------ rows 0232-0234 duct elevations
def build_elev():
    specs = [("D8-REVIT-CENSUS-0232", "middleelev", "FamCensusElevenRevitMiddleElevation", "Middle", 1, "middle", "the elevation of the duct centre"),
             ("D8-REVIT-CENSUS-0233", "bottomelev", "FamCensusElevenRevitBottomElevation", "Bottom", 0, "bottom", "the elevation of the duct bottom"),
             ("D8-REVIT-CENSUS-0234", "topelev", "FamCensusElevenRevitTopElevation", "Top", 2, "top", "the elevation of the duct top")]
    cases_in = [("rectangular 0.3 high at 2.5", 0.3, 2.5), ("round 0.2 across at 3.0", 0.2, 3.0), ("tall 1.2 high at -0.6", 1.2, -0.6), ("thin 0.05 at 0", 0.05, 0.0), ("0.45 high at 4.125", 0.45, 4.125)]
    for rid, key, tname, nm, idx, field, what in specs:
        r = new_row(
            rid, key, "extra::" + tname, "ElevationsFromReference, the %s output" % field,
            "%s Elevation, %s (kernel ElevationsFromReference): for a duct of section height h (a round duct's diameter) the middle elevation is the bottom plus h / 2 and the top is the bottom plus h; "
            "given any one of the three elevations with h the %s elevation is %s; a height that is not positive or not finite, or an elevation that is not finite, is refused." % (nm, what, field, {"middle": "bottom + h/2, middle itself, or top - h/2", "bottom": "bottom itself, middle - h/2, or top - h", "top": "bottom + h, middle + h/2, or top itself"}[field]),
            "the duct tag and properties display, moving the connected fittings when an elevation is edited, the offset from a level and the per-segment justification of a run",
            "ABS", "ABS 1e-12 on the elevations", "duct requests (closed form) and refusals")
        c1, c2, c3 = [], [], []
        for lab, h, v in cases_in:
            for ri, rname in [(0, "bottom"), (1, "middle"), (2, "top")]:
                bottom = float(fr(v) if ri == 0 else (fr(v) - fr(h) / 2 if ri == 1 else fr(v) - fr(h)))
                got = {"bottom": bottom, "middle": float(fr(bottom) + fr(h) / 2), "top": float(fr(bottom) + fr(h))}
                case_in = [ri, v, h]
                if ri == idx:
                    c2.append(case(lab + " given its " + rname, case_in, [got["bottom"], got["middle"], got["top"]], 1e-12))
                else:
                    c1.append(case(lab + " given its " + rname, case_in, [got["bottom"], got["middle"], got["top"]], 1e-12))
        for lab, inp in [("height zero", [idx, 1.0, 0.0]), ("height negative", [idx, 1.0, -0.2]), ("height not a number", [idx, 1.0, NAN]), ("height infinite", [idx, 1.0, INF]),
                         ("elevation not a number", [idx, NAN, 0.3]), ("elevation infinite", [idx, INF, 0.3])]:
            c3.append(case(lab, inp, None))
        chk = "CheckElev" + nm
        r.clause("the %s elevation when the other two references (bottom, middle, top without %s) are the one given with the height, five ducts" % (field, field), chk, c1)
        r.clause("the %s elevation when it is the one given, five ducts" % field, chk, c2)
        r.clause("refused: zero, negative, not-a-number and infinite height; not-a-number and infinite elevation", chk, c3)


# ------------------------------------------------------------------ rows 0157-0159 justification
def build_just():
    zname = ["top", "centre", "origin", "bottom"]
    yname = ["left", "centre", "origin", "right"]

    def zbase(j, d, o):
        return [-fr(d) / 2, Fraction(0), fr(d) / 2 - fr(o), fr(d) / 2][j]

    def ybase(j, w, o):
        return [fr(w) / 2, Fraction(0), fr(w) / 2 - fr(o), -fr(w) / 2][j]
    r = new_row(
        "D8-REVIT-CENSUS-0157", "zjust", "extra::FamCensusElevenRevitZJustification", "ZShift",
        "z-Justification of a beam (kernel ZShift): with a section of depth d the section centre lies relative to the placement line at -d/2 for Top (the line along the top face), +d/2 for Bottom, 0 for Center and "
        "d/2 minus the height of the section origin over its bottom face for Origin, plus an extra offset in every case; a depth that is not positive or not finite, and an origin height or extra offset that is not finite, are refused.",
        "which of the options the interface offers, the effect on the analytical model, the reference level of a beam system and the display of a justified beam in views",
        "ABS", "ABS 1e-12 on the shift", "justification requests (closed form, Fractions) and refusals")
    c1, c2, c3 = [], [], []
    for j in range(4):
        for d, o in [(0.3, 0.1), (0.5, 0.35), (1.2, 0.0), (0.04, 0.04)]:
            c1.append(case("%s depth %g origin %g, no extra" % (zname[j], d, o), [j, d, o, 0.0], [float(zbase(j, d, o))], 1e-12))
    for j in range(4):
        for d, o, e in [(0.3, 0.1, 0.07), (0.5, 0.35, -0.2), (0.8, 0.0, 1.25)]:
            c2.append(case("%s depth %g origin %g extra %g" % (zname[j], d, o, e), [j, d, o, e], [float(zbase(j, d, o) + fr(e))], 1e-12))
    for lab, inp in [("depth zero", [0, 0.0, 0.0, 0.0]), ("depth negative", [3, -0.3, 0.0, 0.0]), ("depth not a number", [1, NAN, 0.0, 0.0]), ("depth infinite", [1, INF, 0.0, 0.0]),
                     ("origin not a number", [2, 0.3, NAN, 0.0]), ("extra infinite", [1, 0.3, 0.0, INF])]:
        c3.append(case(lab, inp, None))
    r.clause("without an extra offset: Top, Center, Origin and Bottom for four sections (16 requests)", "CheckZShift", c1)
    r.clause("with an extra offset added in every option (12 requests with a positive, a negative and a larger offset)", "CheckZShift", c2)
    r.clause("refused: zero, negative, not-a-number and infinite depth; not-a-number origin; infinite extra offset", "CheckZShift", c3)
    r = new_row(
        "D8-REVIT-CENSUS-0158", "yjust", "extra::FamCensusElevenRevitYJustification", "YShift",
        "y-Justification of a beam (kernel YShift): with a section of width w, measured to the right as drawn, the section centre lies relative to the placement line at +w/2 for Left (the line along the left face), -w/2 for Right, "
        "0 for Center and w/2 minus the distance of the section origin from the left face for Origin, plus an extra offset in every case; a width that is not positive or not finite, and an origin distance or extra offset that is not finite, are refused.",
        "which of the options the interface offers, the orientation of the section by the rotation of the beam, the effect on joins and the display of a justified beam in views",
        "ABS", "ABS 1e-12 on the shift", "justification requests (closed form, Fractions) and refusals")
    c1, c2, c3 = [], [], []
    for j in range(4):
        for w, o in [(0.2, 0.05), (0.4, 0.3), (1.0, 0.0), (0.04, 0.04)]:
            c1.append(case("%s width %g origin %g, no extra" % (yname[j], w, o), [j, w, o, 0.0], [float(ybase(j, w, o))], 1e-12))
    for j in range(4):
        for w, o, e in [(0.2, 0.05, 0.07), (0.4, 0.3, -0.2), (0.6, 0.0, 1.25)]:
            c2.append(case("%s width %g origin %g extra %g" % (yname[j], w, o, e), [j, w, o, e], [float(ybase(j, w, o) + fr(e))], 1e-12))
    for lab, inp in [("width zero", [0, 0.0, 0.0, 0.0]), ("width negative", [3, -0.3, 0.0, 0.0]), ("width not a number", [1, NAN, 0.0, 0.0]), ("width infinite", [1, INF, 0.0, 0.0]),
                     ("origin infinite", [2, 0.3, INF, 0.0]), ("extra not a number", [1, 0.3, 0.0, NAN])]:
        c3.append(case(lab, inp, None))
    r.clause("without an extra offset: Left, Center, Origin and Right for four sections (16 requests)", "CheckYShift", c1)
    r.clause("with an extra offset added in every option (12 requests with a positive, a negative and a larger offset)", "CheckYShift", c2)
    r.clause("refused: zero, negative, not-a-number and infinite width; infinite origin distance; not-a-number extra offset", "CheckYShift", c3)
    r = new_row(
        "D8-REVIT-CENSUS-0159", "yzjust", "extra::FamCensusElevenRevitYzJustification", "PlaceSection",
        "yz Justification of a beam (kernel PlaceSection): the section centre relative to the placement line is the pair (dy, dz) in which dy follows the y rule (Left +w/2, Right -w/2, Center 0, Origin w/2 minus the origin distance) "
        "and dz the z rule (Top -d/2, Bottom +d/2, Center 0, Origin d/2 minus the origin height), each with its own extra offset; the two axes do not influence each other, "
        "and the pair is refused when either size is not positive or not finite or any origin or offset is not finite.",
        "the interface that sets both justifications at once, the rotation of the section about the line, the effect on joins and cut lengths and the analytical model",
        "ABS", "ABS 1e-12 on both coordinates", "pair requests (closed form, Fractions) and refusals")
    c1, c2, c3 = [], [], []
    for yj in range(4):
        for zj in range(4):
            w, d, yo, zo, ye, ze = 0.3, 0.6, 0.1, 0.25, 0.0, 0.0
            c1.append(case("%s and %s, no extras" % (yname[yj], zname[zj]), [yj, zj, w, d, yo, zo, ye, ze], [float(ybase(yj, w, yo)), float(zbase(zj, d, zo))], 1e-12))
    for yj in range(4):
        for zj in range(4):
            w, d, yo, zo, ye, ze = 0.5, 0.2, 0.4, 0.05, -0.15, 0.35
            c2.append(case("%s and %s, extras" % (yname[yj], zname[zj]), [yj, zj, w, d, yo, zo, ye, ze], [float(ybase(yj, w, yo) + fr(ye)), float(zbase(zj, d, zo) + fr(ze))], 1e-12))
    for lab, inp in [("width zero", [0, 0, 0.0, 0.6, 0.0, 0.0, 0.0, 0.0]), ("depth zero", [0, 0, 0.3, 0.0, 0.0, 0.0, 0.0, 0.0]), ("width negative with a valid depth", [3, 3, -0.3, 0.6, 0.0, 0.0, 0.0, 0.0]),
                     ("depth not a number", [1, 1, 0.3, NAN, 0.0, 0.0, 0.0, 0.0]), ("y origin infinite", [2, 2, 0.3, 0.6, INF, 0.0, 0.0, 0.0]), ("z extra not a number", [1, 1, 0.3, 0.6, 0.0, 0.0, 0.0, NAN]),
                     ("y extra infinite", [1, 1, 0.3, 0.6, 0.0, 0.0, INF, 0.0])]:
        c3.append(case(lab, inp, None))
    r.clause("all 16 combinations of the four y and four z options with no extra offsets: dy follows the y rule and dz the z rule", "CheckPlace", c1)
    r.clause("all 16 combinations with a different extra offset on each axis: each extra is added to its own axis only", "CheckPlace", c2)
    r.clause("refused: zero or negative or not-a-number size on either axis, infinite origin, infinite or not-a-number extra on either axis", "CheckPlace", c3)


# ------------------------------------------------------------------ emission
def emit_case(c):
    label, inp, want, tol = c
    return "{%s, %s, %s, %s}" % (cstr(label), vlist(inp), "{}" if want is None else vlist(want), num(tol))


def emit_fixcase(c):
    label, fx, ut, dem, want, tol = c
    f = "{" + ", ".join("{%s, %d}" % (cstr(n), k) for n, k in fx) + "}"
    u = "{" + ", ".join("{%s, %s}" % (cstr(n), num(v)) for n, v in ut) + "}"
    d = "{" + ", ".join("{%s, %s}" % (num(a), num(b)) for a, b in dem) + "}"
    return "{%s, %s, %s, %s, %s, %s, %s, %s}" % (cstr(label), f, u, d, "true" if want else "false", num(want[0] if want else 0.0), num(want[1] if want else 0.0), num(tol))


def emit():
    build_wire()
    build_fixture()
    build_slope_check()
    build_slope_dir()
    build_elev()
    build_just()
    d = ["// GENERATED by tools/xo/family_harness/gen_census11.py - do not edit; regenerate with the script.",
         "// Expected values come from the independent Python oracle in that script (Fraction arithmetic, closed forms, the standard maths module).",
         "#pragma once", "", "#include <limits>", "#include <vector>", "", '#include "../fam_census_eleven_revit_support.h"', "", "namespace %s {" % NS, ""]
    t = ["// GENERATED by tools/xo/family_harness/gen_census11.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_census_eleven_revit_data.h through fam_census_eleven_revit_support.h.",
         '#include "data/fam_census_eleven_revit_data.h"', '#include "fam_census_eleven_revit_support.h"', '#include "test_registry.h"', ""]
    rows_json = []
    for r in ROWS:
        t.append("D8_EXTRA_TEST(%s) {" % r.test.split("::")[1])
        for cid, text, checker, tname, cases in r.clauses:
            if checker == "CheckFixtureFlow":
                d.append("inline const std::vector<FixCase> %s = {" % tname)
                d += ["    " + emit_fixcase(c) + "," for c in cases]
            else:
                d.append("inline const std::vector<Case> %s = {" % tname)
                d += ["    " + emit_case(c) + "," for c in cases]
            d += ["};", ""]
            t.append("  // clause: %s %s" % (r.rid, cid))
            t.append('  %s::%s("%s", "%s", %s::%s);' % (NS, checker, r.rid, cid, NS, tname))
        t += ["}", ""]
        ncases = sum(len(c[4]) for c in r.clauses)
        rows_json.append({
            "id": r.rid, "test": r.test, "op": r.op, "statement": r.statement, "rest": r.rest,
            "split_id": "D8-REVIT-SPLITB-%d" % (7101 + len([x for x in rows_json])),
            "clauses": [{"id": cid, "text": text} for cid, text, _c, _t, _cs in r.clauses],
            "corpus": "table of %d cases: %s" % (ncases, r.corpus_note), "tolerance": {"class": r.tol_class, "threshold": r.tol_text},
            "cases": ncases,
            "notes": "P2 census11 2026-12-30: census row rewritten into a measurable clause set and pinned by a table-driven family test (tests/extra/fam_census_eleven_revit_tests.cpp, data from tools/xo/family_harness/gen_census11.py) of the kernel function(s) %s; statement narrowed to what the table pins; the part not pinned lives in D8-REVIT-SPLITB-%d; comparison with the reference application's own results is not claimed." % (r.op, 7101 + len(rows_json)),
        })
    d += ["}  // namespace %s" % NS, ""]
    return "\n".join(d), "\n".join(t), json.dumps(rows_json, indent=1, sort_keys=True, ensure_ascii=False) + "\n"


def main():
    dd, tt, rj = emit()
    outs = [(OUT_DATA, dd), (OUT_TESTS, tt), (OUT_ROWS, rj)]
    if "--check" in sys.argv:
        bad = [p for p, s in outs if not os.path.exists(p) or open(p, encoding="utf-8").read() != s]
        if bad:
            print("DIFFERS: %s" % bad)
            sys.exit(1)
        print("census11 outputs match")
        return
    for p, s in outs:
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, "w", encoding="utf-8", newline="\n") as f:
            f.write(s)
    for r in ROWS:
        print(r.rid, sum(len(c[4]) for c in r.clauses), "cases")


if __name__ == "__main__":
    main()
