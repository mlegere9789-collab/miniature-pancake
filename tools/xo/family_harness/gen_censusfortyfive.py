#!/usr/bin/env python3
"""Generator of the censusfortyfive family: Revit census rows that name a parameter value type, a project information field, a level parameter, a
type parameter, a room parameter or a reference plane property.

Writes dino8-kernel/tests/extra/data/fam_censusfortyfive_data.h, dino8-kernel/tests/extra/fam_censusfortyfive_tests.cpp and
tools/xo/family_harness/censusfortyfive_rows.json.

The spec table below (names, kinds, ranges, choices, defaults) is Dino 8's own declaration, written here from the row text. The expected values come from
an independent Python model of a declared values table (class Model; dates are checked with the datetime module, text with plain character tests);
nothing calls the C++ under test. Standard library only (python 3.9). Run from the repository root:  python3 tools/xo/family_harness/gen_censusfortyfive.py
"""
import datetime
import json
import os
import re

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
NS = "fam_censusfortyfive"


# ------------------------------------------------------------------------------------------------------------------ spec table
def flag(n, d):
    return dict(name=n, kind="flag", lo=0, hi=0, ch=[], de="on" if d else "off", ml=False)


def count(n, lo, hi, d):
    return dict(name=n, kind="count", lo=lo, hi=hi, ch=[], de=str(d), ml=False)


def real(n, lo, hi, d):
    return dict(name=n, kind="real", lo=lo, hi=hi, ch=[], de="%.9g" % d, ml=False)


def choice(n, ch, d):
    assert d in ch
    return dict(name=n, kind="choice", lo=0, hi=0, ch=list(ch), de=d, ml=False)


def text(n, lo, hi, d, ml=False):
    return dict(name=n, kind="text", lo=lo, hi=hi, ch=[], de=d, ml=ml)


def url(n, hi):
    return dict(name=n, kind="url", lo=0, hi=hi, ch=[], de="", ml=False)


def date(n):
    return dict(name=n, kind="date", lo=0, hi=0, ch=[], de="", ml=False)


PARAMTYPE = [real("volume", 0, 1000000, 0), real("angle", -360, 360, 0), real("number", -1000000, 1000000, 0), count("integer", -1000000, 1000000, 0),
             choice("yes_no", ["no", "yes"], "no"), text("text", 0, 255, ""), choice("material", ["none", "concrete", "steel", "timber", "glass", "brick", "aluminium"], "none"),
             url("url", 255), choice("family_type", ["default_type", "small", "medium", "large"], "default_type"), text("multiline_text", 0, 1000, "", True),
             real("currency", 0, 100000000, 0), real("slope", -100, 100, 0), real("electrical_power", 0, 1000000, 0), real("hvac_airflow", 0, 100000, 0),
             real("piping_flow", 0, 100000, 0), real("structural_force", -10000000, 10000000, 0), real("energy", 0, 100000000, 0)]
PROJECTINFO = [text("client_name", 0, 120, ""), date("project_issue_date"), text("building_name", 0, 120, ""), text("organization_name", 0, 120, ""),
               text("organization_description", 0, 1000, "", True)]
LEVEL = [text("story_above", 0, 60, ""), flag("building_story", True), real("computation_height", 0, 1000, 0), flag("structural", False)]
TYPEPARAM = [text("mark", 0, 60, ""), text("comments", 0, 1000, "", True), text("type_comments", 0, 1000, "", True), text("description", 0, 255, ""),
             text("manufacturer", 0, 120, ""), text("model", 0, 120, ""), real("cost", 0, 100000000, 0), url("url", 255), text("assembly_description", 0, 255, ""),
             text("keynote", 0, 60, ""), choice("fire_rating", ["none", "minutes_30", "minutes_60", "minutes_90", "minutes_120", "minutes_180", "minutes_240"], "none")]
ROOM = [text("department", 0, 60, ""), text("occupant", 0, 60, ""), count("occupancy", 0, 100000, 0), text("base_finish", 0, 60, ""), text("ceiling_finish", 0, 60, ""),
        text("wall_finish", 0, 60, ""), text("floor_finish", 0, 60, ""), text("room_name", 1, 60, "Room"),
        choice("area_type", ["gross_building", "rentable", "circulation", "exterior"], "gross_building")]
REFPLANE = [flag("defines_origin", False), choice("is_reference", ["not_a_reference", "weak_reference", "strong_reference", "left", "center_left_right", "right"], "not_a_reference")]
GROUPS = {"paramtype": PARAMTYPE, "projectinfo": PROJECTINFO, "level": LEVEL, "typeparam": TYPEPARAM, "room": ROOM, "refplane": REFPLANE}

# (row number, group, value name, test name part, label from the row text)
ROWS_SPEC = []
for n, p, t, lab in [("1185", "volume", "Volume", "volume"), ("1186", "angle", "Angle", "angle"), ("1187", "number", "Number", "plain number"), ("1188", "integer", "Integer", "whole number"),
                     ("1189", "yes_no", "YesNo", "yes or no"), ("1190", "text", "Text", "text"), ("1191", "material", "Material", "material choice"), ("1192", "url", "Url", "web address"),
                     ("1193", "family_type", "FamilyType", "family type choice"), ("1194", "multiline_text", "MultilineText", "multiline text"), ("1195", "currency", "Currency", "currency"),
                     ("1196", "slope", "Slope", "slope"), ("1197", "electrical_power", "ElectricalPower", "electrical quantity"), ("1198", "hvac_airflow", "HvacAirflow", "HVAC quantity"),
                     ("1199", "piping_flow", "PipingFlow", "piping quantity"), ("1200", "structural_force", "StructuralForce", "structural quantity"), ("1201", "energy", "Energy", "energy quantity")]:
    ROWS_SPEC.append((n, "paramtype", p, "ParameterType" + t, lab))
for n, p, t, lab in [("2340", "client_name", "ClientName", "client name"), ("2341", "project_issue_date", "IssueDate", "project issue date"), ("2342", "building_name", "BuildingName", "building name"),
                     ("2343", "organization_name", "OrganizationName", "organization name"), ("2344", "organization_description", "OrganizationDescription", "organization description")]:
    ROWS_SPEC.append((n, "projectinfo", p, "ProjectInformation" + t, lab))
for n, p, t, lab in [("2352", "story_above", "StoryAbove", "story above"), ("2353", "building_story", "BuildingStory", "building story"),
                     ("2354", "computation_height", "ComputationHeight", "computation height"), ("2355", "structural", "Structural", "structural")]:
    ROWS_SPEC.append((n, "level", p, "Level" + t, lab))
for n, p, t, lab in [("2359", "mark", "Mark", "mark"), ("2360", "comments", "Comments", "comments"), ("2361", "type_comments", "TypeComments", "type comments"),
                     ("2362", "description", "Description", "description"), ("2363", "manufacturer", "Manufacturer", "manufacturer"), ("2364", "model", "Model", "model"),
                     ("2365", "cost", "Cost", "cost"), ("2366", "url", "Url", "web link"), ("2367", "assembly_description", "AssemblyDescription", "assembly description"),
                     ("2368", "keynote", "Keynote", "keynote"), ("2369", "fire_rating", "FireRating", "fire rating")]:
    ROWS_SPEC.append((n, "typeparam", p, "TypeParameter" + t, lab))
for n, p, t, lab in [("2376", "department", "Department", "department"), ("2377", "occupant", "Occupant", "occupant"), ("2378", "occupancy", "Occupancy", "occupancy"),
                     ("2379", "base_finish", "BaseFinish", "base finish"), ("2380", "ceiling_finish", "CeilingFinish", "ceiling finish"), ("2381", "wall_finish", "WallFinish", "wall finish"),
                     ("2382", "floor_finish", "FloorFinish", "floor finish"), ("2384", "room_name", "RoomName", "room name"), ("2385", "area_type", "AreaType", "area type")]:
    ROWS_SPEC.append((n, "room", p, "Room" + t, lab))
for n, p, t, lab in [("1210", "defines_origin", "DefinesOrigin", "defines origin"), ("1211", "is_reference", "IsReferenceStrong", "strong reference"),
                     ("1212", "is_reference", "IsReferenceWeak", "weak reference"), ("1213", "is_reference", "IsReferenceNone", "not a reference"),
                     ("1214", "is_reference", "IsReferenceLeft", "left reference position"), ("1215", "is_reference", "IsReferenceCentre", "centre reference position")]:
    ROWS_SPEC.append((n, "refplane", p, "ReferencePlane" + t, lab))
NAMED_CHOICE = {"1211": "strong_reference", "1212": "weak_reference", "1213": "not_a_reference", "1214": "left", "1215": "center_left_right"}


# ------------------------------------------------------------------------------------------------------------------ the independent model
def fmt(x):
    return "%.9g" % x


def printable(t, ml):
    return all(0x20 <= ord(c) <= 0x7E or (ml and c == "\n") for c in t)


def valid_url(t, hi):
    m = re.match(r"https?://", t)
    return bool(m) and len(t) <= hi and len(t) > m.end() and all(0x20 < ord(c) < 0x7F for c in t[m.end():])


def valid_date(t):
    if not re.fullmatch(r"[0-9]{4}-[0-9]{2}-[0-9]{2}", t):
        return False
    y, m, d = int(t[:4]), int(t[5:7]), int(t[8:])
    if not 1900 <= y <= 2100:
        return False
    try:
        datetime.date(y, m, d)
    except ValueError:
        return False
    return True


def conv(spec, t):
    """-> (True, canonical) or (False, message)"""
    k, n = spec["kind"], spec["name"]
    if k == "flag":
        return (True, t) if t in ("on", "off") else (False, n + ": expected on or off")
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
        if spec["lo"] <= len(t) <= spec["hi"] and printable(t, spec["ml"]):
            return True, t
        return False, "%s: expected printable text of %s to %s characters%s" % (n, fmt(spec["lo"]), fmt(spec["hi"]), " (line breaks allowed)" if spec["ml"] else "")
    if k == "url":
        if t == "" or valid_url(t, spec["hi"]):
            return True, t
        return False, "%s: expected nothing or an http:// or https:// address of at most %s characters without spaces" % (n, fmt(spec["hi"]))
    if k == "date":
        if t == "" or valid_date(t):
            return True, t
        return False, n + ": expected nothing or a date written YYYY-MM-DD from 1900 to 2100"
    if t in spec["ch"]:
        return True, t
    return False, n + ": expected one of " + ", ".join(spec["ch"])


def esc_line(v):
    return v.replace("\\", "\\\\").replace("\n", "\\n")


def unesc_line(v):
    out, k = "", 0
    while k < len(v):
        if v[k] != "\\":
            out += v[k]
            k += 1
            continue
        if k + 1 >= len(v) or v[k + 1] not in "\\n":
            return None
        out += "\\" if v[k + 1] == "\\" else "\n"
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
                return "no:unknown value: " + n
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
                return "no:" + where + "unknown value: " + n
            if n in seen:
                return "no:" + where + "repeated value: " + n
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
    if k == "flag":
        return [spec["de"], "off" if spec["de"] == "on" else "on"]
    if k == "choice":
        return [spec["de"]] + [c for c in spec["ch"] if c != spec["de"]]
    if k == "text":
        vals = [spec["de"], "Alpha 1", "x" * spec["lo"] if spec["lo"] else "Beta~2", "Gamma" + SYMBOLS[:6]]
        if spec["ml"]:
            vals.append("first\nsecond")
        return list(dict.fromkeys(vals))
    if k == "url":
        return ["", "http://a", "https://example.org/a?b=c#d", "http://x.y/" + "z" * 5]
    if k == "date":
        return ["", "2024-02-29", "1999-12-31", "2100-01-01"]
    if k == "count":
        vals = [spec["de"], str(spec["lo"]), str(spec["hi"]), str((spec["lo"] + spec["hi"]) // 2)]
    else:
        vals = [spec["de"], fmt(spec["lo"]), fmt(spec["hi"]), fmt((spec["lo"] + spec["hi"]) / 2.0)]
    return list(dict.fromkeys(vals))


def valid_probes(spec):
    """texts that must be accepted"""
    k = spec["kind"]
    if k == "flag":
        return ["on", "off"]
    if k == "choice":
        return list(spec["ch"])
    if k == "text":
        out = [spec["de"], "a" * spec["lo"] if spec["lo"] else "", "Alpha 1", "b" * spec["hi"], "c" * (spec["hi"] - 1), "c" * (spec["lo"] + 1), SYMBOLS[:min(len(SYMBOLS), spec["hi"])], "~", " "]
        if spec["ml"]:
            out += ["line1\nline2", "\n", "a\n\nb", "tail\n", "back\\slash\\n"]
        return list(dict.fromkeys(out))
    if k == "url":
        h = spec["hi"]
        return ["", "http://a", "https://a", "https://example.org/a?b=c#d", "http://" + "a" * (h - 7), "https://" + "a" * (h - 8), "http://a.b/~c", "http://!"]
    if k == "date":
        return ["", "2024-02-29", "2000-02-29", "1900-01-01", "2100-12-31", "2023-02-28", "2024-04-30", "2024-12-31", "1999-12-31", "2024-01-31", "2024-03-31", "2024-05-31", "2024-07-31", "2024-08-31", "2024-10-31", "2024-06-30", "2024-09-30", "2024-11-30", "2023-02-01"]
    lo, hi = spec["lo"], spec["hi"]
    if k == "count":
        mid = str((lo + hi) // 2)
        out = [spec["de"], str(lo), str(hi), mid, str(lo + 1), str(hi - 1), "0" * (9 - len(mid)) + mid if len(mid) < 9 else mid]
        if lo < 0:
            out.append("-" + str(abs(lo)))
        if lo <= 0:
            out += ["-0", "-" + "0" * 9]
        nines = max(int("9" * j) for j in range(1, 8) if int("9" * j) <= hi)
        out.append(str(nines))
        return list(dict.fromkeys(out))
    out = [spec["de"], fmt(lo), fmt(hi), fmt((lo + hi) / 2.0), "%.1f" % hi, "1e0", "1E0", "+1", "1e+0", "2.5e-1", "1.23456789123", "0.987654321987",
           "%.12g" % (lo + (hi - lo) * 0.001), "%.12g" % (hi - (hi - lo) * 0.001)]
    if lo <= 0 <= hi:
        out += ["-0", "0.0"]
    return list(dict.fromkeys(out))


def invalid_probes(spec):
    k = spec["kind"]
    if k == "flag":
        return ["ON", "yes", "1", "true", "", " on", "on ", "of"]
    if k == "choice":
        c0 = spec["ch"][0]
        return [c0.upper(), c0 + " ", " " + c0, "", "other", c0[:-1], c0 + "x"]
    if k == "text":
        out = ["z" * (spec["hi"] + 1), "tab\there", "bell\007", "del\177", "caf\303\251", "\200"]
        if not spec["ml"]:
            out += ["two\nlines", "\n"]
        else:
            out += ["cr\rhere", "a" * (spec["hi"]) + "\n"]
        if spec["lo"] > 0:
            out.append("a" * (spec["lo"] - 1))
        return out
    if k == "url":
        h = spec["hi"]
        return ["ftp://a", "http://", "https://", "http:/a", "http://a b", "HTTP://a", " http://a", "http://a\177", "http://a\tb", "http://caf\303\251", "httpx://a", "http//a", "www.a.b",
                "http://" + "a" * (h - 6), "https://" + "a" * (h - 7), "http://a\nb"]
    if k == "date":
        return ["1900-00-01", "2023-02-29", "2100-02-29", "1899-12-31", "2101-01-01", "2024-13-01", "2024-04-31", "2024-4-1", "2024/04/01", "20240401", "2024-04-1x", " 2024-01-01",
                "2024-01-011", "2024-01-00", "2024-01101", "202401-011", "2024-01-1", "2024-1-011", "2024-01-0", "1900-02-29", "0000-01-01", "2024-02-30", "2024-06-31", "2024-09-31", "2024-11-31", "2024-01-32", "abcd-ef-gh", "2024-01-01 "]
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
    r.do("set", spec["name"].upper(), pool(spec)[1])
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
    r.do("set", spec["name"], valid_probes(spec)[-1] if spec["kind"] in ("text", "url") else alt)
    r.do("save")
    r.do("reset")
    saved = r.m.save()
    r.m.cur = dict(r.m.cur)
    # load the text saved before the reset: rebuild it from a second model run
    r2 = Rec("x", group)
    for s in specs:
        r2.m.many([(s["name"], pool(s)[1])])
    r2.m.many([(spec["name"], valid_probes(spec)[-1] if spec["kind"] in ("text", "url") else alt)])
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
        for label, t in (("symbols and a backslash", SYMBOLS[:min(len(SYMBOLS), spec["hi"])]), ("a backslash before n", "a\\nb"), ("a trailing backslash", "ab\\"), ("two backslashes", "\\\\")):
            r = Rec("round trip: " + label, group)
            r.do("set", spec["name"], t)
            text = r.do("save")
            r.do("reset")
            r.do("load", text)
            r.do("get", spec["name"])
            cases.append(r)
        if spec["ml"]:
            r = Rec("round trip: line breaks", group)
            r.do("set", spec["name"], "a\nb\n\nc\n")
            text = r.do("save")
            r.do("reset")
            r.do("load", text)
            r.do("get", spec["name"])
            r.do("load", spec["name"] + "=a\nb\n")
            r.do("load", spec["name"] + "=a\\nb\n")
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
def kind_text(s):
    k = s["kind"]
    if k == "flag":
        return "an on/off flag with default %s" % s["de"]
    if k == "count":
        return "a whole number from %d to %d with default %s" % (s["lo"], s["hi"], s["de"])
    if k == "real":
        return "a number from %s to %s with default %s" % (fmt(s["lo"]), fmt(s["hi"]), s["de"])
    if k == "text":
        return "printable ASCII text of %d to %d characters%s with default %s" % (s["lo"], s["hi"], " (line breaks allowed)" if s["ml"] else "", "empty" if s["de"] == "" else repr(s["de"]))
    if k == "url":
        return "empty or an http:// or https:// address of at most %d characters without spaces, default empty" % s["hi"]
    if k == "date":
        return "empty or a Gregorian calendar date written YYYY-MM-DD from 1900 to 2100, default empty"
    return "one of %s with default %s" % (", ".join(s["ch"]), s["de"])


GROUP_TITLE = {"paramtype": "parameter value type", "projectinfo": "project information field", "level": "level parameter", "typeparam": "type parameter",
               "room": "room parameter", "refplane": "reference plane property"}
REST_TEXT = {
    "paramtype": "the parameter dialogs and the families that carry the parameter, units and unit conversion of the quantity, the full value domain of the reference application's type, and equality of results with the reference application",
    "projectinfo": "the project information dialog and the places the field is printed (titleblocks, schedules), the effect of the value on other parts of the model, and equality of results with the reference application",
    "level": "the effect of the value on levels in views, on room volumes and on structure, the interface that edits it, and equality of results with the reference application",
    "typeparam": "the effect of the value in schedules, tags and keynote legends, the library of keynote and assembly code lists, the interface that edits it, and equality of results with the reference application",
    "room": "the effect of the value on schedules, tags, colour schemes and room finishes drawings, the interface that edits it, and equality of results with the reference application",
    "refplane": "the use of a reference plane for snapping, dimensions and the family origin in the drawing and editing tools, the interface that edits it, and equality of results with the reference application",
}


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


def utf8(s):
    return s  # all probe texts hold code points below 256 written as single bytes


def build():
    ROW_OUT = []
    data = ["// GENERATED by tools/xo/family_harness/gen_censusfortyfive.py - do not edit; regenerate with the script.",
            "// Expected values come from the independent Python model in that script; nothing is taken from the code under test.",
            "#pragma once", "", '#include "../fam_censusfortyfive_support.h"', "", "namespace %s {" % NS, ""]
    tests = ["// GENERATED by tools/xo/family_harness/gen_censusfortyfive.py - do not edit; regenerate with the script.",
             "// One registered test per Register row; each runs only its own row's clauses from data/fam_censusfortyfive_data.h through fam_censusfortyfive_support.h.",
             '#include "data/fam_censusfortyfive_data.h"', '#include "fam_censusfortyfive_support.h"', '#include "test_registry.h"', ""]
    for k, (num, group, pname, tname, label) in enumerate(ROWS_SPEC):
        spec = [s for s in GROUPS[group] if s["name"] == pname][0]
        rid = "D8-REVIT-CENSUS-" + num
        gt = GROUP_TITLE[group]
        named = NAMED_CHOICE.get(num)
        extra_c1 = ""
        c1cases = mk_declared(spec, group)
        if named:
            r = Rec("the named choice %s" % named, group)
            r.do("set", pname, named)
            r.do("get", pname)
            r.do("set", pname, named.upper())
            r.do("get", pname)
            r.do("set", pname, named + " ")
            r.do("get", pname)
            c1cases.append(r)
            extra_c1 = "; the choice %s is declared and accepted" % named
        clauses = []
        clauses.append(("c1", "the %s %s is declared as %s: every declared value is accepted and stored in its canonical text (%d accepted texts), %d other texts are refused with a message that names %s and what is expected, a refusal leaves the stored value as it was, an unknown name is refused, and setting it changes no other value%s" % (gt, pname, kind_text(spec), len(valid_probes(spec)), len(invalid_probes(spec)), pname, extra_c1), c1cases))
        clauses.append(("c2", "the values save to text (one line per value in declaration order, a line break written as backslash n and a backslash doubled) and load back to the same state, an unnamed value takes its default, and a line without an equals sign, a blank line, an unknown or repeated name, a bad escape or a refused value is refused with the line number and leaves the state as it was; a load is one undo step", mk_save(spec, group)))
        clauses.append(("c3", "changes of %s are undone and redone one by one, a change after an undo clears redo, a repeated value and a refused change add no undo step, a reset is one undo step, and a batch of changes is all or nothing and one undo step" % pname, mk_undo(spec, group)))
        statement = ("Dino 8 %s %s (kernel declared_values): declared as %s%s; it accepts only declared values and stores them in one canonical text, refuses any other text with a message that names the value and what is expected and leaves the value as it was; "
                     "the values save to text and load back to the same state, and every change is one undo step that can be redone." % (gt, pname, kind_text(spec), extra_c1))
        reg = {"paramtype": "ParameterTypeValues", "projectinfo": "ProjectInformationValues", "level": "LevelValues", "typeparam": "TypeParameterValues", "room": "RoomValues", "refplane": "ReferencePlaneValues"}[group]
        op = "%s and Table" % reg
        short = "revit" + num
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
        tests.append("D8_EXTRA_TEST(FamCensusFortyFive%s) {" % tname)
        tests += body
        tests.append("}")
        tests.append("")
        split_id = "D8-REVIT-SPLITB-%d" % (9901 + k)
        ROW_OUT.append({"id": rid, "test": "extra::FamCensusFortyFive" + tname, "op": op, "statement": statement, "rest": REST_TEXT[group], "clauses": clause_out, "cases": ncases,
                        "corpus": "tables of %d cases in tools/xo/family_harness/gen_censusfortyfive.py (independent Python model of the declared values table; dates checked with the datetime module), grouped into %d clauses" % (ncases, len(clause_out)),
                        "tolerance": {"class": "EXACT", "threshold": "exact text, flag and count equality; reals compared as their canonical %.9g text; no numeric tolerance"}, "split_id": split_id, "group": group,
                        "notes": ("P2 census45 2026-12-31: census row rewritten into a measurable clause set and pinned by a table-driven family test (tests/extra/fam_censusfortyfive_tests.cpp, data from "
                                  "tools/xo/family_harness/gen_censusfortyfive.py) of the kernel code %s in sq45_declared_values.h; statement narrowed to what the table pins; the part not pinned lives in %s; "
                                  "equality with the reference application's own results is not claimed." % (op, split_id))})
    data.append("}  // namespace %s" % NS)
    open(os.path.join(ROOT, "dino8-kernel/tests/extra/data/fam_censusfortyfive_data.h"), "w", newline="\n").write("\n".join(data) + "\n")
    open(os.path.join(ROOT, "dino8-kernel/tests/extra/fam_censusfortyfive_tests.cpp"), "w", newline="\n").write("\n".join(tests) + "\n")
    json.dump(ROW_OUT, open(os.path.join(ROOT, "tools/xo/family_harness/censusfortyfive_rows.json"), "w"), indent=1)
    print("rows %d cases %d" % (len(ROW_OUT), sum(r["cases"] for r in ROW_OUT)))


if __name__ == "__main__":
    build()
