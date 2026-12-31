#!/usr/bin/env python3
"""Generator of the censusthirtyfour family: Revit census rows that name a setting (view template include flags, view cube, scripting editor,
print setup and schedule display options).

Writes dino8-kernel/tests/extra/data/fam_censusthirtyfour_data.h, dino8-kernel/tests/extra/fam_censusthirtyfour_tests.cpp and
tools/xo/family_harness/censusthirtyfour_rows.json.

The spec table below (names, kinds, ranges, choices, defaults) is Dino 8's own declaration, written here from the row text. The expected values
come from an independent Python model of a declared settings table (class Model) and from a closed-form schedule layout (schedule_lines); nothing
calls the C++ under test. Standard library only (python 3.9). Run from the repository root:  python3 tools/xo/family_harness/gen_censusthirtyfour.py
"""
import json
import os
import re

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
NS = "fam_censusthirtyfour"


# ------------------------------------------------------------------------------------------------------------------ spec table
def flag(n, d):
    return dict(name=n, kind="flag", lo=0, hi=0, ch=[], de="on" if d else "off")


def count(n, lo, hi, d):
    return dict(name=n, kind="count", lo=lo, hi=hi, ch=[], de=str(d))


def real(n, lo, hi, d):
    return dict(name=n, kind="real", lo=lo, hi=hi, ch=[], de="%.9g" % d)


def choice(n, ch, d):
    assert d in ch
    return dict(name=n, kind="choice", lo=0, hi=0, ch=list(ch), de=d)


VT = [
    count("model_category_overrides", 0, 500, 0), count("annotation_category_overrides", 0, 500, 0), count("analytical_category_overrides", 0, 500, 0),
    count("import_category_overrides", 0, 500, 0), count("filter_overrides", 0, 200, 0), count("workset_overrides", 0, 200, 0), count("link_overrides", 0, 200, 0),
    choice("model_display", ["wireframe", "hidden", "shaded", "flat", "realistic"], "shaded"), flag("shadows", False), flag("sketchy_lines", False),
    choice("lighting", ["none", "sun", "artificial", "both"], "sun"), real("exposure", -5, 5, 0), flag("depth_cueing", False),
    choice("detail_level", ["coarse", "medium", "fine"], "medium"), count("scale", 1, 10000, 100), real("view_range_cut_height", 0, 10, 1.2),
    choice("phase_filter", ["show_all", "show_new", "show_existing", "show_demolished"], "show_all"),
    choice("discipline", ["architecture", "structure", "mechanical", "electrical", "plumbing", "coordination"], "coordination"),
    choice("underlay_orientation", ["look_down", "look_up"], "look_down"), choice("far_clipping", ["none", "clip_without_line", "clip_with_line"], "none"),
    choice("parts_visibility", ["parts", "original", "both"], "original"), choice("show_hidden_lines", ["by_discipline", "all", "none"], "by_discipline"),
    choice("color_scheme_location", ["background", "foreground"], "background"), choice("color_scheme", ["none", "rooms", "areas", "departments"], "none"),
    flag("system_color_schemes", False), choice("analysis_display_style", ["none", "surface", "markers", "vectors"], "none"), flag("sun_path", False),
    choice("orientation", ["project_north", "true_north"], "project_north"), choice("visible_in_option", ["primary_only", "all_options"], "primary_only"),
]
VIEWCUBE = [flag("show_cube", True), flag("show_compass", True), choice("screen_position", ["top_right", "top_left", "bottom_right", "bottom_left"], "top_right"),
            choice("size", ["tiny", "small", "normal", "large"], "normal"), count("inactive_opacity", 0, 100, 50), flag("snap_to_closest", True),
            flag("keep_upright", True), flag("orient_to_view", True)]
SCRIPTING = [flag("show_run_preview", False), flag("show_edges", False), flag("isolate_selected", False), count("render_precision", 1, 1000, 128),
             count("backup_interval", 1, 1440, 60), choice("python_engine", ["classic", "modern"], "modern"), flag("show_preview_bubbles", True),
             choice("connector_type", ["curved", "polyline"], "curved")]
PRINT = [choice("paper_size", ["a4", "a3", "a2", "a1", "a0", "letter", "tabloid"], "a4"), choice("orientation", ["portrait", "landscape"], "landscape"),
         choice("paper_placement", ["center", "offset"], "center"), choice("hidden_line_views", ["vector", "raster"], "vector"), count("zoom_percent", 25, 400, 100),
         choice("raster_quality", ["low", "general", "high", "presentation"], "general"), choice("colors", ["color", "gray_scale", "black_lines"], "color")]
SCHEDULE = [flag("itemize_every_instance", True), flag("grand_totals", False), flag("grid_lines", True), flag("outline", False), flag("show_title", True),
            flag("show_headers", True), flag("blank_row_before_data", False), flag("totals_only", False)]
GROUPS = {"viewtemplate": VT, "viewcube": VIEWCUBE, "scripting": SCRIPTING, "print": PRINT, "schedule": SCHEDULE}

# (row id number, group, setting name, test name, label from the row text, one-clause effect text for the narrowed statement)
ROWS_SPEC = []
VT_ROWS = [("0598", "model_category_overrides", "ModelCategoryOverrides", "model category overrides"), ("0599", "annotation_category_overrides", "AnnotationCategoryOverrides", "annotation category overrides"),
           ("0600", "analytical_category_overrides", "AnalyticalCategoryOverrides", "analytical category overrides"), ("0601", "import_category_overrides", "ImportCategoryOverrides", "import category overrides"),
           ("0602", "filter_overrides", "FilterOverrides", "filter overrides"), ("0603", "workset_overrides", "WorksetOverrides", "workset overrides"),
           ("0604", "link_overrides", "LinkOverrides", "link overrides"), ("0605", "model_display", "ModelDisplay", "model display"), ("0606", "shadows", "Shadows", "shadows"),
           ("0607", "sketchy_lines", "SketchyLines", "sketchy lines"), ("0608", "lighting", "Lighting", "lighting"), ("0609", "exposure", "Exposure", "exposure"),
           ("0610", "depth_cueing", "DepthCueing", "depth cueing"), ("0611", "detail_level", "DetailLevel", "detail level"), ("0612", "scale", "Scale", "scale"),
           ("0613", "view_range_cut_height", "ViewRange", "view range"), ("0614", "phase_filter", "PhaseFilter", "phase filter"), ("0615", "discipline", "Discipline", "discipline"),
           ("0616", "underlay_orientation", "UnderlayOrientation", "underlay orientation"), ("0617", "far_clipping", "FarClipping", "far clipping"),
           ("0618", "parts_visibility", "PartsVisibility", "parts visibility"), ("0619", "show_hidden_lines", "ShowHiddenLines", "hidden lines"),
           ("0620", "color_scheme_location", "ColorSchemeLocation", "colour scheme location"), ("0621", "color_scheme", "ColorSchemeName", "colour scheme"),
           ("0622", "system_color_schemes", "SystemColorSchemes", "system colour schemes"), ("0623", "analysis_display_style", "AnalysisDisplayStyle", "analysis display style"),
           ("0624", "sun_path", "SunPath", "sun path"), ("0625", "orientation", "Orientation", "orientation"), ("0626", "visible_in_option", "VisibleInOption", "visible in option")]
for n, p, t, lab in VT_ROWS:
    ROWS_SPEC.append((n, "viewtemplate", p, "ViewTemplate" + t, lab))
for n, p, t, lab in [("1150", "show_cube", "ShowCube", "show the view cube"), ("1151", "show_compass", "ShowCompass", "show the compass"),
                     ("1152", "screen_position", "ScreenPosition", "on screen position"), ("1153", "size", "Size", "size"),
                     ("1154", "inactive_opacity", "InactiveOpacity", "inactive opacity"), ("1155", "snap_to_closest", "SnapToClosest", "snap to closest view"),
                     ("1156", "keep_upright", "KeepUpright", "keep scene upright"), ("1157", "orient_to_view", "OrientToView", "orient to view")]:
    ROWS_SPEC.append((n, "viewcube", p, "ViewCube" + t, lab))
for n, p, t, lab in [("1877", "show_run_preview", "ShowRunPreview", "show run preview"), ("1878", "show_edges", "ShowEdges", "show edges"),
                     ("1879", "isolate_selected", "IsolateSelected", "isolate selected geometry"), ("1880", "render_precision", "RenderPrecision", "render precision"),
                     ("1883", "backup_interval", "BackupInterval", "backup interval"), ("1884", "python_engine", "PythonEngine", "default python engine"),
                     ("1885", "show_preview_bubbles", "ShowPreviewBubbles", "show preview bubbles"), ("1886", "connector_type", "ConnectorType", "connector type")]:
    ROWS_SPEC.append((n, "scripting", p, "ScriptEditor" + t, lab))
for n, p, t, lab in [("1090", "paper_size", "PaperSize", "paper size"), ("1091", "orientation", "Orientation", "orientation"), ("1092", "paper_placement", "PaperPlacement", "paper placement"),
                     ("1093", "hidden_line_views", "HiddenLineViews", "hidden line views"), ("1094", "zoom_percent", "ZoomPercent", "zoom"),
                     ("1097", "raster_quality", "RasterQuality", "raster quality"), ("1098", "colors", "Colors", "colours")]:
    ROWS_SPEC.append((n, "print", p, "PrintSetup" + t, lab))
for n, p, t, lab in [("1326", "itemize_every_instance", "ItemizeEveryInstance", "itemize every instance"), ("1327", "grand_totals", "GrandTotals", "grand totals"),
                     ("1329", "grid_lines", "GridLines", "grid lines"), ("1330", "outline", "Outline", "outline"), ("1332", "show_title", "ShowTitle", "show title"),
                     ("1333", "show_headers", "ShowHeaders", "show headers"), ("1334", "blank_row_before_data", "BlankRowBeforeData", "blank row before data"),
                     ("1349", "totals_only", "TotalsOnly", "totals only")]:
    ROWS_SPEC.append((n, "schedule", p, "ScheduleDisplay" + t, lab))


# ------------------------------------------------------------------------------------------------------------------ the independent model
def conv(spec, text):
    """-> (True, canonical) or (False, message)"""
    k, n = spec["kind"], spec["name"]
    if k == "flag":
        if text in ("on", "off"):
            return True, text
        return False, n + ": expected on or off"
    if k == "count":
        if re.fullmatch(r"-?[0-9]{1,9}", text) and spec["lo"] <= int(text) <= spec["hi"]:
            return True, str(int(text))
        return False, "%s: expected a whole number from %.9g to %.9g" % (n, spec["lo"], spec["hi"])
    if k == "real":
        v = None
        if re.fullmatch(r"[0-9.+\-eE]+", text):
            try:
                v = float(text)
            except ValueError:
                v = None
        if v is not None and v == v and abs(v) != float("inf") and spec["lo"] <= v <= spec["hi"]:
            return True, "%.9g" % (0.0 if v == 0 else v)
        return False, "%s: expected a number from %.9g to %.9g" % (n, spec["lo"], spec["hi"])
    if text in spec["ch"]:
        return True, text
    return False, n + ": expected one of " + ", ".join(spec["ch"])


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
        return "".join("%s=%s\n" % (n, self.cur[n]) for n in self.order)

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
            ok, c = conv(self.specs[n], t)
            if not ok:
                return "no:" + where + c
            new[n] = c
        self.commit(new)
        return "ok"


def schedule_lines(opt, title, items):
    sep = " | " if opt["grid_lines"] == "on" else "  "
    out = []
    if opt["show_title"] == "on":
        out.append(title)
    if opt["show_headers"] == "on":
        out.append("Type" + sep + "Count")
    if opt["totals_only"] != "on":
        if opt["blank_row_before_data"] == "on":
            out.append(sep)
        if opt["itemize_every_instance"] == "on":
            rows = [(t, q) for t, q in items]
        else:
            rows = []
            for t, q in items:
                for k, r in enumerate(rows):
                    if r[0] == t:
                        rows[k] = (t, r[1] + q)
                        break
                else:
                    rows.append((t, q))
        out += ["%s%s%d" % (t, sep, q) for t, q in rows]
    if opt["grand_totals"] == "on":
        out.append("Total%s%d" % (sep, sum(q for t, q in items)))
    if opt["outline"] == "on":
        w = max([len(x) for x in out] or [0])
        out = ["-" * w] + out + ["-" * w]
    return out


# ------------------------------------------------------------------------------------------------------------------ cases
class Rec:
    """records steps for one case and fills the expected text from the Python models"""

    def __init__(self, label, group):
        self.label, self.group = label, group
        self.steps = []
        specs = GROUPS[group]
        self.m = {"v": Model(specs), "t": Model(specs), "i": Model(includes(specs) if group == "viewtemplate" else [])}

    def do(self, op, a="", b=""):
        tgt, name = op.split(".") if "." in op else ("", op)
        want = ""
        if name == "set":
            want = self.m[tgt].many([(a, b)])
        elif name == "many":
            want = self.m[tgt].many([tuple(x.split("=", 1)) for x in a.split(";")])
        elif name == "get":
            want = self.m[tgt].cur.get(a, "")
        elif name == "save":
            want = self.m[tgt].save()
        elif name == "load":
            want = self.m[tgt].load(a)
        elif name == "undo":
            want = self.m[tgt].undo()
        elif name == "redo":
            want = self.m[tgt].redo()
        elif name == "reset":
            want = self.m[tgt].reset()
        elif name == "apply":
            ch = [(n, self.m["t"].cur[n]) for n in self.m["v"].order if self.m["i"].cur[n] == "on"]
            want = self.m["v"].many(ch)
        elif name == "sched":
            items = [(x.split(":")[0], int(x.split(":")[1])) for x in b.split(",") if x]
            want = "\n".join(schedule_lines(self.m["v"].cur, a, items))
        self.steps.append((op, a, b, want))
        return want


def includes(specs):
    return [flag(s["name"], False) for s in specs]


def pool(spec):
    """distinct valid canonical values, the default first"""
    k = spec["kind"]
    if k == "flag":
        return [spec["de"], "off" if spec["de"] == "on" else "on"]
    if k == "choice":
        return [spec["de"]] + [c for c in spec["ch"] if c != spec["de"]]
    if k == "count":
        vals = [spec["de"], str(spec["lo"]), str(spec["hi"]), str((spec["lo"] + spec["hi"]) // 2)]
    else:
        vals = [spec["de"], "%.9g" % spec["lo"], "%.9g" % spec["hi"], "%.9g" % ((spec["lo"] + spec["hi"]) / 2.0)]
    out = []
    for v in vals:
        if v not in out:
            out.append(v)
    return out


def view_value(spec):
    return pool(spec)[1]


def tmpl_value(spec):
    p = pool(spec)
    return p[2] if len(p) > 2 else p[0]


def valid_probes(spec):
    """(text, canonical) texts that must be accepted"""
    k = spec["kind"]
    if k == "flag":
        return [("on", "on"), ("off", "off")]
    if k == "choice":
        return [(c, c) for c in spec["ch"]]
    out = [(v, v) for v in pool(spec)]
    if k == "count":
        mid = str((spec["lo"] + spec["hi"]) // 2)
        out += [("0" * (9 - len(mid)) + mid, mid), ("0" * (8 - len(mid)) + mid if len(mid) < 8 else mid, mid), ("-%d" % abs(spec["lo"]) if spec["lo"] <= 0 else "%d" % spec["lo"], "0" if spec["lo"] <= 0 else str(spec["lo"]))]
        nines = max(int("9" * k) for k in range(1, 6) if int("9" * k) <= spec["hi"])
        out.append((str(nines), str(nines)))
        if spec["lo"] <= 0:
            out.append(("-" + "0" * 9, "0"))
    else:
        assert spec["lo"] <= 1 <= spec["hi"]
        out += [("%.1f" % spec["hi"], "%.9g" % spec["hi"]), ("1e0", "1"), ("1E0", "1"), ("+1", "1"), ("1e+0", "1"), ("2.5e-1", "0.25"),
                ("1.23456789123", "1.23456789"), ("0.987654321987", "0.987654322")]
        if spec["lo"] <= 0 <= spec["hi"]:
            out += [("-0", "0"), ("0.0", "0")]
        out += [("%.9g" % (spec["hi"] - 1e-6), "%.9g" % (spec["hi"] - 1e-6)), ("%.9g" % (spec["lo"] + 1e-6), "%.9g" % (spec["lo"] + 1e-6))]
    return out


def invalid_probes(spec):
    k = spec["kind"]
    if k == "flag":
        return ["ON", "yes", "1", "true", "", " on", "on ", "of"]
    if k == "choice":
        c0 = spec["ch"][0]
        return [c0.upper(), c0 + " ", " " + c0, "", "other", c0[:-1], c0 + "x"]
    lo, hi = spec["lo"], spec["hi"]
    if k == "count":
        mid = str((spec["lo"] + spec["hi"]) // 2)
        return [str(lo - 1), str(hi + 1), "1.5", "", "abc", "+" + mid, "1e2", " " + mid, mid + " ", "0x10", "0" * (10 - len(mid)) + mid, "-", "--1", "-" + "0" * 10]
    return ["%.9g" % (lo - 0.001), "%.9g" % (hi + 0.001), "%.9g" % (lo - 1e-6), "%.9g" % (hi + 1e-6), "", "abc", "nan", "inf", "-inf", "0x1", "1,5", " 1", "1 ", ".", "1e", "--1"]


def mk_declared(spec, group):
    cases = []
    valid = {c for _, c in valid_probes(spec)} | {t for t, _ in valid_probes(spec)}
    assert not (set(invalid_probes(spec)) & valid), spec["name"]
    r = Rec("defaults", group)
    for s in GROUPS[group]:
        r.do("v.get", s["name"])
    r.do("v.get", "no_such_setting")
    cases.append(r)
    for text, _ in valid_probes(spec):
        r = Rec("accepts %r" % text, group)
        r.do("v.set", spec["name"], text)
        r.do("v.get", spec["name"])
        for s in GROUPS[group]:
            if s["name"] != spec["name"]:
                r.do("v.get", s["name"])
        cases.append(r)
    for text in invalid_probes(spec):
        r = Rec("refuses %r" % text, group)
        r.do("v.set", spec["name"], pool(spec)[1])
        r.do("v.set", spec["name"], text)
        r.do("v.get", spec["name"])
        r.do("v.undo")
        r.do("v.get", spec["name"])
        r.do("v.undo")
        cases.append(r)
    r = Rec("unknown name", group)
    r.do("v.set", "no_such_setting", pool(spec)[1])
    r.do("v.set", spec["name"].upper(), pool(spec)[1])
    r.do("v.set", "", pool(spec)[1])
    r.do("v.get", spec["name"])
    r.do("v.undo")
    cases.append(r)
    return cases


def mk_include_flag(spec, group):
    cases = []
    r = Rec("default off", group)
    for s in GROUPS[group]:
        r.do("i.get", s["name"])
    cases.append(r)
    for text in ("on", "off"):
        r = Rec("accepts " + text, group)
        r.do("i.set", spec["name"], "on")
        r.do("i.set", spec["name"], text)
        r.do("i.get", spec["name"])
        cases.append(r)
    for text in ("ON", "yes", "1", "true", "", " on", "on ", "of", "off1"):
        r = Rec("refuses %r" % text, group)
        r.do("i.set", spec["name"], "on")
        r.do("i.set", spec["name"], text)
        r.do("i.get", spec["name"])
        cases.append(r)
    r = Rec("only the named flag changes", group)
    r.do("i.set", spec["name"], "on")
    for s in GROUPS[group]:
        r.do("i.get", s["name"])
    r.do("i.set", "no_such_setting", "on")
    cases.append(r)
    return cases


def setup_apply(r, spec, group, others_included):
    """view values and template values all different; returns nothing"""
    for s in GROUPS[group]:
        r.do("v.set", s["name"], view_value(s))
        r.do("t.set", s["name"], tmpl_value(s))


def mk_apply_included(spec, group):
    cases = []
    r = Rec("only this one included", group)
    setup_apply(r, spec, group, False)
    r.do("i.set", spec["name"], "on")
    r.do("apply")
    for s in GROUPS[group]:
        r.do("v.get", s["name"])
    r.do("v.undo")
    for s in GROUPS[group]:
        r.do("v.get", s["name"])
    r.do("v.redo")
    r.do("v.get", spec["name"])
    r.do("v.redo")
    cases.append(r)
    r = Rec("this one and the next included", group)
    setup_apply(r, spec, group, True)
    names = [s["name"] for s in GROUPS[group]]
    nxt = names[(names.index(spec["name"]) + 1) % len(names)]
    r.do("i.set", spec["name"], "on")
    r.do("i.set", nxt, "on")
    r.do("apply")
    r.do("v.get", spec["name"])
    r.do("v.get", nxt)
    r.do("v.get", names[(names.index(spec["name"]) + 2) % len(names)])
    cases.append(r)
    r = Rec("template value equals the view value", group)
    r.do("v.set", spec["name"], pool(spec)[1])
    r.do("t.set", spec["name"], pool(spec)[1])
    r.do("i.set", spec["name"], "on")
    r.do("apply")
    r.do("v.get", spec["name"])
    r.do("v.undo")
    r.do("v.get", spec["name"])
    cases.append(r)
    r = Rec("template left at the default", group)
    r.do("v.set", spec["name"], pool(spec)[1])
    r.do("i.set", spec["name"], "on")
    r.do("apply")
    r.do("v.get", spec["name"])
    cases.append(r)
    return cases


def mk_apply_excluded(spec, group):
    cases = []
    names = [s["name"] for s in GROUPS[group]]
    other = GROUPS[group][(names.index(spec["name"]) + 1) % len(names)]
    r = Rec("another one included", group)
    setup_apply(r, spec, group, False)
    r.do("i.set", other["name"], "on")
    r.do("apply")
    r.do("v.get", spec["name"])
    r.do("v.get", other["name"])
    r.do("v.undo")
    r.do("v.get", other["name"])
    cases.append(r)
    r = Rec("included then excluded again", group)
    setup_apply(r, spec, group, False)
    r.do("i.set", spec["name"], "on")
    r.do("i.set", spec["name"], "off")
    r.do("apply")
    r.do("v.get", spec["name"])
    cases.append(r)
    r = Rec("nothing included records no step", group)
    setup_apply(r, spec, group, False)
    r.do("apply")
    r.do("v.get", spec["name"])
    r.do("v.undo")
    r.do("v.get", spec["name"])
    cases.append(r)
    r = Rec("all but this one included", group)
    setup_apply(r, spec, group, True)
    for s in GROUPS[group]:
        if s["name"] != spec["name"]:
            r.do("i.set", s["name"], "on")
    r.do("apply")
    for s in GROUPS[group]:
        r.do("v.get", s["name"])
    cases.append(r)
    return cases


def mk_save_template(spec, group):
    cases = []
    r = Rec("flags and values saved", group)
    r.do("i.set", spec["name"], "on")
    r.do("t.set", spec["name"], tmpl_value(spec))
    r.do("i.save")
    r.do("t.save")
    r.do("i.set", "no_such_setting", "on")
    cases.append(r)
    r = Rec("loaded into a fresh template", group)
    text = Rec("x", group)
    text.do("i.set", spec["name"], "on")
    flags_text = text.m["i"].save()
    r.do("i.load", flags_text)
    r.do("i.get", spec["name"])
    r.do("i.save")
    r.do("i.undo")
    r.do("i.get", spec["name"])
    cases.append(r)
    r = Rec("values loaded", group)
    vt = Rec("y", group)
    vt.do("t.set", spec["name"], view_value(spec))
    r.do("t.load", vt.m["t"].save())
    r.do("t.get", spec["name"])
    r.do("t.load", "")
    r.do("t.get", spec["name"])
    cases.append(r)
    for label, text in (("no equals sign", "%s\n" % spec["name"]), ("unknown name", "%s=on\nno_such_setting=on\n" % spec["name"]),
                        ("repeated name", "%s=on\n%s=off\n" % (spec["name"], spec["name"])), ("blank line", "\n"),
                        ("bad flag value", "%s=yes\n" % spec["name"])):
        r = Rec("load refuses: " + label, group)
        r.do("i.set", spec["name"], "on")
        r.do("i.load", text)
        r.do("i.get", spec["name"])
        r.do("i.save")
        cases.append(r)
    other = GROUPS[group][(GROUPS[group].index(spec) + 1) % len(GROUPS[group])]
    r = Rec("an unnamed flag takes the default", group)
    r.do("i.set", spec["name"], "on")
    r.do("i.set", other["name"], "on")
    r.do("i.load", "%s=on" % other["name"])
    r.do("i.get", spec["name"])
    r.do("i.get", other["name"])
    r.do("i.undo")
    r.do("i.get", spec["name"])
    r.do("i.get", other["name"])
    cases.append(r)
    r = Rec("an unnamed value takes the default", group)
    r.do("t.set", spec["name"], view_value(spec))
    r.do("t.set", other["name"], view_value(other))
    r.do("t.load", "%s=%s" % (other["name"], view_value(other)))
    r.do("t.get", spec["name"])
    r.do("t.get", other["name"])
    r.do("t.undo")
    r.do("t.get", spec["name"])
    r.do("t.get", other["name"])
    cases.append(r)
    r = Rec("a load is undone and redone", group)
    r.do("i.set", spec["name"], "on")
    r.do("t.set", spec["name"], view_value(spec))
    r.do("i.load", "%s=on\n%s=on\n" % (other["name"], spec["name"]))
    r.do("t.load", "%s=%s\n" % (other["name"], view_value(other)))
    r.do("i.undo")
    r.do("t.undo")
    r.do("i.get", other["name"])
    r.do("t.get", other["name"])
    r.do("t.get", spec["name"])
    r.do("i.redo")
    r.do("t.redo")
    r.do("i.get", other["name"])
    r.do("t.get", other["name"])
    r.do("t.get", spec["name"])
    r.do("i.save")
    r.do("t.save")
    r.do("i.redo")
    cases.append(r)
    r = Rec("apply is one step and undo/redo of a flag", group)
    setup_apply(r, spec, group, False)
    r.do("i.set", spec["name"], "on")
    r.do("i.undo")
    r.do("i.get", spec["name"])
    r.do("i.redo")
    r.do("i.get", spec["name"])
    r.do("i.redo")
    r.do("i.set", spec["name"], "on")
    r.do("i.undo")
    cases.append(r)
    return cases


def mk_save_flat(spec, group):
    cases = []
    alt = pool(spec)[1]
    r = Rec("changed value saved", group)
    r.do("v.save")
    r.do("v.set", spec["name"], alt)
    r.do("v.save")
    cases.append(r)
    r = Rec("loaded back", group)
    src = Rec("x", group)
    src.do("v.set", spec["name"], alt)
    r.do("v.load", src.m["v"].save())
    r.do("v.get", spec["name"])
    r.do("v.save")
    r.do("v.undo")
    r.do("v.get", spec["name"])
    cases.append(r)
    r = Rec("unnamed settings take their defaults", group)
    for s in GROUPS[group]:
        r.do("v.set", s["name"], pool(s)[1])
    r.do("v.load", "%s=%s" % (spec["name"], alt))
    for s in GROUPS[group]:
        r.do("v.get", s["name"])
    r.do("v.load", "")
    r.do("v.get", spec["name"])
    cases.append(r)
    bad = invalid_probes(spec)[0]
    for label, text in (("no equals sign", "%s\n" % spec["name"]), ("unknown name", "%s=%s\nno_such_setting=1\n" % (spec["name"], alt)),
                        ("repeated name", "%s=%s\n%s=%s\n" % (spec["name"], alt, spec["name"], alt)), ("blank line", "%s=%s\n\n" % (spec["name"], alt)),
                        ("value refused", "%s=%s\n" % (spec["name"], bad))):
        r = Rec("load refuses: " + label, group)
        r.do("v.set", spec["name"], alt)
        r.do("v.load", text)
        r.do("v.get", spec["name"])
        r.do("v.save")
        cases.append(r)
    return cases


def mk_undo_flat(spec, group):
    cases = []
    p = pool(spec)
    other = GROUPS[group][(GROUPS[group].index(spec) + 1) % len(GROUPS[group])]
    r = Rec("two changes, undo, redo", group)
    r.do("v.set", spec["name"], p[1])
    r.do("v.set", spec["name"], p[-1] if len(p) > 2 else p[0])
    r.do("v.undo")
    r.do("v.get", spec["name"])
    r.do("v.undo")
    r.do("v.get", spec["name"])
    r.do("v.undo")
    r.do("v.redo")
    r.do("v.get", spec["name"])
    r.do("v.redo")
    r.do("v.get", spec["name"])
    r.do("v.redo")
    cases.append(r)
    r = Rec("a change after undo clears redo", group)
    r.do("v.set", spec["name"], p[1])
    r.do("v.undo")
    r.do("v.set", spec["name"], p[1])
    r.do("v.redo")
    r.do("v.get", spec["name"])
    cases.append(r)
    r = Rec("same value and refusals add no step", group)
    r.do("v.set", spec["name"], p[1])
    r.do("v.set", spec["name"], p[1])
    r.do("v.set", spec["name"], invalid_probes(spec)[0])
    r.do("v.set", "no_such_setting", "on")
    r.do("v.undo")
    r.do("v.get", spec["name"])
    r.do("v.undo")
    cases.append(r)
    r = Rec("reset is one step", group)
    r.do("v.set", spec["name"], p[1])
    r.do("v.set", other["name"], pool(other)[1])
    r.do("v.reset")
    r.do("v.get", spec["name"])
    r.do("v.get", other["name"])
    r.do("v.reset")
    r.do("v.undo")
    r.do("v.get", spec["name"])
    r.do("v.get", other["name"])
    r.do("v.undo")
    r.do("v.get", spec["name"])
    cases.append(r)
    r = Rec("a batch is all or nothing and one step", group)
    r.do("v.many", "%s=%s;%s=%s" % (spec["name"], p[1], other["name"], pool(other)[1]))
    r.do("v.get", spec["name"])
    r.do("v.get", other["name"])
    r.do("v.many", "%s=%s;%s=%s" % (spec["name"], p[0], other["name"], invalid_probes(other)[0]))
    r.do("v.get", spec["name"])
    r.do("v.many", "%s=%s;no_such_setting=1" % (spec["name"], p[0]))
    r.do("v.get", spec["name"])
    r.do("v.undo")
    r.do("v.get", spec["name"])
    r.do("v.get", other["name"])
    r.do("v.undo")
    cases.append(r)
    return cases


SCHED_ITEMS = [("door", 2), ("window", 3), ("door", 4), ("wall", 5)]


def mk_schedule_effect(spec, group):
    cases = []
    name = spec["name"]
    base = {s["name"]: s["de"] for s in SCHEDULE}
    contexts = [("defaults", {}), ("all on", {s["name"]: "on" for s in SCHEDULE}), ("all off", {s["name"]: "off" for s in SCHEDULE})]
    item_text = ",".join("%s:%d" % it for it in SCHED_ITEMS)
    for cname, ctx in contexts:
        for val in ("on", "off"):
            r = Rec("%s, %s %s" % (cname, name, val), group)
            for k, v in ctx.items():
                r.do("v.set", k, v)
            r.do("v.set", name, val)
            r.do("v.sched", "Doors", item_text)
            cases.append(r)
    r = Rec("an empty schedule with %s on" % name, group)
    for s in SCHEDULE:
        r.do("v.set", s["name"], "off")
    r.do("v.set", name, "on")
    r.do("v.sched", "T", "")
    cases.append(r)
    r = Rec("one type only with %s toggled" % name, group)
    r.do("v.set", "grand_totals", "on")
    r.do("v.set", name, "off")
    r.do("v.sched", "Walls", "wall:7")
    r.do("v.set", name, "on")
    r.do("v.sched", "Walls", "wall:7")
    cases.append(r)
    return cases


# ------------------------------------------------------------------------------------------------------------------ rows
KIND_TEXT = {"flag": "an on/off flag", "count": "a whole number from %s to %s", "real": "a number from %s to %s", "choice": "one of %s"}


def kind_text(s):
    if s["kind"] == "flag":
        return "an on/off flag with default %s" % s["de"]
    if s["kind"] == "count":
        return "a whole number from %d to %d with default %s" % (s["lo"], s["hi"], s["de"])
    if s["kind"] == "real":
        return "a number from %.9g to %.9g with default %s" % (s["lo"], s["hi"], s["de"])
    return "one of %s with default %s" % (", ".join(s["ch"]), s["de"])


GROUP_TITLE = {"viewtemplate": "view template", "viewcube": "view cube", "scripting": "script editor", "print": "print setup", "schedule": "schedule display"}
REST_TEXT = {
    "viewtemplate": "the dialog where users tick the include flag, the drawn effect of the view parameter itself, the other parameters a template can control, applying a template to several views or by view type, and equality of results with the reference application's view templates",
    "viewcube": "the drawn view cube and its mouse behaviour, the interface that edits the setting, and equality of the drawn result with the reference application",
    "scripting": "the visual-programming editor and its preview that the setting acts on, the interface that edits it, and equality of results with the reference application",
    "print": "the print dialog and the printing itself, the effect of the setting on printed output, the interface that edits it, and equality of results with the reference application",
    "schedule": "the schedule dialog, the full schedule layout beyond two columns (fields, sorting, formatting, headers and footers, images), drawn grid lines and frames, and equality of results with the reference application",
}


def build():
    ROW_OUT = []
    data = ["// GENERATED by tools/xo/family_harness/gen_censusthirtyfour.py - do not edit; regenerate with the script.",
            "// Expected values come from the independent Python model and the closed-form schedule layout in that script; nothing is taken from the code under test.",
            "#pragma once", "", '#include "../fam_censusthirtyfour_support.h"', "", "namespace %s {" % NS, ""]
    tests = ["// GENERATED by tools/xo/family_harness/gen_censusthirtyfour.py - do not edit; regenerate with the script.",
             "// One registered test per Register row; each runs only its own row's clauses from data/fam_censusthirtyfour_data.h through fam_censusthirtyfour_support.h.",
             '#include "data/fam_censusthirtyfour_data.h"', '#include "fam_censusthirtyfour_support.h"', '#include "test_registry.h"', ""]
    for k, (num, group, pname, tname, label) in enumerate(ROWS_SPEC):
        spec = [s for s in GROUPS[group] if s["name"] == pname][0]
        rid = "D8-REVIT-CENSUS-" + num
        gt = GROUP_TITLE[group]
        clauses = []

        def add(cid, text, kind, cases):
            clauses.append((cid, text, kind, cases))

        if group == "viewtemplate":
            add("c1", "the view parameter %s is declared in the template model as %s: every declared value is accepted and stored in its canonical text (%d accepted texts), %d other texts are refused with a message that names %s and what is expected, the refusal leaves the stored value as it was, an unknown name is refused, and setting it changes no other parameter" % (pname, kind_text(spec), len(valid_probes(spec)), len(invalid_probes(spec)), pname), "Run", mk_declared(spec, group))
            add("c2", "the include flag %s exists with default off, accepts only on and off, refuses other texts with a message naming it, and changes no other flag" % pname, "Run", mk_include_flag(spec, group))
            add("c3", "applying a template whose flag %s is on copies the template's value of %s into the view (a value that differs from the view's) and leaves every other parameter of the view unchanged, also when the next flag is on too, as one undo step that redo repeats" % (pname, pname), "Run", mk_apply_included(spec, group))
            add("c4", "applying a template whose flag %s is off leaves the view's %s as it was while another included flag is applied, also after the flag was switched on and off again; with nothing included no undo step is recorded; with every other flag on only %s is left out" % (pname, pname, pname), "Run", mk_apply_excluded(spec, group))
            add("c5", "the template saves to text (one line per flag or value) and loads back to the same state, a load that has a line without an equals sign, an unknown or repeated name or a refused value is refused with the line number and leaves the state as it was, a flag or value the text does not name takes its default, and a flag change and a successful load are undone and redone", "Run", mk_save_template(spec, group))
            statement = ("Dino 8 view template include flag for %s (kernel setting_tables): the template has an include flag %s (default off, accepting only on and off) and a value for the view parameter %s (%s); "
                         "applying the template to a view copies that value into the view only when the flag is on and leaves every other parameter of the view as it is, as one undo step; the template saves to text and loads back "
                         "to the same state, a refused text or line giving a message that names the setting." % (label, pname, pname, kind_text(spec)))
            op = "ViewTemplateParameters, ViewTemplateIncludes, ApplyViewTemplate and Table"
        else:
            add("c1", "the setting %s of the %s settings is declared as %s: every declared value is accepted and stored in its canonical text (%d accepted texts), %d other texts are refused with a message that names %s and what is expected, a refusal leaves the stored value as it was, an unknown name is refused, and setting it changes no other setting" % (pname, gt, kind_text(spec), len(valid_probes(spec)), len(invalid_probes(spec)), pname), "Run", mk_declared(spec, group))
            add("c2", "the settings save to text (one line per setting in declaration order) and load back to the same state, an unnamed setting takes its default, and a line without an equals sign, a blank line, an unknown or repeated name or a refused value is refused with the line number and leaves the state as it was", "Run", mk_save_flat(spec, group))
            add("c3", "changes of %s are undone and redone one by one, a change after an undo clears redo, a repeated value and a refused change add no undo step, a reset is one undo step, and a batch of changes is all or nothing and one undo step" % pname, "Run", mk_undo_flat(spec, group))
            if group == "schedule":
                add("c4", "the setting %s changes the plain-text layout of a two-column schedule (lines for title, header, blank row, data rows, grand total and outline; layout rules as given in the row statement) exactly as the layout rules in the statement say, with the other options at their defaults, all on and all off, for an empty schedule and for one type" % pname, "Run", mk_schedule_effect(spec, group))
            statement = ("Dino 8 %s setting %s (kernel setting_tables): declared as %s; it accepts only declared values and stores them in one canonical text, refuses any other text with a message that names the setting and what is expected and leaves the value as it was; "
                         "the settings save to text and load back to the same state, and every change is one undo step that can be redone%s." % (gt, pname, kind_text(spec),
                          "; and the option changes the plain-text layout of a two-column schedule (columns Type and Count) exactly as follows: lines in order are the title (when show_title is on), the header 'Type | Count' (when show_headers is on), a blank row consisting of the separator alone (when blank_row_before_data is on and totals_only is off), the data rows 'type | count' (omitted when totals_only is on; with itemize_every_instance on one row per item in input order, with it off one row per type in order of first appearance with the counts summed), and 'Total | n' with n the sum of all counts (when grand_totals is on); the separator is ' | ' when grid_lines is on and two spaces when it is off; when outline is on a line of '-' as wide as the longest line is added before the first and after the last line (width 0 when there are no lines)" if group == "schedule" else ""))
            op = "%s, Table%s" % ({"viewcube": "ViewCubeSettings", "scripting": "ScriptEditorSettings", "print": "PrintSetupSettings", "schedule": "ScheduleDisplaySettings"}[group], " and ScheduleLines" if group == "schedule" else "")
        short = "revit" + num
        body = []
        ncases = 0
        clause_out = []
        for cid, text, kind, cases in clauses:
            var = "k_%s_%s" % (short, cid)
            data.append("inline const std::vector<Case> %s = {" % var)
            for cs in cases:
                data.append('    {"%s", "%s", {%s}},' % (esc(cs.label), cs.group, ", ".join('{"%s", "%s", "%s", "%s"}' % (esc(o), esc(a), esc(b), esc(w)) for o, a, b, w in cs.steps)))
            data.append("};")
            data.append("")
            ncases += len(cases)
            body.append("  // clause: %s %s" % (rid, cid))
            body.append('  %s::RunClause("%s", "%s", %s::%s);' % (NS, rid, cid, NS, var))
            clause_out.append({"id": cid, "text": text})
        tests.append("D8_EXTRA_TEST(FamCensusThirtyFour%s) {" % tname)
        tests += body
        tests.append("}")
        tests.append("")
        split_id = "D8-REVIT-SPLITB-%d" % (8801 + k)
        ROW_OUT.append({"id": rid, "test": "extra::FamCensusThirtyFour" + tname, "op": op, "statement": statement, "rest": REST_TEXT[group], "clauses": clause_out, "cases": ncases,
                        "corpus": "tables of %d cases in tools/xo/family_harness/gen_censusthirtyfour.py (independent Python model of the declared settings table and closed-form schedule layout), grouped into %d clauses" % (ncases, len(clause_out)),
                        "tolerance": {"class": "EXACT", "threshold": "exact text, flag and count equality; no numeric tolerance"}, "split_id": split_id, "group": group,
                        "notes": ("P2 census34 2026-12-30: census row rewritten into a measurable clause set and pinned by a table-driven family test (tests/extra/fam_censusthirtyfour_tests.cpp, data from "
                                  "tools/xo/family_harness/gen_censusthirtyfour.py) of the kernel code %s in sq34_setting_tables.h; statement narrowed to what the table pins; the part not pinned lives in %s; "
                                  "equality with the reference application's own results is not claimed." % (op, split_id))})
    data.append("}  // namespace %s" % NS)
    open(os.path.join(ROOT, "dino8-kernel/tests/extra/data/fam_censusthirtyfour_data.h"), "w").write("\n".join(data) + "\n")
    open(os.path.join(ROOT, "dino8-kernel/tests/extra/fam_censusthirtyfour_tests.cpp"), "w").write("\n".join(tests) + "\n")
    json.dump(ROW_OUT, open(os.path.join(ROOT, "tools/xo/family_harness/censusthirtyfour_rows.json"), "w"), indent=1)
    print("rows %d cases %d" % (len(ROW_OUT), sum(r["cases"] for r in ROW_OUT)))


def esc(s):
    return s.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n")


if __name__ == "__main__":
    build()
