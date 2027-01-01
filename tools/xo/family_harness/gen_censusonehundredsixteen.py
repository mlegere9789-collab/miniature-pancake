#!/usr/bin/env python3
"""Oracle generator of the census116 family: typed model settings (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censusonehundredsixteen_data.h, dino8-kernel/tests/extra/fam_censusonehundredsixteen_tests.cpp and
tools/xo/family_harness/censusonehundredsixteen_rows.json. `--check` fails when a committed output differs.

Oracle: the spec table SPEC below, typed here from the Register row texts (what each setting is, its kind, default and bounds are my own
definitions, not values of any other program). All expected values come from the small Python model in this file: a regular-expression
grammar for each kind (switch words, a decimal integer, a decimal real, six hex digits, printable text), the bounds, the canonical spelling,
the "key=value" line format, and a journal model for undo and redo. Nothing reads a C++ table.
"""
import json
import math
import os
import re
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
SPLIT0 = 410
BASE_REF = "origin/claude/pdf-audit-i2bvwm"

# (row id, key, kind, default, params, feature name, what the row says it does)
#   kind: b switch, c choice (params = words), i whole (lo, hi), r real (lo, hi, lo_excl), k colour, t text (max_len, allow_empty)
# Names, words, ranges and defaults below are Dino 8's own definitions taken from the meaning of each row text (a length, an angle, a distance,
# a unit, a count of decimals, a scale), not values of any other program. Each setting stands for the one typed parameter the row text talks about.
SPEC = [
    ('D8-ARCHICAD-ANALYSIS-0005', 'energy_report.balance_period', 'c', 'monthly', ['weekly', 'monthly'], 'Energy Performance Report', 'yearly simulation reports with a weekly or monthly balance'),
    ('D8-ARCHICAD-ANALYSIS-0010', 'daylight_factor.grid_spacing_m', 'r', 0.5, (0, 100, True), 'Daylight Factor', 'daylight factor on a grid of points in rooms'),
    ('D8-ARCHICAD-ANALYSIS-0011', 'zone_area.measure', 'c', 'net', ['measured', 'net', 'calculated'], 'Zone Area', 'zone areas as measured, net and calculated values'),
    ('D8-ARCHICAD-ANALYSIS-0018', 'terrain_import.placement', 'c', 'file_coordinates', ['file_coordinates', 'click_point'], 'Terrain From Survey File', 'places a terrain mesh at the file coordinates or by click'),
    ('D8-ARCHICAD-ANALYSIS-0027', 'ground_contact.mode', 'c', 'grade_offset', ['grade_offset', 'mesh'], 'Ground Contact', 'ground contact by a grade-level offset or by mesh'),
    ('D8-ARCHICAD-ANALYSIS-0028', 'life_cycle_indicator.decimals', 'i', 3, (0, 8), 'Life-Cycle Indicators', 'life-cycle indicators held per building material'),
    ('D8-ARCHICAD-ANALYSIS-0030', 'mesh_creation.shape', 'c', 'polygonal', ['polygonal', 'rectangular', 'regular_sloped'], 'Mesh Creation', 'meshes as polygonal, rectangular or regular sloped surfaces'),
    ('D8-ARCHICAD-ANALYSIS-0012', 'collision_check.volume_tolerance', 'r', 0, (0, 1000000, False), 'Collision Detection', 'collisions between two element groups using a volume tolerance'),
    ('D8-ARCHICAD-ANALYSIS-0006', 'opening_frame.psi_value', 'r', 0.05, (0, 10, False), 'Opening Frame Properties', 'glazing and frame properties of openings for the energy model'),
    ('D8-ARCHICAD-ANALYSIS-0008', 'embodied_carbon.decimals', 'i', 2, (0, 6), 'Embodied Carbon', 'embodied carbon reported from component material quantities'),
    ('D8-ARCHICAD-ANALYSIS-0031', 'collision_material.participates', 'b', True, None, 'Material Collision Participation', 'excludes chosen materials from collision detection'),
    ('D8-ARCHICAD-ANALYSIS-0032', 'stair_headroom.clearance_m', 'r', 2.1, (0, 10, True), 'Stair Headroom', 'checks stair headroom clearance by collision detection'),
    ('D8-ARCHICAD-ANALYSIS-0026', 'phpp_export.template_name', 't', 'Template', (64, False), 'Passive House Workbook Export', 'writes energy model data into a copy of a supplied template'),
    ('D8-ARCHICAD-ANALYSIS-0024', 'system_configuration.kind', 'c', 'heating', ['heating', 'cooling', 'ventilation'], 'System Configurations', 'heating, cooling and ventilation configurations of a thermal block'),
    ('D8-ARCHICAD-ANALYSIS-0019', 'mesh_excavation.fit_mode', 'c', 'ridge_preserving', ['ridge_preserving', 'plain'], 'Mesh Excavation', 'a hole in a mesh that fits the surrounding surface to existing ridges'),
    ('D8-ARCHICAD-ANALYSIS-0014', 'support.coordinate_system', 'c', 'global', ['global', 'element_local'], 'Analytical Supports', 'supports in global or element-local coordinates'),
    ('D8-ARCHICAD-ANALYSIS-0016', 'saf_export.scope', 'c', 'whole_project', ['whole_project', 'visible', 'selection'], 'Structural Analysis Export', 'exports the analytical model for the whole project, the visible elements or a selection'),
    ('D8-ARCHICAD-ANALYSIS-0001', 'thermal_block.name', 't', 'Block', (64, False), 'Thermal Blocks', 'groups zones into thermal blocks for the energy model'),
    ('D8-ARCHICAD-SCHED-0003', 'finish_takeoff.scheme', 'c', 'all_finishes', ['all_finishes', 'by_element'], 'Finish Take-Off', 'visible surfaces with exposed areas for finish take-off'),
    ('D8-ARCHICAD-SCHED-0017', 'schedule_save.format', 'c', 'tabbed_text', ['tabbed_text', 'dwf', 'xls', 'pdf', 'doc'], 'Schedule Save', 'saves a schedule in a chosen file format'),
    ('D8-ARCHICAD-SCHED-0019', 'schedule_format.stripe_colour', 'k', '#F0F0F0', None, 'Schedule Cell Format', 'formats schedule cells with alternating stripes and a custom colour'),
    ('D8-ARCHICAD-SCHED-0002', 'component_schedule.keep_components_together', 'b', False, None, 'Component Schedule', 'lists components as rows, optionally keeping each element components together'),
    ('D8-ARCHICAD-SCHED-0020', 'object_schedule.merge_identical', 'b', True, None, 'Object Schedule', 'identical objects merge into counted rows'),
    ('D8-ARCHICAD-SCHED-0026', 'schedule_filter.property', 't', 'Name', (64, False), 'Schedule Filter', 'filters a schedule by a chosen property'),
    ('D8-ARCHICAD-SCHED-0022', 'door_window_schedule.size_basis', 'c', 'nominal', ['nominal', 'leaf', 'egress', 'frame'], 'Door and Window Schedule', 'lists doors and windows with nominal, leaf, egress and frame dimensions'),
    ('D8-ARCHICAD-SCHED-0032', 'schedule_preview.kind', 'c', 'plan_2d', ['plan_2d', 'model_3d'], 'Schedule Preview Pictures', 'includes 2D or 3D preview pictures of elements in schedule cells'),
    ('D8-ARCHICAD-VIZ-0001', 'render.quality', 'c', 'normal', ['draft', 'normal', 'high'], 'Render Settings', 'renders the 3D view with settings for quality'),
    ('D8-ARCHICAD-VIZ-0003', 'gi.sample_count', 'i', 64, (1, 100000), 'Global Illumination Samples', 'selects the GI algorithm with sample counts'),
    ('D8-ARCHICAD-VIZ-0004', 'render_environment.kind', 'c', 'physical_sky', ['physical_sky', 'hdri'], 'Render Environment', 'a physical sky or an HDRI image as render environment'),
    ('D8-ARCHICAD-VIZ-0006', 'light.intensity_unit', 'c', 'relative', ['relative', 'candela', 'lumen'], 'Light Intensity', 'light intensity relative or absolute in candelas or lumens'),
    ('D8-ARCHICAD-VIZ-0007', 'render_marquee.mode', 'c', 'crop', ['crop', 'region_rerender'], 'Render Marquee', 'limits rendering to a region by cropping or re-rendering the region'),
    ('D8-ARCHICAD-VIZ-0008', 'render.alpha_channel', 'b', False, None, 'Render Alpha Channel', 'renders saved with a generated alpha channel'),
    ('D8-ARCHICAD-VIZ-0010', 'camera.iso', 'i', 100, (50, 102400), 'Physical Camera', 'a physical camera controls exposure through F-stop, ISO and shutter speed'),
    ('D8-ARCHICAD-VIZ-0023', 'sun_study.interval_minutes', 'i', 60, (1, 1440), 'Sun Study', 'renders a series of images across a date range and time interval'),
    ('D8-ARCHICAD-VIZ-0002', 'physical_renderer.enabled', 'b', False, None, 'Physical Renderer', 'a physical renderer option as an alternative to the standard renderer'),
    ('D8-ARCHICAD-CENSUS-0362', 'energy_report_pdf.page_size', 'c', 'a4', ['a4', 'a3', 'letter'], 'Energy Report PDF', 'generates a report of energy performance'),
    ('D8-ARCHICAD-CENSUS-0363', 'clash_report.min_severity', 'c', 'low', ['low', 'medium', 'high'], 'Clash Report', 'a list of clashes with severity'),
    ('D8-ARCHICAD-CENSUS-0342', 'gbxml_export.length_unit', 'c', 'metre', ['metre', 'foot'], 'gbXML Export', 'exports building geometry for energy analysis'),
    ('D8-ARCHICAD-CENSUS-0327', 'bimx_measurement.unit_system', 'c', 'metric', ['metric', 'imperial'], 'BIMx Measurement', 'distance measuring inside a viewer'),
    ('D8-ARCHICAD-CENSUS-0163', 'dimension_text_override.text', 't', '', (64, True), 'Dimension Text Override', 'replaces a measured value with custom text'),
    ('D8-ARCHICAD-TOOLBOX-0163', 'zone_boundary.element_effect', 'c', 'bounds', ['bounds', 'reduces_area', 'subtracts', 'none'], 'Zone Boundary Effect', 'whether a wall or column bounds the zone, only reduces its area, subtracts from it or has no effect'),
    ('D8-ARCHICAD-TOOLBOX-0164', 'zone_edge_offset.keep_area', 'b', True, None, 'Zone Edge Offset', 'offsets a zone edge while the polygon adjusts so the area stays constant'),
    ('D8-ARCHICAD-TOOLBOX-0162', 'zone_crop.ignore_roof_holes', 'b', False, None, 'Zone Crop', 'crops a zone volume against roofs, slabs and beams, optionally ignoring roof holes'),
    ('D8-ARCHICAD-UI-0016', 'project_units.area_decimals', 'i', 2, (0, 8), 'Area Units', 'area units with decimal places for the project'),
    ('D8-ARCHICAD-ATTRIB-0033', 'calculation_units.length_decimals', 'i', 3, (0, 8), 'Calculation Units', 'calculation units and decimals for values shown in schedules'),
    ('D8-ARCHICAD-ATTRIB-0034', 'project_location.latitude', 'r', 0, (-90, 90, False), 'Project Location', 'latitude of the project location used by sun and energy analysis'),
    ('D8-ARCHICAD-STRUCT-0010', 'component_quantity.volume_kind', 'c', 'net', ['net', 'gross', 'conditional'], 'Component Volumes', 'component volumes listed as net, gross or conditional'),
    ('D8-ARCHICAD-CAD2D-0011', 'print.colour_mode', 'c', 'colour', ['colour', 'grayscale', 'black_and_white'], 'Print Colour Mode', 'prints or plots in colour, grayscale or forced black and white'),
    ('D8-ARCHICAD-GRAPHIC-0011', 'heatmap_rule.area_threshold', 'r', 20, (0, 1000000, False), 'Area Heatmap Rule', 'a value-range rule such as area above a threshold colouring a heatmap'),
    ('D8-ARCHICAD-NAV-0009', 'plan_view.cut_plane_height_m', 'r', 1, (0, 20, True), 'Plan View Cut Plane', 'a plan view stores its own floor plan cut plane height'),
    ('D8-ARCHICAD-MEP-0010', 'mep_collision.volume_tolerance', 'r', 0, (0, 1000000, False), 'MEP Collision Check', 'collisions between MEP and building elements using a volume tolerance'),
    ('D8-ARCHICAD-IFC-0050', 'energy_export.format', 'c', 'ifc_zone_boundaries', ['ifc_zone_boundaries', 'excel_table'], 'Energy Analysis Export', 'exports model data as an IFC with zone boundaries or as an Excel geometry table'),
    ('D8-ARCHICAD-PROPS-0003', 'option_set_property.allow_multiple', 'b', False, None, 'Option-Set Property', 'an allow-multiple-choices switch on an option-set property'),
    ('D8-ARCHICAD-PROPS-0010', 'renovation.default_status', 'c', 'new', ['existing', 'new', 'to_be_demolished'], 'Renovation Status', 'a renovation status with a default for new elements'),
]
TOKEN = {}


def q(s):
    out = ['"']
    for b in s.encode("utf-8"):
        ch = chr(b)
        if ch == "\\":
            out.append("\\\\")
        elif ch == '"':
            out.append('\\"')
        elif ch == "\n":
            out.append("\\n")
        elif ch == "\t":
            out.append("\\t")
        elif ch == "\r":
            out.append("\\r")
        elif b < 0x20 or b >= 0x7F:
            out.append("\\%03o" % b)
        else:
            out.append(ch)
    out.append('"')
    return "".join(out)


def sq(s):
    """a C++ std::string expression for s (explicit length when it holds a NUL byte)"""
    b = s.encode("utf-8")
    return "std::string(%s, %d)" % (q(s), len(b)) if b"\x00" in b else q(s)


def load_register():
    """the Register rows at the base revision: {id: (row, directory name under parity/register)}"""
    out = {}
    names = subprocess.run(["git", "-C", ROOT, "ls-tree", "-r", "--name-only", BASE_REF, "parity/register"], stdout=subprocess.PIPE, universal_newlines=True, check=True).stdout.split()
    for n in names:
        if not n.endswith(".jsonl"):
            continue
        text = subprocess.run(["git", "-C", ROOT, "show", BASE_REF + ":" + n], stdout=subprocess.PIPE, universal_newlines=True, check=True).stdout
        for ln in text.split("\n"):
            if ln.strip():
                r = json.loads(ln)
                out[r["id"]] = (r, n.split("/")[2])
    return out


# ------------------------------------------------------------------------------------------------------------------ the model
def g12(v):
    return "%.10g" % v


def canon(spec, raw):
    """canonical text or None (refused)"""
    kind, default, par = spec[2], spec[3], spec[4]
    t = raw.strip(" \t")
    if kind == "b":
        w = t.lower()
        if w in ("true", "1", "on"):
            return "true"
        if w in ("false", "0", "off"):
            return "false"
        return None
    if kind == "c":
        w = t.lower()
        return w if w in par else None
    if kind == "i":
        if not re.fullmatch(r"[+-]?[0-9]+", t):
            return None
        v = int(t)
        return str(v) if par[0] <= v <= par[1] else None
    if kind == "r":
        if not re.fullmatch(r"[+-]?([0-9]+\.?[0-9]*|\.[0-9]+)([eE][+-]?[0-9]+)?", t):
            return None
        v = float(t)
        if math.isinf(v) or math.isnan(v):
            return None
        lo, hi, excl = par
        if v < lo or (excl and v == lo) or v > hi:
            return None
        return g12(v + 0.0 if v != 0 else 0.0)
    if kind == "k":
        m = re.fullmatch(r"#?([0-9A-Fa-f]{6})", t)
        return "#" + m.group(1).upper() if m else None
    if kind == "t":
        mx, empty = par
        if any(ord(c) < 0x20 or ord(c) == 0x7F for c in t):
            return None
        if not t and not empty:
            return None
        if len(t.encode("utf-8")) > mx:
            return None
        return t
    raise ValueError(kind)


def default_text(spec):
    kind, d = spec[2], spec[3]
    if kind == "b":
        return "true" if d else "false"
    if kind == "i":
        return str(d)
    if kind == "r":
        return g12(d)
    return d


def check_spec_defaults():
    for s in SPEC:
        assert canon(s, default_text(s)) == default_text(s), s


# ------------------------------------------------------------------------------------------------------------------ case lists
def offers(spec):
    """(accepted [(input, canonical)], refused [input]) from the model"""
    kind, par = spec[2], spec[4]
    cands = []
    if kind == "b":
        cands = ["true", "TRUE", " True ", "1", "on", "ON", "false", "0", "off", "Off\t", "False", "tRuE"]
        cands += ["", "yes", "no", "2", "-1", "tru", "truee", "on off", "t", "01", "00", "y", "of", "onn", " ", "true false"]
    elif kind == "c":
        for w in par:
            cands += [w, w.upper(), "  " + w.capitalize() + " ", w + "x", w[:-1] if len(w) > 1 else w + "0", w + " " + w, "x" + w]
        cands += ["", "other", " ", "-1", "9"]
    elif kind == "i":
        lo, hi = par
        mid = (lo + hi) // 2
        for v in (lo, hi, mid, lo + 1, hi - 1):
            cands += [str(v)]
        cands += ["+%d" % hi, " %d " % mid, "00%d" % hi, str(lo - 1), str(hi + 1), str(hi * 10 + 3), "-" + str(hi + 1), "1.5", str(mid) + ".0", "", "abc", "1e2", "0x10", "--1", "1 2", "99999999999999999999",
                  "+", "-", " ", "5-", "٣", "0" * 12 + str(mid), "+" + "0" * 12 + str(hi), "9" * 9, "1" + "0" * 9, "0" * 9 + str(lo if lo > 0 else hi), "-" + "0" * 9 + "1", "\t" + str(mid), str(mid) + "\t"]
        # wrap-around digit strings above the upper bound (2^64 plus a bound, 2^63 + 1, 2^65 + 1): the model refuses every value above hi
        for big in (2 ** 64 + lo, 2 ** 64 + mid, 2 ** 64 + hi, 2 ** 63 + 1, 2 ** 65 + 1):
            if big > hi:
                cands.append(str(big))
        if lo >= 1:
            cands.append("0")
        if lo <= 0:
            cands.append("-0")
    elif kind == "r":
        lo, hi, excl = par
        mid = (lo + hi) / 2.0
        span = max(abs(lo), abs(hi), 1.0)
        for v in (lo, hi, mid, lo + 0.001 * span, hi - 0.001 * span, lo - 0.001 * span, hi + 0.001 * span, lo - 1e-9 * span, hi + 1e-9 * span, lo + 1e-9 * span, hi - 1e-9 * span, lo - 1e-3, lo - 1e-6, hi + 1e-3, hi + 1e-6):
            cands += [repr(v)]
        # nearest doubles around each bound, printed with repr (17 significant digits) so each text parses to exactly that double; the model compares the parsed value to the bounds
        # exactly, so the neighbour inside a bound is accepted (canonical text from the model) and the neighbour outside is refused, and an excluded lower bound itself is refused;
        # a bound of 0 also gets the smallest positive double and 1e-300, a bound away from 0 also gets offsets of 5e-13 of its magnitude on both sides
        edge = [lo, hi, math.nextafter(lo, -math.inf), math.nextafter(lo, math.inf), math.nextafter(hi, math.inf), math.nextafter(hi, -math.inf), lo * (1 - 5e-13), hi * (1 + 5e-13)]
        for b in (lo, hi):
            if b == 0:
                edge += [5e-324, -5e-324, 1e-300, -1e-300]
            else:
                edge += [b - 5e-13 * abs(b), b + 5e-13 * abs(b)]
        cands += [repr(v) for v in edge]
        # more than ten significant digits: canonical real text is a ten digit rounding (kills a wider precision), 11 digits just above the limit
        for e in (-2, -1, 0, 1, 2, 4, 5):
            for sgn in ("", "-"):
                for m10 in ("1.2345678907", "1.2345678901234", "1.234567890149", "9.876543210987654", "1.00000000004"):
                    cands.append("%s%se%d" % (sgn, m10, e))
        cands += ["12.345678901234", "0.12345678901", "0.123456789012345", "-12.345678901234", "-0.12345678901", "0.99999999994", "0.99999999996"]
        cands += ["%.3e" % mid,"+" + repr(mid), " " + repr(mid) + " ", "." + "5", "5.", "0", "-0", "-0.0", str(int(hi)), str(int(hi) + 1), "1e999", "-1e999", "nan", "inf", "-inf", "", "abc", "1.2.3",
                  "0x1p3", "1,5", "1 2", "e5", ".", "+", "1e", "1e+", "--1", "1d2", "1f", "٣", g12(mid) + "e0", g12(mid) + "E+0", g12(mid) + "e-0", g12(mid) + "e00", g12(mid / 10.0) + "e1", g12(mid * 10.0) + "e-1", "\t" + g12(mid), g12(mid) + "\t"]
    elif kind == "k":
        cands = ["#a1B2c3", "a1B2c3", "#000000", "#FFFFFF", " #ff00ff ", "123456", "#abcdef", "ABCDEF", "", "#fff", "#12345", "#1234567", "#GGGGGG", "##112233", "12 456", "#12345g", "rgb(1,2,3)", "#", "0x112233", "#12-456"]
    elif kind == "t":
        mx, empty = par
        cands = ["x", "  padded  ", "a b", "a" * mx, "a" * (mx + 1), "", "   ", "tab\tinside", "line\nbreak", "ctl\001", "del\177", "\tlead", "trail \t", " ", "\t", "\t\t", "caf\u00e9", "\u00e9" * (mx // 2), "\u00e9" * (mx // 2 + 1), "a" * (mx - 1) + " "]
    base = next((c for c in cands if canon(spec, c) not in (None, "")), None) or "x"
    for pad in ("\r", "\x0c", "\x0b", "\n", "\x00", "\xa0", "\x1f"):
        cands += [pad + base, base + pad, pad + base + pad]
    if kind == "t":
        cands += ["a\x1fb", "a\x20b", "a\x7fb", "a\x00b", "a\x80b", "\x1f", "a\x1f"]
    acc, rej, seen = [], [], set()
    for c in cands:
        if c in seen:
            continue
        seen.add(c)
        r = canon(spec, c)
        (acc.append((c, r)) if r is not None else rej.append(c))
    return acc, rej


def undo_script(spec, acc):
    """ops [(op, text, ok, value, undo_depth, redo_depth)] simulated by a journal model; values are distinct canonical spellings"""
    d = default_text(spec)
    vals = []
    for _, c in acc:
        if c != d and c not in vals:
            vals.append(c)
    v1 = vals[0]
    v2 = vals[1] if len(vals) > 1 else None
    cur, undo, redo = d, [], []
    out = []

    def rec(op, text, ok):
        out.append((op, text, ok, cur, len(undo), len(redo)))

    def setv(text):
        nonlocal cur, redo
        c = canon(spec, text)
        assert c is not None
        if c != cur:
            undo.append((cur, c))
            redo = []
            cur = c
        rec("S", text, True)

    def do_undo():
        nonlocal cur
        if not undo:
            rec("U", "", False)
            return
        b, a = undo.pop()
        redo.append((b, a))
        cur = b
        rec("U", "", True)

    def do_redo():
        nonlocal cur
        if not redo:
            rec("R", "", False)
            return
        b, a = redo.pop()
        undo.append((b, a))
        cur = a
        rec("R", "", True)
    alt = v2 if v2 else d
    do_undo()  # nothing to undo yet
    do_redo()  # nothing to redo
    setv(v1)
    setv(v1)  # same value again: accepted, no journal entry
    setv(alt)
    setv(v1)
    setv(alt)  # four journal entries for every setting, two-valued ones included
    do_undo()
    do_undo()
    do_undo()  # cursor 1 of 4: three redo entries pending
    assert len(undo) == 1 and len(redo) == 3
    setv(alt)  # a new change in the middle of the list discards the three pending redo entries
    assert len(undo) == 2 and len(redo) == 0
    do_undo()
    do_undo()
    do_undo()  # past the start
    do_redo()
    do_redo()
    do_redo()  # past the end
    do_undo()
    do_redo()
    return out


def load_cases(spec, acc, rej):
    """texts for Load: (text, bad lines, value of the key afterwards)"""
    key, d = spec[1], default_text(spec)
    vals = []
    for _, c in acc:
        if c != d and c not in vals:
            vals.append(c)
    a1 = vals[0]
    a2 = vals[1] if len(vals) > 1 else a1  # distinct canonical values wherever the kind has two non-default values
    bad_value = rej[0] if rej else None
    cs = []

    def model(text):
        val, bad = d, 0
        for ln in text.split("\n"):
            ln = ln.rstrip("\r").strip(" \t")
            if not ln or ln.startswith("#"):
                continue
            if "=" not in ln:
                bad += 1
                continue
            k, v = ln.split("=", 1)
            sp = spec if k.strip(" \t") == key else None
            other = k.strip(" \t") in OTHER_KEYS
            if sp is None:
                if not other:
                    bad += 1
                else:
                    c = canon(OTHER_KEYS[k.strip(" \t")], v)
                    if c is None:
                        bad += 1
                continue
            c = canon(spec, v)
            if c is None:
                bad += 1
            else:
                val = c
        return val, bad
    texts = ["", "%s=%s\n" % (key, a1), "%s=%s\n%s=%s\n" % (key, a1, key, a2), "nosuch.key=1\n%s=%s\n" % (key, a1), "%s %s\n" % (key, a1), "  %s = %s  \r\n# comment\n\n%s\n" % (key, a1, "   "),
             "%s=%s\nx" % (key, a1), "%s=%s\n\n\n" % (key, a1), "\n%s=%s" % (key, a1), "x", "%s=%s\r\n%s=zz\r\n" % (key, a1, key), "junk\n%s=%s\n" % (key, a1), "%s=%s\njunk\n" % (key, a1),
             "%s\n" % key, "=%s\n" % a1, "%s=%s" % (key, a1), "# %s=%s\n" % (key, a1),
             "%s=%s\n%s=%s\n" % (key, a1, key, d)]  # alternative value then the default: the later line, the default, must win
    if bad_value is not None:
        texts.append("%s=%s\n" % (key, bad_value.replace("\n", "").replace("\r", "")) if "\n" not in bad_value and "\r" not in bad_value else "%s=zz\n" % key)
        texts.append("%s=%s\n%s=%s\n" % (key, a1, key, "zz" if spec[2] != "t" else "a\001"))
    bv = next((x for x in rej if "\n" not in x and "\r" not in x), "zz" if spec[2] != "t" else "a\001")
    mixed3 = "junk\nnosuch.key=1\n%s=%s\n%s=%s\n" % (key, bv, key, a1)  # no equals sign, unknown key, refused value, then a good line
    mixed5 = "=x\nnoequals\nnosuch.key=1\n%s=%s\n%s=%s\n%s=%s\n" % (key, bv, key, a1, key, bv)  # five lines it cannot apply, one good line between
    texts += [mixed3, mixed5]
    for t in texts:
        v, b = model(t)
        cs.append((t, b, v))
    assert cs[-2][1] == 3 and cs[-2][2] == a1 and cs[-1][1] == 5 and cs[-1][2] == a1
    return cs


OTHER_KEYS = {s[1]: s for s in SPEC}


# ------------------------------------------------------------------------------------------------------------------ rows
def type_text(spec):
    kind, par = spec[2], spec[4]
    d = default_text(spec)
    if kind == "b":
        return "a switch (true, false, 1, 0, on or off in any letter case), default %s" % d
    if kind == "c":
        return "one of the words %s (any letter case), default %s" % (", ".join(par), d)
    if kind == "i":
        return "a whole number from %d to %d, default %s" % (par[0], par[1], d)
    if kind == "r":
        return "a decimal number %s %s up to %s (bounds compared to double precision), default %s" % ("above" if par[2] else "from", g12(par[0]), g12(par[1]), d)
    if kind == "k":
        return "a colour of six hexadecimal digits with or without a leading #, kept as #RRGGBB in capitals, default %s" % d
    mx, empty = par
    return "text of at most %d bytes with blanks around it removed, no control characters, %s, default \"%s\"" % (mx, "an empty text is accepted" if empty else "an empty text is refused", d)


def camel(key):
    return "".join(w.capitalize() for w in re.split(r"[._]", key))


def build_rows(reg):
    rows = []
    CL = {
        "c1": "the setting is declared with its kind and default, listed with all the other declared settings in the saved text in key order, and the default is what a new model holds",
        "c2": "every offered text that fits the declared kind and range is accepted (letter case, blanks, sign and leading zeros as the kind allows) and stored in its canonical spelling, including both ends of the range",
        "c3": "every other text (wrong kind, just outside a bound, empty, malformed or too long) is refused with a message that names the setting, and the stored value and the undo list stay as they were",
        "c4": "a changed value is written as its key=value line in the saved text with every other setting at its default, and a model loading that text holds the same value",
        "c5": "loading settings text counts the lines it cannot apply (no equals sign, unknown key, refused value), applies the later of two lines for one key, ignores blank and comment lines, and resets everything else to the defaults and the undo list to empty",
        "c6": "undo restores the value before the last change, redo applies it again, both report false at the ends of the list, a change that keeps the value adds no entry, and a new change after an undo discards the redo list",
    }
    for idx, spec in enumerate(SPEC):
        rid, key = spec[0], spec[1]
        name, does = spec[5], spec[6]
        par, pdir = reg[rid]
        assert par["status"] == "open" and all(a["test_id"].startswith(("T-", "acc.")) for a in par["acceptance"]), rid
        code = rid.split("-")[1]
        tok = TOKEN.get(rid)
        cl = dict(CL)
        if tok:
            cl["c7"] = "the word %s is one of the declared words: it is accepted, stored and written to the saved text under this key" % tok
        test = "FamCensusOneHundredSixteen" + camel(key) + (camel(tok) if tok else "")
        op = "the model setting %s as %s" % (key, type_text(spec))
        rows.append({
            "id": rid, "program_dir": pdir, "key": key, "token": tok, "test": test, "spec": spec,
            "op": op, "name": name, "does": does, "clauses": cl, "split": "D8-%s-SPLITB-%04d" % (code, SPLIT0 + idx),
            "statement": "Dino 8 keeps the %s setting (%s) as the model setting %s, %s: it takes only values so declared, refuses every other text with a message naming the setting and leaves the stored value unchanged, writes it as one line of the saved settings text and restores it on reload, and undoes and redoes each change." % (name, does, key, type_text(spec)),
            "rest": "what the setting does in the application (%s), the reference application's own panel, values, ranges and defaults, and its own file format" % does,
            "corpus": "fam_censusonehundredsixteen_tests.cpp: %s offered the oracle's accepted and refused texts, saved and reloaded, loaded from 22 settings texts, and walked through an undo and redo script" % key,
        })
    return rows


def tolerance():
    return {"class": "EXACT", "threshold": "canonical text and refusal of every offer compared exactly; canonical real text is the number printed with %.10g (a rounding to ten significant digits, so inputs with more digits lose the rest); both sides of every bound are offered"}


def emit(reg):
    check_spec_defaults()
    rows = build_rows(reg)
    keys = sorted({s[1] for s in SPEC})
    assert len(keys) == len({s[1] for s in SPEC})
    D = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredsixteen.py - do not edit; regenerate with the script.",
         "// Case tables of the census116 family. Every expected value comes from the Python model named in the generator.",
         "#pragma once", "", "#include <vector>", "", '#include "../fam_censusonehundredsixteen_types.h"', "", "namespace fam_censusonehundredsixteen {", ""]
    D.append("inline const std::vector<Declared> k_declared = {")
    done = set()
    for s in sorted(SPEC, key=lambda s: s[1]):
        if s[1] in done:
            continue
        done.add(s[1])
        D.append("    {%s, '%s', %s}," % (q(s[1]), s[2], q(default_text(s))))
    D.append("};")
    D.append("")
    D.append("inline const std::vector<RowCase> k_rows = {")
    for r in rows:
        spec = r["spec"]
        acc, rej = offers(spec)
        assert len(acc) >= 4 and len(rej) >= 4, (r["id"], len(acc), len(rej))
        vals = [c for _, c in acc if c != default_text(spec)]
        assert vals
        script = undo_script(spec, acc)
        lc = load_cases(spec, acc, rej)
        assert len(lc) == 22, (r["id"], len(lc))  # the corpus text says 22 settings texts
        D.append("    {%s, %s, '%s', %s, %s," % (q(r["id"]), q(r["key"]), spec[2], q(default_text(spec)), q(r["token"] or "")))
        D.append("     {" + ", ".join(q(w) for w in (spec[4] if spec[2] == "c" else [])) + "},")
        D.append("     {" + ", ".join("{%s, %s}" % (q(a), q(c)) for a, c in acc) + "},")
        D.append("     {" + ", ".join(sq(x) for x in rej) + "},")
        D.append("     {" + ", ".join("{'%s', %s, %s, %s, %d, %d}" % (o, q(t), "true" if ok else "false", q(v), u, rd) for o, t, ok, v, u, rd in script) + "},")
        D.append("     {" + ", ".join("{%s, %d, %s}" % (q(t), b, q(v)) for t, b, v in lc) + "}},")
    D.append("};")
    D.append("")
    D.append("}  // namespace fam_censusonehundredsixteen")
    T = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredsixteen.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censusonehundredsixteen_data.h through fam_censusonehundredsixteen_support.h.",
         '#include "data/fam_censusonehundredsixteen_data.h"', '#include "fam_censusonehundredsixteen_support.h"', '#include "test_registry.h"', ""]
    ns = "fam_censusonehundredsixteen::"
    for r in rows:
        rid = r["id"]
        T.append("D8_EXTRA_TEST(%s) {" % r["test"])
        calls = [("c1", "CheckDeclared"), ("c2", "CheckAccepts"), ("c3", "CheckRefuses"), ("c4", "CheckSaveReload"), ("c5", "CheckLoad"), ("c6", "CheckUndoRedo")]
        if r["token"]:
            calls.append(("c7", "CheckWord"))
        for cl, fn in calls:
            T.append("  // clause: %s %s" % (rid, cl))
            T.append('  %s%s("%s");' % (ns, fn, rid))
        T.append("}")
        T.append("")
    return "\n".join(D), "\n".join(T), rows


def rows_json(rows):
    out = []
    for r in rows:
        notes = "P2 census116 2026-12-31: test extra::%s in dino8-kernel/tests/extra/fam_censusonehundredsixteen_tests.cpp, tables from tools/xo/family_harness/gen_censusonehundredsixteen.py (oracle: a Python model of the setting kinds: word, whole number, decimal grammar, hex colour, text rules, key=value lines and an undo journal); clauses %s all asserted; narrowed to %s, remainder in open row %s" % (
            r["test"], ", ".join(sorted(r["clauses"])), r["op"], r["split"])
        out.append({"id": r["id"], "split_id": r["split"], "test": "extra::" + r["test"], "program": r["program_dir"], "op": r["op"], "statement": r["statement"],
                    "corpus": r["corpus"], "tolerance": tolerance(), "clauses": [{"id": c, "text": r["clauses"][c]} for c in sorted(r["clauses"])],
                    "rest": r["rest"], "notes": notes})
    return out


def main():
    reg = load_register()
    data, tests, rows = emit(reg)
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusonehundredsixteen_data.h"): data + "\n",
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusonehundredsixteen_tests.cpp"): tests + "\n",
        os.path.join(ROOT, "tools", "xo", "family_harness", "censusonehundredsixteen_rows.json"): json.dumps(rows_json(rows), indent=1, ensure_ascii=False) + "\n",
    }
    bad = 0
    for p, txt in outs.items():
        if "--check" in sys.argv:
            if not os.path.exists(p) or open(p, encoding="utf-8").read() != txt:
                print("DIFFERS:", p)
                bad = 1
        else:
            os.makedirs(os.path.dirname(p), exist_ok=True)
            open(p, "w", encoding="utf-8", newline="\n").write(txt)
            print("wrote", os.path.relpath(p, ROOT))
    print("rows", len(rows))
    sys.exit(bad)


if __name__ == "__main__":
    main()
