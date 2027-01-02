"""Independent oracle and case lists of the unit-format rows (lane formulas): the display of a base-unit value (SI: metres, square metres,
cubic metres, radians, slope as rise over run, a currency amount) in a chosen unit, from the public unit definitions (inch = 0.0254 m, foot = 0.3048 m,
yard = 0.9144 m, hectare = 10000 m2, litre = 1e-3 m3, US gallon = 231 cubic inches, degree = pi/180 rad, gradian = pi/200 rad), and the reading of typed text.
Python standard library only; nothing here calls the C++."""
import math
import re
from fractions import Fraction

PI = 3.14159265358979323846
IN, FT, YD = 0.0254, 0.3048, 0.9144

# id -> (quantity, to_si, symbol, prefix, spaced)
UNITS = {
    "mm": ("Length", 0.001, "mm", False, True), "cm": ("Length", 0.01, "cm", False, True), "m": ("Length", 1.0, "m", False, True),
    "km": ("Length", 1000.0, "km", False, True), "in": ("Length", IN, "in", False, True), "ft": ("Length", FT, "ft", False, True), "yd": ("Length", YD, "yd", False, True),
    "mm2": ("Area", 1e-6, "mm2", False, True), "cm2": ("Area", 1e-4, "cm2", False, True), "m2": ("Area", 1.0, "m2", False, True), "ha": ("Area", 1e4, "ha", False, True),
    "in2": ("Area", IN * IN, "in2", False, True), "ft2": ("Area", FT * FT, "ft2", False, True), "yd2": ("Area", YD * YD, "yd2", False, True),
    "cm3": ("Volume", 1e-6, "cm3", False, True), "L": ("Volume", 1e-3, "L", False, True), "m3": ("Volume", 1.0, "m3", False, True),
    "in3": ("Volume", IN * IN * IN, "in3", False, True), "ft3": ("Volume", FT * FT * FT, "ft3", False, True), "yd3": ("Volume", YD * YD * YD, "yd3", False, True),
    "gal": ("Volume", 231.0 * IN * IN * IN, "gal", False, True),
    "deg": ("Angle", PI / 180.0, "\xc2\xb0", False, False), "rad": ("Angle", 1.0, "rad", False, True), "grad": ("Angle", PI / 200.0, "gon", False, True),
    "percent": ("Slope", 0.0, "%", False, False), "degrees": ("Slope", 0.0, "\xc2\xb0", False, False), "ratio": ("Slope", 0.0, "", False, False), "rise12": ("Slope", 0.0, "", False, False),
    "lmm": ("Layout", 0.001, "mm", False, True), "lcm": ("Layout", 0.01, "cm", False, True), "lin": ("Layout", IN, "in", False, True),
    "usd": ("Currency", 1.0, "$", True, False), "eur": ("Currency", 1.0, "\xe2\x82\xac", True, False), "gbp": ("Currency", 1.0, "\xc2\xa3", True, False),
}
QINDEX = {"Length": 0, "Area": 1, "Volume": 2, "Angle": 3, "Slope": 4, "Currency": 5}
DEFAULT = {"Length": ("m", 2), "Area": ("m2", 2), "Volume": ("m3", 2), "Angle": ("deg", 2), "Slope": ("percent", 2), "Currency": ("usd", 2)}


def half_away(x):
    return -math.floor(-x + 0.5) if x < 0 else math.floor(x + 0.5)


def fixed(v, dec):
    s = "%.*f" % (dec, v)
    if s.strip("-0.") == "" and s.startswith("-"):
        s = s[1:]
    return s


def display(q, unit, si, rounding):
    if q == "Slope":
        if unit == "percent":
            v = si * 100.0
        elif unit == "degrees":
            v = math.atan(si) * 180.0 / PI
        elif unit == "ratio":
            v = 0.0 if si == 0.0 else 1.0 / si
        else:
            v = si * 12.0
    else:
        v = si / UNITS[unit][1]
    if rounding > 0.0:
        v = half_away(v / rounding) * rounding
    return v


def fmt(q, unit, si, dec=2, rounding=0.0, symbol=True, suppress=False, plus=False):
    """text of the value; '' when the unit is not a unit of the quantity"""
    if unit not in UNITS or UNITS[unit][0] != q:
        return ""
    if q == "Slope" and unit == "ratio" and si == 0.0:
        return "level"
    v = display(q, unit, si, rounding)
    n = fixed(v, dec)
    pl = plus and v > 0.0 and n.strip("0.") != ""
    if suppress and "." in n:
        n = n.rstrip("0")
        if n.endswith("."):
            n = n[:-1]
    sign = "+" if pl else ""
    _, _, sym, prefix, spaced = UNITS[unit]
    if q == "Slope" and unit == "ratio":
        return sign + "1:" + n
    if q == "Slope" and unit == "rise12":
        return sign + n + ":12"
    if not symbol or sym == "":
        return sign + n
    if prefix:
        return sign + sym + n
    return sign + n + (" " if spaced else "") + sym


def fmt_exact(q, unit, si_fraction, dec):
    """a second, exact-rational path for plain cases (no rounding increment, no slope): the value as a Fraction, rounded to dec decimals at the exact
    value (ties cannot occur for the chosen cases). Used only to cross-check that the double arithmetic of fmt() does not change a digit."""
    to_si = Fraction(UNITS[unit][1])
    v = si_fraction / to_si
    scaled = v * (10 ** dec)
    r = math.floor(scaled + Fraction(1, 2)) if scaled >= 0 else -math.floor(-scaled + Fraction(1, 2))
    return r, dec


def valid(q, unit, dec, rounding):
    return unit in UNITS and UNITS[unit][0] == q and 0 <= dec <= 8 and rounding >= 0.0 and math.isfinite(rounding)


NUM = re.compile(r"[+-]?(?:\d+\.?\d*|\.\d+)(?:[eE][+-]?\d+)?")


def parse(q, setting_unit, text):
    """returns None when refused, else the base-unit value"""
    if q in ("Slope", "Currency"):
        return None
    if "x" in text or "X" in text:
        return None
    s = text.lstrip(" ")
    m = NUM.match(s)
    if not m:
        return None
    v = float(m.group(0))
    if not math.isfinite(v):
        return None
    rest = s[m.end():].strip(" ")
    unit = setting_unit if rest == "" else rest
    if unit not in UNITS:
        return None
    lengthlike = q == "Length" and UNITS[unit][0] in ("Length", "Layout")
    if UNITS[unit][0] != q and not lengthlike:
        return None
    return v * UNITS[unit][1]


# ---------------------------------------------------------------------------------------------------------------------------------
# case builders: a case is a dict(op, q, unit, dec, rnd, sym, sup, plus, si, text)
def fcase(q, unit, si, dec=2, rnd=0.0, sym=True, sup=False, plus=False):
    return dict(op=0, q=q, unit=unit, dec=dec, rnd=rnd, sym=sym, sup=sup, plus=plus, si=si, text="", label="%s %s si=%r dec=%d rnd=%r sym=%d sup=%d plus=%d" % (q, unit, si, dec, rnd, sym, sup, plus))


def scase(q, unit, dec, rnd, si):
    return dict(op=1, q=q, unit=unit, dec=dec, rnd=rnd, sym=True, sup=False, plus=False, si=si, text="", label="set %s %s dec=%d rnd=%r" % (q, unit, dec, rnd))


def pcase(q, unit, text):
    return dict(op=2, q=q, unit=unit, dec=2, rnd=0.0, sym=True, sup=False, plus=False, si=0.0, text=text, label="parse %s default %s %r" % (q, unit, text))


def dcase(q, si):
    return dict(op=3, q=q, unit=DEFAULT[q][0], dec=2, rnd=0.0, sym=True, sup=False, plus=False, si=si, text="", label="default %s si=%r" % (q, si))


def expect(c):
    """fills want_text / want_ok / want_si from the oracle"""
    c = dict(c)
    q = c["q"]
    if c["op"] == 0:
        c["want_ok"] = True
        c["want_text"] = fmt(q, c["unit"], c["si"], c["dec"], c["rnd"], c["sym"], c["sup"], c["plus"])
        c["want_si"] = 0.0
    elif c["op"] == 1:
        ok = valid(q, c["unit"], c["dec"], c["rnd"])
        c["want_ok"] = ok
        if ok:
            c["want_text"] = fmt(q, c["unit"], c["si"], c["dec"], c["rnd"])
        else:
            du, dd = DEFAULT[q]
            c["want_text"] = fmt(q, du, c["si"], dd)
        c["want_si"] = 0.0
    elif c["op"] == 2:
        r = parse(q, c["unit"], c["text"])
        c["want_ok"] = r is not None
        c["want_text"] = ""
        c["want_si"] = r if r is not None else 0.0
    else:
        du, dd = DEFAULT[q]
        c["want_ok"] = True
        c["want_text"] = fmt(q, du, c["si"], dd)
        c["want_si"] = 0.0
    return c


LENGTH_UNITS = ["mm", "cm", "m", "km", "in", "ft", "yd"]
AREA_UNITS = ["mm2", "cm2", "m2", "ha", "in2", "ft2", "yd2"]
VOLUME_UNITS = ["cm3", "L", "m3", "in3", "ft3", "yd3", "gal"]
ANGLE_UNITS = ["deg", "rad", "grad"]
SLOPE_UNITS = ["percent", "degrees", "ratio", "rise12"]
CURRENCY_UNITS = ["usd", "eur", "gbp"]
OTHER_UNIT = {"Length": "m2", "Area": "m", "Volume": "m2", "Angle": "m", "Slope": "m", "Currency": "m"}


def table_cases(q, units, svals, dec):
    return [fcase(q, u, s, dec) for u in units for s in svals]


def build_unit_rows():
    rows = {}
    # ---- length
    exact = [fcase("Length", "in", IN, 6), fcase("Length", "ft", FT, 6), fcase("Length", "yd", YD, 6), fcase("Length", "ft", 3 * FT, 6), fcase("Length", "yd", 3 * FT, 6),
             fcase("Length", "in", 12 * IN, 6), fcase("Length", "ft", 12 * IN, 6), fcase("Length", "mm", 0.001, 6), fcase("Length", "cm", 0.01, 6), fcase("Length", "km", 1000.0, 6),
             fcase("Length", "m", 1.0, 6), fcase("Length", "km", 1.0, 6), fcase("Length", "mm", 1.0, 6), fcase("Length", "cm", 1.0, 6)]
    lc1 = exact + table_cases("Length", LENGTH_UNITS, [1.0, 2.5, 0.0123, 1234.5678, -3.7], 5)
    lc2 = ([fcase("Length", u, 12.3456, 2, sym=True) for u in LENGTH_UNITS] + [fcase("Length", u, 12.3456, 2, sym=False) for u in LENGTH_UNITS]
           + [fcase("Length", "ft", 1.0, d) for d in range(0, 9)] + [fcase("Length", "m", 12.3456789, d) for d in range(0, 9)]
           + [fcase("Length", "m", 0.0049, 2), fcase("Length", "m", -0.0049, 2), fcase("Length", "m", -0.0001, 3), fcase("Length", "m", -0.0, 2), fcase("Length", "m", 0.0, 2), fcase("Length", "ft", 0.0, 1)])
    lc3 = ([fcase("Length", "m", 2.5, 2, 1.0), fcase("Length", "m", -2.5, 2, 1.0), fcase("Length", "m", 0.5, 2, 1.0), fcase("Length", "m", 2.4, 2, 1.0), fcase("Length", "m", 2.6, 2, 1.0), fcase("Length", "m", -2.6, 2, 1.0),
            fcase("Length", "m", 1.2345, 3, 0.5), fcase("Length", "m", 1.3, 3, 0.5), fcase("Length", "m", 1.25, 3, 0.5), fcase("Length", "m", 1.75, 3, 0.5), fcase("Length", "m", -1.25, 3, 0.5), fcase("Length", "m", 12.0, 1, 5.0), fcase("Length", "m", 12.4, 1, 5.0), fcase("Length", "m", 12.6, 1, 5.0),
            fcase("Length", "m", 2.5, 2, 0.0), fcase("Length", "m", 7.3, 4, 0.25), fcase("Length", "m", 7.4, 4, 0.25), fcase("Length", "cm", 1.0, 2, 5.0), fcase("Length", "cm", 0.123, 2, 5.0), fcase("Length", "mm", 0.1234, 2, 5.0), fcase("Length", "mm", 0.1236, 2, 5.0),
            fcase("Length", "in", 0.3048, 3, 1.0), fcase("Length", "ft", 0.7, 3, 0.5), fcase("Length", "m", 1.7, 2, 0.1), fcase("Length", "m", 3.0, 2, 0.1)]
           + [fcase("Length", "m", 12.5, 2, 0.0, True, True), fcase("Length", "m", 12.0, 2, 0.0, True, True), fcase("Length", "m", 12.0, 0, 0.0, True, True), fcase("Length", "m", 10.0, 3, 0.0, True, True), fcase("Length", "m", 0.0, 3, 0.0, True, True), fcase("Length", "m", 12.34, 4, 0.0, False, True), fcase("Length", "m", 100.0, 0, 0.0, True, True),
              fcase("Length", "m", 12.5, 2, 0.0, True, False, True), fcase("Length", "m", -12.5, 2, 0.0, True, False, True), fcase("Length", "m", 0.0, 2, 0.0, True, False, True), fcase("Length", "m", 0.001, 2, 0.0, True, False, True), fcase("Length", "m", 0.006, 2, 0.0, True, False, True), fcase("Length", "m", 12.5, 2, 0.0, False, False, True),
              fcase("Length", "m", 12.5, 2, 0.0, True, True, True), fcase("Length", "m", 12.0, 2, 0.0, True, True, True), fcase("Length", "m", 0.001, 0, 0.0, True, True, True)])
    lc4 = ([scase("Length", u, 2, 0.0, 12.5) for u in ["mm", "cm", "m", "km", "in", "ft", "yd"]]
           + [scase("Length", "m", d, 0.0, 12.5) for d in (0, 1, 8, 9, -1, 100)]
           + [scase("Length", "m", 2, r, 12.5) for r in (0.0, 0.5, 5.0, -0.5, -1e-9, float("inf"))]
           + [scase("Length", u, 2, 0.0, 12.5) for u in ["m2", "m3", "deg", "rad", "percent", "usd", "none", "furlong", "", "M", "FT", "Ft", "feet", "metre"]])
    lc5 = [pcase("Length", "m", t) for t in ["2.5 ft", "120cm", "2.5", "  3 m  ", "1e2 mm", "-2 in", "1 yd", "2.5 km", "0.5", "10mm", ".5 m", "5. m", "+4 cm", "2.5 ft ", "7 in", "1e3", "12 yd", "3 mm", "0", "-0.25 m",
                                  "abc", "", "  ", "2.5 furlong", "2.5 m2", "2.5 deg", "0x10", "0X1F m", "inf", "-inf", "nan", "2.5 ft ft", "2..5", "m", "ft 2.5", "1e500", "1e", "5e m", "2,5 m", "2.5 FT", "2.5 M", "1 1 m", "5 lmm", "5 lcm", "2 lin", "-3 lmm"]]
    lc5 += [pcase("Length", "ft", t) for t in ["2.5", "10", "2.5 m", "-3", "0.5 in", "1e1"]]
    rows["Length"] = [("c1", "every length unit (mm, cm, m, km, in, ft, yd) shows base-unit lengths divided by its metre size: 1 in is 0.0254 m, 1 ft is 0.3048 m, 1 yd is 0.9144 m (so a yard is three feet and a foot twelve inches), 1 km is 1000 m", lc1),
                      ("c2", "the unit symbol follows the number after one space when shown, is left out when symbol display is off, the decimals setting 0 to 8 gives that many digits after the point, and a value that shows as zero has no minus sign", lc2),
                      ("c3", "a rounding increment (in the display unit) rounds the value to the nearest multiple of it with a tie going away from zero before the decimals are cut; zero suppression drops trailing zeros and a bare point; the plus option puts a + before a positive value that does not show as zero", lc3),
                      ("c4", "a format is accepted when its unit is a length unit, its decimals are 0 to 8 and its rounding is a finite number that is not negative; a refused format changes nothing (the default metre, 2 decimals display stays); showing a value in a unit that is not a length unit gives no text", lc4),
                      ("c5", "typed text is a number with an optional length unit id, or a sheet-length id (lmm, lcm, lin: millimetre, centimetre, inch) that reads as the same length (an unknown unit, a unit of another quantity, a hexadecimal number, text that is not a number and a number that is not finite are refused); without a unit id the number is in the unit of the current setting", lc5)]
    # ---- area
    a_exact = [fcase("Area", "in2", IN * IN, 6), fcase("Area", "ft2", FT * FT, 6), fcase("Area", "yd2", YD * YD, 6), fcase("Area", "ft2", 9 * FT * FT, 6), fcase("Area", "yd2", 9 * FT * FT, 6), fcase("Area", "mm2", 1e-6, 6), fcase("Area", "cm2", 1e-4, 6),
               fcase("Area", "ha", 1e4, 6), fcase("Area", "ha", 5e3, 6), fcase("Area", "m2", 1.0, 6), fcase("Area", "ha", 1.0, 8), fcase("Area", "mm2", 1.0, 6), fcase("Area", "cm2", 1.0, 6), fcase("Area", "in2", 144 * IN * IN, 6), fcase("Area", "ft2", 144 * IN * IN, 6)]
    ac1 = a_exact + table_cases("Area", AREA_UNITS, [1.0, 2.5, 0.0123, 1234.5678, -3.7], 5)
    ac2 = ([fcase("Area", u, 12.3456, 2, sym=True) for u in AREA_UNITS] + [fcase("Area", u, 12.3456, 2, sym=False) for u in AREA_UNITS]
           + [fcase("Area", "m2", 12.3456789, d) for d in range(0, 9)] + [fcase("Area", "ft2", 1.0, d) for d in range(0, 9)]
           + [fcase("Area", "m2", -0.0049, 2), fcase("Area", "ha", -0.0, 2), fcase("Area", "m2", 0.0, 0)])
    ac3 = [fcase("Area", "m2", 2.5, 2, 1.0), fcase("Area", "m2", -2.5, 2, 1.0), fcase("Area", "m2", 1.25, 3, 0.5), fcase("Area", "m2", 1.2345, 3, 0.5), fcase("Area", "ha", 15000.0, 2, 0.5), fcase("Area", "ha", 12500.0, 2, 1.0), fcase("Area", "cm2", 0.0123, 1, 5.0),
           fcase("Area", "m2", 12.5, 2, 0.0, True, True), fcase("Area", "m2", 12.0, 2, 0.0, True, True), fcase("Area", "m2", 12.5, 2, 0.0, True, False, True), fcase("Area", "m2", -12.5, 2, 0.0, True, False, True), fcase("Area", "m2", 0.001, 2, 0.0, True, False, True),
           fcase("Area", "m2", 7.3, 4, 0.25), fcase("Area", "m2", 7.4, 4, 0.25)]
    ac4 = ([scase("Area", u, 2, 0.0, 12.5) for u in AREA_UNITS] + [scase("Area", "m2", d, 0.0, 12.5) for d in (0, 8, 9, -1)] + [scase("Area", "m2", 2, r, 12.5) for r in (0.0, 0.5, -0.5)]
           + [scase("Area", u, 2, 0.0, 12.5) for u in ["m", "ft", "m3", "L", "deg", "usd", "sqft", "HA", "acre", "", "M2"]])
    ac5 = [pcase("Area", "m2", t) for t in ["2.5 ft2", "120 cm2", "2.5", "3 ha", "1e2 mm2", "4 yd2", "-1 in2", "0.5 m2", "10", "2 ha ", "abc", "", "2.5 m", "2.5 m3", "2.5 acre", "0x10", "inf", "2.5 ha ha", "1e500", "2.5 HA", "5 lmm", "5 lcm", "5 lin"]]
    ac5 += [pcase("Area", "ha", t) for t in ["2", "10 m2", "-0.5"]]
    rows["Area"] = [("c1", "every area unit (mm2, cm2, m2, ha, in2, ft2, yd2) shows square metres divided by its square-metre size: in2 is the square of 0.0254 m, ft2 of 0.3048 m, yd2 of 0.9144 m (so a square yard is nine square feet), a hectare is 10000 m2", ac1),
                    ("c2", "the symbol follows after one space when shown and is left out when symbol display is off, the decimals 0 to 8 give that many digits, and a value that shows as zero has no minus sign", ac2),
                    ("c3", "a rounding increment rounds to the nearest multiple with a tie away from zero before the decimals are cut; zero suppression and the plus option behave as for lengths", ac3),
                    ("c4", "a format is accepted when its unit is an area unit, decimals are 0 to 8 and rounding is finite and not negative; a refused format changes nothing", ac4),
                    ("c5", "typed text is a number with an optional area unit id (length and volume ids, unknown ids, hexadecimal and non-finite numbers are refused); without a unit id the number is in the unit of the current setting", ac5)]
    # ---- volume
    v_exact = [fcase("Volume", "in3", IN ** 3, 6), fcase("Volume", "ft3", FT ** 3, 6), fcase("Volume", "yd3", YD ** 3, 6), fcase("Volume", "ft3", 27 * FT ** 3, 6), fcase("Volume", "yd3", 27 * FT ** 3, 6), fcase("Volume", "cm3", 1e-6, 6), fcase("Volume", "L", 1e-3, 6),
               fcase("Volume", "L", 1.0, 3), fcase("Volume", "cm3", 1e-3, 6), fcase("Volume", "m3", 1.0, 6), fcase("Volume", "gal", 231 * IN ** 3, 6), fcase("Volume", "in3", 231 * IN ** 3, 6), fcase("Volume", "gal", 4 * 231 * IN ** 3, 6), fcase("Volume", "gal", 0.003785411784, 6),
               fcase("Volume", "L", 0.003785411784, 6), fcase("Volume", "in3", 1728 * IN ** 3, 6), fcase("Volume", "ft3", 1728 * IN ** 3, 6)]
    vc1 = v_exact + table_cases("Volume", VOLUME_UNITS, [1.0, 2.5, 0.0123, 1234.5678, -3.7], 5)
    vc2 = ([fcase("Volume", u, 12.3456, 2, sym=True) for u in VOLUME_UNITS] + [fcase("Volume", u, 12.3456, 2, sym=False) for u in VOLUME_UNITS]
           + [fcase("Volume", "m3", 12.3456789, d) for d in range(0, 9)] + [fcase("Volume", "L", 1.0, d) for d in range(0, 9)] + [fcase("Volume", "m3", -0.0049, 2), fcase("Volume", "L", -0.0, 2), fcase("Volume", "gal", 0.0, 0)])
    vc3 = [fcase("Volume", "m3", 2.5, 2, 1.0), fcase("Volume", "m3", -2.5, 2, 1.0), fcase("Volume", "m3", 1.25, 3, 0.5), fcase("Volume", "m3", 1.2345, 3, 0.5), fcase("Volume", "L", 0.0125, 2, 5.0), fcase("Volume", "L", 0.0123, 2, 5.0), fcase("Volume", "m3", 7.3, 4, 0.25), fcase("Volume", "m3", 7.4, 4, 0.25),
           fcase("Volume", "m3", 12.5, 2, 0.0, True, True), fcase("Volume", "m3", 12.0, 2, 0.0, True, True), fcase("Volume", "m3", 12.5, 2, 0.0, True, False, True), fcase("Volume", "m3", -12.5, 2, 0.0, True, False, True), fcase("Volume", "m3", 0.001, 2, 0.0, True, False, True)]
    vc4 = ([scase("Volume", u, 2, 0.0, 12.5) for u in VOLUME_UNITS] + [scase("Volume", "m3", d, 0.0, 12.5) for d in (0, 8, 9, -1)] + [scase("Volume", "m3", 2, r, 12.5) for r in (0.0, 0.5, -0.5)]
           + [scase("Volume", u, 2, 0.0, 12.5) for u in ["m", "m2", "ft2", "deg", "usd", "l", "litre", "gallon", "", "M3"]])
    vc5 = [pcase("Volume", "m3", t) for t in ["2.5 ft3", "120 cm3", "2.5", "3 L", "1e2 in3", "4 yd3", "-1 gal", "0.5 m3", "10", "2 L ", "abc", "", "2.5 m", "2.5 m2", "2.5 pint", "0x10", "inf", "2.5 L L", "1e500", "2.5 l"]]
    vc5 += [pcase("Volume", "L", t) for t in ["2", "10 m3", "-0.5"]]
    rows["Volume"] = [("c1", "every volume unit (cm3, L, m3, in3, ft3, yd3, gal) shows cubic metres divided by its cubic-metre size: in3 is the cube of 0.0254 m, ft3 of 0.3048 m, yd3 of 0.9144 m (a cubic yard is 27 cubic feet), a litre is 1e-3 m3, a US gallon is 231 cubic inches", vc1),
                      ("c2", "the symbol follows after one space when shown and is left out when symbol display is off, the decimals 0 to 8 give that many digits, and a value that shows as zero has no minus sign", vc2),
                      ("c3", "a rounding increment rounds to the nearest multiple with a tie away from zero before the decimals are cut; zero suppression and the plus option behave as for lengths", vc3),
                      ("c4", "a format is accepted when its unit is a volume unit, decimals are 0 to 8 and rounding is finite and not negative; a refused format changes nothing", vc4),
                      ("c5", "typed text is a number with an optional volume unit id (other ids, unknown ids, hexadecimal and non-finite numbers are refused); without a unit id the number is in the unit of the current setting", vc5)]
    # ---- angle
    an_exact = [fcase("Angle", "deg", PI, 6), fcase("Angle", "deg", PI / 2, 6), fcase("Angle", "deg", PI / 180.0, 6), fcase("Angle", "deg", 2 * PI, 6), fcase("Angle", "deg", PI / 6, 6), fcase("Angle", "grad", PI, 6), fcase("Angle", "grad", PI / 2, 6), fcase("Angle", "grad", PI / 200.0, 6),
                fcase("Angle", "rad", 1.0, 6), fcase("Angle", "rad", PI, 8), fcase("Angle", "deg", 1.0, 6), fcase("Angle", "grad", 1.0, 6), fcase("Angle", "deg", PI / 4, 6), fcase("Angle", "deg", -PI / 3, 6), fcase("Angle", "grad", 2 * PI, 6), fcase("Angle", "deg", 0.0, 2)]
    anc1 = an_exact + table_cases("Angle", ANGLE_UNITS, [0.5, 1.0, 2.5, 0.0123, -3.7], 5)
    anc2 = ([fcase("Angle", u, 1.2345, 2, sym=True) for u in ANGLE_UNITS] + [fcase("Angle", u, 1.2345, 2, sym=False) for u in ANGLE_UNITS]
            + [fcase("Angle", "deg", 1.0, d) for d in range(0, 9)] + [fcase("Angle", "rad", 1.23456789, d) for d in range(0, 9)] + [fcase("Angle", "deg", -0.00001, 2), fcase("Angle", "rad", -0.0, 2), fcase("Angle", "grad", 0.0, 0)])
    anc3 = [fcase("Angle", "deg", PI / 4, 2, 5.0), fcase("Angle", "deg", PI / 3, 2, 5.0), fcase("Angle", "deg", PI / 3, 2, 15.0), fcase("Angle", "deg", PI / 12, 2, 5.0), fcase("Angle", "deg", -PI / 3, 2, 5.0), fcase("Angle", "rad", 1.25, 3, 0.5), fcase("Angle", "rad", 1.2345, 3, 0.5), fcase("Angle", "grad", PI / 4, 2, 10.0),
            fcase("Angle", "deg", PI / 4, 2, 0.0, True, True), fcase("Angle", "deg", PI / 2, 2, 0.0, True, True), fcase("Angle", "deg", PI / 2, 2, 0.0, True, False, True), fcase("Angle", "deg", -PI / 2, 2, 0.0, True, False, True), fcase("Angle", "deg", 1e-6, 2, 0.0, True, False, True), fcase("Angle", "rad", 1.5, 2, 0.0, True, True, True)]
    anc4 = ([scase("Angle", u, 2, 0.0, 1.0) for u in ANGLE_UNITS] + [scase("Angle", "deg", d, 0.0, 1.0) for d in (0, 8, 9, -1)] + [scase("Angle", "deg", 2, r, 1.0) for r in (0.0, 5.0, -5.0)]
            + [scase("Angle", u, 2, 0.0, 1.0) for u in ["m", "m2", "percent", "degrees", "usd", "degree", "radian", "gon", "", "DEG"]])
    anc5 = [pcase("Angle", "deg", t) for t in ["90", "90 deg", "1 rad", "100 grad", "-45", "180", "0.5 rad", "1e2", "3.14159 rad", "360 deg ", "abc", "", "5 m", "5 percent", "5 gon", "0x10", "inf", "5 deg deg", "1e500", "5 Deg"]]
    anc5 += [pcase("Angle", "rad", t) for t in ["1", "180 deg", "-2"]]
    rows["Angle"] = [("c1", "every angle unit shows radians divided by its radian size: a degree is pi/180 rad (so pi rad is 180 degrees, pi/2 is 90, a full turn 360), a gradian is pi/200 rad (pi rad is 200 gradians), and a radian is itself", anc1),
                     ("c2", "the degree symbol follows the number with no space, the radian symbol rad and the gradian symbol gon follow after one space, the symbol is left out when symbol display is off, decimals 0 to 8 give that many digits and a value that shows as zero has no minus sign", anc2),
                     ("c3", "a rounding increment (in the display unit) rounds to the nearest multiple with a tie away from zero before the decimals are cut; zero suppression and the plus option behave as for lengths", anc3),
                     ("c4", "a format is accepted when its unit is an angle unit (deg, rad, grad), decimals are 0 to 8 and rounding is finite and not negative; a refused format changes nothing (the default degree, 2 decimals display stays)", anc4),
                     ("c5", "typed text is a number with an optional angle unit id (other ids, unknown ids, hexadecimal and non-finite numbers are refused); without a unit id the number is in the unit of the current setting", anc5)]
    # ---- slope
    sl = [0.05, 0.02, 0.25, 0.5, 1.0, 0.0123, -0.05, -0.25, 0.001, 0.125, 2.0, 0.3333333333333333]
    sc1 = ([fcase("Slope", "percent", s, 2) for s in sl] + [fcase("Slope", "degrees", s, 3) for s in sl] + [fcase("Slope", "ratio", s, 2) for s in sl if s != 0.0 and s > 0] + [fcase("Slope", "rise12", s, 3) for s in sl]
           + [fcase("Slope", "percent", 0.0, 2), fcase("Slope", "degrees", 0.0, 2), fcase("Slope", "rise12", 0.0, 2), fcase("Slope", "ratio", 0.0, 2), fcase("Slope", "ratio", 0.0, 0), fcase("Slope", "ratio", 0.0, 2, 0.0, False), fcase("Slope", "degrees", 1.0, 4), fcase("Slope", "degrees", 1.7320508075688772, 4),
              fcase("Slope", "percent", 0.5, 0), fcase("Slope", "ratio", 0.04, 0), fcase("Slope", "ratio", 0.04, 1), fcase("Slope", "rise12", 0.0833333333333333, 3), fcase("Slope", "rise12", 0.25, 0)])
    sc2 = ([fcase("Slope", u, 0.0525, 2, sym=True) for u in SLOPE_UNITS] + [fcase("Slope", u, 0.0525, 2, sym=False) for u in SLOPE_UNITS]
           + [fcase("Slope", "percent", 0.123456789, d) for d in range(0, 9)] + [fcase("Slope", "ratio", 0.0123, d) for d in range(0, 5)] + [fcase("Slope", "percent", -0.00001, 2), fcase("Slope", "percent", -0.0, 2), fcase("Slope", "degrees", -0.00001, 2)])
    sc3 = [fcase("Slope", "percent", 0.052, 2, 0.5), fcase("Slope", "percent", 0.0525, 2, 0.5), fcase("Slope", "percent", 0.0575, 2, 0.5), fcase("Slope", "percent", 0.025, 2, 1.0), fcase("Slope", "percent", -0.025, 2, 1.0), fcase("Slope", "percent", 0.0249, 2, 1.0), fcase("Slope", "percent", 0.025, 2, 0.0),
           fcase("Slope", "percent", 0.05, 2, 0.0, True, True), fcase("Slope", "percent", 0.0525, 4, 0.0, True, True), fcase("Slope", "percent", 0.05, 2, 0.0, True, False, True), fcase("Slope", "percent", -0.05, 2, 0.0, True, False, True), fcase("Slope", "percent", 0.00001, 2, 0.0, True, False, True),
           fcase("Slope", "ratio", 0.02, 2, 0.0, True, True), fcase("Slope", "ratio", 0.02, 2, 0.0, True, False, True), fcase("Slope", "ratio", 0.0, 2, 0.0, True, False, True), fcase("Slope", "rise12", 0.25, 2, 0.0, True, False, True), fcase("Slope", "rise12", 0.25, 2, 0.0, True, True, True), fcase("Slope", "rise12", 0.25, 2, 0.5),
           fcase("Slope", "rise12", 0.0833333333333333, 3, 0.25), fcase("Slope", "ratio", 0.02, 2, 5.0), fcase("Slope", "degrees", 0.0875, 2, 0.5), fcase("Slope", "degrees", 0.0875, 2, 0.0, True, True, True)]
    sc4 = ([scase("Slope", u, 2, 0.0, 0.05) for u in SLOPE_UNITS] + [scase("Slope", "percent", d, 0.0, 0.05) for d in (0, 8, 9, -1)] + [scase("Slope", "percent", 2, r, 0.05) for r in (0.0, 0.5, -0.5)]
           + [scase("Slope", u, 2, 0.0, 0.05) for u in ["m", "deg", "rad", "usd", "m2", "%", "percentage", "", "PERCENT"]])
    sc5 = [pcase("Slope", "percent", t) for t in ["5", "5 percent", "1:50", "0.05", "", "abc"]]
    rows["Slope"] = [("c1", "a slope is held as rise over run and shown in the chosen style: percent is 100 times it, degrees is the arctangent of it in degrees, ratio is 1:N with N the run per unit of rise (a slope of zero reads level), rise12 is 12 times it with the text :12 after it", sc1),
                     ("c2", "percent and degrees follow the number with the symbol % or the degree sign without a space and omit it when symbol display is off, the ratio and rise styles always include their 1: or :12 text, decimals 0 to 8 give that many digits and a value that shows as zero has no minus sign", sc2),
                     ("c3", "a rounding increment (in the display unit) rounds to the nearest multiple with a tie away from zero before the decimals are cut; zero suppression and the plus option behave as for lengths and a ratio gets the plus before its 1:", sc3),
                     ("c4", "a format is accepted when its unit is one of percent, degrees, ratio, rise12, decimals are 0 to 8 and rounding is finite and not negative; a refused format changes nothing (the default percent, 2 decimals display stays)", sc4),
                     ("c5", "typed slope text is not read: the reading function refuses every input, including a plain number and a number with a slope unit id", sc5)]
    # ---- currency
    cm = [1234.5, 0.5, 99.999, 1e6, 0.0, 12.0, 0.004, 7.0, 1234567.891]
    cc1 = ([fcase("Currency", "usd", m, 2) for m in cm] + [fcase("Currency", "eur", m, 2) for m in cm] + [fcase("Currency", "gbp", m, 2) for m in cm] + [fcase("Currency", u, 1234.5, d) for u in CURRENCY_UNITS for d in (0, 1, 3, 8)])
    cc2 = ([fcase("Currency", u, 1234.5, 2, sym=False) for u in CURRENCY_UNITS] + [fcase("Currency", u, 0.0, 2, sym=True) for u in CURRENCY_UNITS] + [fcase("Currency", "usd", 12.3456789, d) for d in range(0, 9)] + [fcase("Currency", "usd", -0.0, 2), fcase("Currency", "eur", 0.001, 2), fcase("Currency", "gbp", 0.001, 0)])
    cc3 = [fcase("Currency", "usd", 1234.5, 2, 5.0), fcase("Currency", "usd", 1232.4, 2, 5.0), fcase("Currency", "usd", 1232.6, 2, 5.0), fcase("Currency", "usd", 2.5, 2, 1.0), fcase("Currency", "usd", 0.125, 3, 0.25), fcase("Currency", "eur", 10.3, 2, 0.05), fcase("Currency", "gbp", 10.375, 2, 0.25),
           fcase("Currency", "usd", 1234.5, 2, 0.0, True, True), fcase("Currency", "usd", 1234.0, 2, 0.0, True, True), fcase("Currency", "usd", 1234.0, 0, 0.0, True, True), fcase("Currency", "usd", 0.0, 2, 0.0, True, True), fcase("Currency", "eur", 12.5, 2, 0.0, False, True),
           fcase("Currency", "usd", 1234.5, 2, 0.0, True, False, True), fcase("Currency", "usd", 0.0, 2, 0.0, True, False, True), fcase("Currency", "usd", 0.001, 2, 0.0, True, False, True), fcase("Currency", "gbp", 0.5, 2, 0.0, True, True, True), fcase("Currency", "eur", 5.0, 2, 0.0, False, False, True)]
    cc4 = ([scase("Currency", u, 2, 0.0, 12.5) for u in CURRENCY_UNITS] + [scase("Currency", "usd", d, 0.0, 12.5) for d in (0, 8, 9, -1)] + [scase("Currency", "usd", 2, r, 12.5) for r in (0.0, 0.5, -0.5)]
           + [scase("Currency", u, 2, 0.0, 12.5) for u in ["m", "m2", "deg", "percent", "$", "dollar", "euro", "", "USD", "chf", "jpy"]] + [dcase("Currency", 12.5), dcase("Currency", 1234.567), dcase("Currency", 0.0)])
    cc5 = [pcase("Currency", "usd", t) for t in ["5", "5 usd", "$5", "5.00", "", "abc"]]
    rows["Currency"] = [("c1", "a currency amount is shown with the currency symbol in front of the number with no space ($ for usd, the euro sign for eur, the pound sign for gbp), the default is usd with 2 decimals, and the amount is not converted between currencies", cc1),
                        ("c2", "the symbol is left out when symbol display is off, decimals 0 to 8 give that many digits and an amount that shows as zero has no minus sign", cc2),
                        ("c3", "a rounding increment rounds to the nearest multiple with a tie away from zero before the decimals are cut; zero suppression drops trailing zeros and a bare point after the symbol; the plus option puts a + before the symbol of a positive amount that does not show as zero", cc3),
                        ("c4", "a format is accepted when its unit is usd, eur or gbp, decimals are 0 to 8 and rounding is finite and not negative; a refused format changes nothing and an untouched setting shows usd with 2 decimals", cc4),
                        ("c5", "typed currency text is not read: the reading function refuses every input, including a plain number and a number with a currency id", cc5)]
    # a unit that is not a unit of the quantity shows no text at all (unknown ids and ids of another quantity)
    for k, cl in rows.items():
        for cid, txt, cases in cl:
            if cid == "c4":
                if "gives no text" not in txt:
                    cl[cl.index((cid, txt, cases))] = (cid, txt + "; showing a value in a unit that is not one of its units gives no text", cases)
                cases.extend([fcase(k, "furlong", 12.5), fcase(k, "", 12.5), fcase(k, OTHER_UNIT[k], 12.5)])
    # negative values below a half step with a rounding increment (the step goes towards zero)
    neg = {"Length": ("m", -2.4), "Area": ("m2", -2.4), "Volume": ("m3", -2.4), "Angle": ("rad", -2.4), "Slope": ("percent", -0.024)}
    for k, (u, v) in neg.items():
        for cid, txt, cases in rows[k]:
            if cid == "c3":
                cases.extend([fcase(k, u, v, 2, 1.0), fcase(k, u, v * 1.5, 2, 1.0)])
    out = {}
    for k, cl in rows.items():
        out[k] = [(cid, txt, [expect(c) for c in cases]) for cid, txt, cases in cl]
    return out
