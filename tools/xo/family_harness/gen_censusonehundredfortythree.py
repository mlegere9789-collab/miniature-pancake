#!/usr/bin/env python3
"""Oracle generator of the census143 family: typed model settings (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censusonehundredfortythree_data.h, dino8-kernel/tests/extra/fam_censusonehundredfortythree_tests.cpp and
tools/xo/family_harness/censusonehundredfortythree_rows.json. `--check` fails when a committed output differs.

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
SPLIT0 = 9710
BASE_REF = "origin/claude/pdf-audit-i2bvwm"

# (row id, key, kind, default, params, feature name, what the row says it does)
#   kind: b switch, c choice (params = words), i whole (lo, hi), r real (lo, hi, lo_excl), k colour, t text (max_len, allow_empty)
# Names, words, ranges and defaults below are Dino 8's own definitions taken from the meaning of each row text (a length, an angle, a distance,
# a unit, a count of decimals, a scale), not values of any other program. Each setting stands for the one typed parameter the row text talks about.
SPEC = [
    ('D8-REVIT-IFC-0004', 'ifc.space_boundary_level', 'c', 'none', ['none', 'first', 'second'], 'Space Boundary Level', 'the level of room and space boundaries written on an export for energy analysis: none, first level or second level'),
    ('D8-REVIT-IFC-0005', 'ifc.tessellation_level', 'c', 'medium', ['extra_low', 'low', 'medium', 'high'], 'Tessellation Level', 'how finely stairs, ramps, railings, floors, spaces and fittings are meshed on export: extra low, low, medium or high'),
    ('D8-REVIT-IFC-0011', 'ifc.solid_geometry', 'c', 'mixed', ['extrusion', 'brep', 'mixed', 'triangulated'], 'Solid Geometry Form', 'how solid geometry is written: extrusions, boundary representations, a mix of both inside one entity, or triangulated faces'),
    ('D8-REVIT-IFC-0022', 'ifc.link_origin', 'c', 'internal_origin', ['internal_origin', 'survey_point'], 'Linked Model Origin', 'whether a linked model is positioned by the host internal origin or by the host survey point'),
    ('D8-REVIT-IFC-0033', 'ifc.linked_output', 'c', 'separate', ['separate', 'combined', 'shared_site'], 'Linked Model Output', 'whether linked models are written as separate files, as one combined project or as one shared site'),
    ('D8-REVIT-IFC-0034', 'ifc.split_by_story', 'b', False, None, 'Split By Story', 'whether multi-level walls, columns and ducts are split at each building-story level during export'),
    ('D8-REVIT-COLLAB-0003', 'worksets.grey_others', 'b', True, None, 'Grey Other Worksets', 'whether the worksets other than the active one are shown greyed'),
    ('D8-REVIT-COLLAB-0009', 'backup.becomes_central', 'b', False, None, 'Backup Becomes Central', 'whether an extracted backup version replaces the central model (only when saved explicitly as one)'),
    ('D8-REVIT-COLLAB-0010', 'collab.colour_by', 'c', 'owner', ['owner', 'checkout_status', 'model_updates', 'workset'], 'Collaboration Colour Mode', 'what elements are coloured by in a view: owner, checkout status, model updates or workset'),
    ('D8-REVIT-COLLAB-0011', 'detach.worksets', 'c', 'keep', ['keep', 'discard'], 'Detach Workset Handling', 'whether worksets are kept or discarded when a workshared file is opened detached from the central'),
    ('D8-REVIT-COLLAB-0013', 'sync.compact_central', 'b', False, None, 'Compact Central On Sync', 'whether the central file is shrunk while saving, at the cost of a longer synchronize'),
    ('D8-REVIT-COLLAB-0019', 'cloud.open_mode', 'c', 'plain', ['plain', 'worksets', 'audit'], 'Cloud Open Mode', 'how a cloud model is opened: plainly, with worksets or with an audit'),
    ('D8-REVIT-COLLAB-0022', 'collab.save_reminder_minutes', 'i', 30, (1, 600), 'Save Reminder Interval', 'the number of minutes between save reminders'),
    ('D8-REVIT-COLLAB-0024', 'link.transparency_percent', 'i', 0, (0, 100), 'Coordination Link Transparency', 'the transparency in percent of a linked coordination model'),
    ('D8-ARCHICAD-IFC-0001', 'ifc.schema', 'c', 'ifc4', ['ifc2x3', 'ifc4', 'ifc4x3'], 'Export Schema', 'the schema an IFC export is written in: IFC2x3, IFC4 or IFC4.3'),
    ('D8-ARCHICAD-IFC-0004', 'ifc.geometry_mode', 'c', 'parametric_with_brep', ['brep_all', 'parametric', 'parametric_with_brep'], 'Element Geometry Mode', 'how element geometry is exported: boundary representation for all, parametric extrusions and revolutions, or parametric with boundary representation exceptions'),
    ('D8-ARCHICAD-IFC-0008', 'ifc.space_boundaries', 'b', False, None, 'Export Space Boundaries', 'whether zones export their space boundary geometry'),
    ('D8-ARCHICAD-IFC-0037', 'markup.duplicates', 'c', 'skip', ['skip', 'include'], 'Markup Duplicates', 'whether duplicate markups are skipped or included when markups are imported back as issues'),
    ('D8-ARCHICAD-IFC-0040', 'cad.merge_target', 'c', 'model_space', ['model_space', 'paper_spaces', 'external_drawing'], 'Drawing File Merge Target', 'where a drawing file goes: merged as model space, appended as paper spaces, or placed as an external drawing'),
    ('D8-ARCHICAD-IFC-0047', 'pointcloud.scale', 'r', 1, (0.001, 1000, False), 'Point Cloud Scale', 'the scale factor applied to an imported point cloud'),
    ('D8-ARCHICAD-IFC-0058', 'issues.import_scope', 'c', 'all', ['selected', 'marked', 'all'], 'Issue Import Scope', 'which issues are imported: selected, marked or all'),
    ('D8-ARCHICAD-PROPS-0004', 'property.default_kind', 'c', 'undefined', ['undefined', 'fixed', 'expression'], 'Property Default Kind', 'whether a property default is undefined, a fixed value or an expression'),
    ('D8-ARCHICAD-PROPS-0005', 'property.availability', 'c', 'all', ['all', 'none', 'custom'], 'Property Availability', 'whether a property is available to all classifications, to none or to a custom selection'),
    ('D8-ARCHICAD-PROPS-0011', 'element.structural_function', 'c', 'undefined', ['undefined', 'load_bearing', 'non_load_bearing'], 'Structural Function', 'whether an element is marked load-bearing or non-load-bearing as its structural function'),
    ('D8-ARCHICAD-PROPS-0046', 'id.renumber_scope', 'c', 'all_of_type', ['all_of_type', 'selection_only'], 'Renumber Scope', 'whether the ID manager renumbers every element of the chosen type or only the selection'),
    ('D8-ARCHICAD-NAV-0013', 'view3d.projection', 'c', 'perspective', ['parallel', 'perspective'], 'Projection Type', 'whether a 3D view uses a parallel or a perspective projection'),
    ('D8-ARCHICAD-NAV-0014', 'doc3d.source', 'c', 'floor_plan', ['floor_plan', 'window_projection'], 'Document Source', 'whether a 3D document is generated from a floor plan projection or from the 3D window projection'),
    ('D8-ARCHICAD-NAV-0020', 'master.draw_order', 'c', 'below', ['above', 'below'], 'Master Draw Order', 'whether master layout items draw above or below the layout content'),
    ('D8-ARCHICAD-NAV-0021', 'drawing.update_mode', 'c', 'auto', ['auto', 'manual'], 'Drawing Update Mode', 'whether a placed drawing updates automatically or only on demand'),
    ('D8-ARCHICAD-NAV-0022', 'drawing.scale_denominator', 'i', 100, (1, 100000), 'Drawing Scale', 'the denominator of the scale of a placed drawing'),
    ('D8-ARCHICAD-NAV-0026', 'layout_id.mode', 'c', 'subset_hierarchy', ['subset_hierarchy', 'flat'], 'Layout ID Mode', 'whether layout IDs follow the subset hierarchy or a flat order'),
    ('D8-ARCHICAD-NAV-0028', 'pdf.output', 'c', 'merged', ['merged', 'separate'], 'PDF Output', 'whether layouts or views are published to one merged PDF or to separate PDFs'),
    ('D8-ARCHICAD-NAV-0031', 'print.scaling', 'c', 'fit_to_page', ['fit_to_page', 'percent'], 'Print Scaling', 'whether a print is fitted to the page or scaled by a percentage'),
    ('D8-ARCHICAD-NAV-0032', 'image.format', 'c', 'png', ['bmp', 'jpeg', 'gif', 'tiff', 'png'], 'Image Format', 'the format views or layouts are saved as: BMP, JPEG, GIF, TIFF or PNG'),
    ('D8-ARCHICAD-NAV-0034', 'publish.structure', 'c', 'folders', ['single_file', 'folders', 'flat'], 'Publish Structure', 'whether a publisher set saves a single file, a real folder structure or a flat structure'),
    ('D8-ARCHICAD-NAV-0051', 'publish.target', 'c', 'whole_set', ['whole_set', 'selected_items', 'current_transmittal'], 'Publish Target', 'whether publishing targets the whole set, only selected items, or only layouts in the current transmittal set'),
    ('D8-ARCHICAD-NAV-0053', 'arrange.sequence', 'c', 'name', ['name', 'id', 'navigator_position'], 'Arrange Sequence', 'whether automatically arranged drawings are sequenced by name, by ID or by navigator position'),
    ('D8-ARCHICAD-NAV-0054', 'viewindex.filter', 'c', 'none', ['none', 'not_on_layout', 'not_in_publisher'], 'View Index Filter', 'whether a view index lists all views, only views not on any layout or only views not in any publisher set'),
    ('D8-ARCHICAD-HOTLINK-0002', 'hotlink.alignment', 'c', 'project_origin', ['project_origin', 'survey_point'], 'Hotlink Alignment', 'whether a placed module is aligned to the project origin or the survey point'),
    ('D8-ARCHICAD-HOTLINK-0008', 'hotlink.nested_modules', 'c', 'include', ['include', 'skip'], 'Nested Modules', 'whether nested modules are included or skipped in a placed hotlink'),
    ('D8-ARCHICAD-HOTLINK-0024', 'xref.nested_handling', 'c', 'attachment', ['attachment', 'overlay'], 'Nested Reference Handling', 'whether nested references of an attached drawing file are handled as attachment or as overlay'),
    ('D8-ARCHICAD-MEP-0001', 'duct.segment_shape', 'c', 'rectangular', ['rectangular', 'circular'], 'Duct Segment Shape', 'whether a duct route segment is rectangular or circular'),
    ('D8-ARCHICAD-MEP-0011', 'opening.offset_mm', 'r', 2.5, (0, 1000, True), 'Opening Offset', 'the offset in millimetres, above zero, of an opening made where an element crosses a wall or slab'),
    ('D8-ARCHICAD-MEP-0015', 'mep.plan_display', 'c', 'projected', ['projected', 'full', 'simplified', 'schematic'], 'Plan Display Mode', 'how MEP elements show in plan: projected, full with insulation, simplified without it, or schematic'),
    ('D8-ARCHICAD-MEP-0016', 'system.route_kind', 'c', 'duct', ['duct', 'pipe', 'cable'], 'System Route Kind', 'whether a system is bound to ductwork, pipework or cabling'),
    ('D8-ARCHICAD-TEAM-0018', 'rollback.mode', 'c', 'new_project', ['overwrite', 'new_project'], 'Rollback Mode', 'whether a rollback overwrites the current project or creates a new one from the snapshot'),
    ('D8-ARCHICAD-TEAM-0026', 'team.colour_mode', 'c', 'own_free_others', ['by_user', 'own_free_others'], 'Reservation Colour Mode', 'whether the model is coloured by owning user or as own, free and others'),
    ('D8-ARCHICAD-RENO-0004', 'reno.filter', 'c', 'existing_plan', ['existing_plan', 'demolition_plan', 'after_demolition', 'planned_status'], 'Renovation Filter', 'which predefined renovation filter is shown'),
    ('D8-ARCHICAD-RENO-0005', 'reno.cut_fill', 'c', 'original', ['original', 'solid'], 'Renovation Cut Fill', 'whether the cut fill of existing or demolished elements keeps its own fill or is replaced by a solid fill'),
    ('D8-ARCHICAD-RENO-0014', 'reno.fallback_status', 'c', 'existing', ['existing', 'demolished', 'new'], 'Fallback Renovation Status', 'the renovation status given on IFC import to elements that have none'),
    ('D8-ARCHICAD-RENO-0025', 'reno.exclude_annotations', 'b', True, None, 'Exclude Annotations', 'whether annotation elements are excluded from renovation overrides'),
    ('D8-ARCHICAD-GRAPHIC-0020', 'cutting_planes.max', 'i', 0, (0, 9), 'Cutting Plane Count', 'the number of cutting planes that cut away the 3D model, at most nine'),
    ('D8-ARCHICAD-GRAPHIC-0023', 'curtain.detail_level', 'c', 'detailed', ['detailed', 'simplified', 'schematic'], 'Curtain Wall Detail', 'whether curtain wall parts display detailed, simplified or schematic'),
    ('D8-ARCHICAD-GRAPHIC-0026', 'style.view_mode', 'c', 'shading', ['wireframe', 'hidden_line', 'shading'], '3D View Mode', 'whether a 3D style shows wireframe, hidden line or shading'),
    ('D8-ARCHICAD-GRAPHIC-0028', 'sketch.line_style', 'c', 'pencil', ['felt_tip', 'pencil', 'graphite', 'marker'], 'Sketch Line Style', 'the line style of the sketch rendering: felt-tip, pencil, graphite or marker'),
    ('D8-ARCHICAD-GRAPHIC-0030', 'style.contour_quality', 'i', 5, (1, 10), 'Contour Quality', 'the quality setting of drawn model contours'),
    ('D8-ARCHICAD-GRAPHIC-0034', 'display.filter', 'c', 'all', ['all', 'selected', 'story_range'], 'Display Filter', 'whether the 3D window shows everything, only selected elements, or a limited story range'),
    ('D8-ARCHICAD-CAD2D-0001', 'fill.orientation', 'c', 'project_origin', ['project_origin', 'fill_origin'], 'Fill Orientation', 'whether fill patterns are oriented to the project origin or to a fill origin'),
    ('D8-ARCHICAD-CAD2D-0015', 'elevation.dimension_origin', 'c', 'project_zero', ['project_zero', 'sea_level', 'reference_level'], 'Elevation Dimension Origin', 'whether elevation dimensions measure from project zero, sea level or a reference level'),
    ('D8-ARCHICAD-CAD2D-0020', 'gradient.kind', 'c', 'linear', ['linear', 'radial'], 'Gradient Kind', 'whether a gradient fill is linear or radial'),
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
        for w in (2 ** 64 + lo, 2 ** 64 + mid, 2 ** 64 + hi, 2 ** 63 + 1, 2 ** 65 + 1):  # digit strings that wrap an unsigned 64-bit value
            for pre in ("", "+", "0", "+000", "-"):
                cands.append(pre + str(w))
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
        # more than ten significant digits: canonical real text is a ten digit rounding (kills a wider precision), 11 digits just above the limit
        eh = int(math.floor(math.log10(hi))) if hi > 0 else 0  # exponents just below the top of the range, so long inputs are accepted for ranges far from 1
        for e in sorted({-2, -1, 0, 1, 2, 4, 5, eh - 1, eh - 2}):
            for sgn in ("", "-"):
                for m10 in ("1.2345678907", "1.2345678901234", "1.234567890149", "9.876543210987654", "1.00000000004"):
                    cands.append("%s%se%d" % (sgn, m10, e))
        cands += ["12.345678901234", "0.12345678901", "0.123456789012345", "-12.345678901234", "-0.12345678901", "0.99999999994", "0.99999999996"]
        cands += ["%.3e" % mid,"+" + repr(mid), " " + repr(mid) + " ", "." + "5", "5.", "0", "-0", "-0.0", str(int(hi)), str(int(hi) + 1), "1e999", "-1e999", "nan", "inf", "-inf", "", "abc", "1.2.3",
                  "0x1p3", "1,5", "1 2", "e5", ".", "+", "1e", "1e+", "--1", "1d2", "1f", "٣", g12(mid) + "e0", g12(mid) + "E+0", g12(mid) + "e-0", g12(mid) + "e00", g12(mid / 10.0) + "e1", g12(mid * 10.0) + "e-1", "\t" + g12(mid), g12(mid) + "\t"]
    elif kind == "k":
        cands = ["#a1B2c3", "a1B2c3", "#000000", "#FFFFFF", " #ff00ff ", "123456", "#abcdef", "ABCDEF", "", "#fff", "#12345", "#1234567", "#12345678", "12345678", "#1f1f1f1", "#GGGGGG", "##112233", "12 456", "#12345g", "rgb(1,2,3)", "#", "0x112233", "#12-456"]
    elif kind == "t":
        mx, empty = par
        # texts with an equals sign and with a leading hash come first: the first accepted text that differs from the default is the alternative
        # value of the save and reload and the undo scripts, so a saved line "key=a=b" must come back whole and "key=#h" must not read as a comment
        cands = ["a=b", "x=", "=x", "#h", "x", "  padded  ", "a b", "a" * mx, "a" * (mx + 1), "", "   ", "tab\tinside", "line\nbreak", "ctl\001", "del\177", "\tlead", "trail \t", " ", "\t", "\t\t", "caf\u00e9", "\u00e9" * (mx // 2), "\u00e9" * (mx // 2 + 1), "a" * (mx - 1) + " "]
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
    if spec[2] == "t":
        # values that carry an equals sign or start with a hash: only the first equals sign of a line splits key from value
        for t in ["%s=a=b\n" % key, "%s==x\n" % key, "%s=x=\n" % key, "%s=#h\n" % key, "  %s = a=b = c  \n" % key, "a=b\n%s=#h\n" % key]:
            v, b = model(t)
            cs.append((t, b, v))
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
        "c3": "every other text (wrong kind, just outside a bound, empty, malformed or too long) is refused with a message that names the setting, and the stored value, the undo list and the redo list (also while redo entries are pending, which a later redo still applies) stay as they were",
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
        assert tok is None or tok in spec[4], rid
        cl = dict(CL)
        if tok:
            cl["c7"] = "the word %s is one of the declared words: it is accepted, stored and written to the saved text under this key" % tok
        test = "FamCensusOneHundredFortyThree" + camel(key) + (camel(tok) if tok else "")
        op = "the model setting %s as %s" % (key, type_text(spec))
        rows.append({
            "id": rid, "program_dir": pdir, "key": key, "token": tok, "test": test, "spec": spec,
            "op": op, "name": name, "does": does, "clauses": cl, "split": "D8-%s-SPLITB-%04d" % (code, SPLIT0 + idx),
            "statement": "Dino 8 keeps the %s setting (%s) as the model setting %s, %s: it takes only values so declared, refuses every other text with a message naming the setting and leaves the stored value unchanged, writes it as one line of the saved settings text and restores it on reload, and undoes and redoes each change." % (name, does, key, type_text(spec)),
            "rest": "what the setting does in the application (%s), the reference application's own panel, values, ranges and defaults, and its own file format" % does,
            "corpus": "fam_censusonehundredfortythree_tests.cpp: %s offered the oracle's accepted and refused texts, saved and reloaded, loaded from %d settings texts, refused while redo entries are pending, and walked through an undo and redo script" % (key, 28 if spec[2] == "t" else 22),
        })
    return rows


def tolerance():
    return {"class": "EXACT", "threshold": "canonical text and refusal of every offer compared exactly; canonical real text is the number printed with %.10g (a rounding to ten significant digits, so inputs with more digits lose the rest); both sides of every bound are offered"}


def emit(reg):
    check_spec_defaults()
    rows = build_rows(reg)
    keys = sorted({s[1] for s in SPEC})
    assert len(keys) == len({s[1] for s in SPEC})
    D = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredfortythree.py - do not edit; regenerate with the script.",
         "// Case tables of the census143 family. Every expected value comes from the Python model named in the generator.",
         "#pragma once", "", "#include <vector>", "", '#include "../fam_censusonehundredfortythree_types.h"', "", "namespace fam_censusonehundredfortythree {", ""]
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
        assert len(lc) == (28 if spec[2] == 't' else 22), (r["id"], len(lc))  # the corpus text says so
        D.append("    {%s, %s, '%s', %s, %s," % (q(r["id"]), q(r["key"]), spec[2], q(default_text(spec)), q(r["token"] or "")))
        D.append("     {" + ", ".join(q(w) for w in (spec[4] if spec[2] == "c" else [])) + "},")
        D.append("     {" + ", ".join("{%s, %s}" % (q(a), q(c)) for a, c in acc) + "},")
        D.append("     {" + ", ".join(sq(x) for x in rej) + "},")
        D.append("     {" + ", ".join("{'%s', %s, %s, %s, %d, %d}" % (o, q(t), "true" if ok else "false", q(v), u, rd) for o, t, ok, v, u, rd in script) + "},")
        D.append("     {" + ", ".join("{%s, %d, %s}" % (q(t), b, q(v)) for t, b, v in lc) + "}},")
    D.append("};")
    D.append("")
    D.append("}  // namespace fam_censusonehundredfortythree")
    T = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredfortythree.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censusonehundredfortythree_data.h through fam_censusonehundredfortythree_support.h.",
         '#include "data/fam_censusonehundredfortythree_data.h"', '#include "fam_censusonehundredfortythree_support.h"', '#include "test_registry.h"', ""]
    ns = "fam_censusonehundredfortythree::"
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
        notes = "P2 census143 2027-01-01: test extra::%s in dino8-kernel/tests/extra/fam_censusonehundredfortythree_tests.cpp, tables from tools/xo/family_harness/gen_censusonehundredfortythree.py (oracle: a Python model of the setting kinds: word, whole number, decimal grammar, hex colour, text rules, key=value lines and an undo journal); clauses %s all asserted; narrowed to %s, remainder in open row %s" % (
            r["test"], ", ".join(sorted(r["clauses"])), r["op"], r["split"])
        out.append({"id": r["id"], "split_id": r["split"], "test": "extra::" + r["test"], "program": r["program_dir"], "op": r["op"], "statement": r["statement"],
                    "corpus": r["corpus"], "tolerance": tolerance(), "clauses": [{"id": c, "text": r["clauses"][c]} for c in sorted(r["clauses"])],
                    "rest": r["rest"], "notes": notes})
    return out


def main():
    reg = load_register()
    data, tests, rows = emit(reg)
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusonehundredfortythree_data.h"): data + "\n",
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusonehundredfortythree_tests.cpp"): tests + "\n",
        os.path.join(ROOT, "tools", "xo", "family_harness", "censusonehundredfortythree_rows.json"): json.dumps(rows_json(rows), indent=1, ensure_ascii=False) + "\n",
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
