#!/usr/bin/env python3
"""Oracle generator of the census123 family: typed model settings (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censusonehundredtwentythree_data.h, dino8-kernel/tests/extra/fam_censusonehundredtwentythree_tests.cpp and
tools/xo/family_harness/censusonehundredtwentythree_rows.json. `--check` fails when a committed output differs.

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
SPLIT0 = 4610
BASE_REF = "origin/claude/pdf-audit-i2bvwm"

# (row id, key, kind, default, params, feature name, what the row says it does)
S = [
 ("PAIN-0001","instancing.gpu_threshold_count","i",1000,(2,1000000),"GPU Instancing Threshold","keeps the viewport interactive on scenes with very many instances through instancing, culling and level of detail"),
 ("PAIN-0002","compute.worker_threads","i",4,(1,256),"Worker Thread Count","spreads geometry, display and file work across all cores"),
 ("PAIN-0004","import_budget.max_triangles","i",500000,(1000,100000000),"Import Triangle Budget","runs every imported asset through a budget check with a proxy and level-of-detail chain"),
 ("PAIN-0005","frame_rate.target_fps","i",30,(5,240),"Target Frame Rate","degrades viewport effects to hold the target frame rate"),
 ("PAIN-0006","save.purge_unused","b",True,None,"Purge Unused On Save","purges unused materials, components and styles on save and lists what was removed"),
 ("PAIN-0009","video_export.parallel_frames","i",4,(1,64),"Parallel Frame Export","exports animation frames in parallel"),
 ("PAIN-0013","defect.fix_within_releases","i",2,(1,10),"Defect Fix Window","fixes every reproducible defect within a stated number of releases"),
 ("PAIN-0024","boolean.relative_tolerance_ppm","r",1,(0,1000,True),"Relative Geometry Tolerance","evaluates geometry with a tolerance relative to model size"),
 ("PAIN-0025","repair.volume_check_percent","r",0.1,(0,100,False),"Repair Volume Check","applies a solid repair with a volume check"),
 ("PAIN-0042","sync.block_size_kib","i",256,(4,65536),"Sync Block Size","syncs only the changed blocks of a project file"),
 ("PAIN-0044","inspector.explain_visibility","b",True,None,"Visibility Inspector","an inspector that states why any object is shown or hidden"),
 ("PAIN-0048","viewport_dimension.decimals","i",2,(0,8),"Viewport Dimension Decimals","reports model units at the viewport scale"),
 ("PAIN-0049","section_cut.line_weight_mm","r",0.5,(0,5,True),"Section Cut Line Weight","draws section cuts with a cut line weight"),
 ("PAIN-0051","sheet_export.parallel_sheets","i",4,(1,64),"Parallel Sheet Export","exports sheets in parallel"),
 ("PAIN-0053","interface.scale_percent","i",100,(50,400),"Interface Scale","draws every control scaled to follow the system scale"),
 ("PAIN-0062","store_review.decision_days","i",3,(1,30),"Store Review Decision Time","decides extension reviews within a stated number of days"),
 ("PAIN-0063","licence.seat_kind","c","floating",["floating","named"],"Seat Kind","offers floating and named seats"),
 ("REQ-0001","viewport.ink_mode","c","colour",["colour","greyscale","line_only","custom"],"Viewport Ink Mode","switches a sheet viewport to greyscale, line-only or custom ink mapping"),
 ("REQ-0002","font.missing_replacement","t","",(64,True),"Missing Font Replacement","offers one global replacement for a missing font and remembers the mapping"),
 ("REQ-0003","spelling.language_tag","t","en",(35,False),"Spelling Language","underlines misspellings in the language the user chose"),
 ("REQ-0005","drafting_aids.visible","b",True,None,"Drafting Aids Visibility","switches rulers, guides and grids on and off from one control"),
 ("REQ-0006","library_item.real_width_m","r",1,(0,10000,True),"Library Item Real Width","stores a real-world size with every library item"),
 ("REQ-0009","bevel.distance_m","r",0.01,(0,1000,True),"Bevel Distance","bevel, fillet and chamfer with numeric input"),
 ("REQ-0011","animation.easing","c","linear",["linear","ease_in","ease_out","ease_in_out"],"Animation Easing","a timeline animation editor with keyframes and easing"),
 ("REQ-0014","sheet_fillet.radius_mm","r",5,(0,100000,True),"Sheet Fillet Radius","fillet on 2D linework with a typed radius"),
 ("REQ-0015","paragraph.indent_mm","r",0,(0,1000,False),"Paragraph Indent","named text and paragraph styles with indents"),
 ("REQ-0016","sheet_field.date_format","c","iso",["iso","day_month_year","month_day_year"],"Sheet Date Field Format","a live date field on sheets"),
 ("REQ-0019","subdivision.crease_sharpness","r",0,(0,10,False),"Subdivision Crease Sharpness","native subdivision modelling with crease control"),
 ("REQ-0020","component_browser.search_scope","c","name",["name","tag","material","attribute"],"Component Browser Search Scope","searches the open model by name, tag, material and attribute"),
 ("REQ-0023","hatch.angle_degrees","r",45,(0,360,False),"Hatch Angle","stores hatch pattern, scale and angle on materials and tags"),
 ("REQ-0025","status_panel.show_utilisation","b",True,None,"Utilisation Status Panel","reports core and graphics utilisation in a status panel"),
 ("REQ-0027","dimension.kind","c","linear",["linear","aligned","angular","radial","diameter","arc_length","ordinate"],"Dimension Kind","provides linear, aligned, angular, radial, diameter, arc-length and ordinate dimensions"),
 ("REQ-0030","selection.nesting_mode","c","top_level",["top_level","any_depth"],"Selection Nesting Mode","a selection mode that picks through any nesting level"),
 ("REQ-0033","proxy.detail","c","full",["full","proxy"],"Proxy Detail","swaps heavy objects for lightweight proxies and restores full detail on demand"),
 ("REQ-0034","linetype.pattern_scale","r",1,(0,1000,True),"Linetype Pattern Scale","named linetypes with dashes and dots scaled at every drawing scale"),
 ("REQ-0035","line_style.default_colour","k","#000000",None,"Default Line Colour","assigns line weight, colour and linetype per object, tag or material"),
 ("REQ-0039","ground_detection.tolerance_m","r",0.05,(0,100,True),"Point Cloud Ground Tolerance","detects ground in a point cloud"),
 ("REQ-0040","weld.result_kind","c","curve",["curve","polyline"],"Weld Result","a native weld that merges connected edges into one curve or polyline"),
 ("UX-0101","toolbar.default_tool_count","i",8,(1,12),"Default Toolbar Size","a core toolbar of at most 12 default tools"),
 ("UX-0106","interface.theme","c","light",["light","dark"],"Interface Theme","light and dark themes"),
 ("UX-0109","hint.repeat_threshold","i",3,(2,10),"Hint After Repeated Failure","detects a beginner repeating a failed action and offers a hint"),
 ("UX-0111","panel.state","c","expanded",["expanded","collapsed","pinned"],"Panel State","collapsible, dockable panels with pinned sections"),
 ("UX-0113","palette.max_actions_to_reach","i",2,(1,2),"Tool Reach Limit","any tool reachable in at most two actions"),
 ("UX-0114","icon_set.name","c","outline",["outline","filled","classic"],"Icon Set","selectable icon sets"),
 ("UX-0115","classic_layout.enabled","b",False,None,"Classic Layout Toggle","a classic toggle for one full release after an interface change"),
 ("UX-0117","shortcut.conflict_policy","c","warn",["warn","replace","refuse"],"Shortcut Conflict Policy","conflict-aware shortcut editing"),
 ("UX-0118","solid.own_object_default","b",True,None,"Solid In Own Object","puts each drawn solid in its own object by default"),
 ("UX-0119","press_pull.typed_distance_m","r",1,(-10000,10000,False),"Press-Pull Typed Distance","a press-pull that accepts a typed distance"),
 ("UX-0120","workspace.stage","c","simple",["simple","intermediate","full"],"Workspace Stage","a staged path in which the simple tool set unlocks advanced modelling"),
 ("UX-0122","navigation.preset","c","native",["native","orbit_centric","turntable"],"Navigation Preset","ships navigation presets"),
 ("UX-0123","outliner.filter_kind","c","none",["none","tag","material","type"],"Outliner Filter","an outliner that filters by tag, material and type"),
 ("UX-0126","content_browser.fit_to_scale","b",True,None,"Content Fit To Scale","a content browser with fit-to-scale"),
 ("UX-0127","snap.candidate_limit","i",5,(1,20),"Snap Candidate Limit","cycling among snap candidates before clicking"),
 ("UX-0132","style.modified_indicator","b",True,None,"Style Modified Indicator","an explicit modified indicator on styles"),
 ("UX-0133","locked_tool.display","c","grey_labelled",["grey_labelled","grey"],"Plan-Limited Tool Display","greys out and labels a plan-limited tool rather than hiding it"),
 ("UX-0134","material_browser.view","c","grid",["list","grid"],"Material Browser View","list and grid views of materials"),
 ("UX-0135","type_a_value.cue","b",True,None,"Type-A-Value Cue","a visible type-a-value cue during every drawing action"),
 ("UX-0137","navigation_hint.first_use","b",True,None,"Navigation Hints On First Use","interactive navigation hints on first use"),
 ("UX-0138","sheet_dimension.unit_basis","c","model",["model","page"],"Sheet Dimension Unit Basis","a sheet dimension tool that labels whether it measures model or page units"),
]
SPEC = [("D8-SKETCHUP-" + s[0],) + s[1:] for s in S]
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
        cands = ["#a1B2c3", "a1B2c3", "#000000", "#FFFFFF", " #ff00ff ", "123456", "#abcdef", "ABCDEF", "", "#fff", "#12345", "#1234567", "#GGGGGG", "##112233", "12 456", "#11223344", "11223344", "#AABBCCDD", "#12345g", "rgb(1,2,3)", "#", "0x112233", "#12-456", "012345", "0a0b0c", " 00ff00 ", "0ABCDE", "000000"]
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
             "%s=%s\n%s=%s\n" % (key, a1, key, d),
             ";%s=%s\n" % (key, a1), "%s=%s # trailing\n" % (key, a1)]  # alternative value then the default: the later line, the default, must win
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
        test = "FamCensusOneHundredTwentyThree" + camel(key) + (camel(tok) if tok else "")
        op = "the model setting %s as %s" % (key, type_text(spec))
        rows.append({
            "id": rid, "program_dir": pdir, "key": key, "token": tok, "test": test, "spec": spec,
            "op": op, "name": name, "does": does, "clauses": cl, "split": "D8-%s-SPLITB-%04d" % (code, SPLIT0 + idx),
            "statement": "Dino 8 keeps the %s setting (%s) as the model setting %s, %s: it takes only values so declared, refuses every other text with a message naming the setting and leaves the stored value unchanged, writes it as one line of the saved settings text and restores it on reload, and undoes and redoes each change." % (name, does, key, type_text(spec)),
            "rest": "what the setting does in the application (%s), the reference application's own panel, values, ranges and defaults, and its own file format" % does,
            "corpus": "fam_censusonehundredtwentythree_tests.cpp: %s offered the oracle's accepted and refused texts, saved and reloaded, loaded from 24 settings texts, and walked through an undo and redo script" % key,
        })
    return rows


def tolerance():
    return {"class": "EXACT", "threshold": "canonical text and refusal of every offer compared exactly; canonical real text is the number printed with %.10g (a rounding to ten significant digits, so inputs with more digits lose the rest); both sides of every bound are offered"}


def emit(reg):
    check_spec_defaults()
    rows = build_rows(reg)
    keys = sorted({s[1] for s in SPEC})
    assert len(keys) == len({s[1] for s in SPEC})
    D = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredtwentythree.py - do not edit; regenerate with the script.",
         "// Case tables of the census123 family. Every expected value comes from the Python model named in the generator.",
         "#pragma once", "", "#include <vector>", "", '#include "../fam_censusonehundredtwentythree_types.h"', "", "namespace fam_censusonehundredtwentythree {", ""]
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
        assert len(lc) == 24, (r["id"], len(lc))  # the corpus text says 24 settings texts
        D.append("    {%s, %s, '%s', %s, %s," % (q(r["id"]), q(r["key"]), spec[2], q(default_text(spec)), q(r["token"] or "")))
        D.append("     {" + ", ".join(q(w) for w in (spec[4] if spec[2] == "c" else [])) + "},")
        D.append("     {" + ", ".join("{%s, %s}" % (q(a), q(c)) for a, c in acc) + "},")
        D.append("     {" + ", ".join(sq(x) for x in rej) + "},")
        D.append("     {" + ", ".join("{'%s', %s, %s, %s, %d, %d}" % (o, q(t), "true" if ok else "false", q(v), u, rd) for o, t, ok, v, u, rd in script) + "},")
        D.append("     {" + ", ".join("{%s, %d, %s}" % (q(t), b, q(v)) for t, b, v in lc) + "}},")
    D.append("};")
    D.append("")
    D.append("}  // namespace fam_censusonehundredtwentythree")
    T = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredtwentythree.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censusonehundredtwentythree_data.h through fam_censusonehundredtwentythree_support.h.",
         '#include "data/fam_censusonehundredtwentythree_data.h"', '#include "fam_censusonehundredtwentythree_support.h"', '#include "test_registry.h"', ""]
    ns = "fam_censusonehundredtwentythree::"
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
        notes = "P2 census123 2026-12-31: test extra::%s in dino8-kernel/tests/extra/fam_censusonehundredtwentythree_tests.cpp, tables from tools/xo/family_harness/gen_censusonehundredtwentythree.py (oracle: a Python model of the setting kinds: word, whole number, decimal grammar, hex colour, text rules, key=value lines and an undo journal); clauses %s all asserted; narrowed to %s, remainder in open row %s" % (
            r["test"], ", ".join(sorted(r["clauses"])), r["op"], r["split"])
        out.append({"id": r["id"], "split_id": r["split"], "test": "extra::" + r["test"], "program": r["program_dir"], "op": r["op"], "statement": r["statement"],
                    "corpus": r["corpus"], "tolerance": tolerance(), "clauses": [{"id": c, "text": r["clauses"][c]} for c in sorted(r["clauses"])],
                    "rest": r["rest"], "notes": notes})
    return out


def main():
    reg = load_register()
    data, tests, rows = emit(reg)
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusonehundredtwentythree_data.h"): data + "\n",
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusonehundredtwentythree_tests.cpp"): tests + "\n",
        os.path.join(ROOT, "tools", "xo", "family_harness", "censusonehundredtwentythree_rows.json"): json.dumps(rows_json(rows), indent=1, ensure_ascii=False) + "\n",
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
