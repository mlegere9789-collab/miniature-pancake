#!/usr/bin/env python3
"""Generator of the censusfortysix family: AutoCAD census rows that name a system variable of the drafting application (display and navigation,
visual styles, mesh conversion, dimension style, interface and name settings).

Writes dino8-kernel/tests/extra/data/fam_censusfortysix_data.h, dino8-kernel/tests/extra/fam_censusfortysix_tests.cpp and
tools/xo/family_harness/censusfortysix_rows.json.

The spec table below (names, kinds, ranges, choices, defaults) is Dino 8's own declaration, written here from the row text. The expected values come from
an independent Python model of a declared settings table (class Model; numbers by regular expression and the float function, text by plain character
tests); nothing calls the C++ under test. Standard library only (python 3.9). Run from the repository root:  python3 tools/xo/family_harness/gen_censusfortysix.py
"""
import json
import os
import re

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
NS = "fam_censusfortysix"


# ------------------------------------------------------------------------------------------------------------------ spec table
def flag(n, d):
    return count(n, 0, 1, d)


def count(n, lo, hi, d):
    return dict(name=n, kind="count", lo=lo, hi=hi, ch=[], de=str(d), ml=False)


def real(n, lo, hi, d):
    return dict(name=n, kind="real", lo=lo, hi=hi, ch=[], de="%.9g" % d, ml=False)


def choice(n, ch, d):
    assert d in ch
    return dict(name=n, kind="choice", lo=0, hi=0, ch=list(ch), de=d, ml=False)


def text(n, lo, hi, d):
    return dict(name=n, kind="text", lo=lo, hi=hi, ch=[], de=d, ml=False)


VIEW = [flag("NAVBARDISPLAY", 1), count("NAVVCUBEDISPLAY", 0, 3, 3), count("NAVVCUBEOPACITY", 0, 100, 50), count("NAVSWHEELOPACITYBIG", 0, 100, 50),
        count("NAVSWHEELOPACITYMINI", 0, 100, 50), count("VTDURATION", 0, 5000, 750), count("VTFPS", 1, 30, 7), count("VTENABLE", 0, 7, 3),
        count("ZOOMFACTOR", 3, 100, 60), real("GLOBALOPACITY", 0, 100, 100), flag("WORLDVIEW", 1), flag("VPROTATEASSOC", 1)]
VISUALSTYLE = [count("VSEDGEJITTER", 1, 3, 2), count("VSEDGELEX", 1, 100, 6), count("VSEDGESMOOTH", 0, 180, 60), count("VSHALOGAP", 0, 100, 0),
               count("VSSILHWIDTH", 0, 25, 5), real("VSFACEOPACITY", -100, 100, 0), flag("VSISOONTOP", 0), choice("VSSHADOWS", ["off", "ground", "full"], "off"),
               flag("VSSILHEDGES", 1), count("SHADEDGE", 0, 3, 3), count("SHADEDIF", 0, 100, 70)]
MESH = [real("FACETERDEVNORMAL", 0, 180, 40), real("FACETERDEVSURFACE", 0, 1000, 0.001), real("FACETERGRIDRATIO", 0, 100, 0),
        real("FACETERMAXEDGELENGTH", 0, 1000000, 0), count("FACETERMAXGRID", 0, 4096, 4096), count("FACETERMINUGRID", 0, 1024, 0),
        count("FACETERMINVGRID", 0, 1024, 0), choice("FACETERMESHTYPE", ["mesh", "legacy"], "mesh"), count("SMOOTHMESHGRID", 0, 4, 3),
        count("SMOOTHMESHMAXFACE", 1, 10000000, 1000000), real("LOFTANG1", 0, 360, 90), real("LOFTANG2", 0, 360, 90)]
DIMENSION = [count("DIMALTTZ", 0, 15, 0), count("DIMARCSYM", 0, 2, 0), text("DIMBLK1", 0, 31, ""), text("DIMBLK2", 0, 31, ""), real("DIMDLE", 0, 1000, 0),
             text("DIMLDRBLK", 0, 31, ""), count("DIMLWD", -3, 211, -2), count("DIMLWE", -3, 211, -2), flag("DIMSAH", 0), flag("DIMUPT", 0)]
INTERFACE = [count("SHORTCUTMENUDURATION", 0, 10000, 250), flag("TRAYICONS", 1), flag("TRAYNOTIFY", 1), count("TRAYTIMEOUT", 0, 10, 0), flag("TOOLTIPMERGE", 0),
             flag("TEMPOVERRIDES", 1), count("FILETABPREVIEW", 0, 2, 1), flag("FILETABTHUMBHOVER", 1), count("DTEXTED", 0, 2, 2),
             choice("DYNPIFORMAT", ["polar", "cartesian"], "polar"), choice("DYNPIVIS", ["never", "during", "always"], "during")]
NAMES = [text("INSNAME", 0, 255, ""), text("CMATERIAL", 1, 255, "ByLayer"), text("CPLOTSTYLE", 1, 255, "ByColor"), text("QNEWTEMPLATE", 0, 255, "")]
GROUPS = {"view": VIEW, "visualstyle": VISUALSTYLE, "mesh": MESH, "dimension": DIMENSION, "interface": INTERFACE, "names": NAMES}

IDS = {"NAVBARDISPLAY": "0449", "NAVVCUBEDISPLAY": "0455", "NAVVCUBEOPACITY": "0457", "NAVSWHEELOPACITYBIG": "0451", "NAVSWHEELOPACITYMINI": "0452", "VTDURATION": "0625", "VTFPS": "0627", "VTENABLE": "0626", "ZOOMFACTOR": "0641", "GLOBALOPACITY": "0373", "WORLDVIEW": "0633", "VPROTATEASSOC": "0595", "VSEDGEJITTER": "0598", "VSEDGELEX": "0599", "VSEDGESMOOTH": "0602", "VSHALOGAP": "0606", "VSSILHWIDTH": "0622", "VSFACEOPACITY": "0605", "VSISOONTOP": "0611", "VSSHADOWS": "0620", "VSSILHEDGES": "0621", "SHADEDGE": "0526", "SHADEDIF": "0527", "FACETERDEVNORMAL": "0348", "FACETERDEVSURFACE": "0349", "FACETERGRIDRATIO": "0350", "FACETERMAXEDGELENGTH": "0351", "FACETERMAXGRID": "0352", "FACETERMINUGRID": "0354", "FACETERMINVGRID": "0355", "FACETERMESHTYPE": "0353", "SMOOTHMESHGRID": "0534", "SMOOTHMESHMAXFACE": "0535", "LOFTANG1": "0424", "LOFTANG2": "0425", "DIMALTTZ": "0276", "DIMARCSYM": "0281", "DIMBLK1": "0287", "DIMBLK2": "0288", "DIMDLE": "0293", "DIMLDRBLK": "0299", "DIMLWD": "0304", "DIMLWE": "0305", "DIMSAH": "0307", "DIMUPT": "0325", "SHORTCUTMENUDURATION": "0529", "TRAYICONS": "0572", "TRAYNOTIFY": "0573", "TRAYTIMEOUT": "0574", "TOOLTIPMERGE": "0566", "TEMPOVERRIDES": "0561", "FILETABPREVIEW": "0359", "FILETABTHUMBHOVER": "0360", "DTEXTED": "0334", "DYNPIFORMAT": "0337", "DYNPIVIS": "0338", "INSNAME": "0405", "CMATERIAL": "0240", "CPLOTSTYLE": "0254", "QNEWTEMPLATE": "0500"}  # setting name -> number of its Register row D8-AUTOCAD-CENSUS-nnnn
ROWS_SPEC = []  # (row number, group, setting name, test name part)
for _g, _specs in GROUPS.items():
    for _s in _specs:
        ROWS_SPEC.append((IDS[_s["name"]], _g, _s["name"], _s["name"].title()))



# ------------------------------------------------------------------------------------------------------------------ the independent model
def fmt(x):
    return "%.9g" % x


def printable(t):
    return all(0x20 <= ord(c) <= 0x7E for c in t)


def conv(spec, t):
    """-> (True, canonical) or (False, message)"""
    k, n = spec["kind"], spec["name"]
    if k == "count":
        if re.fullmatch(r"-?[0-9]{1,9}", t) and spec["lo"] <= int(t) <= spec["hi"]:
            return True, str(int(t))
        return False, "%s: expected a whole number from %s to %s" % (n, fmt(spec["lo"]), fmt(spec["hi"]))
    if k == "real":
        v = None
        if re.fullmatch(r"[0-9.+\-eE]+", t):
            try:
                v = float(t)
            except ValueError:
                v = None
        if v is not None and v == v and abs(v) != float("inf") and spec["lo"] <= v <= spec["hi"]:
            return True, fmt(0.0 if v == 0 else v)
        return False, "%s: expected a number from %s to %s" % (n, fmt(spec["lo"]), fmt(spec["hi"]))
    if k == "text":
        if spec["lo"] <= len(t) <= spec["hi"] and printable(t):
            return True, t
        return False, "%s: expected printable text of %s to %s characters" % (n, fmt(spec["lo"]), fmt(spec["hi"]))
    if t in spec["ch"]:
        return True, t
    return False, n + ": expected one of " + ", ".join(spec["ch"])


def esc_line(v):
    return v.replace("\\", "\\\\")


def unesc_line(v):
    out, k = "", 0
    while k < len(v):
        if v[k] != "\\":
            out += v[k]
            k += 1
            continue
        if k + 1 >= len(v) or v[k + 1] != "\\":
            return None
        out += "\\"
        k += 2
    return out


class Model:
    def __init__(self, specs):
        self.specs = {s["name"]: s for s in specs}
        self.order = [s["name"] for s in specs]
        self.cur = {s["name"]: s["de"] for s in specs}
        self.past, self.future = [], []

    def commit(self, new):
        if new != self.cur:
            self.past.append(self.cur)
            self.future = []
            self.cur = new

    def many(self, pairs):
        new = dict(self.cur)
        for n, t in pairs:
            if n not in self.specs:
                return "no:unknown setting: " + n
            ok, c = conv(self.specs[n], t)
            if not ok:
                return "no:" + c
            new[n] = c
        self.commit(new)
        return "ok"

    def reset(self):
        self.commit({n: self.specs[n]["de"] for n in self.order})
        return "ok"

    def undo(self):
        if not self.past:
            return "no"
        self.future.append(self.cur)
        self.cur = self.past.pop()
        return "yes"

    def redo(self):
        if not self.future:
            return "no"
        self.past.append(self.cur)
        self.cur = self.future.pop()
        return "yes"

    def save(self):
        return "".join("%s=%s\n" % (n, esc_line(self.cur[n])) for n in self.order)

    def load(self, text):
        lines = text.split("\n")
        if lines and lines[-1] == "":
            lines.pop()
        new = {n: self.specs[n]["de"] for n in self.order}
        seen = set()
        for i, ln in enumerate(lines, 1):
            where = "line %d: " % i
            if "=" not in ln:
                return "no:" + where + "expected name=value"
            n, t = ln.split("=", 1)
            if n not in self.specs:
                return "no:" + where + "unknown setting: " + n
            if n in seen:
                return "no:" + where + "repeated setting: " + n
            seen.add(n)
            raw = unesc_line(t)
            if raw is None:
                return "no:" + where + n + ": bad escape"
            ok, c = conv(self.specs[n], raw)
            if not ok:
                return "no:" + where + c
            new[n] = c
        self.commit(new)
        return "ok"


# ------------------------------------------------------------------------------------------------------------------ cases
class Rec:
    def __init__(self, label, group):
        self.label, self.group = label, group
        self.steps = []
        self.m = Model(GROUPS[group])

    def do(self, op, a="", b=""):
        want = ""
        if op == "set":
            want = self.m.many([(a, b)])
        elif op == "many":
            want = self.m.many([tuple(x.split("=", 1)) for x in a.split(";")])
        elif op == "get":
            want = self.m.cur.get(a, "")
        elif op == "save":
            want = self.m.save()
        elif op == "load":
            want = self.m.load(a)
        elif op == "undo":
            want = self.m.undo()
        elif op == "redo":
            want = self.m.redo()
        elif op == "reset":
            want = self.m.reset()
        self.steps.append((op, a, b, want))
        return want


SYMBOLS = " !\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~"


def pool(spec):
    """distinct valid canonical values, the default first"""
    k = spec["kind"]
    if k == "choice":
        return [spec["de"]] + [c for c in spec["ch"] if c != spec["de"]]
    if k == "text":
        vals = [spec["de"], "Alpha 1", "x" * spec["lo"] if spec["lo"] else "Beta~2", "Gamma" + SYMBOLS[:6]]
        return list(dict.fromkeys(vals))
    if k == "count":
        vals = [spec["de"], str(spec["lo"]), str(spec["hi"]), str((spec["lo"] + spec["hi"]) // 2)]
    else:
        vals = [spec["de"], fmt(spec["lo"]), fmt(spec["hi"]), fmt((spec["lo"] + spec["hi"]) / 2.0)]
    return list(dict.fromkeys(vals))


def valid_probes(spec):
    """texts that must be accepted"""
    k = spec["kind"]
    if k == "choice":
        return list(spec["ch"])
    if k == "text":
        out = [spec["de"], "a" * spec["lo"] if spec["lo"] else "", "Alpha 1", "b" * spec["hi"], "c" * (spec["hi"] - 1), "c" * (spec["lo"] + 1), SYMBOLS[:min(len(SYMBOLS), spec["hi"])], "~", " "]
        out += ["back\\slash\\n", "\\", "a\\\\b"]
        return list(dict.fromkeys(out))
    lo, hi = spec["lo"], spec["hi"]
    if k == "count":
        mid = str((lo + hi) // 2)
        out = [spec["de"], str(lo), str(hi), mid, str(lo + 1), str(hi - 1), "0" * (9 - len(mid)) + mid if len(mid) < 9 else mid]
        if lo < 0:
            out.append("-" + str(abs(lo)))
        if lo <= 0:
            out += ["-0", "-" + "0" * 9]
        nines = [int("9" * j) for j in range(1, 8) if int("9" * j) <= hi]
        if nines:
            out.append(str(max(nines)))
        return list(dict.fromkeys(out))
    out = [spec["de"], fmt(lo), fmt(hi), fmt((lo + hi) / 2.0), "%.1f" % hi, "1e0", "1E0", "+1", "1e+0", "2.5e-1", "1.23456789123", "0.987654321987",
           "%.12g" % (lo + (hi - lo) * 0.001), "%.12g" % (hi - (hi - lo) * 0.001)]
    if lo <= 0 <= hi:
        out += ["-0", "0.0"]
    return list(dict.fromkeys(out))


def invalid_probes(spec):
    k = spec["kind"]
    if k == "choice":
        c0 = spec["ch"][0]
        return [c0.upper(), c0 + " ", " " + c0, "", "other", c0[:-1], c0 + "x"]
    if k == "text":
        out = ["z" * (spec["hi"] + 1), "tab\there", "bell\007", "del\177", "caf\303\251", "\200"]
        out += ["two\nlines", "\n", "cr\rhere", "a" * (spec["hi"]) + "\n"]
        if spec["lo"] > 0:
            out.append("a" * (spec["lo"] - 1))
        return out
    lo, hi = spec["lo"], spec["hi"]
    if k == "count":
        mid = str((lo + hi) // 2)
        return [str(lo - 1), str(hi + 1), "1.5", "", "abc", "+" + mid, "1e2", " " + mid, mid + " ", "0x10", "0" * (10 - len(mid)) + mid, "-", "--1", "-" + "0" * 10]
    eps_lo = max(abs(lo) * 1e-3, 0.001)
    eps_hi = max(abs(hi) * 1e-3, 0.001)
    return ["%.12g" % (lo - eps_lo), "%.12g" % (hi + eps_hi), "%.12g" % (hi * 1.0001 + 0.001), "", "abc", "nan", "inf", "-inf", "0x1", "1,5", " 1", "1 ", ".", "1e", "--1", "1e999"]


def check_probes(spec):
    for t in valid_probes(spec):
        assert conv(spec, t)[0], (spec["name"], repr(t))
    for t in invalid_probes(spec):
        assert not conv(spec, t)[0], (spec["name"], repr(t))


def mk_declared(spec, group):
    check_probes(spec)
    cases = []
    r = Rec("defaults", group)
    for s in GROUPS[group]:
        r.do("get", s["name"])
    r.do("get", "no_such_value")
    cases.append(r)
    for t in valid_probes(spec):
        r = Rec("accepts %r" % t[:24], group)
        r.do("set", spec["name"], t)
        r.do("get", spec["name"])
        for s in GROUPS[group]:
            if s["name"] != spec["name"]:
                r.do("get", s["name"])
        cases.append(r)
    for t in invalid_probes(spec):
        r = Rec("refuses %r" % t[:24], group)
        r.do("set", spec["name"], pool(spec)[1])
        r.do("set", spec["name"], t)
        r.do("get", spec["name"])
        r.do("undo")
        r.do("get", spec["name"])
        r.do("undo")
        cases.append(r)
    r = Rec("unknown name", group)
    r.do("set", "no_such_value", pool(spec)[1])
    r.do("set", spec["name"].lower(), pool(spec)[1])
    r.do("set", "", pool(spec)[1])
    r.do("get", spec["name"])
    r.do("undo")
    cases.append(r)
    return cases


def mk_save(spec, group):
    cases = []
    alt = pool(spec)[1]
    specs = GROUPS[group]
    r = Rec("round trip of every value", group)
    for s in specs:
        r.do("set", s["name"], pool(s)[1])
    r.do("set", spec["name"], valid_probes(spec)[-1] if spec["kind"] in ("text",) else alt)
    r.do("save")
    r.do("reset")
    saved = r.m.save()
    r.m.cur = dict(r.m.cur)
    # load the text saved before the reset: rebuild it from a second model run
    r2 = Rec("x", group)
    for s in specs:
        r2.m.many([(s["name"], pool(s)[1])])
    r2.m.many([(spec["name"], valid_probes(spec)[-1] if spec["kind"] in ("text",) else alt)])
    text = r2.m.save()
    r.do("load", text)
    r.do("save")
    for s in specs:
        r.do("get", s["name"])
    r.do("undo")
    r.do("save")
    r.do("redo")
    r.do("save")
    cases.append(r)
    if spec["kind"] in ("text",):
        for label, t in (("symbols and a backslash", SYMBOLS[:min(len(SYMBOLS), spec["hi"])]), ("a backslash before n", "a\\nb"), ("a backslash and an equals sign", "k=\\v="), ("a trailing backslash", "ab\\"), ("two backslashes", "\\\\")):
            r = Rec("round trip: " + label, group)
            r.do("set", spec["name"], t)
            text = r.do("save")
            r.do("reset")
            r.do("load", text)
            r.do("get", spec["name"])
            cases.append(r)
    r = Rec("unnamed values take their defaults", group)
    for s in specs:
        r.do("set", s["name"], pool(s)[1])
    r.do("load", "%s=%s" % (spec["name"], esc_line(alt)))
    for s in specs:
        r.do("get", s["name"])
    r.do("load", "")
    r.do("get", spec["name"])
    cases.append(r)
    bad = invalid_probes(spec)[0]
    for label, t in (("no equals sign", "%s\n" % spec["name"]), ("unknown name", "%s=%s\nno_such_value=1\n" % (spec["name"], esc_line(alt))),
                     ("repeated name", "%s=%s\n%s=%s\n" % (spec["name"], esc_line(alt), spec["name"], esc_line(alt))), ("blank line", "%s=%s\n\n" % (spec["name"], esc_line(alt))),
                     ("value refused", "%s=%s\n" % (spec["name"], esc_line(bad))), ("bad escape", "%s=a\\q\n" % spec["name"]), ("lone backslash at the end", "%s=a\\\n" % spec["name"])):
        r = Rec("load refuses: " + label, group)
        r.do("set", spec["name"], alt)
        r.do("load", t)
        r.do("get", spec["name"])
        r.do("save")
        r.do("undo")
        r.do("get", spec["name"])
        cases.append(r)
    return cases


def mk_undo(spec, group):
    cases = []
    p = pool(spec)
    other = GROUPS[group][(GROUPS[group].index(spec) + 1) % len(GROUPS[group])]
    r = Rec("two changes, undo, redo", group)
    r.do("set", spec["name"], p[1])
    r.do("set", spec["name"], p[-1] if len(p) > 2 else p[0])
    r.do("undo")
    r.do("get", spec["name"])
    r.do("undo")
    r.do("get", spec["name"])
    r.do("undo")
    r.do("redo")
    r.do("get", spec["name"])
    r.do("redo")
    r.do("get", spec["name"])
    r.do("redo")
    r.do("undo")
    r.do("get", spec["name"])
    r.do("undo")
    r.do("get", spec["name"])
    cases.append(r)
    r = Rec("a change after undo clears redo", group)
    r.do("set", spec["name"], p[1])
    r.do("undo")
    r.do("set", spec["name"], p[1])
    r.do("redo")
    r.do("get", spec["name"])
    cases.append(r)
    r = Rec("same value and refusals add no step", group)
    r.do("set", spec["name"], p[1])
    r.do("set", spec["name"], p[1])
    r.do("set", spec["name"], invalid_probes(spec)[0])
    r.do("set", "no_such_value", "on")
    r.do("undo")
    r.do("get", spec["name"])
    r.do("undo")
    cases.append(r)
    r = Rec("reset is one step", group)
    r.do("set", spec["name"], p[1])
    r.do("set", other["name"], pool(other)[1])
    r.do("reset")
    r.do("get", spec["name"])
    r.do("get", other["name"])
    r.do("reset")
    r.do("undo")
    r.do("get", spec["name"])
    r.do("get", other["name"])
    r.do("undo")
    r.do("get", spec["name"])
    cases.append(r)
    r = Rec("a batch is all or nothing and one step", group)
    r.do("many", "%s=%s;%s=%s" % (spec["name"], p[1], other["name"], pool(other)[1]))
    r.do("get", spec["name"])
    r.do("get", other["name"])
    r.do("many", "%s=%s;%s=%s" % (spec["name"], p[0], other["name"], invalid_probes(other)[0]))
    r.do("get", spec["name"])
    r.do("many", "%s=%s;no_such_value=1" % (spec["name"], p[0]))
    r.do("get", spec["name"])
    r.do("undo")
    r.do("get", spec["name"])
    r.do("get", other["name"])
    r.do("undo")
    cases.append(r)
    return cases


# ------------------------------------------------------------------------------------------------------------------ rows
MEANING = {"NAVBARDISPLAY": "navigation bar display", "NAVVCUBEDISPLAY": "ViewCube display in viewports", "NAVVCUBEOPACITY": "opacity of the ViewCube when inactive", "NAVSWHEELOPACITYBIG": "opacity of big steering wheels", "NAVSWHEELOPACITYMINI": "opacity of mini steering wheels", "VTDURATION": "duration of smooth view transition", "VTFPS": "minimum frame rate of smooth view transitions", "VTENABLE": "smooth view transitions on or off", "ZOOMFACTOR": "zoom increment per mouse wheel step", "GLOBALOPACITY": "transparency of all objects in the drawing", "WORLDVIEW": "UCS changes to WCS for VPOINT and DVIEW", "VPROTATEASSOC": "rotation of view with viewport rotation", "VSEDGEJITTER": "wobble of edges for sketchy effect", "VSEDGELEX": "length of line extension", "VSEDGESMOOTH": "smoothing angle of edges", "VSHALOGAP": "halo gap percentage", "VSSILHWIDTH": "silhouette edge width", "VSFACEOPACITY": "transparency of faces", "VSISOONTOP": "isolines displayed on top of shaded faces", "VSSHADOWS": "shadows in the visual style", "VSSILHEDGES": "silhouette edge display", "SHADEDGE": "shading of edges in rendering", "SHADEDIF": "ratio of diffuse to ambient light", "FACETERDEVNORMAL": "maximum angle deviation of facets from smooth surfaces", "FACETERDEVSURFACE": "maximum deviation of faceted mesh from the surface", "FACETERGRIDRATIO": "maximum aspect ratio of mesh grids", "FACETERMAXEDGELENGTH": "maximum edge length of mesh facets", "FACETERMAXGRID": "maximum grid lines per mesh face", "FACETERMINUGRID": "minimum grid lines in U for mesh facets", "FACETERMINVGRID": "minimum grid lines in V for mesh facets", "FACETERMESHTYPE": "mesh type produced when converting objects", "SMOOTHMESHGRID": "maximum grid size for mesh smoothing", "SMOOTHMESHMAXFACE": "maximum faces in a smooth mesh", "LOFTANG1": "loft draft angle of first cross section", "LOFTANG2": "loft draft angle of last cross section", "DIMALTTZ": "zero suppression of alternate tolerance values", "DIMARCSYM": "placement of arc symbol in arc length dimensions", "DIMBLK1": "first arrowhead block name", "DIMBLK2": "second arrowhead block name", "DIMDLE": "dimension line extension beyond ticks", "DIMLDRBLK": "arrowhead type for leaders", "DIMLWD": "lineweight of dimension lines", "DIMLWE": "lineweight of extension lines", "DIMSAH": "separate arrowhead blocks", "DIMUPT": "cursor controls text placement and user positioned text", "SHORTCUTMENUDURATION": "time before right-click shows menu", "TRAYICONS": "whether the tray is displayed", "TRAYNOTIFY": "whether service notifications display", "TRAYTIMEOUT": "time notifications are displayed", "TOOLTIPMERGE": "merges drafting tooltips into one", "TEMPOVERRIDES": "enables temporary override keys", "FILETABPREVIEW": "file tab preview display", "FILETABTHUMBHOVER": "thumbnail preview when pointing at file tabs", "DTEXTED": "single-line text editing interface", "DYNPIFORMAT": "pointer input polar or Cartesian format", "DYNPIVIS": "when pointer input is displayed", "INSNAME": "default block name for INSERT", "CMATERIAL": "current material for new objects", "CPLOTSTYLE": "current plot style for new objects", "QNEWTEMPLATE": "default template file used by QNEW"}


def kind_text(s):
    k = s["kind"]
    if k == "count" and s["lo"] == 0 and s["hi"] == 1:
        return "a switch holding 0 or 1 with default %s" % s["de"]
    if k == "count":
        return "a whole number from %d to %d with default %s" % (s["lo"], s["hi"], s["de"])
    if k == "real":
        return "a number from %s to %s with default %s" % (fmt(s["lo"]), fmt(s["hi"]), s["de"])
    if k == "text":
        return "printable ASCII text of %d to %d characters with default %s" % (s["lo"], s["hi"], "empty" if s["de"] == "" else repr(s["de"]))
    return "one of %s with default %s" % (", ".join(s["ch"]), s["de"])


GROUP_TITLE = {"view": "display and navigation", "visualstyle": "visual style", "mesh": "mesh conversion and loft", "dimension": "dimension style",
               "interface": "interface", "names": "name"}
COMMON_REST = "what the variable does to the drawing, the commands and the display, the interface that edits it, the values and defaults of the reference application, and equality of results with the reference application"
REST_TEXT = {g: COMMON_REST for g in GROUP_TITLE}


def esc(s):
    out = []
    for c in s:
        o = ord(c)
        if c == "\\":
            out.append("\\\\")
        elif c == '"':
            out.append('\\"')
        elif c == "?":
            out.append("\\?")  # no trigraphs
        elif 0x20 <= o <= 0x7E:
            out.append(c)
        else:
            out.append("\\%03o" % o if o < 256 else "?")
    return "".join(out)


def build():
    ROW_OUT = []
    data = ["// GENERATED by tools/xo/family_harness/gen_censusfortysix.py - do not edit; regenerate with the script.",
            "// Expected values come from the independent Python model in that script; nothing is taken from the code under test.",
            "#pragma once", "", '#include "../fam_censusfortysix_support.h"', "", "namespace %s {" % NS, ""]
    tests = ["// GENERATED by tools/xo/family_harness/gen_censusfortysix.py - do not edit; regenerate with the script.",
             "// One registered test per Register row; each runs only its own row's clauses from data/fam_censusfortysix_data.h through fam_censusfortysix_support.h.",
             '#include "data/fam_censusfortysix_data.h"', '#include "fam_censusfortysix_support.h"', '#include "test_registry.h"', ""]
    for k, (num, group, pname, tname) in enumerate(ROWS_SPEC):
        spec = [s for s in GROUPS[group] if s["name"] == pname][0]
        rid = "D8-AUTOCAD-CENSUS-" + num
        gt = GROUP_TITLE[group]
        meaning = MEANING[pname]
        c1cases = mk_declared(spec, group)
        clauses = []
        clauses.append(("c1", "the %s system variable %s is declared as %s: every declared value is accepted and stored in its canonical text (%d accepted texts), %d other texts are refused with a message that names %s and what is expected, a refusal leaves the stored value as it was, an unknown name is refused, and setting it changes no other variable" % (gt, pname, kind_text(spec), len(valid_probes(spec)), len(invalid_probes(spec)), pname), c1cases))
        clauses.append(("c2", "the variables save to text (one line per variable in declaration order, a backslash doubled) and load back to the same state, an unnamed variable takes its default, and a line without an equals sign, a blank line, an unknown or repeated name, a bad escape or a refused value is refused with the line number and leaves the state as it was; a load is one undo step", mk_save(spec, group)))
        clauses.append(("c3", "changes of %s are undone and redone one by one, a change after an undo clears redo, a repeated value and a refused change add no undo step, a reset is one undo step, and a batch of changes is all or nothing and one undo step" % pname, mk_undo(spec, group)))
        statement = ("Dino 8 provides the %s system variable, which holds or controls: %s. Narrowed to the settings table of the 2D drafting kernel (cad2d_census46 Table): the variable is declared as %s; "
                     "it accepts only declared values and stores them in one canonical text, refuses any other text with a message that names the variable and what is expected and leaves the value as it was; "
                     "the variables save to text and load back to the same state, and every change is one undo step that can be redone." % (pname, meaning, kind_text(spec)))
        reg = {"view": "ViewSettings", "visualstyle": "VisualStyleSettings", "mesh": "MeshSettings", "dimension": "DimensionSettings", "interface": "InterfaceSettings", "names": "NameSettings"}[group]
        op = "%s and Table" % reg
        short = "autocad" + num
        body, ncases, clause_out = [], 0, []
        for cid, ctext, cases in clauses:
            var = "k_%s_%s" % (short, cid)
            data.append("inline const std::vector<Case> %s = {" % var)
            for cs in cases:
                data.append('    {"%s", "%s", {%s}},' % (esc(cs.label), cs.group, ", ".join('{"%s", "%s", "%s", "%s"}' % (esc(o), esc(a), esc(b), esc(w)) for o, a, b, w in cs.steps)))
            data.append("};")
            data.append("")
            ncases += len(cases)
            body.append("  // clause: %s %s" % (rid, cid))
            body.append('  %s::RunClause("%s", "%s", %s::%s);' % (NS, rid, cid, NS, var))
            clause_out.append({"id": cid, "text": ctext})
        tests.append("D8_EXTRA_TEST(FamCensusFortySix%s) {" % tname)
        tests += body
        tests.append("}")
        tests.append("")
        split_id = "D8-AUTOCAD-SPLITB-%d" % (10001 + k)
        ROW_OUT.append({"id": rid, "test": "extra::FamCensusFortySix" + tname, "op": op, "statement": statement, "rest": REST_TEXT[group], "clauses": clause_out, "cases": ncases,
                        "corpus": "tables of %d cases in tools/xo/family_harness/gen_censusfortysix.py (independent Python model of the declared settings table), grouped into %d clauses" % (ncases, len(clause_out)),
                        "tolerance": {"class": "EXACT", "threshold": "exact text and count equality; reals compared as their canonical %.9g text; no numeric tolerance"}, "split_id": split_id, "group": group,
                        "notes": ("P2 census46 2026-12-31: census row rewritten into a measurable clause set and pinned by a table-driven family test (tests/extra/fam_censusfortysix_tests.cpp, data from "
                                  "tools/xo/family_harness/gen_censusfortysix.py) of the kernel code %s in cad2d_census46_values.h; statement narrowed to what the table pins; the part not pinned lives in %s; "
                                  "equality with the reference application's own results is not claimed." % (op, split_id))})
    data.append("}  // namespace %s" % NS)
    open(os.path.join(ROOT, "dino8-kernel/tests/extra/data/fam_censusfortysix_data.h"), "w", newline="\n").write("\n".join(data) + "\n")
    open(os.path.join(ROOT, "dino8-kernel/tests/extra/fam_censusfortysix_tests.cpp"), "w", newline="\n").write("\n".join(tests) + "\n")
    json.dump(ROW_OUT, open(os.path.join(ROOT, "tools/xo/family_harness/censusfortysix_rows.json"), "w"), indent=1)
    print("rows %d cases %d" % (len(ROW_OUT), sum(r["cases"] for r in ROW_OUT)))


if __name__ == "__main__":
    build()
