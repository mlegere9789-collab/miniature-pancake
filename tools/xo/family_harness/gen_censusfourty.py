#!/usr/bin/env python3
"""Generator and independent oracle of the census40 family (typed export and import option profiles, mapping tables and named setup lists).

The spec table below (profiles, options, maps) is written from the row texts in this file's own words; no vendor value is used. The reference model
(RefProfile, RefMap, RefSetups) is a separate Python implementation (regular expressions, state lists with a pointer) of the behaviour documented in
dino8-kernel/include/dino8/kernel/interop_profile.h. It writes dino8-kernel/tests/extra/data/fam_exchange_settings_data.h,
dino8-kernel/tests/extra/fam_exchange_settings_tests.cpp and tools/xo/family_harness/censusfourty_rows.json. Standard library only."""
import json
import os
import re

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
NS = "fam_exchange_settings"


# ---------------------------------------------------------------------------------------------------------------------------------
# spec table
def B(key, default="false", **kw):
    d = dict(key=key, type="bool", values=[], lo=0, hi=0, max_len=120, prefix="", default=default, needs_key="", needs_values=[])
    d.update(kw)
    return d


def E(key, values, default, **kw):
    d = B(key, default, **kw)
    d.update(type="enum", values=values)
    return d


def W(key, lo, hi, default, **kw):
    d = B(key, str(default), **kw)
    d.update(type="whole", lo=lo, hi=hi)
    return d


def T(key, default, max_len=120, prefix="", **kw):
    d = B(key, default, **kw)
    d.update(type="text", max_len=max_len, prefix=prefix)
    return d


PROFILES = {
    "ifc_export": [
        E("ifc_version", ["2x3", "4", "4x3"], "4"),
        E("file_type", ["ifc", "ifcxml", "ifczip"], "ifc"),
        T("phase_to_export", "last phase", 64),
        E("space_boundaries", ["none", "level1", "level2"], "none"),
        B("split_by_level"),
        B("schedules_as_property_sets"),
        B("parameter_property_sets", "true"),
        B("rooms_in_3d_views"),
        B("steel_elements"),
        B("room_boundaries_2d"),
        B("name_from_family_and_type"),
        B("parts_as_elements"),
        B("geometry_from_active_view"),
        B("bounding_box"),
        B("links_as_separate_files"),
        E("level_of_detail", ["low", "medium", "high"], "medium"),
        T("classification_settings", "unclassified", 80),
        T("property_mapping_file", "none", 200),
        E("additional_content", ["none", "links", "extra_elements", "both"], "none"),
        T("export_as_class", "IfcBuildingElementProxy", 60, "Ifc"),
        E("link_path_mode", ["absolute", "relative"], "relative"),
    ],
    "dwg_export": [
        E("layer_standard", ["aia", "iso13567", "bs1192"], "aia"),
        E("layer_naming", ["category", "category_and_modifier"], "category"),
        E("colour_mode", ["true_colour", "indexed"], "indexed"),
        B("rooms_as_polylines"),
        B("views_as_external_references"),
        B("hide_scope_boxes", "true"),
        B("hide_reference_planes", "true"),
        B("hide_unreferenced_view_tags", "true"),
        B("keep_coincident_lines"),
        E("coordinate_basis", ["shared", "internal"], "internal"),
        E("solid_mode", ["acis_solid", "polymesh"], "polymesh"),
        E("file_version", ["r2000", "r2004", "r2007", "r2010", "r2013", "r2018"], "r2013"),
        E("file_naming", ["view_name", "sheet_number", "sheet_name_and_number"], "view_name"),
        B("separate_files_per_view"),
    ],
    "ifc_translator": [
        E("geometry_mode", ["extruded", "brep", "tessellated"], "extruded"),
        W("tessellation_level", 1, 5, 3, needs_key="geometry_mode", needs_values=["tessellated"]),
        E("model_view", ["coordination_view_2", "reference_view", "design_transfer_view"], "reference_view"),
        E("space_boundaries", ["none", "level1", "level2"], "none"),
        E("guid_handling", ["keep", "regenerate", "keep_if_valid"], "keep_if_valid"),
        E("property_set_export", ["none", "all", "selected"], "selected"),
        E("site_handling", ["project_origin", "survey_point", "site_location"], "project_origin"),
        W("site_offset_mm", -10000, 10000, 0, needs_key="site_handling", needs_values=["survey_point", "site_location"]),
    ],
    "dwg_translator": [
        E("file_version", ["r2000", "r2004", "r2007", "r2010", "r2013", "r2018"], "r2018"),
    ],
}

# maps: name -> (key spec, value spec)
MAPS = {
    "category_class": (T("category", "x", 60), T("ifc_class", "x", 60, "Ifc")),
    "type_family": (T("ifc_type", "x", 60, "Ifc"), T("family", "x", 80)),
    "layer_modifier": (T("layer", "x", 60), T("suffix", "x", 20)),
    "non_plotting": (T("layer", "x", 60), B("non_plotting", "false")),
    "element_class": (T("element_type", "x", 60), T("ifc_class", "x", 60, "Ifc")),
    "entity_override": (W("element_number", 1, 99999, 1), T("ifc_class", "x", 60, "Ifc")),
    "layer_conversion": (T("cad_layer", "x", 60), T("target_layer", "x", 60)),
    "pen_conversion": (W("cad_colour", 1, 255, 1), W("pen", 1, 255, 1)),
}

# rows: id suffix, program, kind (option, map, setup), profile or map name, key (option) or op name, short description, remainder text
IFC, DWG, ITR, DTR = "ifc_export", "dwg_export", "ifc_translator", "dwg_translator"
ROWS = [
    ("REVIT-CENSUS-2386", "option", IFC, "ifc_version", "the schema version of the exported file", "which version names the reference application lists and how each changes the file written"),
    ("REVIT-CENSUS-2387", "option", IFC, "file_type", "plain, XML or zipped output", "the bytes written for each file type"),
    ("REVIT-CENSUS-2388", "option", IFC, "phase_to_export", "the name of the phase that is exported", "which elements each phase selects"),
    ("REVIT-CENSUS-2389", "option", IFC, "space_boundaries", "the level of space-boundary output", "the boundary records written at each level"),
    ("REVIT-CENSUS-2390", "option", IFC, "split_by_level", "splitting tall walls and columns at levels", "the split geometry"),
    ("REVIT-CENSUS-2392", "option", IFC, "schedules_as_property_sets", "writing schedules as property sets", "the property sets written"),
    ("REVIT-CENSUS-2394", "option", IFC, "parameter_property_sets", "writing element parameters as property sets", "the property sets written"),
    ("REVIT-CENSUS-2396", "option", IFC, "rooms_in_3d_views", "exporting rooms that show in 3D views", "which rooms are exported"),
    ("REVIT-CENSUS-2397", "option", IFC, "steel_elements", "including steel fabrication elements", "which elements count as steel"),
    ("REVIT-CENSUS-2398", "option", IFC, "room_boundaries_2d", "using 2D room boundaries for room volumes", "the room volumes produced"),
    ("REVIT-CENSUS-2399", "option", IFC, "name_from_family_and_type", "naming references from family and type", "the names written"),
    ("REVIT-CENSUS-2400", "option", IFC, "parts_as_elements", "exporting parts as building elements", "the elements written for parts"),
    ("REVIT-CENSUS-2401", "option", IFC, "geometry_from_active_view", "taking geometry detail from the active view", "the geometry written"),
    ("REVIT-CENSUS-2403", "option", IFC, "bounding_box", "writing the bounding-box representation", "the representation written"),
    ("REVIT-CENSUS-2404", "option", IFC, "links_as_separate_files", "writing links as separate files", "the files written"),
    ("REVIT-CENSUS-2406", "option", IFC, "level_of_detail", "low, medium or high geometry detail", "the geometry written at each detail"),
    ("REVIT-CENSUS-2408", "option", IFC, "classification_settings", "the name of the classification written", "the classification data written"),
    ("REVIT-CENSUS-2409", "option", IFC, "property_mapping_file", "the path of the property mapping file", "reading that file and applying it"),
    ("REVIT-CENSUS-2411", "option", IFC, "additional_content", "adding links and extra elements", "the content added"),
    ("REVIT-CENSUS-2413", "option", IFC, "export_as_class", "the IFC class an element is exported as", "which classes the reference application accepts and the file written"),
    ("REVIT-CENSUS-2419", "option", IFC, "link_path_mode", "absolute or relative paths when linking IFC files", "resolving the links"),
    ("REVIT-CENSUS-2410", "map", "category_class", None, "the table from model categories to IFC classes", "the reference application's default table and its use during export"),
    ("REVIT-CENSUS-2420", "map", "type_family", None, "the table from IFC types to families", "the reference application's use of the table during import"),
    ("REVIT-CENSUS-2416", "setup", IFC, "modify", "modifying a named export setup", "the editor window of the reference application"),
    ("REVIT-CENSUS-2417", "setup", IFC, "rename", "renaming a named export setup", "the reference application's naming rules"),
    ("REVIT-CENSUS-2418", "setup", IFC, "delete", "deleting a named export setup", "the reference application's built-in setups"),
    ("REVIT-CENSUS-2429", "option", DWG, "layer_standard", "the layer standard selection (value aia)", "the layer names each standard produces"),
    ("REVIT-CENSUS-2430", "option", DWG, "layer_standard", "the layer standard selection (value iso13567)", "the layer names each standard produces"),
    ("REVIT-CENSUS-2431", "option", DWG, "layer_standard", "the layer standard selection (value bs1192)", "the layer names each standard produces"),
    ("REVIT-CENSUS-2433", "option", DWG, "layer_naming", "layers named by category alone or by category and modifier", "the layer names written"),
    ("REVIT-CENSUS-2435", "option", DWG, "colour_mode", "true colour output (value true_colour)", "the colour values written"),
    ("REVIT-CENSUS-2436", "option", DWG, "colour_mode", "indexed colour output (value indexed)", "the colour values written"),
    ("REVIT-CENSUS-2437", "option", DWG, "rooms_as_polylines", "exporting room boundaries as polylines", "the polylines written"),
    ("REVIT-CENSUS-2438", "option", DWG, "views_as_external_references", "exporting views on sheets as external references", "the files and references written"),
    ("REVIT-CENSUS-2439", "option", DWG, "hide_scope_boxes", "hiding scope boxes", "what is hidden"),
    ("REVIT-CENSUS-2440", "option", DWG, "hide_reference_planes", "hiding reference planes", "what is hidden"),
    ("REVIT-CENSUS-2441", "option", DWG, "hide_unreferenced_view_tags", "hiding view tags that point nowhere", "what is hidden"),
    ("REVIT-CENSUS-2442", "option", DWG, "keep_coincident_lines", "keeping coincident lines", "the lines written"),
    ("REVIT-CENSUS-2443", "option", DWG, "coordinate_basis", "shared or internal origin as the coordinate basis", "the coordinates written"),
    ("REVIT-CENSUS-2444", "option", DWG, "solid_mode", "exporting solids as 3D solids (value acis_solid)", "the entities written"),
    ("REVIT-CENSUS-2445", "option", DWG, "solid_mode", "exporting solids as meshes (value polymesh)", "the entities written"),
    ("REVIT-CENSUS-2447", "option", DWG, "file_version", "the file version written", "the version names of the reference application and the file layout"),
    ("REVIT-CENSUS-2448", "option", DWG, "file_naming", "the rule that names exported files", "the names produced"),
    ("REVIT-CENSUS-2449", "option", DWG, "separate_files_per_view", "one file for each view or sheet", "the files written"),
    ("REVIT-CENSUS-2434", "map", "layer_modifier", None, "the table of layer suffixes for overrides", "the suffixes the reference application applies"),
    ("REVIT-CENSUS-2446", "map", "non_plotting", None, "the table marking layers as non-plotting", "the plot flags written"),
    ("ARCHICAD-CENSUS-0263", "option", ITR, "geometry_mode", "boundary-representation geometry (value brep)", "the solids written"),
    ("ARCHICAD-CENSUS-0265", "option", ITR, "geometry_mode", "triangle-mesh geometry (value tessellated) and its detail level", "the triangles written"),
    ("ARCHICAD-CENSUS-0266", "option", ITR, "model_view", "the coordination view choice (value coordination_view_2)", "the content of that view definition"),
    ("ARCHICAD-CENSUS-0267", "option", ITR, "model_view", "the reference view choice (value reference_view)", "the content of that view definition"),
    ("ARCHICAD-CENSUS-0268", "option", ITR, "model_view", "the design transfer view choice (value design_transfer_view)", "the content of that view definition"),
    ("ARCHICAD-CENSUS-0270", "option", ITR, "space_boundaries", "the level of space-boundary output", "the boundary records written"),
    ("ARCHICAD-CENSUS-0272", "option", ITR, "guid_handling", "which element identifiers are kept", "the identifiers written"),
    ("ARCHICAD-CENSUS-0273", "option", ITR, "property_set_export", "which property sets are written", "the property sets written"),
    ("ARCHICAD-CENSUS-0277", "option", ITR, "site_handling", "how site and building placement is written", "the placement written"),
    ("ARCHICAD-CENSUS-0297", "option", DTR, "file_version", "the release format chosen for saving", "the version names of the reference application and the file layout"),
    ("ARCHICAD-CENSUS-0279", "map", "element_class", None, "the table from element types to IFC entity types", "the reference application's default table"),
    ("ARCHICAD-CENSUS-0282", "map", "entity_override", None, "the table of per-element IFC type overrides", "the reference application's override behaviour"),
    ("ARCHICAD-CENSUS-0291", "map", "layer_conversion", None, "the table mapping CAD layers to target layers", "the reference application's conversion on import"),
    ("ARCHICAD-CENSUS-0292", "map", "pen_conversion", None, "the table mapping CAD colour numbers to pen numbers", "the reference application's pen set"),
]


EXTRAS = {
    "ARCHICAD-CENSUS-0265": [("tessellation_level", "c6", "rule", []), ("tessellation_level", "c7", "values", [("geometry_mode", "tessellated")])],
    "ARCHICAD-CENSUS-0277": [("site_offset_mm", "c6", "values", [("site_handling", "survey_point")]), ("site_offset_mm", "c6", "values", [("site_handling", "site_location")]), ("site_offset_mm", "c7", "rule", [])],
}
EXTRA_CLAUSES = {
    "ARCHICAD-CENSUS-0265": [("c6", "the mesh detail level tessellation_level may leave its default 3 only while geometry_mode is tessellated: setting it otherwise, or leaving tessellated while it is set, is refused with a message naming the rule, and a load that breaks the rule is refused and changes nothing"),
                             ("c7", "with geometry_mode tessellated the detail level accepts the whole numbers 1 to 5 written as an optional sign and 1 to 18 digits (so leading zeros are allowed up to that many digits; blanks around ignored; stored without sign and zeros) and refuses any other text, a digit string longer than 18 digits, or a number outside 1 to 5 with a message")],
    "ARCHICAD-CENSUS-0277": [("c7", "the placement offset site_offset_mm may leave its default 0 only while site_handling is survey_point or site_location: setting it otherwise, or going back to project_origin while it is set, is refused with a message naming the rule, and a load that breaks the rule is refused and changes nothing"),
                             ("c6", "with site_handling survey_point the placement offset site_offset_mm accepts whole millimetres from -10000 to 10000 written as an optional plus or minus sign and 1 to 18 digits (blanks around ignored, leading zeros allowed up to that many digits, stored without plus sign and zeros, minus zero stored as 0) and refuses any other text, a digit string longer than 18 digits, or a number outside that range with a message; and when site_handling is site_location the offset is accepted in the same way (the rule above holds for both survey_point and site_location)")],
}


# ---------------------------------------------------------------------------------------------------------------------------------
# reference model (independent of the C++ code)
def norm(spec, text):
    k = spec["key"]
    t = spec["type"]
    if t == "bool":
        s = text.strip(" \t").lower()
        if s in ("true", "yes", "on", "1"):
            return True, "true"
        if s in ("false", "no", "off", "0"):
            return True, "false"
        return False, k + ": not a yes-no value"
    if t == "enum":
        s = text.strip(" \t").lower()
        if s in spec["values"]:
            return True, s
        return False, k + ": not one of " + ", ".join(spec["values"])
    if t == "whole":
        s = text.strip(" \t")
        if re.fullmatch(r"[+-]?[0-9]{1,18}", s) is None:
            return False, k + ": not a whole number"
        v = int(s)
        if v < spec["lo"] or v > spec["hi"]:
            return False, "%s: out of range %d..%d" % (k, spec["lo"], spec["hi"])
        return True, str(v)
    if text == "":
        return False, k + ": empty"
    if len(text.encode()) > spec["max_len"]:
        return False, "%s: longer than %d" % (k, spec["max_len"])
    if any(ord(c) < 0x20 or ord(c) == 0x7F for c in text):
        return False, k + ": contains a control character"
    p = spec["prefix"]
    if p and not (len(text) > len(p) and text.startswith(p)):
        return False, "%s: must start with %s and continue" % (k, p)
    return True, text


def split_lines(text):
    return text.split("\n")


class RefProfile:
    def __init__(self, specs):
        self.specs = specs
        self.states = [{s["key"]: s["default"] for s in specs}]
        self.at = 0

    @property
    def cur(self):
        return self.states[self.at]

    def rules(self, v):
        for s in self.specs:
            if s["needs_key"] and v[s["key"]] != s["default"] and v[s["needs_key"]] not in s["needs_values"]:
                return False, "%s: needs %s to be one of %s" % (s["key"], s["needs_key"], ", ".join(s["needs_values"]))
        return True, ""

    def set(self, key, text):
        spec = next((s for s in self.specs if s["key"] == key), None)
        if spec is None:
            return False, key + ": unknown option"
        ok, c = norm(spec, text)
        if not ok:
            return False, c
        nxt = dict(self.cur)
        nxt[key] = c
        ok, m = self.rules(nxt)
        if not ok:
            return False, m
        if nxt != self.cur:
            self.states = self.states[: self.at + 1] + [nxt]
            self.at += 1
        return True, ""

    def undo(self):
        if self.at == 0:
            return False
        self.at -= 1
        return True

    def redo(self):
        if self.at == len(self.states) - 1:
            return False
        self.at += 1
        return True

    def depths(self):
        return self.at, len(self.states) - 1 - self.at

    def text(self):
        return "".join("%s=%s\n" % (s["key"], self.cur[s["key"]]) for s in self.specs)

    def load(self, text):
        nxt = {s["key"]: s["default"] for s in self.specs}
        seen = set()
        for n, line in enumerate(split_lines(text), 1):
            if line == "":
                continue
            if "=" not in line:
                return False, "line %d: no '='" % n
            key, val = line.split("=", 1)
            spec = next((s for s in self.specs if s["key"] == key), None)
            if spec is None:
                return False, key + ": unknown option"
            if key in seen:
                return False, key + ": repeated"
            seen.add(key)
            ok, c = norm(spec, val)
            if not ok:
                return False, c
            nxt[key] = c
        ok, m = self.rules(nxt)
        if not ok:
            return False, m
        self.states = [nxt]
        self.at = 0
        return True, ""


class RefMap:
    def __init__(self, kspec, vspec):
        self.k, self.v = kspec, vspec
        self.states = [{}]
        self.at = 0

    @property
    def cur(self):
        return self.states[self.at]

    def push(self, d):
        self.states = self.states[: self.at + 1] + [d]
        self.at += 1

    def set(self, key, val):
        ok, k = norm(self.k, key)
        if not ok:
            return False, k
        if "=" in k:
            return False, self.k["key"] + ": contains '='"
        ok, v = norm(self.v, val)
        if not ok:
            return False, v
        if self.cur.get(k) == v:
            return True, ""
        d = dict(self.cur)
        d[k] = v
        self.push(d)
        return True, ""

    def remove(self, key):
        ok, k = norm(self.k, key)
        if not ok:
            return False, k
        if k not in self.cur:
            return False, self.k["key"] + ": no such entry"
        d = dict(self.cur)
        del d[k]
        self.push(d)
        return True, ""

    def lookup(self, key):
        ok, k = norm(self.k, key)
        if not ok or k not in self.cur:
            return False, ""
        return True, self.cur[k]

    def undo(self):
        if self.at == 0:
            return False
        self.at -= 1
        return True

    def redo(self):
        if self.at == len(self.states) - 1:
            return False
        self.at += 1
        return True

    def depths(self):
        return self.at, len(self.states) - 1 - self.at

    def text(self):
        return "".join("%s=%s\n" % (k, self.cur[k]) for k in sorted(self.cur))

    def load(self, text):
        d = {}
        for n, line in enumerate(split_lines(text), 1):
            if line == "":
                continue
            if "=" not in line:
                return False, "line %d: no '='" % n
            a, b = line.split("=", 1)
            ok, k = norm(self.k, a)
            if not ok:
                return False, k
            ok, v = norm(self.v, b)
            if not ok:
                return False, v
            if k in d:
                return False, self.k["key"] + ": repeated"
            d[k] = v
        self.states = [d]
        self.at = 0
        return True, ""


class RefSetups:
    def __init__(self, specs):
        self.specs = specs
        self.defaults = {s["key"]: s["default"] for s in specs}
        self.states = [[["default", dict(self.defaults)]]]
        self.at = 0

    @property
    def cur(self):
        return self.states[self.at]

    def push(self, st):
        self.states = self.states[: self.at + 1] + [st]
        self.at += 1

    def find(self, name):
        for i, e in enumerate(self.cur):
            if e[0].lower() == name.lower():
                return i
        return -1

    @staticmethod
    def name_ok(name):
        if name == "":
            return False, "name: empty"
        if len(name.encode()) > 40:
            return False, "name: longer than 40"
        if any(ord(c) < 0x20 or ord(c) == 0x7F for c in name):
            return False, "name: contains a control character"
        return True, ""

    def clone(self):
        return [[n, dict(v)] for n, v in self.cur]

    def add(self, name):
        ok, m = self.name_ok(name)
        if not ok:
            return False, m
        if self.find(name) >= 0:
            return False, "name: already exists"
        st = self.clone()
        st.append([name, dict(self.defaults)])
        self.push(st)
        return True, ""

    def rename(self, a, b):
        i = self.find(a)
        if i < 0:
            return False, "name: no such setup"
        ok, m = self.name_ok(b)
        if not ok:
            return False, m
        j = self.find(b)
        if j >= 0 and j != i:
            return False, "name: already exists"
        if self.cur[i][0] == b:
            return True, ""
        st = self.clone()
        st[i][0] = b
        self.push(st)
        return True, ""

    def delete(self, a):
        i = self.find(a)
        if i < 0:
            return False, "name: no such setup"
        if len(self.cur) == 1:
            return False, "name: the last setup cannot be deleted"
        st = self.clone()
        del st[i]
        self.push(st)
        return True, ""

    def modify(self, a, key, val):
        i = self.find(a)
        if i < 0:
            return False, "name: no such setup"
        p = RefProfile(self.specs)
        p.states = [dict(self.cur[i][1])]
        ok, m = p.set(key, val)
        if not ok:
            return False, m
        if p.cur == self.cur[i][1]:
            return True, ""
        st = self.clone()
        st[i][1] = dict(p.cur)
        self.push(st)
        return True, ""

    def get(self, a, key):
        i = self.find(a)
        if i < 0 or key not in self.cur[i][1]:
            return False, ""
        return True, self.cur[i][1][key]

    def undo(self):
        if self.at == 0:
            return False
        self.at -= 1
        return True

    def redo(self):
        if self.at == len(self.states) - 1:
            return False
        self.at += 1
        return True

    def depths(self):
        return self.at, len(self.states) - 1 - self.at

    def names(self):
        return "|".join(n for n, _ in self.cur)


# ---------------------------------------------------------------------------------------------------------------------------------
# script builders. A step: op, a, b, c, ok, msg, want, text (None = not checked), undo, redo (-1 = not checked), clause
def step(clause, op, a="", b="", c="", ok=True, msg="", want=None, text=None, undo=-1, redo=-1):
    return dict(clause=clause, op=op, a=a, b=b, c=c, ok=ok, msg=msg, want=want, text=text, undo=undo, redo=redo)


def probes(spec):
    t = spec["type"]
    out = []
    if t == "bool":
        out = ["true", "false", "TRUE", "False", " yes ", "NO", "On", "\toff\t", "1", "0", "", "2", "tru", "truee", "y", "maybe", "-1", "true false", "o"]
    elif t == "enum":
        for v in spec["values"]:
            out += [v, v.upper(), " " + v + "\t"]
        v0 = spec["values"][0]
        out += [v0 + "x", v0[:-1], "", "bogus", " ", spec["values"][-1] + " " + spec["values"][0]]
    elif t == "whole":
        lo, hi = spec["lo"], spec["hi"]
        mid = (lo + hi) // 2
        out = [str(lo), str(hi), str(mid), str(lo - 1), str(hi + 1), "+" + str(hi), " %d " % mid, "000000000000000%d" % lo if 0 <= lo < 10 else str(lo),
               "0" * 19 + str(lo) if lo >= 0 else "", "-0" if lo <= 0 <= hi else str(lo), "1.5", "abc", "", "-", "+", "1e2", "0x10", "9" * 18, "9" * 19, str(hi).zfill(18), str(hi).zfill(19), (("-" + str(-lo).zfill(18)) if lo < 0 else str(lo).zfill(18)), (("-" + str(-lo).zfill(19)) if lo < 0 else str(lo).zfill(19)), "- 5", "5-", "-1", "-" + str(hi), " -3 ", "+0", "-" + str(abs(lo) + 1)]
    else:
        pre = spec["prefix"]
        ml = spec["max_len"]
        out = [pre + "x" if pre else "a", pre + "abc" if pre else "Wall", (pre + "a" * (ml - len(pre))) if pre else "a" * ml,
               (pre + "a" * (ml - len(pre) + 1)) if pre else "a" * (ml + 1), "", " lead and trail ", "a=b", "tab\there", "line\nbreak", "bell\x07", "del\x7f", "unit\x1fsep", "sp ace", "tilde~\x7e", "\x1f", " ", "x\x1f"]
        if pre:
            out += [pre, pre[:-1] + "x", pre.lower() + "x", pre.upper() + "x", " " + pre + "x"]
        out.append(pre + "caf\u00e9")
    seen, res = set(), []
    for x in out:
        if x not in seen:
            seen.add(x)
            res.append(x)
    return res


def emit(sc, clause, ref, key, o):
    """Performs one operation on the live reference object and records the step with the outcome the reference gives."""
    if o[0] == "S":
        ok, m = ref.set(key, o[1])
        sc.append(step(clause, "S", key, o[1], ok=ok, msg=m, want=ref.cur[key], text=ref.text(), undo=ref.depths()[0], redo=ref.depths()[1]))
    elif o[0] == "N":
        nk = next(s_["needs_key"] for s_ in ref.specs if s_["key"] == key)
        ok, m = ref.set(nk, o[1])
        sc.append(step(clause, "S", nk, o[1], ok=ok, msg=m, want=ref.cur[nk], text=ref.text(), undo=ref.depths()[0], redo=ref.depths()[1]))
    elif o[0] == "L":
        ok, m = ref.load(o[1])
        sc.append(step(clause, "F", o[1], ok=ok, msg=m, want=ref.cur[key], text=ref.text(), undo=ref.depths()[0], redo=ref.depths()[1]))
    else:
        ok = ref.undo() if o[0] == "U" else ref.redo()
        sc.append(step(clause, o[0], ok=ok, want=ref.cur[key], text=ref.text(), undo=ref.depths()[0], redo=ref.depths()[1]))


def option_scripts(profile, key, extras=()):
    specs = PROFILES[profile]
    spec = next(s for s in specs if s["key"] == key)
    sc = []
    ref = RefProfile(specs)
    # c1: declared with default; other options are untouched by reading
    sc.append(step("c1", "G", key, ok=True, want=spec["default"]))
    sc.append(step("c1", "G", key + "_nope", ok=False))
    sc.append(step("c1", "T", text=ref.text(), undo=0, redo=0))
    # c2 / c3: each probe from a fresh profile
    accepted, rejected = [], []
    for p in probes(spec):
        r = RefProfile(specs)
        ok, m = r.set(key, p)
        (accepted if ok else rejected).append((p, ok, m, r))
    for p, ok, m, r in accepted:
        sc.append(step("c2", "S", key, p, ok=True, want=r.cur[key], undo=r.depths()[0], redo=0))
        sc.append(step("c2", "R"))  # reset the object between probes
    for p, ok, m, r in rejected:
        sc.append(step("c3", "S", key, p, ok=False, msg=m, want=spec["default"], undo=0, redo=0))
    sc.append(step("c3", "S", key + "_nope", "1", ok=False, msg=key + "_nope: unknown option"))
    # c4: round trip
    nd = next(((p, r) for p, ok, m, r in accepted if r.cur[key] != spec["default"]), None)
    if nd is None:
        raise SystemExit("no non-default accepted probe for " + key)
    p, r = nd
    saved = r.text()
    sc.append(step("c4", "S", key, p, ok=True, want=r.cur[key]))
    sc.append(step("c4", "T", text=saved))
    sc.append(step("c4", "R"))
    sc.append(step("c4", "F", saved, ok=True, want=r.cur[key], text=saved, undo=0, redo=0))
    sc.append(step("c4", "F", "\n" + saved + "\n\n", ok=True, want=r.cur[key], text=saved))
    d0 = RefProfile(specs)
    sc.append(step("c4", "F", saved.rstrip("\n"), ok=True, want=r.cur[key], text=saved, undo=0, redo=0))
    sc.append(step("c4", "F", "", ok=True, want=spec["default"], text=d0.text()))
    sc.append(step("c4", "F", "zzz=1", ok=False, msg="zzz: unknown option", text=d0.text()))
    sc.append(step("c4", "F", "zzz=1\n", ok=False, msg="zzz: unknown option", text=d0.text()))
    sc.append(step("c4", "F", "novalue\n", ok=False, msg="line 1: no '='", text=d0.text()))
    sc.append(step("c4", "F", "\n" + "x\n", ok=False, msg="line 2: no '='", text=d0.text()))
    sc.append(step("c4", "F", "%s=%s\n%s=%s\n" % (key, r.cur[key], key, r.cur[key]), ok=False, msg=key + ": repeated", text=d0.text()))
    if rejected:
        bp, _, bm, _ = rejected[0]
        if "\n" not in bp and bp != "":
            sc.append(step("c4", "F", "%s=%s\n" % (key, bp), ok=False, msg=bm, text=d0.text()))
    sc.append(step("c4", "F", "%s=%s\n" % (key, ""), ok=False, msg=norm(spec, "")[1], text=d0.text()))
    # c5: undo and redo (expected values come from a live reference object that performs the same operations)
    lr = RefProfile(specs)
    nd_other = next((q for q, ok_, m_, r_ in accepted if r_.cur[key] not in (r.cur[key], spec["default"])), None)
    if nd_other is None:
        nd_other = next(q for q, ok_, m_, r_ in accepted if r_.cur[key] != r.cur[key])
    seq = [("U",), ("Y",), ("S", p), ("S", p)]
    if rejected:
        seq.append(("S", rejected[0][0]))
    seq += [("U",), ("U",), ("Y",), ("Y",), ("U",), ("S", nd_other), ("Y",), ("U",), ("U",)]
    seq += [("S", p), ("U",), ("L", saved), ("Y",), ("U",), ("S", nd_other), ("L", saved), ("U",), ("Y",)]
    for o in seq:
        emit(sc, "c5", lr, key, o)
    for ekey, clause, mode, prereqs in extras:
        especs = next(x for x in specs if x["key"] == ekey)
        if mode == "values":
            for pr in probes(especs):
                rr = RefProfile(specs)
                sc.append(step(clause, "R"))
                for pk, pv in prereqs:
                    okp, _ = rr.set(pk, pv)
                    sc.append(step(clause, "S", pk, pv, ok=okp, want=rr.cur[pk]))
                ok_, m_ = rr.set(ekey, pr)
                sc.append(step(clause, "S", ekey, pr, ok=ok_, msg=m_, want=rr.cur[ekey], undo=rr.depths()[0], redo=0 if ok_ else -1))
            continue
        nk = especs["needs_key"]
        nspec = next(s_ for s_ in specs if s_["key"] == nk)
        bad = next(v for v in nspec["values"] if v not in especs["needs_values"])
        nondef = next(x for x in probes(especs) if norm(especs, x)[0] and norm(especs, x)[1] != especs["default"])
        for good in especs["needs_values"]:
            lr = RefProfile(specs)
            sc.append(step(clause, "R"))
            for o in [("S", nondef), ("N", good), ("S", nondef), ("N", bad), ("S", especs["default"]), ("N", bad), ("N", good), ("S", nondef), ("U",), ("U",)]:
                emit(sc, clause, lr, ekey, o)
            sc.append(step(clause, "T", text=lr.text()))
            for txt in ("%s=%s\n%s=%s\n" % (nk, bad, ekey, norm(especs, nondef)[1]), "%s=%s\n%s=%s\n" % (nk, good, ekey, norm(especs, nondef)[1])):
                rg = RefProfile(specs)
                okg, mg = rg.load(txt)
                sc.append(step(clause, "R"))
                sc.append(step(clause, "F", txt, ok=okg, msg=mg, text=rg.text() if okg else RefProfile(specs).text()))
    return sc


def map_scripts(name):
    kspec, vspec = MAPS[name]
    scripts = []

    def run(clause, ops):
        ref = RefMap(kspec, vspec)
        for op in ops:
            o = op[0]
            if o == "S":
                ok, m = ref.set(op[1], op[2])
                scripts.append(step(clause, "S", op[1], op[2], ok=ok, msg=m, text=ref.text(), undo=ref.depths()[0], redo=ref.depths()[1]))
            elif o == "R":
                ok, m = ref.remove(op[1])
                scripts.append(step(clause, "X", op[1], ok=ok, msg=m, text=ref.text(), undo=ref.depths()[0], redo=ref.depths()[1]))
            elif o == "L":
                ok, v = ref.lookup(op[1])
                scripts.append(step(clause, "L", op[1], ok=ok, want=v if ok else None, text=ref.text(), undo=ref.depths()[0], redo=ref.depths()[1]))
            elif o == "U":
                ok = ref.undo()
                scripts.append(step(clause, "U", ok=ok, text=ref.text(), undo=ref.depths()[0], redo=ref.depths()[1]))
            elif o == "Y":
                ok = ref.redo()
                scripts.append(step(clause, "Y", ok=ok, text=ref.text(), undo=ref.depths()[0], redo=ref.depths()[1]))
            elif o == "F":
                ok, m = ref.load(op[1])
                scripts.append(step(clause, "F", op[1], ok=ok, msg=m, text=ref.text(), undo=ref.depths()[0], redo=ref.depths()[1]))
        scripts.append(step(clause, "R"))

    def good_k(i):
        if kspec["type"] == "whole":
            return [str(kspec["lo"]), str(kspec["hi"]), str((kspec["lo"] + kspec["hi"]) // 2)][i]
        return ["Walls", "Doors & frames", "Roof/deck"][i]

    def good_v(i):
        if vspec["type"] == "whole":
            return [str(vspec["lo"]), str(vspec["hi"]), str((vspec["lo"] + vspec["hi"]) // 2)][i]
        if vspec["type"] == "bool":
            return ["true", "false", "yes"][i]
        pre = vspec["prefix"]
        return [pre + "Wall", pre + "Door", pre + "Slab"][i]

    k0, k1, k2 = good_k(0), good_k(1), good_k(2)
    v0, v1, v2 = good_v(0), good_v(1), good_v(2)
    bad_k = [p for p in probes(kspec) if not norm(kspec, p)[0]]
    bad_v = [p for p in probes(vspec) if not norm(vspec, p)[0]]
    sign_ops = []
    if kspec["type"] == "whole":
        sign_ops += [("S", "+%d" % kspec["hi"], v0), ("L", str(kspec["hi"])), ("S", " 0%d\t" % kspec["lo"], v1), ("L", str(kspec["lo"])), ("L", "+%d" % kspec["lo"])]
    if vspec["type"] == "whole":
        sign_ops += [("S", k1, " +%d " % vspec["hi"]), ("L", k1), ("S", k2, "0%d" % vspec["lo"]), ("L", k2)]
    run("c1", [("L", k0), ("X", k0) if False else ("R", k0), ("U",), ("Y",), ("F", "")])
    run("c2", [("S", k0, v0), ("S", k1, v1), ("S", k2, v2), ("L", k0), ("L", k1), ("L", k2), ("S", k0, v1), ("L", k0), ("S", k0, v1), ("R", k1), ("L", k1), ("R", k1)] + sign_ops)
    ref_ops = [("S", k0, v0)]
    for bk in bad_k:
        ref_ops.append(("S", bk, v0))
        ref_ops.append(("L", bk))
    for bv in bad_v:
        ref_ops.append(("S", k1, bv))
    ref_ops.append(("S", "a=b" if kspec["type"] == "text" else k1, v0))
    ref_ops.append(("R", k2))
    run("c3", ref_ops)
    order_ops = []
    if kspec["type"] == "whole":
        order_ops = [("S", "9", v0), ("S", "10", v1), ("S", "2", v2), ("S", "100", v0)]
    else:
        order_ops = [("S", "abc", v0), ("S", "Zed", v1), ("S", "ABC", v2)]
    run("c4", order_ops + [("S", k1, v1), ("S", k0, v0)] + [("F", RefMapText([("9", v0), ("10", v1), ("100", v2)], kspec, vspec))] * (1 if kspec["type"] == "whole" else 0))
    run("c4", [("S", k1, v1), ("S", k0, v0), ("S", k2, v2), ("F", "\n" + RefMapText([(k0, v0), (k1, v1), (k2, v2)], kspec, vspec) + "\n"), ("F", "novalue\n"),
               ("F", "%s=%s\n%s=%s\n" % (k0, v0, k0, v1)), ("F", "%s=%s\n" % (k0, bad_v[0] if bad_v else v0)), ("F", "%s=%s\n" % (bad_k[0] if bad_k else k0, v0)), ("F", ""),
               ("S", k0, v0), ("U",), ("F", RefMapText([(k1, v1)], kspec, vspec).rstrip("\n")), ("U",), ("Y",)])
    run("c5", [("U",), ("Y",), ("S", k0, v0), ("S", k0, v0), ("S", k1, v1), ("U",), ("U",), ("U",), ("Y",), ("Y",), ("Y",), ("U",), ("S", k2, v2), ("Y",), ("R", k0), ("U",),
               ("S", k0, bad_v[0] if bad_v else v0), ("U",),
               ("S", k0, v0), ("S", k1, v1), ("U",), ("R", k0), ("Y",), ("U",), ("U",), ("U",)])
    return scripts


def RefMapText(pairs, kspec, vspec):
    r = RefMap(kspec, vspec)
    for k, v in pairs:
        r.set(k, v)
    return r.text()


def modify_values_ok():
    """values of the three option types written in other spellings (blanks and a tab around, capitals at both ends of the alphabet, every yes-no word, a text of the
    longest length and one with the required start), each read back"""
    ops = [("M", "second", "file_type", "  IfcXml \t"), ("G", "second", "file_type"), ("M", "second", "file_type", "IFCZIP"), ("G", "second", "file_type"),
           ("M", "second", "link_path_mode", "ABSOLUTE"), ("G", "second", "link_path_mode"), ("M", "second", "additional_content", "EXTRA_ELEMENTS"), ("G", "second", "additional_content")]
    for w, _ in (("TRUE", 1), ("yes", 1), ("On", 1), ("1", 1), ("false", 0), ("No", 0), ("OFF", 0), ("0", 0), ("  tRuE\t", 1), (" 0 ", 0)):
        ops += [("M", "second", "split_by_level", w), ("G", "second", "split_by_level")]
    ops += [("M", "second", "phase_to_export", "x" * 64), ("G", "second", "phase_to_export"), ("M", "second", "phase_to_export", " keeps blanks "), ("G", "second", "phase_to_export"),
            ("M", "second", "export_as_class", "IfcWall"), ("G", "second", "export_as_class"), ("M", "second", "export_as_class", "IfcX"), ("G", "second", "export_as_class")]
    return ops


def modify_values_refused():
    """the refusals of the three option types, each with its message and the value read back unchanged"""
    ops = []
    for w in ("2", "tru", "yess", "y", "o", "-1", "t r u e"):
        ops += [("M", "default", "split_by_level", w), ("G", "default", "split_by_level")]
    ops += [("M", "default", "link_path_mode", "abs"), ("M", "default", "link_path_mode", "absolutes"), ("M", "default", "link_path_mode", "abso lute"), ("G", "default", "link_path_mode"),
            ("M", "default", "phase_to_export", ""), ("M", "default", "phase_to_export", "x" * 65), ("M", "default", "phase_to_export", "a\x01b"), ("M", "default", "phase_to_export", "a\x7fb"),
            ("M", "default", "phase_to_export", "\x1f"), ("G", "default", "phase_to_export"),
            ("M", "default", "export_as_class", "Ifc"), ("M", "default", "export_as_class", "Xfc123"), ("M", "default", "export_as_class", "ifcWall"), ("M", "default", "export_as_class", "IfWall"),
            ("M", "default", "export_as_class", " IfcWall"), ("M", "default", "export_as_class", "I"), ("G", "default", "export_as_class")]
    return ops


def setup_scripts(op):
    specs = PROFILES[IFC]
    d0 = {s["key"]: s["default"] for s in specs}
    scripts = []

    def run(clause, ops):
        ref = RefSetups(specs)
        for o in ops:
            c = o[0]
            if c == "A":
                ok, m = ref.add(o[1])
                scripts.append(step(clause, "A", o[1], ok=ok, msg=m, text=ref.names(), undo=ref.depths()[0], redo=ref.depths()[1]))
            elif c == "N":
                ok, m = ref.rename(o[1], o[2])
                scripts.append(step(clause, "N", o[1], o[2], ok=ok, msg=m, text=ref.names(), undo=ref.depths()[0], redo=ref.depths()[1]))
            elif c == "D":
                ok, m = ref.delete(o[1])
                scripts.append(step(clause, "D", o[1], ok=ok, msg=m, text=ref.names(), undo=ref.depths()[0], redo=ref.depths()[1]))
            elif c == "M":
                ok, m = ref.modify(o[1], o[2], o[3])
                scripts.append(step(clause, "M", o[1], o[2], o[3], ok=ok, msg=m, text=ref.names(), undo=ref.depths()[0], redo=ref.depths()[1]))
            elif c == "G":
                ok, v = ref.get(o[1], o[2])
                scripts.append(step(clause, "G", o[1], o[2], ok=ok, want=v if ok else None, text=ref.names(), undo=ref.depths()[0], redo=ref.depths()[1]))
            elif c == "U":
                ok = ref.undo()
                scripts.append(step(clause, "U", ok=ok, text=ref.names(), undo=ref.depths()[0], redo=ref.depths()[1]))
            elif c == "Y":
                ok = ref.redo()
                scripts.append(step(clause, "Y", ok=ok, text=ref.names(), undo=ref.depths()[0], redo=ref.depths()[1]))
        scripts.append(step(clause, "R"))

    long_name = "n" * 40
    if op == "modify":
        run("c1", [("G", "default", "ifc_version"), ("G", "default", "file_type"), ("G", "nobody", "ifc_version"), ("G", "default", "no_such_key"), ("A", "second"),
                   ("M", "second", "file_type", "IFCXML"), ("G", "second", "file_type"), ("G", "default", "file_type"), ("M", "SECOND", "level_of_detail", "high"), ("G", "second", "level_of_detail")] + modify_values_ok())
        run("c2", [("M", "nobody", "file_type", "ifc"), ("M", "default", "no_such_key", "ifc"), ("M", "default", "file_type", "zip"), ("M", "default", "ifc_version", ""),
                   ("M", "default", "split_by_level", "maybe"), ("G", "default", "split_by_level"), ("M", "default", "export_as_class", "Wall"), ("G", "default", "export_as_class")] + modify_values_refused())
        run("c3", [("M", "default", "file_type", "ifcxml"), ("M", "default", "file_type", "ifcxml"), ("M", "default", "split_by_level", "yes"), ("U",), ("G", "default", "split_by_level"), ("G", "default", "file_type"),
                   ("U",), ("G", "default", "file_type"), ("U",), ("Y",), ("Y",), ("Y",), ("G", "default", "split_by_level"),
                   ("U",), ("M", "default", "level_of_detail", "low"), ("Y",), ("A", "extra"), ("U",), ("M", "extra", "file_type", "ifc"), ("U",)])
    elif op == "rename":
        run("c1", [("A", "second"), ("N", "second", "Archive"), ("N", "ARCHIVE", "archive"), ("N", "archive", "archive"), ("N", "default", "Archive"), ("N", "default", "DEFAULT2")])
        run("c2", [("N", "nobody", "x"), ("N", "default", ""), ("N", "default", "a" * 41), ("N", "default", "a" * 40), ("N", "a" * 40, "tab\there"), ("N", "a" * 40, "new\nline"),
                   ("A", "other"), ("N", "other", "A" * 40), ("N", "other", "other"),
                   ("A", ""), ("A", "b" * 41), ("A", "c\nd"), ("A", "A" * 40), ("A", "b" * 40)])
        run("c2", [("N", "default", "ctl\x1fx"), ("N", "default", "\x1f"), ("N", "default", "x\x1f"), ("N", "default", "sp ace"), ("N", "sp ace", "tilde\x7e"), ("N", "tilde\x7e", "del\x7fx"),
                   ("A", "ctl\x1fy"), ("A", "sp ace2"), ("A", "q\x7f"), ("A", "\x1f"), ("A", " ")])
        run("c3", [("A", "second"), ("N", "second", "renamed"), ("M", "renamed", "file_type", "ifczip"), ("N", "renamed", "again"), ("G", "again", "file_type"), ("U",), ("G", "renamed", "file_type"),
                   ("U",), ("U",), ("G", "second", "file_type"), ("U",), ("U",), ("Y",), ("Y",), ("Y",), ("Y",), ("N", "again", "x"), ("U",), ("Y",),
                   ("U",), ("N", "default", "other"), ("Y",), ("A", "zz"), ("U",), ("A", "yy"), ("Y",)])
        run("c3", [("A", "second"), ("N", "second", "renamed"), ("N", "renamed", "renamed"), ("U",), ("G", "second", "file_type"), ("Y",), ("N", "renamed", "renamed"), ("N", "RENAMED", "RENAMED"),
                    ("U",), ("U",), ("U",), ("N", "default", "default"), ("U",), ("Y",), ("Y",), ("N", "default", "bad\x1f"), ("U",), ("Y",)])
    else:
        run("c1", [("A", "second"), ("A", "third"), ("D", "second"), ("D", "SECOND"), ("D", "THIRD"), ("D", "default"), ("A", "default")])
        run("c2", [("D", "default"), ("D", "nobody"), ("A", "x"), ("D", "default"), ("A", "default"), ("D", "x")])
        run("c3", [("A", "second"), ("M", "second", "file_type", "ifczip"), ("D", "second"), ("U",), ("G", "second", "file_type"), ("U",), ("U",), ("Y",), ("Y",), ("G", "second", "file_type"), ("U",), ("Y",),
                   ("D", "default"), ("A", long_name), ("U",), ("U",), ("U",), ("U",),
                   ("A", "p"), ("A", "q"), ("U",), ("D", "p"), ("Y",), ("U",), ("U",), ("U",)])
    return scripts


# ---------------------------------------------------------------------------------------------------------------------------------
def cstr(s):
    if s is None:
        return "nullptr"
    out = []
    for ch in s:
        o = ord(ch)
        if ch == "\\":
            out.append("\\\\")
        elif ch == '"':
            out.append('\\"')
        elif ch == "\n":
            out.append("\\n")
        elif ch == "\t":
            out.append("\\t")
        elif o < 0x20 or o == 0x7F:
            out.append("\\%03o" % o)
        elif o > 0x7F:
            out.append("".join("\\%03o" % b for b in ch.encode()))
        else:
            out.append(ch)
    return '"' + "".join(out) + '"'


def spec_lit(s):
    t = {"bool": "kBool", "enum": "kEnum", "whole": "kWhole", "text": "kText"}[s["type"]]
    return "{%s, %s, %s, %dLL, %dLL, %d, %s, %s, %s, %s}" % (cstr(s["key"]), t, cstr("|".join(s["values"])), s["lo"], s["hi"], s["max_len"], cstr(s["prefix"]),
                                                                 cstr(s["default"]), cstr(s["needs_key"]), cstr("|".join(s["needs_values"])))


def main():
    pnames = list(PROFILES)
    mnames = list(MAPS)
    data = ["// GENERATED by tools/xo/family_harness/gen_censusfourty.py - do not edit; regenerate with the script.",
            "#pragma once", '#include "../fam_exchange_settings_types.h"', "", "namespace %s {" % NS, ""]
    for pn in pnames:
        data.append("const SpecRow k_profile_%s[] = {" % pn)
        for s in PROFILES[pn]:
            data.append("    " + spec_lit(s) + ",")
        data.append("};")
    data.append("const ProfileDef k_profiles[] = {")
    for pn in pnames:
        data.append('    {"%s", k_profile_%s, %d},' % (pn, pn, len(PROFILES[pn])))
    data.append("};")
    data.append("const MapDef k_maps[] = {")
    for mn in mnames:
        data.append('    {"%s", %s, %s},' % (mn, spec_lit(MAPS[mn][0]), spec_lit(MAPS[mn][1])))
    data.append("};")
    steps = []
    scripts = []
    rows_out = []
    tests = ["// GENERATED by tools/xo/family_harness/gen_censusfourty.py - do not edit; regenerate with the script.",
             "// One registered test per Register row; each runs only its own row's scripts from data/fam_exchange_settings_data.h through fam_exchange_settings_support.h.",
             '#include "data/fam_exchange_settings_data.h"', '#include "fam_exchange_settings_support.h"', '#include "test_registry.h"', ""]
    split_no = 9400
    clause_text = {}
    for rid, kind, prof, key, desc, rest in ROWS:
        prog = rid.split("-")[0]
        full = "D8-" + rid
        if kind == "option":
            scr = option_scripts(prof, key, EXTRAS.get(rid, ()))
            pidx = pnames.index(prof)
            midx = -1
            spec = next(s for s in PROFILES[prof] if s["key"] == key)
            vdesc = {"bool": "a yes-no switch", "enum": "one of %s" % ", ".join(spec["values"]), "whole": "a whole number from %d to %d (an optional sign, then 1 to 18 digits)" % (spec["lo"], spec["hi"]),
                     "text": "a text of 1 to %d bytes without control characters%s" % (spec["max_len"], (" that starts with " + spec["prefix"] + " and continues") if spec["prefix"] else "")}[spec["type"]]
            clauses = [
                ("c1", "the option %s of the %s profile exists and starts at its default %s, an unknown option name is reported as unknown, and reading does not change the profile" % (key, prof.replace("_", " "), spec["default"])),
                ("c2", "every accepted spelling (%s; blanks around and letter case are ignored where the type says so) is stored in its canonical form, as one undo step" % vdesc),
                ("c3", "every other value is refused with a message that starts with the option name and states the reason, and the profile, undo and redo lists are left unchanged"),
                ("c4", "the profile saves as key=value lines in declaration order and loads back to the same values, and a load with an unknown option, a line without =, a repeated option or an invalid value is refused with a message and changes nothing"),
                ("c5", "undo and redo restore the previous and the later value, a new value ends the redo list, re-entering the current value is not a step, and a refused value is not a step")]
            clauses += EXTRA_CLAUSES.get(rid, [])
            statement = ("Dino 8's %s profile has the option %s, which sets %s: it exists with default %s, takes %s, refuses every other value with a message naming the option and the reason and leaves the profile unchanged, "
                         "is saved to text and loaded back exactly, and each accepted change is one undo step with redo; the effect of the option on a written file and equality with the reference application are not part of this row."
                         % (prof.replace("_", " "), key, desc, spec["default"], vdesc))
            if rid in EXTRAS:
                statement += " The same profile also pins: " + "; ".join(t for _, t in EXTRA_CLAUSES[rid]) + "."
            # rows that share a key with siblings pin one value of the enum explicitly
            m = re.search(r"\(value (\w+)\)", desc)
            if m:
                clauses.append(("c8", "the value %s is accepted (also written in upper case or with blanks around) and is stored as %s" % (m.group(1), m.group(1))))
                for w in (m.group(1), m.group(1).upper(), " " + m.group(1) + "\t"):
                    rr = RefProfile(PROFILES[prof])
                    ok_, mm_ = rr.set(key, w)
                    scr.append(step("c8", "S", key, w, ok=ok_, want=rr.cur[key], undo=rr.depths()[0], redo=0))
                    scr.append(step("c8", "R"))
                    if not ok_:
                        raise SystemExit("value %s not accepted" % w)
                # c7 also pins that the neighbouring value is a different value
                others = [v for v in spec["values"] if v != m.group(1)]
                rr = RefProfile(PROFILES[prof])
                rr.set(key, others[0])
                scr.append(step("c8", "S", key, others[0], ok=True, want=others[0], undo=1 if others[0] != spec["default"] else 0, redo=0))
                scr.append(step("c8", "R"))
        elif kind == "map":
            scr = map_scripts(prof)
            pidx = -1
            midx = mnames.index(prof)
            kspec, vspec = MAPS[prof]
            clauses = [
                ("c1", "the table %s starts empty (no entries, empty saved text), a lookup finds nothing, removing a missing key is refused with a message, and undo, redo and loading empty text on the empty table do nothing harmful" % prof),
                ("c2", "adding stores each key with its value, a second add of a key replaces its value, a lookup returns the stored value, and removing a key deletes its entry"),
                ("c3", "a key or value that the %s or %s rule refuses, a key containing = (text keys), and removing a missing key are refused with a message and change nothing" % (kspec["key"], vspec["key"])),
                ("c4", "the table saves as key=value lines in ascending order of the canonical key text compared as text byte by byte (so the whole-number key 10 is saved before 9 and 100 before 2) and loads back exactly (blank lines ignored), and a load with a line without =, a repeated key or an invalid key or value is refused with a message and changes nothing"),
                ("c5", "each accepted add, replacement or removal is one undo step, undo and redo walk through them in order, re-adding an identical pair is not a step, and a refused change is not a step")]
            statement = ("Dino 8 has the mapping table %s, %s: keys and values are validated (key %s, value %s), entries are saved in ascending text order of the canonical key, an add replaces an existing key's value, a missing key cannot be removed, refused input leaves the table unchanged with a message, "
                         "the table is saved to text and loaded back exactly, and each accepted change is one undo step with redo; the use of the table when a file is written or read and equality with the reference application are not part of this row."
                         % (prof, desc, "a whole number %d to %d written as an optional sign and 1 to 18 digits" % (kspec["lo"], kspec["hi"]) if kspec["type"] == "whole" else "a text of 1 to %d bytes without control characters" % kspec["max_len"],
                            "a whole number %d to %d written as an optional sign and 1 to 18 digits" % (vspec["lo"], vspec["hi"]) if vspec["type"] == "whole" else ("a yes-no switch" if vspec["type"] == "bool" else "a text of 1 to %d bytes without control characters%s" % (vspec["max_len"], " starting with " + vspec["prefix"] if vspec["prefix"] else ""))))
        else:
            scr = setup_scripts(key)
            pidx = pnames.index(prof)
            midx = -1
            what = {"modify": ("c1", "a setup is found by name in any letter case, changing an option of one setup leaves the others alone and reading an unknown setup or option fails",
                               "c2", "a change to an unknown setup, an unknown option or an invalid value is refused with a message and changes nothing",
                               "c3", "each accepted change is one undo step with redo, re-entering the current value is not a step, and a refused change is not a step"),
                    "rename": ("c1", "a setup is renamed to a new name, a change of letter case of its own name is accepted, a name already used by another setup in any letter case is refused",
                               "c2", "an unknown setup, an empty name, a name over 40 bytes or a name containing a byte below 0x20 or the byte 0x7f is refused with a message and changes nothing; 40 bytes, a blank inside a name and the byte 0x7e are accepted",
                               "c3", "each accepted rename is one undo step with redo, keeps the setup's option values, and a refused rename, or a rename to the exact current name, is not a step (undo then reverses the step before it)"),
                    "delete": ("c1", "a setup is deleted by name in any letter case and the others keep their order, the same name can be added again afterwards",
                               "c2", "an unknown setup is refused and the last remaining setup cannot be deleted, each with a message and no change",
                               "c3", "each accepted delete is one undo step with redo and undo brings back the setup with its option values")}[key]
            clauses = [(what[0], what[1]), (what[2], what[3]), (what[4], what[5])]
            statement = ("Dino 8's export setup list (starting with one setup named default, names of 1 to 40 bytes unique in any letter case) supports %s: %s; each action is one undo step with redo, refused actions leave the list unchanged with a message; "
                         "the editor window and equality with the reference application are not part of this row." % (desc, what[1].split(", ", 1)[0] if False else what[1]))
        base = len(steps)
        by_clause = {}
        for s in scr:
            by_clause.setdefault(s["clause"], []).append(s)
        cl_order = [c for c, _ in clauses]
        tname = "FamExchangeSettings" + rid.split("-")[0].title() + rid.split("-")[-1]
        tests.append("D8_EXTRA_TEST(%s) {" % tname)
        for cid, ctext in clauses:
            first = len(steps)
            for s in by_clause.get(cid, []):
                steps.append(s)
            scripts.append((full, cid, kind, pidx, midx, first, len(steps) - first))
            tests.append("  // clause: %s %s" % (full, cid))
            tests.append('  %s::RunScript("%s", "%s");' % (NS, full, cid))
        tests.append("}")
        tests.append("")
        split_no += 1
        sid = "D8-%s-SPLITB-%d" % (prog, split_no)
        rows_out.append(dict(id=full, program=prog.lower(), kind=kind, statement=statement, test="extra::" + tname, split_id=sid, desc=desc, rest=rest,
                             clauses=[{"id": c, "text": t} for c, t in clauses],
                             corpus="generated table: %d scripted steps from tools/xo/family_harness/gen_censusfourty.py (spec table in the generator, expected values from its separate reference model)" % sum(len(v) for v in by_clause.values()),
                             tolerance={"class": "EXACT", "threshold": "every refusal message, canonical value, saved text and undo depth equals the reference model's string exactly (no numeric tolerance)"},
                             notes="P2 census40 2026-12-30: narrowed to a measurable settings clause set (valid values, refusal messages, text round trip, undo and redo) pinned by a separately written Python reference model; no equality with the reference application is claimed; remainder in %s." % sid))
    data.append("const Step k_steps[] = {")
    for s in steps:
        data.append("    {%s, '%s', %s, %s, %s, %s, %s, %s, %s, %d, %d}," % (cstr(s["clause"]), s["op"], cstr(s["a"]), cstr(s["b"]), cstr(s["c"]), "true" if s["ok"] else "false", cstr(s["msg"]),
                                                                          cstr(s["want"]), cstr(s["text"]), s["undo"], s["redo"]))
    data.append("};")
    data.append("const Script k_scripts[] = {")
    for sc in scripts:
        data.append('    {%s, %s, %d, %d, %d, %d, %d},' % (cstr(sc[0]), cstr(sc[1]), {"option": 0, "map": 1, "setup": 2}[sc[2]], sc[3], sc[4], sc[5], sc[6]))
    data.append("};")
    data.append("const int k_script_count = %d;" % len(scripts))
    data.append("const int k_profile_count = %d;" % len(pnames))
    data.append("const int k_map_count = %d;" % len(mnames))
    data.append("")
    data.append("}  // namespace %s" % NS)
    os.makedirs(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data"), exist_ok=True)
    with open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_exchange_settings_data.h"), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(data) + "\n")
    with open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_exchange_settings_tests.cpp"), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(tests) + "\n")
    with open(os.path.join(ROOT, "tools", "xo", "family_harness", "censusfourty_rows.json"), "w", encoding="utf-8", newline="\n") as f:
        json.dump(rows_out, f, indent=1, ensure_ascii=False)
        f.write("\n")
    print("rows %d, scripts %d, steps %d" % (len(rows_out), len(scripts), len(steps)))


if __name__ == "__main__":
    main()
