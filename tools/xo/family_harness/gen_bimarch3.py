#!/usr/bin/env python3
"""Oracle generator of the bimarch3 DXF-structure family (python 3.9, standard library only, no call into the repository).

Writes dino8-kernel/tests/extra/data/fam_bimarch3_data.h (tables), dino8-kernel/tests/extra/fam_bimarch3_tests.cpp (one registered test per Register row,
clause tags above each check) and tools/xo/family_harness/bimarch3_counts.json. The expected files come from the DXF file layout (code and value lines, the
binary form, the section and table structure) and from the SI definitions of the length units, never from the C++ code under test.
`--check` fails when a committed output differs from a fresh run."""
import decimal
import json
import math
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import bimarch3_rows  # noqa: E402

ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
DATA_H = os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_bimarch3_data.h")
TESTS_CPP = os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_bimarch3_tests.cpp")
COUNTS = os.path.join(HERE, "bimarch3_counts.json")
SENTINEL = b"AutoCAD Binary DXF\r\n\x1a\x00"

RANGES = [(0, 9, 's'), (10, 59, 'd'), (60, 79, 'h'), (90, 99, 'i'), (100, 102, 's'), (105, 105, 's'), (110, 149, 'd'),
          (160, 169, 'l'), (170, 179, 'h'), (210, 239, 'd'), (270, 289, 'h'), (290, 299, 'b'), (300, 309, 's'),
          (310, 319, 'c'), (320, 369, 's'), (370, 389, 'h'), (390, 399, 's'), (400, 409, 'h'), (410, 419, 's'),
          (420, 429, 'i'), (430, 439, 's'), (440, 459, 'i'), (460, 469, 'd'), (470, 481, 's'), (999, 999, 's'),
          (1000, 1009, 's'), (1010, 1059, 'd'), (1060, 1070, 'h'), (1071, 1071, 'i')]


def kind(code):
    for lo, hi, k in RANGES:
        if lo <= code <= hi:
            return k
    raise ValueError(code)


VERSIONS = ["AC1009", "AC1012", "AC1014", "AC1015", "AC1018", "AC1021", "AC1024", "AC1027", "AC1032"]


def fmt(x):
    s = repr(float(x))
    return s[:-2] if s.endswith(".0") else s


# ------------------------------------------------------------------------------------------------ encoders (the oracle)
def text_bytes(v, version):
    """How a text value is written: from release 2007 (AC1021) as UTF-8, a backslash that would read back as the start of a \\U+XXXX escape written as the escape \\U+005C; before that
    every character above 127 as \\U+XXXX (four capital hex digits, characters above U+FFFF as the two UTF-16 units) and the same for such a backslash. Well-formed text only."""
    if version >= "AC1021":
        return v.replace("\\U+", "\\U+005CU+").encode("utf-8")
    out = []
    i = 0
    while i < len(v):
        ch = v[i]
        if ch == "\\" and v[i + 1:i + 3] == "U+":
            out.append("\\U+005C")
        elif ord(ch) < 0x80:
            out.append(ch)
        elif ord(ch) < 0x10000:
            out.append("\\U+%04X" % ord(ch))
        else:
            u = ord(ch) - 0x10000
            out.append("\\U+%04X\\U+%04X" % (0xD800 + (u >> 10), 0xDC00 + (u & 0x3FF)))
        i += 1
    return "".join(out).encode("ascii")


def ascii_groups(groups, version):
    return b"".join(b"%3d\r\n" % c + text_bytes(v, version) + b"\r\n" for c, v in groups)


def bin_groups(groups, version):
    b = b""
    for code, v in groups:
        if version == "AC1009":
            b += bytes([code]) if code < 255 else bytes([255]) + struct.pack("<H", code)
        else:
            b += struct.pack("<H", code)
        k = kind(code)
        if k == 's':
            b += text_bytes(v, version) + b"\x00"
        elif k == 'd':
            b += struct.pack("<d", float(v))
        elif k == 'h':
            b += struct.pack("<h", int(v))
        elif k == 'i':
            b += struct.pack("<i", int(v))
        elif k == 'l':
            b += struct.pack("<q", int(v))
        elif k == 'b':
            b += bytes([int(v)])
        elif k == 'c':
            raw = bytes.fromhex(v)
            b += bytes([len(raw)]) + raw
    return b


def header_groups(version, extra=()):
    return [(0, "SECTION"), (2, "HEADER"), (9, "$ACADVER"), (1, version)] + list(extra) + [(0, "ENDSEC")]


def file_groups(version, sections, header_extra=()):
    """sections: list of (name, groups) as supplied (already filtered by release availability)."""
    g = header_groups(version, header_extra)
    for name, groups in sections:
        g += [(0, "SECTION"), (2, name)] + list(groups) + [(0, "ENDSEC")]
    return g + [(0, "EOF")]


def both(version, sections, header_extra=()):
    g = file_groups(version, sections, header_extra)
    return ascii_groups(g, version), SENTINEL + bin_groups(g, version)


def avail(section, version):
    if version not in VERSIONS:
        return False
    i = VERSIONS.index(version)
    if section in ("CLASSES", "OBJECTS"):
        return i >= VERSIONS.index("AC1012")
    if section == "THUMBNAILIMAGE":
        return i >= VERSIONS.index("AC1015")
    if section == "ACDSDATA":
        return i >= VERSIONS.index("AC1027")
    return True


# ------------------------------------------------------------------------------------------------ C++ literal helpers
def cs(s):
    out = []
    for ch in s:
        if ch == "\\":
            out.append("\\\\")
        elif ch == '"':
            out.append('\\"')
        elif ch == "\n":
            out.append("\\n")
        elif ch == "\r":
            out.append("\\r")
        elif ch == "\t":
            out.append("\\t")
        elif ord(ch) >= 0x80:
            out.extend("\\%03o" % b for b in ch.encode("utf-8"))
        else:
            assert 0x20 <= ord(ch) < 0x7F, repr(s)
            out.append(ch)
    return '"' + "".join(out) + '"'


class Out:
    def __init__(self):
        self.lines = []
        self.n = 0

    def uid(self, prefix):
        self.n += 1
        return "%s%d" % (prefix, self.n)

    def glist(self, groups):
        """emits an array of Grp and returns the GList initialiser text"""
        if not groups:
            return "{nullptr, 0}"
        name = self.uid("g")
        self.lines.append("static const Grp %s[] = {%s};" % (name, ", ".join("{%d, %s}" % (c, cs(v)) for c, v in groups)))
        return "{%s, %d}" % (name, len(groups))

    def bytes(self, b):
        name = self.uid("b")
        self.lines.append("static const unsigned char %s[] = {%s};" % (name, ",".join(str(x) for x in b)))
        return "{%s, %d}" % (name, len(b))

    def arr(self, ctype, items, prefix="a"):
        if not items:
            return "nullptr", 0
        name = self.uid(prefix)
        self.lines.append("static const %s %s[] = {%s};" % (ctype, name, ",\n    ".join(items)))
        return name, len(items)

    def probes(self, probes):
        return self.arr("Probe", ["{%d, %s, %d, %d}" % (i, cs(v), a, b) for i, v, a, b in probes], "p")


# ------------------------------------------------------------------------------------------------ probes
BAD = {'d': ["abc", "", "1.5z", "inf", " "], 'h': ["32768", "-32769", "1.5", "", "abc", " "], 'i': ["2147483648", "-2147483649", "1.5", "", "3000000000", " "],
       'b': ["2", "-1", "", "true", " "], 'c': ["ABC", "GG", " 00"], 'l': ["9223372036854775808", "-9223372036854775809", "1.5", ""]}
GOOD = {'d': ["1e3", "-0.25"], 'h': ["32767", "-32768"], 'i': ["2147483647", "-2147483648"], 'b': ["0", "1"], 'c': ["00FF", "aB"], 'l': ["9223372036854775807", "-9223372036854775808"]}
PADS = [" ", "\t", "\r", "\n", " \t\r\n"]


def make_probes(groups, allowed, sidx=None):
    """one group of each value type among the allowed indexes gets out-of-type texts (refused), boundary texts (accepted) and its own value
    padded with blanks (accepted and written trimmed: the file equals the unpadded one); a string group gets a CR or LF (refused in ASCII, kept in binary)"""
    out = []
    seen = set()
    for idx in allowed:
        k = kind(groups[idx][0])
        if k in BAD and k not in seen:
            seen.add(k)
            out += [(idx, v, 0, 0) for v in BAD[k]] + [(idx, v, 1, 1) for v in GOOD[k]]
            if k in ('d', 'h', 'i', 'b'):
                orig = groups[idx][1]
                out += [(idx, p + orig + p, 2, 2) for p in PADS] + [(idx, p + orig, 2, 2) for p in (" ", "\t")] + [(idx, orig + p, 2, 2) for p in (" ", "\r\n")]
    if sidx is not None:
        out += [(sidx, "a\nb", 0, 1), (sidx, "a\rb", 0, 1)]
    return out


# ------------------------------------------------------------------------------------------------ tables
MARK = {"APPID": "AcDbRegAppTableRecord", "DIMSTYLE": "AcDbDimStyleTableRecord", "LAYER": "AcDbLayerTableRecord", "LTYPE": "AcDbLinetypeTableRecord",
        "STYLE": "AcDbTextStyleTableRecord", "UCS": "AcDbUCSTableRecord", "VIEW": "AcDbViewTableRecord", "VPORT": "AcDbViewportTableRecord",
        "BLOCK_RECORD": "AcDbBlockTableRecord"}


class Hand:
    def __init__(self, start=0x10):
        self.v = start

    def __call__(self):
        self.v += 1
        return "%X" % self.v


def table(name, entries_fields, version, h, extra_header=None, with_ext=False, reactor=False):
    r13 = version != "AC1009"
    th = h()
    if extra_header is not None:
        header = extra_header
    elif r13:
        header = [(5, th), (330, "0"), (100, "AcDbSymbolTable")]
    else:
        header = []
    entries = []
    for fields in entries_fields:
        if r13:
            code = 105 if name == "DIMSTYLE" else 5
            e = [(0, name), (code, h())]
            if with_ext:
                e += [(102, "{ACAD_XDICTIONARY"), (360, h()), (102, "}")]
            if reactor:
                e += [(102, "{ACAD_REACTORS"), (330, th), (102, "}")]
            e += [(330, th), (100, "AcDbSymbolTableRecord"), (100, MARK[name])] + fields
        else:
            e = [(0, name)] + fields
        entries.append(e)
    return {"name": name, "header": header, "entries": entries}


def section_of(tables):
    out = []
    idx = []  # indexes of entry groups (probe candidates)
    sidx = []
    for t in tables:
        out += [(0, "TABLE"), (2, t["name"])] + t["header"] + [(70, str(len(t["entries"])))]
        for e in t["entries"]:
            for g in e:
                if kind(g[0]) != 's':
                    idx.append(len(out))
                elif g[0] == 2:
                    sidx.append(len(out))
                out.append(g)
        out.append((0, "ENDTAB"))
    return out, idx, sidx


def tab_case(o, label, version, tables, probes=True):
    section, idx, sidx = section_of(tables)
    asc, bn = both(version, [("TABLES", section)])
    pr = make_probes(section, idx, sidx[0] if sidx else None) if probes else []
    ins = []
    for t in tables:
        ents = [o.glist(e) for e in t["entries"]]
        ea, en = o.arr("GList", ents, "e")
        ins.append("{%s, %s, %s, %d}" % (cs(t["name"]), o.glist(t["header"]), ea, en))
    ta, tn = o.arr("TabIn", ins, "t")
    pa, pn = o.probes(pr)
    return "{%s, %s, %s, %d, %s, %s, %s, %s, %d}" % (cs(label), cs(version), ta, tn, o.glist(section), o.bytes(asc), o.bytes(bn), pa, pn)


def tabin_text(o, t):
    ents = [o.glist(e) for e in t["entries"]]
    ea, en = o.arr("GList", ents, "e")
    return "{%s, %s, %s, %d}" % (cs(t["name"]), o.glist(t["header"]), ea, en)


def gen_tab_rows(o):
    rows = {}
    # ---- scaffold 0110
    h = Hand()
    lt = [[(2, "ByBlock"), (70, "0"), (3, ""), (72, "65"), (73, "0"), (40, "0")],
          [(2, "Continuous"), (70, "0"), (3, "Solid line"), (72, "65"), (73, "0"), (40, "0")],
          [(2, "DASHED"), (70, "0"), (3, " Dashed __ __ "), (72, "65"), (73, "2"), (40, "0.75"), (49, "0.5"), (74, "0"), (49, "-0.25"), (74, "0")]]
    ly = [[(2, "0"), (70, "0"), (62, "7"), (6, "Continuous")], [(2, "WALLS"), (70, "0"), (62, "1"), (6, "DASHED")]]
    cases = [tab_case(o, "LTYPE before LAYER with entries, release 2000", "AC1015", [table("LTYPE", lt, "AC1015", h), table("LAYER", ly, "AC1015", h)])]
    h = Hand(0x40)
    cases.append(tab_case(o, "an empty table and a one-entry table", "AC1015", [table("VPORT", [], "AC1015", h), table("APPID", [[(2, "ACAD"), (70, "0")]], "AC1015", h)]))
    h = Hand(0x60)
    names = ["VPORT", "LTYPE", "LAYER", "STYLE", "VIEW", "UCS", "APPID", "DIMSTYLE", "BLOCK_RECORD"]
    cases.append(tab_case(o, "all nine table names, minimal records", "AC1015", [table(n, [[(2, "X" + n[:2]), (70, "0")]], "AC1015", h, extra_header=[]) for n in names]))
    h = Hand()
    cases.append(tab_case(o, "release 12 file without handles", "AC1009", [table("LAYER", [[(2, "0"), (70, "0"), (62, "7"), (6, "CONTINUOUS")], [(2, "A" * 3), (70, "1"), (62, "-3"), (6, "CONTINUOUS")]], "AC1009", h),
                                                                  table("STYLE", [[(2, "STANDARD"), (70, "0"), (40, "0"), (41, "1"), (1000, "xdata text")]], "AC1009", h)]))
    bad_parse = [("no ENDTAB", [(0, "TABLE"), (2, "LAYER"), (70, "0")]),
                 ("entry of another type", [(0, "TABLE"), (2, "LAYER"), (70, "1"), (0, "STYLE"), (2, "S"), (0, "ENDTAB")]),
                 ("unknown table name", [(0, "TABLE"), (2, "LAYERS"), (70, "0"), (0, "ENDTAB")]),
                 ("table without a name", [(0, "TABLE"), (70, "0"), (0, "ENDTAB")]),
                 ("groups before the first table", [(2, "LAYER"), (0, "TABLE"), (2, "LAYER"), (70, "0"), (0, "ENDTAB")]),
                 ("a record that is not TABLE at the top", [(0, "LAYER"), (2, "A")]),
                 ("a record that is not TABLE whose second group is the text TABLE", [(0, "LAYER"), (2, "TABLE"), (70, "0")]),
                 ("a TABLE record with nothing else", [(0, "TABLE"), (0, "ENDTAB")]),
                 ("a table whose name group has another code", [(0, "TABLE"), (70, "LAYER"), (70, "0"), (0, "ENDTAB")]),
                 ("a table with two 70 groups", [(0, "TABLE"), (2, "LAYER"), (70, "0"), (70, "0"), (0, "ENDTAB")])]
    bad_build = [("unknown table name", {"name": "LAYERS", "header": [], "entries": []}),
                 ("entry of another type", {"name": "STYLE", "header": [], "entries": [[(0, "LAYER"), (2, "S")]]}),
                 ("empty entry", {"name": "LAYER", "header": [], "entries": [[]]}),
                 ("entry not starting with group 0", {"name": "LAYER", "header": [], "entries": [[(2, "A"), (0, "LAYER")]]}),
                 ("a 70 group in the header", {"name": "LAYER", "header": [(70, "3")], "entries": []})]
    rows["scaffold"] = (cases, bad_parse, bad_build)
    # ---- header codes 0111
    h = Hand()
    t1 = table("LAYER", [[(2, "0"), (70, "0")]], "AC1015", h)
    t2 = table("STYLE", [[(2, "STANDARD"), (70, "0")]], "AC1015", h, extra_header=[(5, h()), (102, "{ACAD_XDICTIONARY"), (360, h()), (102, "}"), (330, "0"), (100, "AcDbSymbolTable")])
    t3 = table("DIMSTYLE", [[(2, "STANDARD"), (70, "0")]], "AC1015", h, extra_header=[(105, h()), (330, "0"), (100, "AcDbSymbolTable")])
    t4 = table("APPID", [[(2, "ACAD"), (70, "0")]], "AC1009", h)
    cases = [tab_case(o, "LAYER table with handle, owner and marker", "AC1015", [t1], probes=False),
             tab_case(o, "STYLE table with an extension dictionary", "AC1015", [t2], probes=False),
             tab_case(o, "DIMSTYLE table with its handle in group 105", "AC1015", [t3], probes=False),
             tab_case(o, "release 12 table without header groups", "AC1009", [t4], probes=False)]
    rows["header"] = (cases, [], [])
    # ---- entry codes 0112
    h = Hand()
    cases = [tab_case(o, "LAYER entries with extension dictionary and reactors", "AC1015", [table("LAYER", [[(2, "A"), (70, "0"), (62, "7"), (6, "Continuous")], [(2, "B"), (70, "1"), (62, "3"), (6, "Continuous")]], "AC1015", h, with_ext=True, reactor=True)], probes=False),
             tab_case(o, "STYLE entry with reactors only", "AC1015", [table("STYLE", [[(2, "STANDARD"), (70, "0")]], "AC1015", h, reactor=True)], probes=False),
             tab_case(o, "DIMSTYLE entries with handle in group 105", "AC1015", [table("DIMSTYLE", [[(2, "STANDARD"), (70, "0")], [(2, "ISO-25"), (70, "0")]], "AC1015", h, with_ext=True)], probes=False)]
    rows["entrycodes"] = (cases, [], [("an entry of another type", {"name": "LAYER", "header": [], "entries": [[(0, "STYLE"), (5, "AA")]]})])
    # ---- appid
    h = Hand()
    ap = [[(2, "ACAD"), (70, "0")], [(2, "MY_APP"), (70, "0")], [(2, "XREF|APP"), (70, "16")], [(2, "XREF2|APP"), (70, "48")]]
    cases = [tab_case(o, "four applications, flags 0, 16 and 48", "AC1015", [table("APPID", ap, "AC1015", h)]),
             tab_case(o, "an empty table", "AC1015", [table("APPID", [], "AC1015", h)]),
             tab_case(o, "release 12", "AC1009", [table("APPID", ap[:3], "AC1009", h)])]
    rows["appid"] = (cases, [], [])
    # ---- dimstyle
    h = Hand()
    dim_in = [(2, "STANDARD"), (70, "0"), (3, ""), (4, ""), (40, "1"), (41, "0.18"), (42, "0.0625"), (43, "0.38"), (44, "0.18"), (45, "0"), (46, "0"), (47, "0"), (48, "0"),
              (140, "0.18"), (141, "0.09"), (142, "0"), (143, "25.4"), (144, "1"), (145, "0"), (71, "0"), (72, "0"), (73, "1"), (74, "1"), (75, "0"), (76, "0"), (77, "0"), (78, "0"),
              (170, "0"), (171, "2"), (172, "0"), (173, "0"), (174, "0"), (175, "0"), (176, "0"), (177, "0"), (178, "0"), (340, "11")]
    dim_m = [(2, "ISO-25"), (70, "0"), (3, "<>"), (4, "<>"), (40, "1"), (41, "2.5"), (42, "0.625"), (43, "3.75"), (44, "1.25"), (45, "0.01"), (46, "0"), (47, "0.1"), (48, "-0.1"),
             (140, "2.5"), (141, "2.5"), (142, "0"), (143, "0.03937"), (144, "0.5"), (145, "1"), (71, "1"), (72, "1"), (73, "0"), (74, "0"), (75, "1"), (76, "1"), (77, "1"), (78, "8"),
             (170, "1"), (171, "3"), (172, "1"), (173, "1"), (174, "1"), (175, "1"), (176, "256"), (177, "-5"), (178, "32767"), (340, "12")]
    dim_12 = [g for g in dim_in if g[0] != 340]
    cases = [tab_case(o, "inch style", "AC1015", [table("DIMSTYLE", [dim_in], "AC1015", h)]),
             tab_case(o, "metric style with other values", "AC1015", [table("DIMSTYLE", [dim_m], "AC1015", h)]),
             tab_case(o, "release 12 style", "AC1009", [table("DIMSTYLE", [dim_12], "AC1009", h)])]
    rows["dimstyle"] = (cases, [], [])
    # ---- layer
    h = Hand()
    l_r13 = [[(2, "0"), (70, "0"), (62, "7"), (6, "Continuous"), (290, "1"), (370, "-3"), (390, "F")],
             [(2, "OFF_LAYER"), (70, "0"), (62, "-3"), (6, "DASHED"), (290, "1"), (370, "25"), (390, "F")],
             [(2, "FROZEN"), (70, "1"), (62, "5"), (6, "Continuous"), (290, "0"), (370, "-1"), (390, "F")],
             [(2, "LOCKED"), (70, "4"), (62, "250"), (6, "Continuous"), (290, "1"), (370, "211"), (390, "F")]]
    l_r12 = [[(2, "0"), (70, "0"), (62, "7"), (6, "CONTINUOUS")], [(2, "OFF"), (70, "5"), (62, "-1"), (6, "HIDDEN")]]
    cases = [tab_case(o, "layers on, off, frozen and locked with the release 2000 groups", "AC1015", [table("LAYER", l_r13, "AC1015", h)]),
             tab_case(o, "release 2000 without the plot groups", "AC1015", [table("LAYER", [[(2, "A"), (70, "0"), (62, "7"), (6, "Continuous")]], "AC1015", h)]),
             tab_case(o, "release 12", "AC1009", [table("LAYER", l_r12, "AC1009", h)])]
    rows["layer"] = (cases, [], [])
    # ---- text style
    h = Hand()
    st = [[(2, "STANDARD"), (70, "0"), (40, "0"), (41, "1"), (50, "0"), (71, "0"), (42, "2.5"), (3, "txt"), (4, "")],
          [(2, "ROMANC"), (70, "0"), (40, "0"), (41, "0.8"), (50, "15"), (71, "0"), (42, "0.2"), (3, "romanc.shx"), (4, "")],
          [(2, "VERT"), (70, "5"), (40, "3.5"), (41, "1"), (50, "0"), (71, "6"), (42, "3.5"), (3, "vert.shx"), (4, "big.shx")]]
    cases = [tab_case(o, "standard, condensed oblique and vertical styles", "AC1015", [table("STYLE", st, "AC1015", h)]),
             tab_case(o, "release 12", "AC1009", [table("STYLE", st[:2], "AC1009", h)])]
    rows["textstyle"] = (cases, [], [])
    # ---- ucs
    h = Hand()
    uc = [[(2, "PLAN"), (70, "0"), (10, "0"), (20, "0"), (30, "0"), (11, "1"), (21, "0"), (31, "0"), (12, "0"), (22, "1"), (32, "0"), (79, "0"), (146, "0")],
          [(2, "ROT30"), (70, "0"), (10, "5"), (20, "-2.5"), (30, "0"), (11, "0.8660254037844386"), (21, "0.5"), (31, "0"), (12, "-0.5"), (22, "0.8660254037844386"), (32, "0"), (79, "0"), (146, "0")],
          [(2, "RAISED"), (70, "0"), (10, "0"), (20, "0"), (30, "3"), (11, "1"), (21, "0"), (31, "0"), (12, "0"), (22, "1"), (32, "0"), (79, "1"), (146, "3.25")]]
    cases = [tab_case(o, "plan, rotated and raised UCS", "AC1015", [table("UCS", uc, "AC1015", h)]),
             tab_case(o, "release 12", "AC1009", [table("UCS", [[g for g in uc[1] if g[0] != 146]], "AC1009", h)])]
    rows["ucs"] = (cases, [], [])
    # ---- view
    h = Hand()
    vw = [[(2, "PLAN"), (70, "0"), (40, "20"), (10, "5"), (20, "6"), (41, "30"), (11, "0"), (21, "0"), (31, "1"), (12, "0"), (22, "0"), (32, "0"), (42, "50"), (43, "0"), (44, "0"), (50, "0"), (71, "0"), (281, "0")],
          [(2, "PERSP"), (70, "0"), (40, "12.5"), (10, "1.5"), (20, "-2"), (41, "18"), (11, "0.5"), (21, "-0.5"), (31, "0.7071067811865476"), (12, "10"), (22, "10"), (32, "0"), (42, "35"), (43, "2"), (44, "100"), (50, "12.5"), (71, "1"), (281, "3")],
          [(2, "PAPER"), (70, "1"), (40, "297"), (10, "148.5"), (20, "105"), (41, "420"), (11, "0"), (21, "0"), (31, "1"), (12, "0"), (22, "0"), (32, "0"), (42, "50"), (43, "0"), (44, "0"), (50, "0"), (71, "0"), (281, "0")]]
    cases = [tab_case(o, "plan, perspective and paper-space views", "AC1015", [table("VIEW", vw, "AC1015", h)]),
             tab_case(o, "release 12", "AC1009", [table("VIEW", [[g for g in vw[1] if g[0] != 281]], "AC1009", h)])]
    rows["view"] = (cases, [], [])
    return rows


# ------------------------------------------------------------------------------------------------ blocks
def blk(name, layer="0", flags=0, base=(0, 0, 0), xref="", handle="", owner="", end="", ents=()):
    return {"name": name, "layer": layer, "flags": flags, "base": base, "xref": xref, "handle": handle, "owner": owner, "end": end, "ents": list(ents)}


def blk_groups(b, version):
    r13 = version != "AC1009"
    g = [(0, "BLOCK")]
    if r13:
        g += [(5, b["handle"]), (330, b["owner"]), (100, "AcDbEntity")]
    g += [(8, b["layer"])]
    if r13:
        g += [(100, "AcDbBlockBegin")]
    g += [(2, b["name"]), (70, str(b["flags"])), (10, fmt(b["base"][0])), (20, fmt(b["base"][1])), (30, fmt(b["base"][2])), (3, b["name"])]
    if b["xref"]:
        g += [(1, b["xref"])]
    for e in b["ents"]:
        g += e
    g += [(0, "ENDBLK")]
    if r13:
        g += [(5, b["end"]), (330, b["owner"]), (100, "AcDbEntity")]
    g += [(8, b["layer"])]
    if r13:
        g += [(100, "AcDbBlockEnd")]
    return g


def blk_text(o, b):
    ents = [o.glist(e) for e in b["ents"]]
    ea, en = o.arr("GList", ents, "e")
    return "{%s, %s, %d, %s, %s, %s, %s, %s, %s, %s, %s, %d}" % (cs(b["name"]), cs(b["layer"]), b["flags"], fmt(b["base"][0]), fmt(b["base"][1]), fmt(b["base"][2]),
                                                               cs(b["xref"]), cs(b["handle"]), cs(b["owner"]), cs(b["end"]), ea, en)


def blk_case(o, label, version, defs, probes=True):
    section = []
    idx = []
    for b in defs:
        rec = ""
        for g in blk_groups(b, version):
            if g[0] == 0:
                rec = g[1]
            if (rec == "BLOCK" and g[0] == 10) or (rec not in ("BLOCK", "ENDBLK") and g[0] in (40, 71, 91)):
                idx.append(len(section))
            section.append(g)
    asc, bn = both(version, [("BLOCKS", section)])
    pr = make_probes(section, idx) if probes else []
    da, dn = o.arr("BlkDef", [blk_text(o, b) for b in defs], "d")
    pa, pn = o.probes(pr)
    return "{%s, %s, %s, %d, %s, %s, %s, %s, %d}" % (cs(label), cs(version), da, dn, o.glist(section), o.bytes(asc), o.bytes(bn), pa, pn)


def line(h, layer="0", p=(0, 0, 0), q=(10, 0, 0), owner="1F"):
    return [(0, "LINE"), (5, h()), (330, owner), (100, "AcDbEntity"), (8, layer), (100, "AcDbLine"), (10, fmt(p[0])), (20, fmt(p[1])), (30, fmt(p[2])), (11, fmt(q[0])), (21, fmt(q[1])), (31, fmt(q[2]))]


def insert(h, name, at, layer="0", owner="1F"):
    return [(0, "INSERT"), (5, h()), (330, owner), (100, "AcDbEntity"), (8, layer), (100, "AcDbBlockReference"), (2, name), (10, fmt(at[0])), (20, fmt(at[1])), (30, fmt(at[2]))]


def gen_blk_rows(o):
    rows = {}
    h = Hand(0x100)
    defs = [blk("DOOR", "0", 0, (0, 0, 0), handle=h(), owner="1F", end=h(), ents=[line(h, "0", (0, 0, 0), (0.9, 0, 0)), insert(h, "KNOB", (0.8, 0.05, 0))]),
            blk("KNOB", "FIXTURES", 2, (0.05, 0.05, 0), handle=h(), owner="2F", end=h(), ents=[line(h, "FIXTURES", (0, 0, 0), (0.1, 0, 0), "2F")]),
            blk("*X1", "0", 1, (0, 0, 0), handle=h(), owner="3F", end=h(),
                ents=[[(0, "HATCH"), (5, h()), (330, "3F"), (100, "AcDbEntity"), (8, "0"), (100, "AcDbHatch"), (10, "0"), (20, "0"), (30, "0"), (210, "0"), (220, "0"), (230, "1"), (2, "SOLID"), (70, "1"), (71, "0"), (91, "1")]]),
            blk("*D1", "0", 1, (12.5, -3.25, 100), handle=h(), owner="4F", end=h(), ents=[line(h, "0", (0, 0, 0), (5, 5, 0), "4F")])]
    cases = [blk_case(o, "plain, nested INSERT, anonymous hatch and dimension blocks", "AC1015", defs)]
    h = Hand(0x200)
    xr = [blk("XSITE", "XREF", 4, (0, 0, 0), xref="C:\\proj\\site.dwg", handle=h(), owner="5F", end=h()),
          blk("XOVER", "XREF", 8, (1, 2, 3), xref="over.dwg", handle=h(), owner="6F", end=h()),
          blk("ALLFLAGS", "0", 127, (0, 0, 0), xref="all.dwg", handle=h(), owner="7F", end=h()),
          blk("RESOLVED", "0", 32 + 16, (0, 0, 0), handle=h(), owner="8F", end=h(), ents=[line(h)])]
    cases.append(blk_case(o, "external references with paths, flags up to 127", "AC1015", xr))
    h = Hand()
    cases.append(blk_case(o, "release 12 blocks", "AC1009", [blk("DOOR", "0", 0, (0, 0, 0), ents=[[(0, "LINE"), (8, "0"), (10, "0"), (20, "0"), (30, "0"), (11, "1"), (21, "0"), (31, "0")], [(0, "INSERT"), (8, "0"), (2, "KNOB"), (10, "1"), (20, "1"), (30, "0")]]),
                                                            blk("KNOB", "FIX", 0, (0.5, 0.5, 0), ents=[[(0, "CIRCLE"), (8, "FIX"), (10, "0"), (20, "0"), (30, "0"), (40, "0.05")]])]))
    cases.append(blk_case(o, "an empty block section", "AC1015", []))
    # block names: every printable ASCII character but the forbidden ones (and a star only as the first character), the longest name, names that differ only by a letter's case,
    # by a character next to a letter in the table, or by length
    forbidden = '<>/\\":;?*|,=`'
    allowed = "".join(chr(c) for c in range(0x20, 0x7F) if chr(c) not in forbidden)
    h = Hand(0x400)
    def nb(name, layer="0", flags=0, **kw):
        return blk(name, layer, flags, (0, 0, 0), handle=h(), owner="9F", end=h(), **kw)
    names = [allowed, "*" + allowed, "*", "*U1", "N" * 255, "N" * 254, "A", "AB", "a1", "Z[", "a{", "A@", "a_", "DOOR", "DOORS", "Door2"]
    cases.append(blk_case(o, "names of every allowed character, a leading star, 255 characters and names differing by length or by a character beside a letter", "AC1015", [nb(n) for n in names], probes=False))
    cases.append(blk_case(o, "the same names in release 12", "AC1009", [blk(n, "0", 0, (0, 0, 0)) for n in names[:4] + names[6:]], probes=False))
    # text values outside ASCII: names, layers and paths, in the releases before and from 2007 (boundary AC1018 / AC1021), with backslash sequences that would read back as an escape
    tx = ["T\u00fcr", "\u7a93", "\U0001f600", "\u0080\u07ff\u0800\uffff", "\ud7ff\ue000\ufffd", "\U00010000\U0010ffff", "*\u00e9"]
    lay = ["\u00c9b\u00e8ne", "L\\U+0041", "a\\b", "\\U", "\\U+", "\\u+0041", "U+0041", "\\\\U+0041", "\\U-0041\u00e9", "\u6570\\U+"]
    xp = ["C:\\projets\\\u00e9t\u00e9.dwg", "D:\\U+plans\\\U0001f3e0.dwg", "e\\U+", "..\\\u7a93\\U+5C"]
    for ver in ("AC1015", "AC1018", "AC1021", "AC1032"):
        hh = Hand(0x500)
        defs = []
        for i, t in enumerate(tx):
            defs.append(blk(t, lay[i], 0, (0, 0, 0), handle=hh(), owner="AF", end=hh()))
        for i, l in enumerate(lay[len(tx):]):
            defs.append(blk("L%d" % i, l, 0, (0, 0, 0), handle=hh(), owner="AF", end=hh()))
        for i, x in enumerate(xp):
            defs.append(blk("X%d" % i, lay[i], 4, (0, 0, 0), xref=x, handle=hh(), owner="AF", end=hh()))
        cases.append(blk_case(o, "text outside ASCII and backslash sequences in names, layers and paths, release %s" % ver, ver, defs, probes=False))
    cases.append(blk_case(o, "text outside ASCII in a release 12 file", "AC1009", [blk(t, lay[i], 0, (0, 0, 0)) for i, t in enumerate(tx)], probes=False))
    ok = blk("B", "0", 0, (0, 0, 0), handle="B1", owner="B0", end="B2")
    ent_line = [(0, "LINE"), (8, "0")]

    def bad(label, version, **kw):
        d = dict(ok)
        d.update(kw)
        return (label, version, [d])

    bb = [bad("a BLOCK record inside a definition", "AC1015", ents=[[(0, "BLOCK"), (2, "N")]]),
          bad("an ENDBLK record as an entity", "AC1015", ents=[[(0, "ENDBLK")]]),
          bad("a SECTION record as an entity", "AC1015", ents=[[(0, "SECTION"), (2, "ENTITIES")]]),
          bad("an ENDSEC record as an entity", "AC1015", ents=[[(0, "ENDSEC")]]),
          bad("an EOF record as an entity", "AC1015", ents=[[(0, "EOF")]]),
          bad("an empty entity record", "AC1015", ents=[[]]),
          bad("an entity not starting with group 0", "AC1015", ents=[[(8, "0"), (0, "LINE")]]),
          bad("xref flag 4 without a path", "AC1015", flags=4),
          bad("xref flag 8 without a path", "AC1015", flags=8),
          bad("a path without the xref flags", "AC1015", xref="a.dwg"),
          bad("a path with the flags 1 and 2 only", "AC1015", flags=3, xref="a.dwg"),
          bad("flags 128", "AC1015", flags=128),
          bad("flags -1", "AC1015", flags=-1),
          bad("no handle (release 2000)", "AC1015", handle=""),
          bad("no owner (release 2000)", "AC1015", owner=""),
          bad("no end handle (release 2000)", "AC1015", end=""),
          bad("an empty layer", "AC1009", layer=""),
          bad("an unknown release", "AC1033"),
          bad("an empty name", "AC1015", name=""),
          bad("a name of 256 characters", "AC1015", name="N" * 256),
          bad("a star that is not the first character", "AC1015", name="A*"),
          bad("two stars", "AC1015", name="**"),
          bad("a star in the middle", "AC1015", name="A*B")]
    for ch in forbidden:
        bb.append(bad("the character %s in a name" % ch, "AC1015", name="A" + ch + "B"))
        if ch != "*":  # a name that is one star is an anonymous name
            bb.append(bad("a name that is the character %s" % ch, "AC1009", name=ch))
    bb.append(bad("a name beginning with the character /", "AC1015", name="/A"))
    bb.append(bad("a name ending with the character `", "AC1015", name="A`"))
    two = lambda label, v, n1, n2: (label, v, [dict(ok, name=n1, handle="B1", end="B2"), dict(ok, name=n2, handle="C1", end="C2")])
    bb += [two("the same name twice", "AC1015", "DOOR", "DOOR"), two("names that differ only by case", "AC1015", "Door", "DOOR"), two("names that differ only by case, release 12", "AC1009", "abc", "ABC"),
           two("the same anonymous name twice", "AC1015", "*X1", "*x1"), two("mixed case inside a longer name", "AC1015", "Aa Zz_09", "aA zZ_09"),
           ("the first name again after another", "AC1015", [dict(ok, name="A", handle="B1", end="B2"), dict(ok, name="B", handle="C1", end="C2"), dict(ok, name="a", handle="D1", end="D2")]),
           two("the same name with a non-ASCII letter", "AC1015", "T\u00fcr", "T\u00fcr")]
    bb = [(l, v, ds) for l, v, ds in bb]
    rows["defs"] = (cases, bb, None)
    # endblk row
    h = Hand(0x300)
    d2 = [blk("A", "WALLS", 0, (0, 0, 0), handle=h(), owner="A0", end=h(), ents=[line(h, "WALLS", owner="A0")]),
          blk("B", "0", 0, (1, 1, 0), handle=h(), owner="B0", end=h()),
          blk("C", "A-DOOR", 0, (0, 0, 0), handle=h(), owner="C0", end=h(), ents=[line(h, "A-DOOR", owner="C0"), insert(h, "A", (1, 0, 0), "A-DOOR", "C0")])]
    cases2 = [blk_case(o, "blocks on other layers with end handles", "AC1015", d2, probes=False),
              blk_case(o, "release 12 block on a layer", "AC1009", [blk("W", "WALLS", 0, (0, 0, 0), ents=[[(0, "LINE"), (8, "WALLS"), (10, "0"), (20, "0"), (30, "0"), (11, "1"), (21, "0"), (31, "0")]])], probes=False),
              blk_case(o, "release 2018 block", "AC1032", [blk("S", "STRUCT", 0, (0, 0, 0), handle="E1", owner="E0", end="E2")], probes=False)]
    bb2 = [bad("no end handle (release 2000)", "AC1015", end=""), bad("no end handle (release 2018)", "AC1032", end="")]
    rows["endblk"] = (cases2, bb2, None)
    bad_parse = [("a BLOCK inside a block", [(0, "BLOCK"), (2, "A"), (70, "0"), (0, "BLOCK"), (2, "B"), (70, "0"), (0, "ENDBLK"), (0, "ENDBLK")]),
                 ("an ENDBLK without BLOCK", [(0, "ENDBLK")]),
                 ("a block without ENDBLK", [(0, "BLOCK"), (2, "A"), (70, "0")]),
                 ("an entity outside a block", [(0, "LINE"), (8, "0")]),
                 ("a BLOCK with two names", [(0, "BLOCK"), (2, "A"), (2, "B"), (70, "0"), (0, "ENDBLK")]),
                 ("a group before the first record", [(2, "A"), (0, "BLOCK"), (2, "A"), (0, "ENDBLK")]),
                 ("a SECTION record inside a block", [(0, "BLOCK"), (2, "A"), (70, "0"), (0, "SECTION"), (0, "ENDBLK")]),
                 ("a path without the xref flags", [(0, "BLOCK"), (2, "A"), (70, "0"), (1, "a.dwg"), (0, "ENDBLK")]),
                 ("xref flag 8 without a path", [(0, "BLOCK"), (2, "A"), (70, "8"), (0, "ENDBLK")]),
                 ("flags above 127", [(0, "BLOCK"), (2, "A"), (70, "128"), (0, "ENDBLK")]),
                 ("a BLOCK without a name", [(0, "BLOCK"), (70, "0"), (0, "ENDBLK")]),
                 ("a BLOCK with two 70 groups", [(0, "BLOCK"), (2, "A"), (70, "0"), (70, "0"), (0, "ENDBLK")])]
    bad_parse_end = [("an ENDBLK whose owner differs", [(0, "BLOCK"), (5, "B1"), (330, "B0"), (8, "0"), (2, "A"), (70, "0"), (0, "ENDBLK"), (5, "B2"), (330, "OTHER"), (8, "0")]),
                     ("an ENDBLK without BLOCK", [(0, "ENDBLK"), (5, "B2"), (330, "B0"), (8, "0")]),
                     ("a block without ENDBLK", [(0, "BLOCK"), (5, "B1"), (330, "B0"), (8, "0"), (2, "A"), (70, "0")])]
    return rows, bad_parse, bad_parse_end


# ------------------------------------------------------------------------------------------------ thumbnails
def thumb_bytes(n):
    return bytes((i * 37 + 11) % 256 for i in range(n))


def thumb_section(raw):
    g = [(90, str(len(raw)))]
    for i in range(0, len(raw), 127):
        g.append((310, raw[i:i + 127].hex().upper()))
    return g


def gen_thumb(o):
    cases = []
    for n, lower in [(0, 0), (1, 0), (2, 0), (126, 0), (127, 0), (128, 0), (254, 0), (255, 0), (256, 0), (381, 0), (382, 0), (500, 0), (130, 1)]:
        raw = thumb_bytes(n)
        sec = thumb_section(raw)
        if lower:
            sec = [(c, v.lower() if c == 310 else v) for c, v in sec]
        asc, bn = both("AC1015", [("THUMBNAILIMAGE", sec)])
        idx = [0] + ([1] if len(sec) > 1 else [])
        pr = make_probes(sec, idx) if n in (1, 500) else []
        pa, pn = o.probes(pr)
        cases.append("{%s, %s, %s, %s, %s, %s, %d, %d}" % (cs("%d bytes%s" % (n, ", lower-case hexadecimal" if lower else "")), o.bytes(raw), o.glist(sec), o.bytes(asc), o.bytes(bn), pa, pn, 0 if lower else 1))
    sec5 = thumb_section(thumb_bytes(5))
    bad = [("empty section", []), ("does not start with 90", [(91, "5"), (310, sec5[1][1])]), ("count too large", [(90, "6"), (310, sec5[1][1])]),
           ("count too small", [(90, "4"), (310, sec5[1][1])]), ("count with no chunks", [(90, "5")]), ("negative count", [(90, "-1")]),
           ("count not a number", [(90, "five"), (310, sec5[1][1])]), ("a group other than 310 after the count", [(90, "5"), (1, sec5[1][1])]),
           ("odd-length chunk", [(90, "5"), (310, "ABCDEF012")]), ("chunk that is not hexadecimal", [(90, "5"), (310, "ZZZZZZZZZZ")]),
           ("chunk records but a zero count", [(90, "0"), (310, "00")]),
           ("a chunk of 128 bytes", [(90, "128"), (310, thumb_bytes(128).hex().upper())]), ("a chunk of 255 bytes", [(90, "255"), (310, thumb_bytes(255).hex().upper())]),
           ("a blank before the chunk", [(90, "1"), (310, " " + thumb_bytes(1).hex().upper())])]
    ba, bn_ = o.arr("BadSection", ["{%s, %s}" % (cs(l), o.glist(g)) for l, g in bad], "bs")
    ca, cn = o.arr("ThCase", cases, "th")
    return ca, cn, ba, bn_


# ------------------------------------------------------------------------------------------------ file cases
def file_case(o, label, version, sections, ok=True, header_extra=()):
    """sections as supplied: list of (name, groups)"""
    secs = [(n, g) for n, g in sections]
    sa, sn = o.arr("SecIn", ["{%s, %s}" % (cs(n), o.glist(g)) for n, g in secs], "s")
    if not ok:
        return "{%s, %s, %s, %d, 0, {nullptr, 0}, {nullptr, 0}}" % (cs(label), cs(version), sa, sn)
    kept = [(n, g) for n, g in secs if n == "HEADER" or avail(n, version)]
    hdr = [g for n, g in kept if n == "HEADER"]
    he = hdr[0] if hdr else []
    # the writer puts $ACADVER first and keeps the other header variables
    rest = []
    i = 0
    while i < len(he):
        if he[i] == (9, "$ACADVER"):
            i += 2
            continue
        rest.append(he[i])
        i += 1
    asc, bn = both(version, [(n, g) for n, g in kept if n != "HEADER"], rest)
    return "{%s, %s, %s, %d, 1, %s, %s}" % (cs(label), cs(version), sa, sn, o.bytes(asc), o.bytes(bn))


def gen_files(o):
    thumb = thumb_section(thumb_bytes(130))
    thumb2 = thumb_section(thumb_bytes(100))
    pres = [file_case(o, "preview supplied, release %s" % v, v, [("THUMBNAILIMAGE", thumb)]) for v in VERSIONS]
    pres += [file_case(o, "no preview, release %s" % v, v, []) for v in ["AC1009", "AC1015", "AC1032"]]
    pres.append(file_case(o, "preview with other sections, release AC1015", "AC1015", [("TABLES", [(0, "TABLE"), (2, "APPID"), (70, "0"), (0, "ENDTAB")]), ("THUMBNAILIMAGE", thumb2)]))
    pres.append(file_case(o, "preview with other sections, release AC1014", "AC1014", [("TABLES", [(0, "TABLE"), (2, "APPID"), (70, "0"), (0, "ENDTAB")]), ("THUMBNAILIMAGE", thumb2)]))
    ver = []
    for v in VERSIONS:
        ver.append(file_case(o, "header only, %s" % v, v, []))
    for v in VERSIONS:
        ver.append(file_case(o, "CLASSES, THUMBNAILIMAGE and ACDSDATA supplied, %s" % v, v, [("CLASSES", []), ("THUMBNAILIMAGE", [(90, "0")]), ("ACDSDATA", [])]))
    ver.append(file_case(o, "stale $ACADVER replaced, other variables kept (AC1018)", "AC1018", [("HEADER", [(9, "$ACADVER"), (1, "AC1032"), (9, "$INSUNITS"), (70, "4")])]))
    ver.append(file_case(o, "$ACADVER after another variable (AC1027)", "AC1027", [("HEADER", [(9, "$INSUNITS"), (70, "6"), (9, "$ACADVER"), (1, "AC1009"), (9, "$MEASUREMENT"), (70, "1")])]))
    ver.append(file_case(o, "an unavailable section before an available one (AC1009)", "AC1009", [("CLASSES", []), ("TABLES", [(0, "TABLE"), (2, "APPID"), (70, "0"), (0, "ENDTAB")])]))
    ver.append(file_case(o, "a supplied HEADER between other sections (AC1015)", "AC1015", [("TABLES", [(0, "TABLE"), (2, "APPID"), (70, "0"), (0, "ENDTAB")]), ("HEADER", [(9, "$INSUNITS"), (70, "1")]), ("BLOCKS", [])]))
    ver.append(file_case(o, "header without $ACADVER (AC1009)", "AC1009", [("HEADER", [(9, "$INSUNITS"), (70, "1")])]))
    for bad in ["AC1006", "AC1013", "AC1033", "AC1019", "", "ac1015", "AC1015 ", " AC1015", "AC10150", "AC", "2000", "AC1015\n"]:
        ver.append(file_case(o, "unknown id '%s'" % bad.replace("\n", "\\n"), bad, [], ok=False))
    known = [("{%s, %d}" % (cs(v), 1)) for v in VERSIONS] + ["{%s, 0}" % cs(v) for v in ["AC1006", "AC1013", "AC1033", "AC1019", "", "ac1015", "AC1015 ", " AC1015", "AC10150", "AC", "2000", "AC1015\n"]]
    ka, kn = o.arr("VerKnown", known, "k")
    av = []
    for v in VERSIONS + ["AC1033", ""]:
        for s in ["HEADER", "CLASSES", "TABLES", "BLOCKS", "ENTITIES", "OBJECTS", "THUMBNAILIMAGE", "ACDSDATA"]:
            av.append("{%s, %s, %d}" % (cs(v), cs(s), 1 if avail(s, v) else 0))
    aa, an = o.arr("VerAvail", av, "va")
    pa, pn = o.arr("FileCase", pres, "fc")
    va, vn = o.arr("FileCase", ver, "fc")
    return (pa, pn), (ka, kn, aa, an, va, vn)


# ------------------------------------------------------------------------------------------------ the value-type table
def kind_or_u(code):
    for lo, hi, k in RANGES:
        if lo <= code <= hi:
            return k
    return 'u'


GOOD_V = {'s': "abc", 'u': "abc", 'd': "1e3", 'h': "32767", 'i': "2147483647", 'l': "9223372036854775807", 'b': "1", 'c': "00FF"}
BAD_V = {'d': "abc", 'h': "32768", 'i': "2147483648", 'l': "9223372036854775808", 'b': "2", 'c': "GG"}


def gen_types(o):
    kinds = ["{%d, '%s'}" % (c, kind_or_u(c)) for c in range(-2, 1080)]
    ka, kn = o.arr("CodeKind", kinds, "ck")
    codes = {-1, 0, 1071, 1072, 1073, 2000, 80, 89, 150, 254, 255, 256}
    for lo, hi, k in RANGES:
        codes.update([lo - 1, lo, hi, hi + 1])
    pr = []
    for c in sorted(codes):
        k = kind_or_u(c)
        inrange = 0 <= c <= 1071
        pr.append("{%d, %s, %d, %d}" % (c, cs(GOOD_V[k]), 1 if inrange else 0, 1 if inrange and k != 'u' else 0))
        if k in BAD_V:
            pr.append("{%d, %s, 0, 0}" % (c, cs(BAD_V[k])))
    pr.append("{310, %s, 1, 1}" % cs(thumb_bytes(255).hex().upper()))
    pr.append("{310, %s, 1, 0}" % cs(thumb_bytes(256).hex().upper()))
    pr.append("{310, %s, 1, 1}" % cs(""))
    pr.append("{310, %s, 0, 0}" % cs("0"))
    pa, pn = o.arr("CodeProbe", pr, "cp")
    typed = [("one value of each type, release 2000", "AC1015", [(0, "POINT"), (8, "L"), (10, "1.5"), (70, "-7"), (90, "123456"), (160, "-9000000000"), (290, "1"), (310, "00FF7F"), (1000, "x"), (1071, "-5")]),
             ("one value of each type, release 12 (codes from 255 on carry the 255 escape)", "AC1009", [(0, "POINT"), (8, "L"), (10, "1.5"), (70, "-7"), (160, "9000000000"), (270, "2"), (290, "0"), (310, "7F"), (1000, "x")])]
    fa, fn = o.arr("FileCase", [file_case(o, l, v, [("ENTITIES", g)]) for l, v, g in typed], "tf")
    return ka, kn, pa, pn, fa, fn


# ------------------------------------------------------------------------------------------------ units
UNIT = {1: "0.0254", 2: "0.3048", 3: "1609.344", 4: "0.001", 5: "0.01", 6: "1", 7: "1000", 8: "0.0000000254", 9: "0.0000254", 10: "0.9144", 11: "1e-10", 12: "1e-9", 13: "1e-6",
        14: "0.1", 15: "10", 16: "100", 17: "1e9", 18: "149597870700", 19: "9460730472580800"}


def unit_metres(code):
    decimal.getcontext().prec = 60
    if code == 20:
        pi = decimal.Decimal("3.14159265358979323846264338327950288419716939937510582097494")
        return decimal.Decimal(648000) / pi * decimal.Decimal("149597870700")
    if 1 <= code <= 19:
        return decimal.Decimal(UNIT[code])
    return None


def gen_units(o):
    cases = []
    for c in range(-1, 22):
        for d in range(0, 21):
            a, b = unit_metres(c), unit_metres(d)
            f = 1.0 if (a is None or b is None) else float(a / b)
            cases.append("{%d, %d, %s}" % (c, d, repr(f)))
    return o.arr("UnitCase", cases, "u")


# ------------------------------------------------------------------------------------------------ main
def build():
    o = Out()
    counts = {}
    tabrows = gen_tab_rows(o)
    brows, bad_parse, bad_parse_end = gen_blk_rows(o)
    ths = gen_thumb(o)
    pres, ver = gen_files(o)
    units = gen_units(o)
    types = gen_types(o)
    decls = []
    for r in bimarch3_rows.ROWS:
        rid = r["id"].split("-")[-1]
        nm = "kRow_" + rid
        if r["kind"] == "tab":
            cases, bp, bb = tabrows[r["key"]]
            ca, cn = o.arr("TabCase", cases, "tc")
            pa, pn = o.arr("BadSection", ["{%s, %s}" % (cs(l), o.glist(g)) for l, g in bp], "bs")
            ba, bn = o.arr("BadTable", ["{%s, %s}" % (cs(l), tabin_text(o, t)) for l, t in bb], "bt")
            tk = types if r["key"] == "entrycodes" else ("nullptr", 0, "nullptr", 0, "nullptr", 0)
            decls.append("static const TabRow %s = {%s, %s, %d, %s, %d, %s, %d, %s, %d, %s, %d, %s, %d};" % (nm, cs(r["id"]), ca, cn, pa, pn, ba, bn, tk[0], tk[1], tk[2], tk[3], tk[4], tk[5]))
            counts[r["key"]] = len(cases)
        elif r["kind"] == "blk":
            cases, bb, _ = brows[r["key"]]
            ca, cn = o.arr("BlkCase", cases, "bc")
            bba, bbn = o.arr("BlkBad", ["{%s, %s, %s, %d}" % (cs(l), cs(v), o.arr("BlkDef", [blk_text(o, d) for d in ds], "d")[0], len(ds)) for l, v, ds in bb], "bb")
            src = bad_parse if r["key"] == "defs" else bad_parse_end
            pa, pn = o.arr("BadSection", ["{%s, %s}" % (cs(l), o.glist(g)) for l, g in src], "bs")
            decls.append("static const BlkRow %s = {%s, %s, %d, %s, %d, %s, %d};" % (nm, cs(r["id"]), ca, cn, bba, bbn, pa, pn))
            counts[r["key"]] = len(cases)
        elif r["kind"] == "file":
            decls.append("static const FileRow %s = {%s, %s, %d};" % (nm, cs(r["id"]), pres[0], pres[1]))
            counts[r["key"]] = pres[1]
        elif r["kind"] == "thumb":
            decls.append("static const ThRow %s = {%s, %s, %d, %s, %d};" % (nm, cs(r["id"]), ths[0], ths[1], ths[2], ths[3]))
            counts[r["key"]] = ths[1]
        elif r["kind"] == "ver":
            decls.append("static const VerRow %s = {%s, %s, %d, %s, %d, %s, %d};" % (nm, cs(r["id"]), ver[0], ver[1], ver[2], ver[3], ver[4], ver[5]))
            counts[r["key"]] = ver[1] + ver[5]
        elif r["kind"] == "unit":
            decls.append("static const UnitRow %s = {%s, %s, %d};" % (nm, cs(r["id"]), units[0], units[1]))
            counts[r["key"]] = units[1]
    data = ("// GENERATED by tools/xo/family_harness/gen_bimarch3.py - do not edit; regenerate with the script.\n#pragma once\n#include \"../fam_bimarch3_types.h\"\n\n"
            "namespace fam_bimarch3 {\nnamespace {\n" + "\n".join(o.lines) + "\n\n" + "\n".join(decls) + "\n}  // namespace\n}  // namespace fam_bimarch3\n")
    tests = ["// GENERATED by tools/xo/family_harness/gen_bimarch3.py - do not edit; regenerate with the script.",
             "// One registered test per Register row; each runs only its own row's cases from data/fam_bimarch3_data.h through the shared checks of fam_bimarch3_support.h.",
             '#include "data/fam_bimarch3_data.h"', '#include "fam_bimarch3_support.h"', '#include "test_registry.h"', ""]
    for r in bimarch3_rows.ROWS:
        rid = r["id"].split("-")[-1]
        tname = r["test"].split("::")[1]
        tests.append("D8_EXTRA_TEST(%s) {" % tname)
        tests.append("  const auto& row = fam_bimarch3::kRow_%s;" % rid)
        for cid, text, fn in r["clauses"]:
            tests.append("  // clause: %s %s" % (r["id"], cid))
            tests.append("  fam_bimarch3::%s(row);" % fn)
        tests.append("}")
        tests.append("")
    return data, "\n".join(tests), json.dumps(counts, indent=1, sort_keys=True) + "\n"


def main():
    data, tests, counts = build()
    outs = [(DATA_H, data), (TESTS_CPP, tests), (COUNTS, counts)]
    if "--check" in sys.argv:
        bad = [p for p, t in outs if not os.path.exists(p) or open(p, encoding="utf-8").read() != t]
        if bad:
            print("DIFFERS:", bad)
            sys.exit(1)
        print("outputs identical")
        return
    for p, t in outs:
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, "w", encoding="utf-8", newline="\n") as f:
            f.write(t)
    print("wrote", ", ".join(os.path.relpath(p, ROOT) for p, _ in outs))


if __name__ == "__main__":
    main()
