#!/usr/bin/env python3
"""Independent oracle and emitter of the CENSUS29 batch (Blender render/output/scene/light/object setting rows of the render-anim factory).

Reads the spec table census29_spec.py (names, kinds, ranges, choices, defaults, defined by Dino 8) and writes
  dino8-kernel/include/dino8/kernel/blender_props29_spec.h        the table the kernel registry is built from (a mechanical rendering of the spec table),
  dino8-kernel/tests/extra/data/fam_census29_data.h               probes with expected outcomes, histories, load documents and unit conversions,
  dino8-kernel/tests/extra/fam_census29_tests.cpp                 one registered test per row with the clause tags.
Every expected outcome (accept or refuse, the normalised text, the refusal reason, the undo history, the saved line, the unit factors) is computed here by code written
separately from the C++ (regular expressions, decimal and exact rational arithmetic, public unit definitions); nothing here calls the repository.
    python3 tools/xo/family_harness/gen_census29.py          # regenerate
    python3 tools/xo/family_harness/gen_census29.py --check  # fail when a committed output differs
Python 3.9, standard library only."""
import os
import re
import sys
from decimal import Decimal, getcontext
from fractions import Fraction as Fr

sys.path.insert(0, os.path.dirname(__file__))
from census29_spec import SPEC, QUANTITY  # noqa: E402

getcontext().prec = 60
ROOT = os.path.normpath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
OUT_SPEC = os.path.join(ROOT, "dino8-kernel", "include", "dino8", "kernel", "blender_props29_spec.h")
OUT_DATA = os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_census29_data.h")
OUT_TEST = os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_census29_tests.cpp")
PREFIX = "D8-BLENDER-CENSUS-"
NS = "fam_censustwentynine"


class Prop:
    def __init__(self, t):
        self.row, self.name, self.title, self.path, self.kind, lo, hi, self.choices, self.default = t
        self.lo, self.hi = Decimal(str(lo)), Decimal(str(hi))


PROPS = [Prop(t) for t in SPEC]
KIND_NAME = {"b": "Bool", "i": "Int", "f": "Float", "e": "Enum", "t": "Text", "v": "Vec3"}


# ------------------------------------------------------------------------------------------------------------------------ oracle
DEC = re.compile(r"^-?[0-9]+(\.[0-9]+)?$")
INTRE = re.compile(r"^-?[0-9]+$")


def norm_decimal(s):
    d = Decimal(s)
    if d == 0:
        return "0"
    return format(d.normalize(), "f")


def check(p, text):
    """-> (accepted, stored text, reason keyword)"""
    if p.kind == "b":
        return (True, text, "") if text in ("true", "false") else (False, None, "not a boolean")
    if p.kind == "i":
        if not INTRE.match(text):
            return False, None, "not a whole number"
        v = int(text)
        return (True, str(v), "") if p.lo <= v <= p.hi else (False, None, "out of range")
    if p.kind == "f":
        if not DEC.match(text):
            return False, None, "not a number"
        return (True, norm_decimal(text), "") if p.lo <= Decimal(text) <= p.hi else (False, None, "out of range")
    if p.kind == "e":
        return (True, text, "") if text in p.choices else (False, None, "not an allowed choice")
    if p.kind == "t":
        if len(text.encode("latin-1")) > p.hi:
            return False, None, "text too long"
        if any(ord(c) < 32 or ord(c) == 127 for c in text):
            return False, None, "control character"
        return True, text, ""
    parts = text.split(" ")
    if len(parts) != 3:
        return False, None, "three numbers"
    out = []
    for q in parts:
        if not DEC.match(q):
            return False, None, "not a number"
        if not (p.lo <= Decimal(q) <= p.hi):
            return False, None, "out of range"
        out.append(norm_decimal(q))
    return True, " ".join(out), ""


def dtext(x):
    """Decimal -> plain text without exponent"""
    return format(x.normalize(), "f") if x != 0 else "0"


def probes_for(p):
    lo, hi = p.lo, p.hi
    if p.kind == "b":
        return ["true", "false", "TRUE", "True", "1", "0", "yes", "", " true", "true ", "falsey"]
    if p.kind == "i":
        mid = (int(lo) + int(hi)) // 2
        r = [str(int(lo)), str(int(hi)), str(int(lo) - 1), str(int(hi) + 1), str(mid), "00" + str(mid), "+" + str(mid), "1.5", "abc", "", "-", " " + str(mid), str(mid) + " ",
             "1e2", "99999999999999999999999", "-99999999999999999999999", "000000000000000000000" + str(int(hi)), str(int(hi)) + ".0"]
        if lo <= 0 <= hi:
            r.append("-0")
        return r
    if p.kind == "f":
        eps = Decimal("0.000001")
        mid = dtext((lo + hi) / 2)
        r = [dtext(lo), dtext(hi), dtext(lo - eps), dtext(hi + eps), dtext(hi + abs(hi) / 1000), dtext(lo - abs(lo) / 1000 - eps), mid, "00" + mid, mid + "0", dtext(hi) + ".000",
             ".5", "5.", "1e-3", "nan", "inf", "abc", "", "-", "+" + mid, " " + mid, mid + " ", mid + ",5", "1/2"]
        if lo <= 0 <= hi:
            r += ["-0", "-0.000", "0.0"]
        return r
    if p.kind == "e":
        r = list(p.choices) + [""]
        c0 = p.choices[0]
        r += [c0.upper() if c0.upper() != c0 else c0 + "_", c0 + "x", " " + c0, c0 + " ", c0[:-1], "none_such"]
        return r
    if p.kind == "t":
        mx = int(hi)
        return ["abc", "a=b c", "", "x" * mx, "x" * (mx + 1), "tab\there", "line\nbreak", "cr\rhere", "del\x7fchar", "two  spaces ", " lead", "\u00e9"[:0] + "y" * (mx // 2)]
    mid = dtext((lo + hi) / 2)
    eps = Decimal("0.000001")
    lo_t, hi_t = dtext(lo), dtext(hi)
    return [mid + " " + mid + " " + mid, lo_t + " " + hi_t + " " + lo_t, hi_t + " " + hi_t + " " + hi_t, lo_t + " " + lo_t + " " + lo_t, dtext(lo - eps) + " " + mid + " " + mid,
            mid + " " + dtext(hi + eps) + " " + mid, mid + " " + mid + " " + dtext(hi + abs(hi) / 1000), "1 2", "1 2 3 4", "1,2,3", "1  2 3", " 1 2 3", "1 2 3 ", "a b c", "", "1 2 x",
            "00" + mid + " 1.50 -0"]


def simulate(p, texts):
    cur, depth, hist = p.default, 0, [p.default]
    rows = []
    for t in texts:
        ok, canon, kw = check(p, t)
        if ok and canon != cur:
            cur = canon
            depth += 1
            hist.append(cur)
        rows.append((t, ok, kw, cur, depth))
    return rows, hist


def default_text():
    return "".join("%s=%s\n" % (p.name, p.default) for p in PROPS)


def load_cases(i, p, rows):
    """mode 0 replace line i, 1 delete line i, 2 append, 3 an empty line in front, 4 an empty line in front and line i replaced, 5 line i replaced and no final line feed, 6 a one-character line appended with no final line feed; -> (mode, line text, accepted, line number, keyword, expected value)"""
    name = p.name
    out = []
    acc = [r for r in rows if r[1]]
    if acc:
        t = acc[-1][0]
        out.append((0, name + "=" + t, True, 0, "", check(p, t)[1]))
    seen = set()
    for t, ok, kw, cur, depth in rows:
        if not ok and "\n" not in t and kw not in seen and len(seen) < 3:
            seen.add(kw)
            out.append((0, name + "=" + t, False, i + 1, kw, ""))
    out.append((0, name + "_x=" + p.default, False, i + 1, "unknown property", ""))
    out.append((0, name, False, i + 1, "no equals sign", ""))
    out.append((2, name + "=" + p.default, False, len(PROPS) + 1, "repeated", ""))
    out.append((1, "", True, 0, "", p.default))
    out.append((3, "", True, 0, "", p.default))
    bad = [r for r in rows if not r[1] and "\n" not in r[0]]
    if bad:
        out.append((4, name + "=" + bad[0][0], False, i + 2, bad[0][2], ""))
    out.append((6, "x", False, len(PROPS) + 1, "no equals sign", ""))
    if acc:
        out.append((5, name + "=" + acc[-1][0], True, 0, "", check(p, acc[-1][0])[1]))
    return out


# ------------------------------------------------------------------------------------------------------------------------ units (public definitions)
PI = Fr("3.14159265358979323846264338327950288")
# quantity -> unit -> (factor to the base unit, shift): base = (value + shift) * factor; international inch, pound and thermodynamic temperature definitions
UNITS = {
    "length": {"mm": (Fr(1, 1000), 0), "cm": (Fr(1, 100), 0), "m": (Fr(1), 0), "km": (Fr(1000), 0), "in": (Fr(254, 10000), 0), "ft": (Fr(3048, 10000), 0), "yd": (Fr(9144, 10000), 0),
               "mi": (Fr(1609344, 1000), 0)},
    "mass": {"g": (Fr(1, 1000), 0), "kg": (Fr(1), 0), "t": (Fr(1000), 0), "lb": (Fr(45359237, 100000000), 0), "oz": (Fr(45359237, 100000000) / 16, 0)},
    "time": {"ms": (Fr(1, 1000), 0), "s": (Fr(1), 0), "min": (Fr(60), 0), "h": (Fr(3600), 0), "d": (Fr(86400), 0)},
    "temperature": {"K": (Fr(1), 0), "C": (Fr(1), Fr("273.15")), "F": (Fr(5, 9), Fr("459.67"))},
    "rotation": {"deg": (PI / 180, 0), "rad": (Fr(1), 0)},
}
VALUES = [Fr(0), Fr(1), Fr(-1), Fr("37.5"), Fr("1234.5678"), Fr("-273.15"), Fr("0.001")]


def convert(q, a, b, v):
    fa, sa = UNITS[q][a]
    fb, sb = UNITS[q][b]
    return (v + sa) * fa / fb - sb


# ------------------------------------------------------------------------------------------------------------------------ emitters
def num(x):
    f = float(x)
    r = repr(f)
    if r == "-0.0":
        r = "0.0"
    if "e" not in r and "." not in r:
        r += ".0"
    return r


def cs(s):
    out = []
    for c in s:
        o = ord(c)
        if c in '"\\?' or o < 32 or o > 126:
            out.append("\\%03o" % o)
        else:
            out.append(c)
    return '"' + "".join(out) + '"'


def emit_spec():
    L = ["// GENERATED by tools/xo/family_harness/gen_census29.py from census29_spec.py. Do not edit.",
         "// The declared properties of the registry in blender_props29.h: name, kind, range (number of bytes for text), choices and default, in our own words.",
         "#pragma once", "", "#include <string>", "#include <vector>", "", "namespace dino8::kernel::blenderprops29 {", "",
         "enum class Kind { Bool, Int, Float, Enum, Text, Vec3 };", "",
         "struct PropSpec {", "  std::string name;", "  Kind kind;", "  double lo;", "  double hi;", "  std::vector<std::string> choices;", "  std::string def;", "};", "",
         "inline const std::vector<PropSpec>& Spec() {", "  static const std::vector<PropSpec> t = {"]
    for p in PROPS:
        ch = "{" + ", ".join(cs(c) for c in p.choices) + "}"
        L.append("      {%s, Kind::%s, %s, %s, %s, %s}," % (cs(p.name), KIND_NAME[p.kind], dtext(p.lo) if p.lo != 0 else "0", dtext(p.hi) if p.hi != 0 else "0", ch, cs(p.default)))
    L += ["  };", "  return t;", "}", "", "}  // namespace dino8::kernel::blenderprops29", ""]
    return "\n".join(L)


def emit_data():
    L = ["// GENERATED by tools/xo/family_harness/gen_census29.py. Do not edit.  Probes and their expected outcomes, undo histories, load documents and unit conversions of the CENSUS29 rows,",
         "// computed by the oracle in that script (not by the code under test).",
         "#pragma once", "", "#include <string>", "#include <vector>", "", "namespace %s {" % NS, "",
         "struct Probe {", "  std::string text;", "  bool ok;", "  std::string keyword;  // the reason a refusal must name", "  std::string after;   // the stored value after the probe", "  int depth;           // undo depth after the probe", "};",
         "struct LoadCase {", "  int mode;            // 0 replace the line of the property, 1 delete it, 2 append a line, 3 empty line in front, 4 empty line in front and replace, 5 replace and drop the final line feed, 6 append a one-character line and drop the final line feed", "  std::string line;", "  bool ok;", "  int number;          // line number a refusal names",
         "  std::string keyword;", "  std::string value;   // the stored value after an accepted load", "};",
         "struct ConvCase {", "  const char* from;", "  const char* to;", "  double value;", "  double want;", "};",
         "struct ScaleCase {", "  double value;", "  double scale;", "  const char* unit;", "  double want;", "};",
         "struct RowCase {", "  const char* id;", "  int spec;", "  const char* quantity;  // \"\" when the property is not a unit", "  std::string name;", "  std::string def;", "  std::vector<Probe> probes;",
         "  std::vector<std::string> history;  // stored values after each changing probe, default first", "  std::string savedLine;", "  std::vector<LoadCase> loads;", "  std::vector<ConvCase> conv;",
         "  std::vector<ScaleCase> scale;", "};", "", "inline const std::string kDefaultText = " + cs(default_text()) + ";", "", "inline const std::vector<RowCase> kRows = {"]
    for i, p in enumerate(PROPS):
        texts = probes_for(p)
        rows, hist = simulate(p, texts)
        q = QUANTITY.get(p.row, "")
        conv, scale = [], []
        if q:
            assert sorted(p.choices) == sorted(UNITS[q].keys()), p.name
            for a in p.choices:
                for b in p.choices:
                    for v in VALUES:
                        conv.append((a, b, v, convert(q, a, b, v)))
        if p.row == "0927":
            for u in UNITS["length"]:
                for v in (Fr(1), Fr("2.5"), Fr(-3)):
                    for sc in (Fr("0.001"), Fr(1), Fr("0.3048"), Fr(1000)):
                        scale.append((v, sc, u, v * sc * UNITS["length"][u][0]))
        L.append("    {%s, %d, %s, %s, %s, {" % (cs(PREFIX + p.row), i, cs(q), cs(p.name), cs(p.default)))
        for t, ok, kw, cur, depth in rows:
            L.append("        {%s, %s, %s, %s, %d}," % (cs(t), "true" if ok else "false", cs(kw), cs(cur), depth))
        L.append("    }, {" + ", ".join(cs(h) for h in hist) + "}, " + cs("%s=%s" % (p.name, hist[-1])) + ", {")
        for mode, line, ok, n, kw, val in load_cases(i, p, rows):
            L.append("        {%d, %s, %s, %d, %s, %s}," % (mode, cs(line), "true" if ok else "false", n, cs(kw), cs(val)))
        L.append("    }, {")
        for a, b, v, w in conv:
            L.append("        {%s, %s, %s, %s}," % (cs(a), cs(b), num(v), num(w)))
        L.append("    }, {")
        for v, sc, u, w in scale:
            L.append("        {%s, %s, %s, %s}," % (num(v), num(sc), cs(u), num(w)))
        L.append("    }},")
    L += ["};", "", "}  // namespace " + NS, ""]
    return "\n".join(L)


def emit_tests():
    L = ["// GENERATED by tools/xo/family_harness/gen_census29.py. Do not edit.",
         "// CENSUS29: Blender render, output, scene, light and object setting rows of the render-anim factory rewritten into measurable clauses (D8-BLENDER-CENSUS-*).",
         "// Code under test: blender_props29.h (Registry, Validate, NormaliseDecimal, ConvertUnit, LengthInMetres) and the spec table blender_props29_spec.h.",
         "// Oracle: data/fam_census29_data.h from tools/xo/family_harness/gen_census29.py (regular expressions, decimal and exact rational arithmetic written in the generator).",
         '#include "fam_census29_support.h"', "#include \"test_registry.h\"", ""]
    for i, p in enumerate(PROPS):
        rid = PREFIX + p.row
        L.append("// %s (rewritten): the declared setting %s." % (rid, p.name))
        L.append("D8_EXTRA_TEST(Census29Row%s) {" % p.row)
        L.append("  using namespace %s;" % NS)
        L.append("  const RowCase& r = kRows[%d];" % i)
        steps = [("1", "CheckDefault"), ("2", "CheckAccepted"), ("3", "CheckRefused"), ("4", "CheckUndoRedo"), ("5", "CheckSaveLoad")]
        if p.row in QUANTITY:
            steps.append(("6", "CheckConversions"))
        if p.row == "0927":
            steps.append(("6", "CheckScale"))
        for cid, fn in steps:
            L.append("  // clause: %s %s" % (rid, cid))
            L.append("  %s(r);" % fn)
        L += ["}", ""]
    return "\n".join(L)


def main():
    outs = {OUT_SPEC: emit_spec(), OUT_DATA: emit_data(), OUT_TEST: emit_tests()}
    if "--check" in sys.argv:
        bad = [f for f, t in outs.items() if not os.path.exists(f) or open(f, newline="").read() != t]
        if bad:
            print("differs:", bad)
            sys.exit(1)
        print("outputs identical")
        return
    for f, t in outs.items():
        os.makedirs(os.path.dirname(f), exist_ok=True)
        with open(f, "w", newline="") as fh:
            fh.write(t)
    print("wrote", len(PROPS), "properties")


if __name__ == "__main__":
    main()
