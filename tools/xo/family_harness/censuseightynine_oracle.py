#!/usr/bin/env python3
"""Independent oracle of the census89 family (workspace layout model: tabs, panels, toolbars, palettes, ribbon minimize state).

Written from the clause list of the Register rows, not from the C++: the layout is a plain table (SPEC below, this lane's own choice of
names and groupings, no vendor data) and the behaviour is a small state machine over dictionaries. Python 3.9, standard library only.
"""

MAX_BUTTONS = 40
MAX_NAME = 32
MIN_WORDS = ["full", "tabs", "panel_titles", "panel_buttons"]
TRUE_WORDS = ("true", "1", "on")
FALSE_WORDS = ("false", "0", "off")

TABS = ["Architecture", "Structure", "Steel", "Precast", "Systems", "Insert", "Annotate", "Analyze", "Massing & Site",
        "Collaborate", "Manage", "Modify", "Docs", "Concrete Detailing"]

# (name, parent tab, buttons) of the declared panels, in layout order
REVIT_PANELS = [
    ("Properties", "Modify", "properties type_properties"),
    ("Clipboard", "Modify", "paste copy cut"),
    ("Geometry", "Modify", "join cut_geometry"),
    ("Modify", "Modify", "move copy rotate mirror trim offset"),
    ("View", "Modify", "hide override"),
    ("Measure", "Modify", "measure_between measure_chain"),
    ("Mode", "Modify", "finish cancel"),
    ("Draw", "Modify", "line rectangle circle arc"),
    ("Build", "Architecture", "wall door window column floor roof ceiling"),
    ("Circulation", "Architecture", "stair ramp railing"),
    ("Model", "Architecture", "model_text model_line group"),
    ("Room & Area", "Architecture", "room area tag_room"),
    ("Datum", "Architecture", "level grid reference_plane"),
    ("Foundation", "Structure", "wall_foundation isolated slab"),
    ("Dimension", "Annotate", "aligned linear angular radial"),
    ("Detail", "Annotate", "detail_line region component"),
    ("Tag", "Annotate", "tag_by_category tag_all"),
    ("Text", "Annotate", "text spell_check"),
]

TOOLBARS = [
    ("Getting Started", "select line rectangle push_pull orbit zoom"),
    ("Large Tool Set", "select make_component paint erase line rectangle arc move rotate push_pull tape orbit pan zoom"),
    ("Standard", "new open save cut copy paste erase undo redo print"),
    ("Principal", "select make_component paint erase"),
    ("Drawing", "line rectangle circle arc freehand"),
    ("Edit", "move push_pull rotate follow_me scale offset"),
    ("Construction", "tape protractor axes dimensions text"),
    ("Camera", "orbit pan zoom zoom_window previous_view next_view zoom_extents"),
    ("Walkthrough", "position_camera walk look_around"),
    ("Sections", "section_plane display_planes display_cuts display_fill"),
    ("Styles", "wireframe hidden_line shaded textured monochrome"),
    ("Views", "iso top front right back left"),
    ("Layers", "tag_selector"),
    ("Tags", "active_tag tags_dialog"),
    ("Sandbox", "from_contours from_scratch smoove stamp drape add_detail flip_edge"),
    ("Dynamic Components", "interact options attributes"),
    ("Warehouse", "get_models share_model share_component extension_store"),
    ("Location", "add_location toggle_terrain"),
    ("Standard Row", "new open save undo redo print"),
]

PALETTES = [("Tool Box", "select wall slab column beam door window"), ("Tool Settings", "")]
PAGES = [("Geometry and Positioning", "size position story_link"), ("Floor Plan and Section", "display_2d pens fills"),
         ("Listing and Labeling", "id layer structural_role"), ("Parameters", "parameter_list")]


def declared():
    """the declared items in layout order: list of dicts with kind, name, parent, buttons"""
    out = []
    for t in TABS:
        out.append({"kind": "tab", "name": t, "parent": "", "buttons": []})
    for n, p, b in REVIT_PANELS:
        out.append({"kind": "panel", "name": n, "parent": p, "buttons": b.split()})
    for n, b in TOOLBARS:
        out.append({"kind": "toolbar", "name": n, "parent": "", "buttons": b.split()})
    for n, b in PALETTES:
        out.append({"kind": "palette", "name": n, "parent": "", "buttons": b.split()})
    for n, b in PAGES:
        out.append({"kind": "panel", "name": n, "parent": "Tool Settings", "buttons": b.split()})
    return out


def children(parent):
    return [i["name"] for i in declared() if i["kind"] == "panel" and i["parent"] == parent]


def strip_blanks(s):
    return s.strip(" \t")


def read_switch(text):
    t = strip_blanks(text).lower()
    if t in TRUE_WORDS:
        return True
    if t in FALSE_WORDS:
        return False
    return None


def valid_button(b):
    if not b or len(b) > MAX_NAME:
        return False
    if b != strip_blanks(b):
        return False
    return not any(c in b for c in ",=\r\n")


class Model:
    def __init__(self):
        self.reset_state()
        self.undo = []
        self.redo = []

    def reset_state(self):
        self.items = {}
        self.order = []
        for i in declared():
            k = i["kind"] + "." + i["name"]
            self.items[k] = {"kind": i["kind"], "visible": True, "buttons": list(i["buttons"])}
            self.order.append(k)
        self.mini = 0

    def snapshot(self):
        return (self.mini, {k: (v["visible"], tuple(v["buttons"])) for k, v in self.items.items()})

    def restore(self, snap):
        self.mini = snap[0]
        for k, (vis, btn) in snap[1].items():
            self.items[k]["visible"] = vis
            self.items[k]["buttons"] = list(btn)

    def save(self):
        lines = ["ribbon.minimize=" + MIN_WORDS[self.mini]]
        for k in self.order:
            v = self.items[k]
            lines.append(k + ".visible=" + ("true" if v["visible"] else "false"))
            lines.append(k + ".buttons=" + ",".join(v["buttons"]))
        return "\n".join(lines) + "\n"

    def item_lines(self, key):
        """the lines a script step compares: the minimize line, then the lines of the key (none for the empty key)"""
        s = self.save().split("\n")
        out = [s[0]]
        if key:
            out += [x for x in s if x.startswith(key + ".visible=") or x.startswith(key + ".buttons=")]
        return "\n".join(out)

    def commit(self, before):
        if self.snapshot() != before:
            self.undo.append(before)
            self.redo = []

    # each operation returns (ok, message)
    def need(self, key):
        return self.items.get(key)

    def missing(self, key):
        kind, name = key.split(".", 1) if key else ("tab", "")
        return (False, "workspace: no %s named %s" % (kind, name))

    def set_visible(self, key, text):
        v = self.need(key)
        if v is None:
            return self.missing(key)
        r = read_switch(text)
        if r is None:
            return (False, "workspace: %s.visible needs true, false, 1, 0, on or off" % key)
        b = self.snapshot()
        v["visible"] = r
        self.commit(b)
        return (True, "")

    def tab_refuse(self, key):
        return (False, "workspace: %s holds panels, not buttons" % key)

    def add(self, key, button, pos):
        v = self.need(key)
        if v is None:
            return self.missing(key)
        if v["kind"] == "tab":
            return self.tab_refuse(key)
        if not valid_button(button):
            return (False, "workspace: button name must be 1 to 32 characters without commas, equal signs, line breaks or outer blanks")
        if button in v["buttons"]:
            return (False, "workspace: %s already has button %s" % (key, button))
        if len(v["buttons"]) >= MAX_BUTTONS:
            return (False, "workspace: %s cannot hold more than 40 buttons" % key)
        n = len(v["buttons"])
        if pos < -1 or pos > n:
            return (False, "workspace: position %d is outside -1 to %d" % (pos, n))
        b = self.snapshot()
        v["buttons"].insert(n if pos == -1 else pos, button)
        self.commit(b)
        return (True, "")

    def remove(self, key, button):
        v = self.need(key)
        if v is None:
            return self.missing(key)
        if v["kind"] == "tab":
            return self.tab_refuse(key)
        if button not in v["buttons"]:
            return (False, "workspace: %s has no button %s" % (key, button))
        b = self.snapshot()
        v["buttons"].remove(button)
        self.commit(b)
        return (True, "")

    def move(self, key, frm, to):
        v = self.need(key)
        if v is None:
            return self.missing(key)
        if v["kind"] == "tab":
            return self.tab_refuse(key)
        n = len(v["buttons"])
        if not (0 <= frm < n and 0 <= to < n):
            return (False, "workspace: move positions must be from 0 to %d" % (n - 1))
        b = self.snapshot()
        x = v["buttons"].pop(frm)
        v["buttons"].insert(to, x)
        self.commit(b)
        return (True, "")

    def set_min(self, text):
        t = strip_blanks(text).lower()
        if t not in MIN_WORDS:
            return (False, "workspace: ribbon.minimize needs full, tabs, panel_titles or panel_buttons")
        b = self.snapshot()
        self.mini = MIN_WORDS.index(t)
        self.commit(b)
        return (True, "")

    def cycle(self):
        b = self.snapshot()
        self.mini = (self.mini + 1) % 4
        self.commit(b)
        return (True, "")

    def reset(self):
        b = self.snapshot()
        self.reset_state()
        self.commit(b)
        return (True, "")

    def do_undo(self):
        if not self.undo:
            return False
        now = self.snapshot()
        self.restore(self.undo.pop())
        self.redo.append(now)
        return True

    def do_redo(self):
        if not self.redo:
            return False
        now = self.snapshot()
        self.restore(self.redo.pop())
        self.undo.append(now)
        return True

    def load(self, text):
        self.undo = []
        self.redo = []
        self.reset_state()
        bad = 0
        for line in text.split("\n"):
            if strip_blanks(line) == "":
                continue
            if not self.apply_line(line):
                bad += 1
        return bad

    def apply_line(self, line):
        if "=" not in line:
            return False
        key, val = line.split("=", 1)
        if key == "ribbon.minimize":
            t = strip_blanks(val).lower()
            if t in MIN_WORDS:
                self.mini = MIN_WORDS.index(t)
                return True
            return False
        if "." not in key:
            return False
        head, field = key.rsplit(".", 1)
        if "." not in head:
            return False
        item = self.items.get(head)
        if item is None:
            return False
        if field == "visible":
            r = read_switch(val)
            if r is None:
                return False
            item["visible"] = r
            return True
        if field == "buttons":
            parts = [] if val == "" else val.split(",")
            if len(parts) > MAX_BUTTONS or len(set(parts)) != len(parts) or not all(valid_button(p) for p in parts):
                return False
            if item["kind"] == "tab" and parts:
                return False
            item["buttons"] = parts
            return True
        return False
