#!/usr/bin/env python3
"""Oracle generator for the DXF entity-record family (P0-6 pilot).

Standard library only (python 3.9). Run from anywhere:

    python3 tools/xo/family_harness/gen_dxf_entities.py [--check]

It writes, byte-identically on every run:
  dino8-kernel/tests/extra/data/fam_dxf_entities_data.h   the expected-value table (the oracle output)
  dino8-kernel/tests/extra/fam_dxf_entities_tests.cpp      one D8_EXTRA_TEST per Register row, clause tags above each check
  tools/xo/family_harness/pilot_rows.json                  the Register edits (narrowed statement, corpus, tolerance, notes)

ORACLE. Nothing here calls the code under test. The expected files are built from the public DXF file reference
alone:
  * ASCII file: every group is two lines, the code right-aligned in three columns, then the value, with CR LF line
    ends; text for releases up to AC1018 is plain ASCII where each UTF-16 unit above U+007F is written \\U+XXXX
    (four upper-case hex digits) and a backslash that precedes U+ is written \\U+005C.
  * Binary file: the sentinel "AutoCAD Binary DXF" CR LF SUB NUL, then per group a 2-byte little-endian code and a
    value whose width follows from the code range (string: bytes + NUL; 16-bit and 32-bit integers and IEEE-754
    doubles little-endian). struct.pack computes the bytes.
  * the group-code type table below is transcribed from the reference's value-type ranges.
The entity records (which group codes an entity of each kind carries, and in which order) are written below from the
reference's per-entity group tables. The values are chosen here: a typical case and an edge case per entity.
"""
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
DATA_H = os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_dxf_entities_data.h")
TESTS_CPP = os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_dxf_entities_tests.cpp")
ROWS_JSON = os.path.join(HERE, "pilot_rows.json")

VERSION = "AC1015"
SENTINEL = b"AutoCAD Binary DXF\r\n\x1a\x00"

# value types by group code range (reference table): s string, d double, h int16, i int32, l int64, b bool, c chunk
RANGES = [(0, 9, 's'), (10, 59, 'd'), (60, 79, 'h'), (90, 99, 'i'), (100, 102, 's'), (105, 105, 's'), (110, 149, 'd'),
          (160, 169, 'l'), (170, 179, 'h'), (210, 239, 'd'), (270, 289, 'h'), (290, 299, 'b'), (300, 309, 's'),
          (310, 319, 'c'), (320, 369, 's'), (370, 389, 'h'), (390, 399, 's'), (400, 409, 'h'), (410, 419, 's'),
          (420, 429, 'i'), (430, 439, 's'), (440, 459, 'i'), (460, 469, 'd'), (470, 481, 's'), (999, 999, 's'),
          (1000, 1009, 's'), (1010, 1059, 'd'), (1060, 1070, 'h'), (1071, 1071, 'i')]


def kind(code):
    for lo, hi, k in RANGES:
        if lo <= code <= hi:
            return k
    raise ValueError("no type for group code %d" % code)


# ----------------------------------------------------------------------------------------------- value pools
POOL = {
    'd': (["0", "1", "2.5", "-3.75", "100", "0.5", "7", "12.25", "1.5", "-0.25", "4", "8.125"],
          ["-1e-07", "1e+10", "0.30000000000000004", "359.99999999999994", "-123456.789", "2.2250738585072014e-308",
           "1.7976931348623157e+308", "-0.0", "3.141592653589793", "1e-300", "-2.5e+15", "0.1"]),
    'h': (["1", "2", "0", "3", "16", "7", "5", "4"], ["-32768", "32767", "-1", "256", "255", "0", "128", "-2"]),
    'i': (["3", "4", "10", "2"], ["-2147483648", "2147483647", "0", "65536"]),
    's': (["Alpha", "Beta", "Gamma", "Delta"], ["Zeta_\u00dcn\u00efcode_\u2713", "Eta\\U+tail", "Theta", "Iota\u00e9"]),
}
# per-code string values (typical, edge)
STR = {8: ("0", "Cote_\u00c9l\u00e9ments"), 1: ("Note 1", "T\u00e9st \u2713 \u00ff \U0001F600 ok \\U+0041 b\\c \u0080\u07ff\u0800\uffff\U00010000"), 2: ("NAME", "Nom\u00e9"),
       3: ("STANDARD", "ISO-25"), 7: ("Standard", "Fran\u00e7ais"), 6: ("CONTINUOUS", "DASHDOT"), 340: ("2A", "FFFF")}
# per-code numeric overrides (typical, edge): semantically plausible flag values
NUM = {370: ("-1", "211"), 70: ("1", "32767"), 71: ("1", "4"), 72: ("1", "2"), 73: ("1", "3"), 74: ("1", "0"), 62: ("1", "-3"), 66: ("1", "1"),
       39: ("0", "2.5"), 210: ("0", "0.5773502691896258"), 220: ("0", "0.5773502691896258"), 230: ("1", "0.5773502691896258"),
       40: ("1.5", "1e-07"), 41: ("1", "1e+10"), 42: ("0", "-1"), 50: ("0", "359.99999999999994"), 51: ("90", "-90.5")}

MARK = {}  # code 100 markers are literal and given in the templates as ("100", "AcDb...")


def auto(code, case, occ):
    k = kind(code)
    if k == 's':
        if code in STR:
            return STR[code][case]
        return POOL['s'][case][occ % 4]
    if code in NUM:
        return NUM[code][case]
    return POOL[k][case][(code + occ) % len(POOL[k][case])]


# ----------------------------------------------------------------------------------------------- templates
# A template is a list of records; a record is (type, [items]); an item is a code (auto value) or (code, "literal").
COMMON = [5, (100, "AcDbEntity"), 8, 370]


def rec(t, *items):
    return (t, list(COMMON) + list(items))


XYZ = lambda a: [a, a + 10, a + 20]
T = {}
T["LINE"] = [rec("LINE", (100, "AcDbLine"), 39, *XYZ(10), *XYZ(11), 210, 220, 230)]
T["ARC"] = [rec("ARC", (100, "AcDbCircle"), 39, *XYZ(10), 40, (100, "AcDbArc"), 50, 51, 210, 220, 230)]
T["CIRCLE"] = [rec("CIRCLE", (100, "AcDbCircle"), 39, *XYZ(10), 40, 210, 220, 230)]
T["ELLIPSE"] = [rec("ELLIPSE", (100, "AcDbEllipse"), *XYZ(10), *XYZ(11), 210, 220, 230, 40, (41, None), (42, None))]
T["POINT"] = [rec("POINT", (100, "AcDbPoint"), *XYZ(10), 39, 210, 220, 230, 50)]
T["RAY"] = [rec("RAY", (100, "AcDbRay"), *XYZ(10), *XYZ(11))]
T["XLINE"] = [rec("XLINE", (100, "AcDbXline"), *XYZ(10), *XYZ(11))]
T["SOLID"] = [rec("SOLID", (100, "AcDbTrace"), *XYZ(10), *XYZ(11), *XYZ(12), *XYZ(13), 39, 210, 220, 230)]
T["TRACE"] = [rec("TRACE", (100, "AcDbTrace"), *XYZ(10), *XYZ(11), *XYZ(12), *XYZ(13), 39, 210, 220, 230)]
T["3DFACE"] = [rec("3DFACE", (100, "AcDbFace"), *XYZ(10), *XYZ(11), *XYZ(12), *XYZ(13), 70)]
T["TEXT"] = [rec("TEXT", (100, "AcDbText"), 39, *XYZ(10), 40, 1, 50, 41, 51, 7, 71, 72, *XYZ(11), 210, 220, 230,
                 (100, "AcDbText"), 73)]
T["SHAPE"] = [rec("SHAPE", (100, "AcDbShape"), 39, *XYZ(10), 40, 2, 50, 41, 51, 210, 220, 230)]
T["INSERT"] = [rec("INSERT", (100, "AcDbBlockReference"), 66, 2, *XYZ(10), 41, (42, None), (43, None), 50, 70, 71, 44, 45,
                   210, 220, 230)]
T["ATTRIB"] = [rec("ATTRIB", (100, "AcDbText"), *XYZ(10), 40, 1, (100, "AcDbAttribute"), 2, 70, 73, 74)]
T["TOLERANCE"] = [rec("TOLERANCE", (100, "AcDbFcf"), 3, *XYZ(10), 1, 210, 220, 230, *XYZ(11))]
T["VERTEX"] = [rec("VERTEX", (100, "AcDbVertex"), (100, "AcDb2dVertex"), *XYZ(10), 40, 41, 42, 70, 50)]
T["SEQEND"] = [rec("SEQEND")]
T["MLINE"] = [rec("MLINE", (100, "AcDbMline"), 2, 340, 40, 70, 71, 72, 73, *XYZ(10), 210, 220, 230,
                  *XYZ(11), *XYZ(12), *XYZ(13), 74, 41, 75, 42)]
T["DIM_ALIGNED"] = [rec("DIMENSION", (100, "AcDbDimension"), 2, *XYZ(10), *XYZ(11), (70, None), 1, 3,
                        (100, "AcDbAlignedDimension"), *XYZ(13), *XYZ(14))]
T["DIM_LINEAR"] = [rec("DIMENSION", (100, "AcDbDimension"), 2, *XYZ(10), *XYZ(11), (70, None), 1, 3,
                       (100, "AcDbAlignedDimension"), *XYZ(13), *XYZ(14), 50, 52, (100, "AcDbRotatedDimension"))]
T["DIM_ORDINATE"] = [rec("DIMENSION", (100, "AcDbDimension"), 2, *XYZ(10), *XYZ(11), (70, None), 1, 3,
                         (100, "AcDbOrdinateDimension"), *XYZ(13), *XYZ(14))]
T["DIM_RADIAL"] = [rec("DIMENSION", (100, "AcDbDimension"), 2, *XYZ(10), *XYZ(11), (70, None), 1, 3,
                       (100, "AcDbRadialDimension"), *XYZ(15), 40)]
T["DIM_ANGULAR3"] = [rec("DIMENSION", (100, "AcDbDimension"), 2, *XYZ(10), *XYZ(11), (70, None), 1, 3,
                         (100, "AcDb3PointAngularDimension"), *XYZ(13), *XYZ(14), *XYZ(15), *XYZ(16))]
# repeated-group entities: the polyline family
T["LWPOLYLINE"] = "lw"
T["SPLINE"] = "spline"
T["POLYFACE"] = "polyface"
DIM_FLAGS = {"DIM_ALIGNED": ("1", "33"), "DIM_LINEAR": ("0", "32"), "DIM_ORDINATE": ("70", "102"), "DIM_RADIAL": ("4", "36"),
             "DIM_ANGULAR3": ("5", "37")}

# ----------------------------------------------------------------------------------------------- the rows
# row suffix -> (template key, display name, narrowed-statement noun phrase)
ROWS = [
    ("0145", "LINE"), ("0125", "ARC"), ("0129", "CIRCLE"), ("0137", "ELLIPSE"), ("0156", "POINT"), ("0158", "RAY"),
    ("0177", "XLINE"), ("0163", "SOLID"), ("0172", "TRACE"), ("0123", "3DFACE"), ("0170", "TEXT"), ("0162", "SHAPE"),
    ("0142", "INSERT"), ("0127", "ATTRIB"), ("0171", "TOLERANCE"), ("0174", "VERTEX"), ("0146", "LWPOLYLINE"),
    ("0164", "SPLINE"), ("0153", "MLINE"), ("0131", "DIM_ALIGNED"), ("0133", "DIM_LINEAR"), ("0134", "DIM_ORDINATE"),
    ("0135", "DIM_RADIAL"), ("0132", "DIM_ANGULAR3"), ("0157", "POLYFACE"),
]
NAMES = {"DIM_ALIGNED": "aligned DIMENSION", "DIM_LINEAR": "linear (rotated) DIMENSION", "DIM_ORDINATE": "ordinate DIMENSION",
         "DIM_RADIAL": "radial DIMENSION", "DIM_ANGULAR3": "three-point angular DIMENSION", "POLYFACE": "polyface-mesh POLYLINE",
         "SEQEND": "SEQEND (sequence terminator)", "VERTEX": "polyline VERTEX"}
PREFIX = "D8-AUTOCAD-DWGFID-"


def build_records(key, case):
    """-> list of records, each a list of (code, value-string)."""
    tmpl = T[key]
    out = []
    occ = {}
    hcount = [0]

    def handle():
        hcount[0] += 1
        return ("%X" % (0x1F + hcount[0])) if case == 0 else ("%X" % (0x7FF0 + hcount[0]))

    def val(code, lit):
        if lit is not None:
            return lit
        if code == 5:
            return handle()
        if key in DIM_FLAGS and code == 70:
            return DIM_FLAGS[key][case]
        o = occ.get(code, 0)
        occ[code] = o + 1
        return auto(code, case, o)

    if tmpl == "lw":
        n = 3 if case == 0 else 4
        r = [(0, "LWPOLYLINE"), (5, handle()), (100, "AcDbEntity"), (8, auto(8, case, 0)), (100, "AcDbPolyline"),
             (90, str(n)), (70, "1" if case == 0 else "129"), (43, "0.25" if case == 0 else "1e-07"), (38, "0" if case == 0 else "-12.5"),
             (39, "0" if case == 0 else "2.5")]
        for v in range(n):
            r += [(10, POOL['d'][case][(v * 2) % 12]), (20, POOL['d'][case][(v * 2 + 1) % 12]), (91, str(v)),
                  (40, POOL['d'][case][(v + 3) % 12]), (41, POOL['d'][case][(v + 5) % 12]),
                  (42, "0" if v % 2 == 0 else ("0.4142135623730951" if case == 0 else "-1"))]
        r += [(210, "0"), (220, "0"), (230, "1")]
        return [r]
    if tmpl == "spline":
        deg = 3
        ncp = 4 if case == 0 else 5
        nk = ncp + deg + 1
        r = [(0, "SPLINE"), (5, handle()), (100, "AcDbEntity"), (8, auto(8, case, 0)), (100, "AcDbSpline"),
             (210, "0"), (220, "0"), (230, "1"), (70, "8" if case == 0 else "1096"), (71, str(deg)), (72, str(nk)),
             (73, str(ncp)), (74, "0" if case == 0 else "2"), (42, "1e-07"), (43, "1e-07"), (44, "1e-10")]
        for v in range(nk):
            r.append((40, "0" if v <= deg else ("1" if v >= nk - deg - 1 else str(v - deg))))
        for v in range(ncp):
            r.append((41, "1" if case == 0 else POOL['d'][1][(v + 1) % 12]))
        for v in range(ncp):
            r += [(10, POOL['d'][case][v]), (20, POOL['d'][case][v + 1]), (30, POOL['d'][case][v + 2])]
        if case == 1:
            for v in range(2):
                r += [(11, POOL['d'][1][v]), (21, POOL['d'][1][v + 2]), (31, POOL['d'][1][v + 4])]
        return [r]
    if tmpl == "polyface":
        nv, nf = (4, 1) if case == 0 else (5, 2)
        recs = [[(0, "POLYLINE"), (5, handle()), (100, "AcDbEntity"), (8, auto(8, case, 0)), (100, "AcDbPolyFaceMesh"),
                 (66, "1"), (10, "0"), (20, "0"), (30, "0"), (70, "64"), (71, str(nv)), (72, str(nf))]]
        for v in range(nv):
            recs.append([(0, "VERTEX"), (5, handle()), (100, "AcDbEntity"), (8, auto(8, case, 0)), (100, "AcDbVertex"),
                         (100, "AcDbPolyFaceMeshVertex"), (10, POOL['d'][case][v]), (20, POOL['d'][case][v + 3]),
                         (30, POOL['d'][case][v + 6]), (70, "192")])
        for f in range(nf):
            recs.append([(0, "VERTEX"), (5, handle()), (100, "AcDbEntity"), (8, auto(8, case, 0)), (100, "AcDbVertex"),
                         (100, "AcDbFaceRecord"), (10, "0"), (20, "0"), (30, "0"), (70, "128"), (71, str(1 + f)),
                         (72, str(2 + f)), (73, str(3 + f)), (74, "-4" if case == 1 else "4")])
        recs.append([(0, "SEQEND"), (5, handle()), (100, "AcDbEntity"), (8, auto(8, case, 0))])
        return recs
    for (t, items) in tmpl:
        r = [(0, t)]
        for it in items:
            if isinstance(it, tuple):
                code, lit = it
                r.append((code, val(code, lit)))
            else:
                r.append((it, val(it, None)))
        out.append(r)
    return out


# ----------------------------------------------------------------------------------------------- encoders (the oracle)
def esc(text, version=VERSION, lower=False):
    """ASCII text of a string value for releases up to AC1018: \\U+XXXX per UTF-16 unit above 0x7F; a backslash
    before 'U+' is written \\U+005C."""
    out = []
    i = 0
    while i < len(text):
        ch = text[i]
        if ord(ch) > 0x7F:
            b = ch.encode("utf-16-le")
            for j in range(0, len(b), 2):
                out.append(("\\U+%04x" if lower else "\\U+%04X") % struct.unpack("<H", b[j:j + 2])[0])
        elif ch == "\\" and text[i + 1:i + 3] == "U+":
            out.append("\\U+005C")
        else:
            out.append(ch)
        i += 1
    return "".join(out)


def ascii_lines(groups):
    s = ""
    for code, v in groups:
        s += "%3d\r\n%s\r\n" % (code, esc(v) if kind(code) == 's' else v)
    return s


def ascii_alt(entity_groups):
    """The ENTITIES section alone (no HEADER: the version is then the reference's default, AC1009), in the other spellings the
    reference allows: LF or CR LF line ends, blanks or tabs before the code and round the numbers."""
    lead = [" ", "\t", "  ", "\t "]
    trail = [" ", "\t", " \t", "\t "]
    ends = ["\n", "\r\n", "\n", "\n"]
    s = ""
    groups = [(0, "SECTION"), (2, "ENTITIES")] + entity_groups + [(0, "ENDSEC"), (0, "EOF")]
    for i, (code, v) in enumerate(groups):
        k = kind(code)
        e = ends[i % 4]
        s += "%s%d%s%s%s%s" % (lead[i % 4] if i % 2 else "", code, e, esc(v, lower=True) if k == 's' else lead[(i + 1) % 4] + v + trail[(i + 2) % 4], "", e)
    return s


def truncations(entity_groups):
    """Cut points inside the first group of each value type (string, double, int16, int32) of the ENTITIES records: the
    code and one byte of the value are present, the rest is missing. A reader must refuse such a file."""
    pos = len(SENTINEL)
    out = []
    seen = set()
    n_head = 7
    for i, (code, v) in enumerate(file_groups(entity_groups)):
        k = kind(code)
        if i >= n_head and k not in seen and i < n_head + len(entity_groups):
            seen.add(k)
            out.append(pos + 3)
        pos += len(bin_groups([(code, v)]))
    return out


def bin_groups(groups):
    b = b""
    for code, v in groups:
        b += struct.pack("<H", code)
        k = kind(code)
        if k == 's':
            b += esc(v).encode("ascii") + b"\x00"
        elif k == 'd':
            b += struct.pack("<d", float(v))
        elif k == 'h':
            b += struct.pack("<h", int(v))
        elif k == 'i':
            b += struct.pack("<i", int(v))
        else:
            raise ValueError("kind %s not used in this family" % k)
    return b


def file_groups(entity_groups):
    head = [(0, "SECTION"), (2, "HEADER"), (9, "$ACADVER"), (1, VERSION), (0, "ENDSEC"), (0, "SECTION"), (2, "ENTITIES")]
    tail = [(0, "ENDSEC"), (0, "EOF")]
    return head + entity_groups + tail


def sanity(entity_groups, ascii_text, binary):
    """self-check of the generator: re-parse its own bytes (independent of the kernel)."""
    lines = ascii_text.split("\r\n")
    assert lines[-1] == "" and len(lines[:-1]) == 2 * len(file_groups(entity_groups))
    pos = len(SENTINEL)
    n = 0
    fg = file_groups(entity_groups)
    while pos < len(binary):
        code = struct.unpack_from("<H", binary, pos)[0]
        pos += 2
        k = kind(code)
        assert code == fg[n][0]
        if k == 's':
            e = binary.index(b"\x00", pos)
            pos = e + 1
        else:
            pos += {'d': 8, 'h': 2, 'i': 4}[k]
        n += 1
    assert n == len(fg)


# ----------------------------------------------------------------------------------------------- output
def cstr(s):
    out = []
    for ch in s:
        if ch == "\\":
            out.append("\\\\")
        elif ch == '"':
            out.append('\\"')
        elif ch == "\r":
            out.append("\\r")
        elif ch == "\n":
            out.append("\\n")
        elif ord(ch) > 0x7E or ord(ch) < 0x20:
            for by in ch.encode("utf-8"):
                out.append("\\%03o" % by)
        else:
            out.append(ch)
    return '"' + "".join(out) + '"'


# out-of-type texts per value type: just outside each range end, a non-integer in an integer group, empty and garbage numbers
BAD = {'d': ["abc", "", "1.5z", "inf"],
       'h': ["32768", "-32769", "1.5", "", "abc"],
       'i': ["2147483648", "-2147483649", "1.5", "", "3000000000"]}


def refusals(groups):
    """out-of-type values, put on the first group of each value type (the reference's value types)."""
    out = []
    seen = set()
    for idx, (code, v) in enumerate(groups):
        k = kind(code)
        if k in BAD and k not in seen and code not in (0, 5):
            seen.add(k)
            for bad in BAD[k]:
                out.append((idx, bad))
    return out


def codes_text(key, case_groups):
    cs = []
    for g in case_groups:
        c = g[0]
        if c not in cs and c not in (0, 5, 100, 8):
            cs.append(c)
    cs.sort()
    return ", ".join(str(c) for c in cs)


def statement(key, name, codes):
    return ("Writing a DXF drawing whose ENTITIES section holds %s records (group codes %s, after the entity, handle, subclass "
            "and layer groups) in the ASCII and the binary encoding gives the exact layout of the public DXF file reference, "
            "reading either file back gives the same groups with the same values, and a value outside the type of its group "
            "code is refused with no file made." % (name, codes))


def main():
    check = "--check" in sys.argv
    rows_out = []
    h = ["// GENERATED by tools/xo/family_harness/gen_dxf_entities.py - do not edit; regenerate with the script.",
         "// Expected files of the DXF entity-record family, computed from the public DXF file reference (see the script header).",
         "#pragma once", "", '#include "../fam_dxf_types.h"', "", "namespace famdxf {", ""]
    cpp = ["// GENERATED by tools/xo/family_harness/gen_dxf_entities.py - do not edit; regenerate with the script.",
           "// One registered test per Register row; each runs only its own row's cases from data/fam_dxf_entities_data.h",
           "// through the shared checks of fam_dxf_support.h.", '#include "data/fam_dxf_entities_data.h"',
           '#include "fam_dxf_support.h"', '#include "test_registry.h"', ""]
    for suffix, key in ROWS:
        rid = PREFIX + suffix
        name = NAMES.get(key, key + (" entities" if False else ""))
        cases = []
        for case in (0, 1):
            recs = build_records(key, case)
            eg = [g for r in recs for g in r]
            a = ascii_lines(file_groups(eg))
            b = SENTINEL + bin_groups(file_groups(eg))
            sanity(eg, a, b)
            cases.append((eg, a, b))
        # data
        h.append("// ---- %s (%s)" % (rid, key))
        for ci, (eg, a, b) in enumerate(cases):
            sym = "%s_%d" % (suffix, ci)
            h.append("static const Grp kG_%s[] = {%s};" % (sym, ", ".join("{%d, %s}" % (c, cstr(v)) for c, v in eg)))
            h.append("static const char kA_%s[] = %s;" % (sym, cstr(a)))
            h.append("static const char kL_%s[] = %s;" % (sym, cstr(ascii_alt(eg))))
            h.append("static const unsigned char kB_%s[] = {%s};" % (sym, ",".join(str(x) for x in b)))
            rf = refusals(eg)
            h.append("static const unsigned long kT_%s[] = {%s};" % (sym, ",".join(str(x) for x in truncations(eg))))
            h.append("static const Refusal kR_%s[] = {%s};" % (sym, ", ".join("{%d, %s}" % (i, cstr(v)) for i, v in rf)))
        h.append("static const Case kC_%s[] = {" % suffix)
        for ci, (eg, a, b) in enumerate(cases):
            sym = "%s_%d" % (suffix, ci)
            lab = ["typical", "edge"][ci]
            h.append('    {"%s", kG_%s, %d, kA_%s, sizeof(kA_%s) - 1, kL_%s, sizeof(kL_%s) - 1, kB_%s, sizeof(kB_%s), kT_%s, %d, kR_%s, %d, 0.0},'
                     % (lab, sym, len(eg), sym, sym, sym, sym, sym, sym, sym, len(truncations(eg)), sym, len(refusals(eg))))
        h.append("};")
        h.append('static const Row kRow_%s = {"%s", "%s", kC_%s, 2};' % (suffix, rid, key, suffix))
        h.append("")
        # tests
        tn = "FamDxfEntityRow" + suffix
        cpp += ["D8_EXTRA_TEST(%s) {" % tn,
                "  const famdxf::Row& row = famdxf::kRow_%s;" % suffix,
                "  // clause: %s c1" % rid, "  famdxf::CheckAsciiLayout(row);",
                "  // clause: %s c2" % rid, "  famdxf::CheckBinaryLayout(row);",
                "  // clause: %s c3" % rid, "  famdxf::CheckReadBack(row, false);",
                "  // clause: %s c4" % rid, "  famdxf::CheckReadBack(row, true);",
                "  // clause: %s c5" % rid, "  famdxf::CheckRefusals(row);", "}", ""]
        codes = codes_text(key, cases[0][0] + cases[1][0])
        nm = {"LWPOLYLINE": "LWPOLYLINE", "SPLINE": "SPLINE", "ARC": "ARC"}.get(key, name)
        rows_out.append({
            "id": rid, "test": "extra::" + tn, "entity": key,
            "statement": statement(key, nm, codes),
            "corpus": "DXF %s records in two cases (typical values, and edge values: negatives, 1e-07 and 1e+10, 17-digit doubles, 16-bit and 32-bit extremes, non-ASCII text) "
                      "written for AC1015 in ASCII and binary, compared with files built from the DXF reference tables, read back, plus one out-of-type value per type refused"
                      % nm,
            "tolerance": {"class": "EXACT", "threshold": "ASCII and binary file bytes equal the reference layout; doubles read back bit-equal after parsing (tolerance 0)"},
            "notes": "P0-6 pilot 2026-12-22: table-driven family test (tests/extra/fam_dxf_entities_tests.cpp, data from tools/xo/family_harness/gen_dxf_entities.py); "
                     "statement narrowed to the group stream of the %s record through dxf_doc Write and Read, not to entity geometry. "
                     "The 'Acceptance sketch' text earlier in these notes is superseded by the narrowed statement. "
                     "Scope: the 25 rows of this pilot are checked through one entity-agnostic group codec (dxf_doc Write and Read) and differ only in the listed group codes." % nm,
            "clauses": [
                {"id": "c1", "text": "the ASCII file of the record equals the layout of the DXF reference (3-column codes, CR LF, escaped non-ASCII text)"},
                {"id": "c2", "text": "the binary file of the record equals the layout of the DXF reference (2-byte codes, little-endian numbers)"},
                {"id": "c3", "text": "reading the ASCII file gives the same groups with the same values"},
                {"id": "c4", "text": "reading the binary file gives the same groups, numbers bit-equal, and a file cut inside a value is refused"},
                {"id": "c5", "text": "a value outside the type of its group code is refused and no file is made"}],
        })
    h += ["}  // namespace famdxf", ""]
    outputs = {DATA_H: "\n".join(h), TESTS_CPP: "\n".join(cpp) + "\n",
               ROWS_JSON: json.dumps(rows_out, indent=1, sort_keys=True) + "\n"}
    # the data header needs the row/case structs before the data: they live in fam_dxf_support.h's data types header
    for path, text in outputs.items():
        if check:
            with open(path, encoding="utf-8") as f:
                if f.read() != text:
                    print("DIFFERS: " + path)
                    sys.exit(1)
        else:
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, "w", encoding="utf-8", newline="\n") as f:
                f.write(text)
    print("%s: %d rows, %d cases" % ("checked" if check else "wrote", len(rows_out), 2 * len(rows_out)))


if __name__ == "__main__":
    main()
