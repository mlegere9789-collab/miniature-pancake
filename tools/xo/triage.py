#!/usr/bin/env python3
"""Rules-based triage of the Dino 8 Register into work lanes (Phase 0, item P0-1).

    python3 tools/xo/triage.py [--register DIR] [--credits FILE] [--out JSON]
                               [--md FILE] [--no-hints] [--sample N --seed S --sample-out FILE]

Lanes (one per row):
  L1    family-batchable: many rows share one implementation family and one table-driven
        test with an independent oracle (closed-form maths, a file-format field list, a
        function or node family with a defined formula).
  L2    single-row headless: an independent closed-form, spec or standard oracle exists and
        the row can be tested in the kernel or app logic without a window or a GPU.
  L3    needs something we do not have: GPU, window, pointer input, desktop UI, live cloud
        service, hardware, or vendor reference output with no derivable oracle.
  L4    unmeasurable census row: a vague "Dino 8 provides X" with no measurable clause.
  L5    already credited, or an alias (alias_of set).
  HELD  QC hold: an acceptance entry whose test id ends with -FULLSCOPE (not claimable).

Deterministic, standard library only (python 3.9 compatible). Row JSON written to --out:
  {id, lane, family_key, reason, program, factory}
The claimable set is L1 + L2. The honest ceiling is (L1 + L2 + credited) / total.
"""
from __future__ import annotations

import argparse
import collections
import glob
import json
import math
import os
import random
import re
import sys

LANES = ["L1", "L2", "L3", "L4", "L5", "HELD"]

# ---------------------------------------------------------------------------------------
# loading
# ---------------------------------------------------------------------------------------


def load_rows(register):
    rows = []
    for f in sorted(glob.glob(os.path.join(register, "**", "*.jsonl"), recursive=True)):
        with open(f, encoding="utf-8") as fh:
            for line in fh:
                line = line.strip()
                if line:
                    rows.append(json.loads(line))
    return rows


def load_credits(path):
    ids = set()
    if not path or not os.path.exists(path):
        return ids
    with open(path, encoding="utf-8") as fh:
        for line in fh:
            line = line.strip()
            if line:
                try:
                    ids.add(json.loads(line)["id"])
                except (ValueError, KeyError):
                    pass
    return ids


# ---------------------------------------------------------------------------------------
# text features
# ---------------------------------------------------------------------------------------

RE_Q = re.compile(r'"([^"]*)"')


PAIN_RE = re.compile(r" so that (this|these) (no longer happens?|finding is addressed|request is met|is addressed|are addressed)")


def seg_of(rid):
    parts = rid.split("-")
    return parts[2] if len(parts) > 2 else ""


def skeleton(s):
    """Mask quoted names, bracketed text, ids, numbers and units so repeated templates collide."""
    s = re.sub(r"\bD8-[A-Z0-9]+-[A-Z0-9]+-\d+\b", "ID", s)
    s = RE_Q.sub('"Q"', s)
    s = re.sub(r"\([^)]*\)", "(P)", s)
    s = re.sub(r"\b\d+(\.\d+)?(\s?(mm|cm|m|km|in|ft|deg|degrees|px|kb|mb|hz)\b|%)?", "N", s)
    s = re.sub(r"\s+", " ", s).strip()
    return s


def lead_key(sk, n=6):
    return " ".join(sk.split()[:n])


# ---- keyword sets -----------------------------------------------------------------------

# things we cannot run headless or verify against an oracle
UI_RE = re.compile(
    r"\b(panel|dialog|dialogue|dedicated [\w ]{0,20}editor|manager|navigator|folders|digital signature|scene properties|point clouds? option|minimi[sz]e|maximi[sz]e|application window|toolbar|tool bar|ribbon|palette|menu|menus|tooltip|cursor|mouse|click|"
    r"double-click|drag|dragging|hover|gizmo|overlay|overlays|widget|viewport|view cube|viewcube|"
    r"navigation bar|status bar|workspace|screen|screens|tab|tabs|icon|icons|theme|"
    r"themes|keymap|keyboard shortcut|shortcut|gesture|touch|stylus|tablet|pen pressure|dock|"
    r"docked|user interface|ui|gui|pointer|pick|picking|on-screen|on screen|tour|tutorial|lesson|"
    r"onboarding|accessibility|screen reader|screen-reader|high-contrast|colou?r-blind|dark mode|"
    r"language|translation|localis|localiz|font size|scale of the interface|resolution scale|"
    r"preferences|splash|prompt|dynamic input|rubber ?band|crosshair|marquee|lasso|"
    r"flyout|context menu|right-click|hotkey|command line|command-line|autocomplet|"
    r"outliner|timeline|sidebar|header|area type|editor type|3d view|viewer|blender's own ui)\b",
    re.I)
GPU_RE = re.compile(
    r"\b(gpu|shader|shaders|shading|render|renders|rendering|rendered|renderer|ray[- ]?trac\w*|"
    r"path[- ]?trac\w*|cycles|eevee|lumen|denois\w*|baking|bake|global illumination|ambient occlusion|"
    r"bloom|depth of field|motion blur|tone[- ]?map\w*|real[- ]?time|realtime|raster\w*|"
    r"anti-?alias\w*|vsync|frame rate|fps|opengl|vulkan|directx|metal api|texture memory|vram|"
    r"particle system display|hair strands|volumetric|caustic\w*|subsurface|bsdf|pbr|reflections?|"
    r"refraction|glossy|specular|sss|lightmap|light map|photometric|ies\b|shadow\w*|sun study|"
    r"sky model|hdri|panorama|vr\b|virtual reality|augmented|xr\b|stereoscop\w*|walkthrough|"
    r"flythrough|fly-through|video output|movie|video|sound|audio|animation playback|playback|"
    r"preview\w*|display\w*|visual\w*|appearance|look|colou?r management|view transform|"
    r"anaglyph|screenshot|thumbnail|image output|bokeh|lens flare|film grain|lighting)\b",
    re.I)
CLOUD_RE = re.compile(
    r"\b(cloud|web-based|online|server|upload|download|sync|synchronis\w*|synchroniz\w*|"
    r"account|sign[- ]in|login|log in|subscription|licen[sc]e\w*|license server|marketplace|app store|"
    r"store|package manager|extension platform|plugin manager|add-on|addon|add-ons|network license|"
    r"collaborat\w*|co-author\w*|live link|live-link|multi-user|multiuser|team\b|teams|workshare|"
    r"worksharing|central model|permissions?|sharing|share link|comment thread|notification|"
    r"mobile|ios|android|ipad|iphone|browser|telemetry|analytics|http|https|rest api|web service|"
    r"add-ins?|\.net runtime|manifest|web callback|oauth|sso|ldap|firewall|proxy|bim 360|bim360|autodesk docs|construction cloud|"
    r"trimble connect|bimcloud|speckle|github|git\b)\b",
    re.I)
HW_RE = re.compile(
    r"\b(hardware|device|devices|3d mouse|spacemouse|gamepad|joystick|controller|headset|printer|"
    r"plotter|scanner|lidar|robot\w*|kuka|abb\b|arduino|serial port|usb|bluetooth|camera device|"
    r"webcam|sensor board|microcontroller|cnc|laser|3d print\w*|g-code|gcode|point cloud scan\w*|"
    r"photogrammetry|total station|gps|gnss|oculus|hololens|quest|vive)\b",
    re.I)
ENGINE_RE = re.compile(
    r"\b(energyplus|radiance|openstudio|daysim|ladybug|honeybee|dragonfly|butterfly|openfoam|"
    r"karamba|kangaroo|wallacei|octopus|galapagos|eddy3d|ansys|abaqus|fluent|cfd|finite element|fea\b|"
    r"genetic|evolutionary|solver|simulation engine|houdini|vdb|openvdb|alembic|usd\b|fbx|"
    r"datasmith|unreal|unity|twinmotion|lumion|v-ray|vray|arnold|corona|keyshot|enscape|"
    r"sketchfab|rhino\.inside|grasshopper player|compute server|hops|metahopper)\b",
    re.I)

OPEN_UI_RE = re.compile(r"\bopen (the |a )?[\w\- ]{0,40}(dialog|palette|panel|manager|window)\b", re.I)
GPU_STRICT = re.compile(r"\b(gpu|shader|shaders|shading|renderer|ray[- ]?trac\w*|path[- ]?trac\w*|cycles|eevee|denois\w*|bsdf|shadows?|lighting|global illumination|tone[- ]?map\w*|hdri|vr\b|sound|audio|video)\b", re.I)

# a measurable, derivable clause: numbers with units, return/round-trip/equality language,
# standards, file-format words, formulas
STRONG_RE = re.compile(
    r"(\d+(\.\d+)?\s?(mm|cm|m|km|deg|degrees|°|%|px|kb|mb|hz|k\b|kelvin|lux|lm|w/m|u-?value|r-?value)\b|"
    r"\breturns?\b|\bround-?trip\w*|\bequals?\b|\bexactly\b|\bformula\b|\bclosed[- ]form\b|\bsum of\b|"
    r"\bwithin a tolerance\b|\btolerance\b|\bprecision\b|\bconverts?\b|\bconversion\b|\bparses?\b|"
    r"\bgroup code\b|\biso\b|\ben\s?\d|\basce\b|\bashrae\b|\bieee\b|\bstandard\b|\bspec(ification)?\b|"
    r"\bwinding\b|\bvolume of\b|\barea of\b|\blength of\b|\bcentroid\b|\bbounding box\b|"
    r"\bnormalis\w*|\bnormaliz\w*|\bdot product\b|\bcross product\b|\bmatrix\b|\bquaternion\b|"
    r"\binvolution\b|\bidempotent\b|\binverse\b|\bsymmetr\w*|\bvertices\b|\bedges\b|\bfaces\b)",
    re.I)

FORMAT_RE = re.compile(
    r"\b(dxf|dwg|ifc|obj|stl|ply|svg|gltf|glb|csv|json|xml|pdf|3dm|skp|rfa|rvt|pln|collada|dae|"
    r"step|iges|sat\b|x_t|gdl|lisp|autolisp|vl-\w+|vlax-\w+|sysvar|system variable|group code)\b",
    re.I)
KERNEL_RE = re.compile(
    r"\b(ramp|slope|riser|sketch|railing|ceiling|opening|profile|curve|curves|surface|surfaces|solid|solids|mesh|meshes|polyline|nurbs|spline|arc|circle|"
    r"ellipse|line|plane|vector|vectors|point|points|offset|extrude|loft|sweep|revolve|fillet|"
    r"chamfer|trim|extend|split|join|explode|boolean|union|intersection|subtract|mirror|rotate|"
    r"scale|move|array|divide|measure|area|volume|length|angle|distance|bounding|tangent|"
    r"curvature|continuity|knot|degree|weld|triangulate|subdivid\w*|smooth\w*|bevel|inset|"
    r"decimate|remesh|dissolve|bridge|fill|loop|vertex|vertices|edge|edges|face|faces|polygon|"
    r"transform|matrix|rotation|translation|quaternion|euler|projection|project|pull|"
    r"intersect\w*|section|contour|hatch|dimension|dimensions|layer|layers|block|blocks|"
    r"attribute|attributes|wall|slab|beam|column|roof|door|window element|stair|room|zone|"
    r"schedule|quantity|quantities|property|properties|parameter|parameters|constraint|"
    r"constraints|snap|grid|level|levels|story|storey|units?|scale factor)s?\b",
    re.I)

# ---- segment priors -----------------------------------------------------------------------

# segment prefixes of the id (third part, truncated by the register) that lean L3 (UI / GPU / cloud)
L3_SEGS = {
    "UX", "UI", "NAV", "WEB", "MOBILE", "CLOUD", "TEAM", "COLLAB", "WSHARE", "RENDER", "CYCLES",
    "SOUND", "HOST", "VIDEO", "PANO", "LENS", "GLASS", "FOG", "WATER", "CLOUDS", "FOLIAGE", "DECAL",
    "STYLES", "QUALITY", "PAINT", "SCULPT", "BRUSH", "GREASEPE", "GPENCIL", "GPEFFECT", "POSE",
    "ARMATURE", "NLA", "ACTION", "PARTICLE", "FLUID", "CLOTH", "BOID", "SEQUENCE", "CLIP", "MASK",
    "DPAINT", "PREFS", "SCREEN", "OUTLINER", "WM", "EXTENSIO", "ASSET", "MARKER", "VIEW3D", "VIEW",
    "LAYOUT", "PLOT", "SHEETSET", "TOOLSETS", "HOTLINK", "SCAN", "PTCLOUD", "PTCACHE", "POINTCLO",
    "UILIST", "BUTTONS", "WORKSPAC", "GIZMOGRO", "VIEW2D", "TEXTED", "CONSOLE", "SPREADSH", "INFO",
    "VCTRL", "DIGIT", "LIC", "AI", "ECO", "DYNCOMP", "EXPOSURE", "SKY", "LIGHT", "CAMERA", "MATERIAL",
    "VIZ", "GRAPHIC", "SPLITB", "STREET", "MARKET", "BOARD", "CARBON", "LANDS", "DISPLAY", "HUMANUI",
    "PAINTCUR", "SCULPTCU", "ED", "EDITOR", "GRAPH", "ANIM", "IMAGE", "FONT", "TEXTURE", "WORLD",
    "UV", "TEXT", "SCRIPT", "MOVIE", "NODE_UI", "SHDNODE",
}
# segments that lean L2 / L1 (geometry kernel, document logic, file formats, functions)
L2_SEGS = {
    "LISP", "SYSVAR", "DWGFID", "CMDLINE", "MODIFY", "DRAW", "DIM", "LAYER", "BLOCK", "XREF", "HATCH",
    "TEXT_", "CONSTR", "SNAP", "SOLID3D", "SOLIDND", "SCR", "CURVE", "CURVES", "SURF", "SURFACE", "MESH",
    "SOLID", "XFORM", "SELECT", "ORG", "SUBD", "ANALYZE", "OBJECT", "MODIFIER", "CONSTRNT", "CONSTRAI",
    "GEONODE", "CMPNODE", "NODE", "ARCH", "STRUCT", "MASS", "SCHED", "INSERT", "PARAM", "MODIFY_",
    "SEO", "MATHS", "SETS", "VECTOR", "PARAMS", "TREES", "XSECT", "CORE", "COCOON", "IFC", "ATTRIB", "PROPS",
    "EDIT", "FAMED", "REL", "ANNOT", "GDL", "API", "RUBY", "CAPI", "NET", "EXPRESS", "ELK", "TRANSFOR",
    "GEOMETRY", "BLDG", "SITE", "DATA", "INTEROP", "FILE", "IO", "SCENE", "LATTICE", "MBALL", "SURFACE_",
    "CURVE_", "ANALYSIS", "STRUCTURE", "MEP", "PARTICLE_", "RIGIDBOD", "COLLECTI", "CAD2D", "RENO",
    "DRAW_", "XFORM_", "MESHPLUS", "PANELING", "LUNCHBOX", "SHAPEDIV", "WEAVER", "DENDRO", "SPLIT",
    "REQ", "PAIN", "CENSUS", "SETTING", "SCRIPT_",
}

# GH plugin segments: a vendor-defined algorithm or engine, no derivable oracle, or hardware
GH_ENGINE_SEGS = {
    "HONEYBEE", "LADYBUG", "DRAGONFL", "KARAMBA", "EDDY3D", "WALLACEI", "OCTOPUS", "FIREFLY", "MACHINA",
    "HAL", "KUKAPRC", "LUNCHBOX", "CORER8", "ROBOTS", "SPECKLE", "HOPS", "METAHOP", "BFLY", "PUFFER", "CLIMATE", "FOLOGRAM",
    "MILLIPED", "LYREBIRD", "POLLINAT", "HERON", "VISARQ", "RIR", "KANGAROO", "OPOSSUM", "BIOMORPH",
    "ELEFRONT", "PLANKTON", "ALPACA4D", "VOLVOX", "GOAT", "TSLOTH", "IVY", "PEACOCK", "ANEMONE",
    "CLIPPER", "TTTOOLBX", "SCRIPT", "HUMANUI", "GH2",
}

# GH category -> closed-form (L1 family) vs geometry (L2) vs UI (L3)
GH_CAT_L1 = re.compile(r"\((maths|sets|vector|transform|params?)\s*>", re.I)
GH_CAT_UI = re.compile(r"\((display|params\s*>\s*(input|special)|menu)\b|\(menu\s*>", re.I)

# geometry-node names we cannot test headless or with a derivable oracle
GEO_L3_RE = re.compile(
    r"\b(grid|sdf|voxel|volume|density|gizmo|viewer|viewport|mouse|3d cursor|sound|warning|face set|"
    r"bake|simulation|for each|repeat|closure|bundle|menu switch|grease pencil|vdb|spz|font|"
    r"image|camera|active element|set selection|xpbd|self object|custom group|tag filter|"
    r"named layer|string to curves|import text|rasterize|light|world|bone info|collection info|"
    r"object info|is viewport|selection|material|set id|id\b|field to|filter list|combine list|"
    r"list length|accumulate|capture|evaluate|deform curves|distribute points in volume|"
    r"uv unwrap|pack uv|geometry custom)\b", re.I)
GEO_FILE_RE = re.compile(r"^(import (obj|ply|stl|csv))$", re.I)

CMP_L1 = re.compile(
    r"^(alpha over|brightness/contrast|color balance|color correction|combine color|separate color|crop|"
    r"rgb curves|invert color|compositornodegamma|hue correct|hue/saturation/value|flip|levels|box mask|"
    r"ellipse mask|normalize|pixelate|posterize|alpha convert|rgb to bw|rotate|scale|set alpha|translate|"
    r"transform|split|switch|difference key|chroma key|luminance key|color key|channel key|color spill|"
    r"blur|directional blur|dilate/erode|filter|convolve|despeckle|blank image|color|depth combine|"
    r"normal|id mask|double edge mask|image info|relative to pixel|convert to display|tonemap)$", re.I)
SHD_L1 = re.compile(
    r"^(value|color|rgb curves|float curve|vector curves|checker texture|brick texture|blackbody|"
    r"wavelength|normal map|bump|uv map|texture coordinate|geometry|object info|particle info|"
    r"point info|curves info|volume info|camera data|tangent|squeeze value \(legacy\)|"
    r"mix \(legacy\)|light path|layer weight|light falloff)$", re.I)

# physics / simulation segments where closed-form integrator oracles exist
SIM_L2 = re.compile(r"\b(closed[- ]form|analytic\w*|integrator|energy|momentum|spring|mass|"
                    r"gravity|friction|collision|drag coefficient|velocity|acceleration)\b", re.I)

RESIDUAL_L3 = re.compile(
    r"\b(bpy|invocation|invoke|undo|poll|report text|mouse|ui menu|dialog|panel|menu|viewport|operator'?s own|"
    r"matching blender|comparison against blender|blender'?s own|output data|keyboard|"
    r"interactive|interactively|redo panel|gpu|drag|click|modal|byte-for-byte|reference output|golden)\b", re.I)

LISP_UI = re.compile(r"\b(prompt|getpoint|getkword|getstring|getint|getreal|getdist|getangle|getcorner|"
                     r"getorient|grread|grtext|grdraw|osnap|sound|beep|menu|dialog|dcl|load_dialog|"
                     r"new_dialog|start_dialog|vlax-ename|vla-|vlax-|vlr-|reactor|dde|com\b|"
                     r"activex|regapp|findfile|getfiled|open\b|close\b|read-line|write-line|"
                     r"vba|acet-sys|acet-reg|acet-ui|acet-file|acet-dos|spawn|external program|process|event|withevents|class module|vl-file|vl-registry|vl-load|startapp|command-s|ssget|entsel|nentsel|"
                     r"ssadd|ssname|entmake|entmod|entget|entupd|tblsearch|tblnext|namedobjdict)\b", re.I)


# ---------------------------------------------------------------------------------------
# classification
# ---------------------------------------------------------------------------------------


def first_quote(s):
    m = RE_Q.search(s)
    return m.group(1) if m else ""


STRONG_VAGUE = re.compile(STRONG_RE.pattern.replace("|\\bconverts?\\b|\\bconversion\\b", "").replace("|\\bvertices\\b|\\bedges\\b|\\bfaces\\b", "").replace("|\\breturns?\\b", "").replace("|\\bequals?\\b", ""), re.I)


def is_census_vague(r, s):
    """'Dino 8 provides X ...' with nothing measurable."""
    if not s.startswith("Dino 8 provides"):
        return False
    if PAIN_RE.search(s):
        return False
    words = len(s.split())
    return words <= 45 and not STRONG_VAGUE.search(s)


def classify(r, credited, ctx):
    """Return (lane, reason). ctx has family sizes."""
    rid = r["id"]
    s = r["statement"]
    sl = s.lower()
    seg = seg_of(rid)
    prog = r["program"][0] if r.get("program") else ""
    fac = r.get("factory", "")
    kind = (r.get("source") or {}).get("kind", "")
    name = first_quote(s)
    ref = ((r.get("source") or {}).get("ref") or "")

    # ---- L5 / HELD
    if r.get("alias_of"):
        return "L5", "alias of %s" % r["alias_of"]
    if any(str(a.get("test_id", "")).endswith("-FULLSCOPE") for a in r.get("acceptance", [])):
        return "HELD", "QC hold: acceptance entry ends -FULLSCOPE"
    if rid in credited:
        return "L5", "already credited"

    ui = len(UI_RE.findall(s)) + 2 * len(OPEN_UI_RE.findall(s))
    gpu = len(GPU_RE.findall(s))
    cloud = len(CLOUD_RE.findall(s))
    hw = len(HW_RE.findall(s))
    eng = len(ENGINE_RE.findall(s))
    strong = len(STRONG_RE.findall(s))
    fmt = len(FORMAT_RE.findall(s))
    kern = len(KERNEL_RE.findall(s))

    # ---- split residuals: clauses the first credited test left out
    if seg.startswith("SPLIT"):
        if RESIDUAL_L3.search(s):
            return "L3", "residual clause needs UI invocation, undo, or vendor reference output"
        if kern + strong >= 2:
            return "L2", "residual logic clause with a derivable oracle"
        return "L3", "residual clause with no derivable oracle"

    # ---- pain-point / requirement rows
    if PAIN_RE.search(s):
        if fmt or (kern >= 3 and not (ui or gpu or cloud)):
            return "L4", "pain-point statement, no measurable clause (rewrite needed)"
        return "L4", "pain-point statement, no measurable clause"

    # ---- program-specific families before the generic census rule
    # Blender node graph rows
    if s.startswith("Add the ") and " node to a " in s:
        if "geometry node graph" in s:
            if GEO_FILE_RE.match(name):
                return "L1", "node family: file import format with a published field list"
            if GEO_L3_RE.search(name) or not name:
                return "L3", "geometry node needing grids, volumes, UI, vendor zone semantics or reference output"
            return "L1", "geometry node family: table of inputs vs closed-form geometry"
        if "compositor node graph" in s:
            if CMP_L1.match(name):
                return "L1", "compositor node family: per-pixel formula table"
            return "L3", "compositor node without a derivable oracle (vendor algorithm or tracking/UI)"
        if "material or world node graph" in s:
            if SHD_L1.match(name):
                return "L1", "shader utility node family with closed-form output"
            return "L3", "shader/BSDF/texture node needs a renderer or vendor reference output"
    if s.startswith("Add the ") and " modifier " in s:
        return ("L1", "modifier family: closed-form mesh counts/bounds table") if not (gpu or ui) else ("L3", "modifier needs display or vendor reference")
    if s.startswith("Add the ") and " constraint " in s:
        return "L1", "constraint family: closed-form transform table"
    if s.startswith("Saving a graph that holds the"):
        return "L1", "node family: save/reload round trip of settings"
    if s.startswith(("Create new content in ", "Remove or clear content in ", "Copy content in ",
                     "Switch visibility, lock, mute or expansion state in ", "Change a setting, assignment or conversion in ",
                     "Change what is selected in ", "Reposition or reshape the current selection in ",
                     "Run the data operation ", "Use \"", "Switch a workspace area", "Write document content to disk",
                     "Bring content into the document", "Change the view or current position in ")):
        return classify_operator_template(r, s, seg, ui, gpu, cloud, hw, strong, kern)

    # ---- census vague rows
    if is_census_vague(r, s) and "(Plugin " in s:
        return "L3", "third-party plugin component, vendor behaviour"
    if is_census_vague(r, s) and re.search(r"\b(mouse|drag|gesture|click|pointer|hover)\b", s, re.I):
        return "L3", "vague census row about a pointer gesture"
    if is_census_vague(r, s) and not seg.startswith(("LISP", "SYSVAR")) and kind != "setting" and len(GPU_STRICT.findall(re.sub(r"\([^)]*\)", " ", RE_Q.sub(" ", s)))) >= 2:
        return "L3", "vague census row about a renderer/shader/sound/video feature"
    if seg in ("REQ", "PAIN", "UX", "UI") and strong == 0 and not fmt and kern < 3 and len(s.split()) <= 40:
        if ui:
            return "L3", "requirement about interface behaviour"
        return "L4", "requirement sentence with no measurable clause"
    if s.startswith("Rhino 9") or s.startswith("Rhino 8:"):
        return "L3", "vendor-new algorithm or pipeline named by release, no derivable oracle"
    if is_census_vague(r, s) and not seg.startswith(("LISP", "SYSVAR")):
        if (kern >= 1 or fmt) and kind in ("command", "operator", "tool", "node", "modifier", "constraint", "component"):
            return "L4", "census row, no measurable clause (kernel-nameable, rewrite candidate)"
        return "L4", "census row, no measurable clause"

    # ---- AutoLISP: function families
    if seg == "LISP":
        if LISP_UI.search(s) or ui or gpu:
            return "L3", "AutoLISP function needing drawing database, dialogs, registry or host application"
        return "L1", "AutoLISP function family: closed-form return values table"
    if seg == "SYSVAR":
        return "L1", "system-variable family: default/range/type table"
    if seg == "DWGFID":
        if re.search(r"\b(dxf|group code|import/export|round-trip|read|write|preserve)\b", sl) and not (ui or cloud):
            return "L1", "file-format field family (DXF/DWG entity fields)"
        return "L3", "DWG fidelity needs vendor reference files or UI"

    # ---- Grasshopper components
    if prog == "grasshopper":
        if seg in GH_ENGINE_SEGS:
            return "L3", "third-party engine/hardware/service component without derivable oracle"
        if GH_CAT_UI.search(s):
            return "L3", "Grasshopper canvas/display component (UI)"
        if GH_CAT_L1.search(s) and not (gpu or ui):
            return "L1", "Grasshopper data/maths/vector/transform component family"
        if re.search(r"\((maths|sets|vector)\b", s, re.I):
            return "L1", "Grasshopper data/maths/vector component family"
        if ui or gpu or cloud or hw or eng:
            return "L3", "Grasshopper component needing UI, display, service or engine"
        return "L2", "Grasshopper geometry component with a closed-form oracle on primitives"

    # ---- generic scoring
    l3score = 0
    reasons = []
    if ui:
        l3score += ui
        reasons.append("UI")
    if gpu:
        l3score += gpu
        reasons.append("GPU/display")
    if cloud:
        l3score += cloud
        reasons.append("cloud/service")
    if hw:
        l3score += 2 * hw
        reasons.append("hardware")
    if eng:
        l3score += 2 * eng
        reasons.append("external engine")
    oracle = strong + (1 if fmt else 0) + (1 if kern >= 3 else 0)
    prior = 0
    if seg in L3_SEGS:
        prior += 1
    if seg in L2_SEGS:
        prior -= 1
    if prog in ("enscape",):
        prior += 1
    seg_prior = prior != 0
    if seg_prior:
        pass
    elif fac in ("render-anim", "ux-access-i18n", "collab-cloud", "performance"):
        prior += 1
    elif fac in ("kernel-geometry", "cad-2d", "direct-modeling", "bim-struct-mep", "bim-arch", "drafting-docs", "mesh-subd-sculpt", "analysis-site"):
        prior -= 1
    score = l3score + prior - oracle
    if strong == 0 and (ui >= 2 or (ui >= 1 and kern < 2)):
        return "L3", "needs UI (" + "/".join(reasons) + ")"
    if hw or eng or cloud >= 2:
        return "L3", "needs " + "/".join(reasons)
    if score >= 1:
        return "L3", "needs " + ("/".join(reasons) if reasons else "visual output or UI by segment default")
    # claimable only when a measurable clause exists
    if not strong and not fmt and not re.search(r"\d", re.sub(r"\bD8-[A-Z0-9-]+\b", "", s)) and len(s.split()) < 28:
        return "L4", "short sentence with no measurable clause (no value, unit, format, return or tolerance)"
    return ("L2", "headless-testable clause with a derivable oracle") if True else ("L2", "")


def classify_operator_template(r, s, seg, ui, gpu, cloud, hw, strong, kern):
    """Blender operator-pattern rows: 'Create new content in X with "Name"; ...'."""
    name = first_quote(s)
    low = s.lower()
    if low.startswith("change what is selected in") and not re.search(r"video sequencer|movie clip|grease pencil|paint|sculpt|image editor|\b(mouse|cursor|pointer)\b", low):
        return "L1", "selection operator family: selection-state table with undo"
    if re.search(r"simulation|bake|cache|fluid|cloth|smoke|physics", name, re.I):
        return "L3", "operator runs a vendor simulation/bake with no derivable oracle"
    area = ""
    m = re.search(r" in (.+?) with \"", s)
    if m:
        area = m.group(1).lower()
    l3_area = re.search(r"(video sequencer|movie clip|grease pencil|texture, vertex and weight painting|"
                        r"sculpt|image editor|outliner|node editors?|window manager|workspace|"
                        r"animation, channels and keying|uv editing|extension|preferences|"
                        r"scene management|asset|spreadsheet|file browser|console)", area + " " + low)
    # data operations on the document (mesh/curve/object mode) are testable headless
    headless_area = re.search(r"(object mode|mesh edit|curve and nurbs|armature|metaball|lattice|"
                              r"particle|collection)", area + " " + low)
    if re.search(r"\b(mouse|cursor|drag|click|gizmo|interactive|viewport|redo panel|display|overlay|"
                 r"brush stroke|stroke pressure|stylus|tablet)\b", low) and not headless_area:
        return "L3", "operator needs pointer input or viewport display"
    if headless_area and not re.search(r"\b(mouse|drag|click|gizmo|stylus|tablet)\b", low):
        return "L1", "operator family on the document model: selection/data-op state table with undo"
    if l3_area:
        if re.search(r"\((buttons|menu|hotkey|ui)\)", name, re.I) or re.search(r"outliner", area):
            return "L3", "operator tied to a UI context"
        if re.search(r"(node editors?|scene management|animation, channels)", area):
            return "L1", "operator family: document-state table (selection/visibility/creation) with undo"
        return "L3", "operator in an editor that needs images, strokes, video or UI state"
    return "L2", "operator with a derivable state-change oracle"


# ---------------------------------------------------------------------------------------
# families
# ---------------------------------------------------------------------------------------


def family_keys(rows):
    skel = [skeleton(r["statement"]) for r in rows]
    cnt = collections.Counter((sk, r.get("factory", "")) for sk, r in zip(skel, rows))
    keys = []
    for sk, r in zip(skel, rows):
        fac = r.get("factory", "")
        if cnt[(sk, fac)] >= 3:
            keys.append("%s | %s" % (sk[:110], fac))
        else:
            keys.append("%s | %s | %s" % (lead_key(sk), seg_of(r["id"])[:8], fac))
    return keys


# ---------------------------------------------------------------------------------------
# hints (nearest code/test files by identifier overlap)
# ---------------------------------------------------------------------------------------

STOP = set("""this that with from have lets user users does into which when then than also each their
there where while will must should would could other more most such some only same what your
dino provides provide feature setting command operator tool node component modifier editor
selection selected current object objects objects result results value values state document
undo step after before about over under between using used uses make makes made allow allows
need needs""".split())


def toks(text):
    out = []
    for w in re.findall(r"[A-Za-z][A-Za-z0-9]+", text):
        for p in re.sub(r"([a-z0-9])([A-Z])", r"\1 \2", w).replace("_", " ").split():
            p = p.lower()
            if len(p) >= 4 and p not in STOP:
                out.append(p)
    return out


def build_index(root, subdirs):
    files = []
    for sd in subdirs:
        for dp, dn, fn in os.walk(os.path.join(root, sd)):
            dn.sort()
            for f in sorted(fn):
                if f.endswith((".h", ".hpp", ".cpp", ".cc", ".c", ".mm", ".py", ".js", ".ts", ".tsx", ".swift", ".cs")):
                    files.append(os.path.join(dp, f))
    idx = {}
    for p in files:
        try:
            if os.path.getsize(p) > 3_000_000:
                continue
            with open(p, encoding="utf-8", errors="ignore") as fh:
                idx[os.path.relpath(p, root)] = set(toks(fh.read()))
        except OSError:
            pass
    df = collections.Counter()
    for t in idx.values():
        df.update(t)
    return idx, df


def nearest(idx, df, qtoks, k=3):
    n = max(1, len(idx))
    sc = []
    for p, ts in idx.items():
        s = 0.0
        for t, w in qtoks.items():
            if t in ts:
                s += w * math.log(1 + n / (1 + df[t]))
        if s > 0:
            sc.append((-s, p))
    sc.sort()
    return [p for _, p in sc[:k]]


def family_hints(root, fams, rows_by_family):
    code_idx, code_df = build_index(root, ["dino8-kernel/include", "dino8-app/src"])
    test_idx, test_df = build_index(root, ["dino8-kernel/tests"])
    out = {}
    for key in fams:
        q = collections.Counter()
        for r in rows_by_family[key][:40]:
            ref = ((r.get("source") or {}).get("ref") or "")
            for t in toks(" ".join(RE_Q.findall(r["statement"])) + " " + ref):
                q[t] += 1
        # tokens common to many members (the family theme) and a few rare name tokens
        qt = {t: min(c, 6) for t, c in q.items() if c >= 1}
        out[key] = (nearest(code_idx, code_df, qt), nearest(test_idx, test_df, qt))
    return out


# ---------------------------------------------------------------------------------------
# main
# ---------------------------------------------------------------------------------------


def main(argv=None):
    ap = argparse.ArgumentParser()
    here = os.path.dirname(os.path.abspath(__file__))
    root = os.path.abspath(os.path.join(here, "..", ".."))
    ap.add_argument("--register", default=os.path.join(root, "parity", "register"))
    dflt = "/tmp/claude-0/s/182825443961/scratchpad/crb24/credits.json"
    if not os.path.exists(dflt):
        dflt = os.path.join(root, "ledger", "credits.jsonl")
    ap.add_argument("--credits", default=dflt)
    ap.add_argument("--out", default=None)
    ap.add_argument("--md", default=None)
    ap.add_argument("--no-hints", action="store_true")
    ap.add_argument("--sample", type=int, default=0)
    ap.add_argument("--seed", type=int, default=31)
    ap.add_argument("--sample-out", default=None)
    ap.add_argument("--exclude-ids", default=None, help="JSON blind file whose ids are left out of a fresh sample")
    ap.add_argument("--sample-ids", default=None, help="JSON blind file whose ids/order are reused (keeps a validation sample fixed)")
    a = ap.parse_args(argv)

    rows = load_rows(a.register)
    credited = load_credits(a.credits)
    fkeys = family_keys(rows)
    res = []
    for r, fk in zip(rows, fkeys):
        lane, reason = classify(r, credited, None)
        res.append({"id": r["id"], "lane": lane, "family_key": fk, "reason": reason,
                    "program": r["program"][0] if r.get("program") else "", "factory": r.get("factory", "")})

    # summary
    tot = len(res)
    by = collections.Counter(x["lane"] for x in res)
    print("rows %d  credits-file ids %d" % (tot, len(credited)))
    for l in LANES:
        print("  %-5s %6d  %5.1f%%" % (l, by[l], 100.0 * by[l] / tot))
    claim = by["L1"] + by["L2"]
    n_alias = sum(1 for x in res if x["lane"] == "L5" and x["reason"].startswith("alias"))
    print("claimable (L1+L2): %d; honest ceiling (claimable+credited)/total = %.1f%%  (aliases excluded)" %
          (claim, 100.0 * (claim + by["L5"] - n_alias) / tot))
    if a.out:
        os.makedirs(os.path.dirname(os.path.abspath(a.out)), exist_ok=True)
        with open(a.out, "w", encoding="utf-8") as fh:
            json.dump(res, fh, indent=0, sort_keys=True)
            fh.write("\n")
    if a.sample:
        sample_rows(rows, res, a.sample, a.seed, a.sample_out, a.sample_ids, a.exclude_ids)
    if a.md:
        write_md(a.md, root, rows, res, credited, a.no_hints)
    return 0


def sample_rows(rows, res, n, seed, out, fixed=None, exclude=None):
    """Stratified sample across lanes: proportional with a floor, fixed seed."""
    rnd = random.Random(seed)
    idx_by = collections.defaultdict(list)
    skip = set(x["id"] for x in json.load(open(exclude))) if exclude else set()
    for i, x in enumerate(res):
        if x["id"] not in skip:
            idx_by[x["lane"]].append(i)
    quota = {"L1": 30, "L2": 30, "L3": 30, "L4": 30, "L5": 20, "HELD": 10}
    tot = sum(quota.values())
    quota = {k: int(round(v * n / tot)) for k, v in quota.items()}
    pick = []
    for l in LANES:
        pool = idx_by[l]
        pick += rnd.sample(pool, min(quota[l], len(pool)))
    pick = sorted(pick)
    rnd.shuffle(pick)
    if fixed:
        pos = {r["id"]: i for i, r in enumerate(rows)}
        pick = [pos[x["id"]] for x in json.load(open(fixed))]
    # the blind file shows the statement but never the script's lane
    blind = [{"n": k, "id": rows[i]["id"], "factory": rows[i].get("factory"), "kind": rows[i]["source"]["kind"],
              "statement": rows[i]["statement"][:600]} for k, i in enumerate(pick)]
    key = [{"n": k, "id": rows[i]["id"], "script": res[i]["lane"], "reason": res[i]["reason"]} for k, i in enumerate(pick)]
    if out:
        with open(out + ".blind.json", "w", encoding="utf-8") as fh:
            json.dump(blind, fh, indent=1)
        with open(out + ".key.json", "w", encoding="utf-8") as fh:
            json.dump(key, fh, indent=1)


def md_table(head, body):
    out = ["| " + " | ".join(head) + " |", "|" + "|".join("---" for _ in head) + "|"]
    for b in body:
        out.append("| " + " | ".join(str(x) for x in b) + " |")
    return "\n".join(out)


def write_md(path, root, rows, res, credited, no_hints):
    tot = len(res)
    by = collections.Counter(x["lane"] for x in res)
    claim = by["L1"] + by["L2"]
    L = []
    L.append("# Register triage (P0-1)\n")
    L.append("Generated by `tools/xo/triage.py` (deterministic, standard library only). Rows: **%d**. "
             "Credits file: %d ids.\n" % (tot, len(credited)))
    L.append("> **Read the validation section at the end first.** Out of sample the lane rules agree with a human reading on only ~70% of "
             "rows (target was 90%). L1 and L4 are reliable; L2 and L3 are fuzzy. Quote the ceiling as roughly 30-35%, not as a precise figure.\n")
    L.append("## 1. Lane counts overall\n")
    names = {"L1": "L1 family-batchable", "L2": "L2 single-row headless", "L3": "L3 needs GPU/window/UI/service/hardware/vendor reference",
             "L4": "L4 unmeasurable census row", "L5": "L5 already credited or alias", "HELD": "HELD (QC hold, -FULLSCOPE; not claimable)"}
    L.append(md_table(["lane", "rows", "share"], [(names[l], by[l], "%.1f%%" % (100.0 * by[l] / tot)) for l in LANES]))
    n_alias = sum(1 for x in res if x["lane"] == "L5" and x["reason"].startswith("alias"))
    L.append("\nL5 = %d credited + %d alias.\n" % (by["L5"] - n_alias, n_alias))
    L.append("**Claimable (L1+L2): %d.**  " % claim)
    L.append("**Honest ceiling = (claimable + already credited) / total = (%d + %d) / %d = %.1f%%.**  "
             "Credited alone is %.1f%%; if every HELD row were released it would add at most %d rows (%.1f%%).\n" %
             (claim, by["L5"] - n_alias, tot, 100.0 * (claim + by["L5"] - n_alias) / tot,
              100.0 * (by["L5"] - n_alias) / tot, by["HELD"], 100.0 * by["HELD"] / tot))
    L.append("(Aliases are never counted, as in percent.py; the ceiling above excludes them from the numerator.)\n")

    for title, fn in (("program", lambda x: x["program"]), ("factory", lambda x: x["factory"])):
        L.append("## Lane counts per %s\n" % title)
        groups = collections.defaultdict(collections.Counter)
        for x in res:
            groups[fn(x)][x["lane"]] += 1
        body = []
        for g in sorted(groups, key=lambda g: -sum(groups[g].values())):
            c = groups[g]
            t = sum(c.values())
            cl = c["L1"] + c["L2"]
            body.append([g, t] + [c[l] for l in LANES] + [cl, "%.0f%%" % (100.0 * (cl + c["L5"]) / t)])
        L.append(md_table([title, "total"] + LANES + ["claimable", "ceiling"], body))
        L.append("")

    # what makes up L3 / L4
    L.append("## What makes up L3 and L4 (plain language)\n")
    r3 = collections.Counter(x["reason"] for x in res if x["lane"] == "L3")
    r4 = collections.Counter(x["reason"] for x in res if x["lane"] == "L4")
    L.append("**L3 (needs something we do not have), by cause:**\n")
    for k, v in r3.most_common(12):
        L.append("- %d rows: %s" % (v, k))
    L.append("\n**L4 (unmeasurable), by cause:**\n")
    for k, v in r4.most_common(8):
        L.append("- %d rows: %s" % (v, k))
    L.append("")
    L.append("Plain reading: L3 is rows whose pass condition is a picture, a window, a pointer gesture, "
             "a live cloud service, a device, or a vendor engine whose output we cannot derive from a "
             "closed form (renderer, BSDF/texture nodes, Grasshopper third-party plugin solvers, tracking, "
             "sculpt/paint strokes, video/sequencer, licence/account/sync). L4 is the census: sentences "
             "of the form \"Dino 8 provides X, which does Y\" with no value, return, tolerance or "
             "round-trip that a test could check. The plan parks these unless an existing passing test "
             "really pins them.\n")

    # families
    fam = collections.defaultdict(list)
    for r, x in zip(rows, res):
        fam[x["family_key"]].append((r, x))
    ranked = sorted(fam, key=lambda k: (-len(fam[k]), k))[:50]
    hints = {}
    if not no_hints:
        try:
            hints = family_hints(root, ranked, {k: [r for r, _ in fam[k]] for k in ranked})
        except Exception as e:  # pragma: no cover
            hints = {}
            L.append("(hint index failed: %s)\n" % e)
    L.append("## Top 50 families by size\n")
    L.append("Family = statement skeleton (quoted names, numbers, units, ids masked) + factory; rows whose skeleton "
             "is unique fall back to the first six masked words + id segment + factory. `claimable` counts L1+L2 members. Nearest code/tests are guesses from identifier overlap (low confidence, especially for census families); confirm before relying on them.\n")
    body = []
    for i, k in enumerate(ranked, 1):
        mem = fam[k]
        lc = collections.Counter(x["lane"] for _, x in mem)
        ex = ", ".join(r["id"] for r, _ in mem[:3])
        code, tests = hints.get(k, ([], []))
        body.append([i, len(mem), lc["L1"] + lc["L2"], "L1 %d / L2 %d / L3 %d / L4 %d / L5+H %d" % (lc["L1"], lc["L2"], lc["L3"], lc["L4"], lc["L5"] + lc["HELD"]),
                     "`" + k.replace("|", "/")[:90] + "`", ex, "; ".join("`%s`" % c for c in code), "; ".join("`%s`" % t for t in tests)])
    L.append(md_table(["#", "size", "claimable", "lanes", "family", "examples", "nearest code", "nearest tests"], body))
    L.append("")

    # batch order
    L.append("## Recommended batch order (rows per effort)\n")
    L.append("Effort model: an L1 family costs one harness + one oracle table (3 units) plus 0.2 units per row; "
             "an L2 group (same id segment) costs 1 unit per row. Score = claimable rows / effort. "
             "Families below are L1 families with at least 6 claimable members, then L2 groups by segment.\n")
    cand = []
    for k, mem in fam.items():
        n1 = sum(1 for _, x in mem if x["lane"] == "L1")
        if n1 >= 6:
            cand.append((n1 / (3.0 + 0.2 * n1), "L1", k, n1, mem))
    # merge tiny L1 families by id segment to avoid dust: group by (program-seg) too
    segs = collections.defaultdict(list)
    for r, x in zip(rows, res):
        if x["lane"] == "L1":
            segs[(r["id"].split("-")[1] + "-" + seg_of(r["id"]))].append(r["id"])
    segs2 = collections.defaultdict(list)
    for r, x in zip(rows, res):
        if x["lane"] == "L2":
            segs2[(r["id"].split("-")[1] + "-" + seg_of(r["id"]))].append(r["id"])
    cand.sort(key=lambda c: (-c[0], c[2]))
    L.append("**Step A: L1 families (best rows per effort first)**\n")
    body = []
    for sc, lane, k, n, mem in cand[:40]:
        body.append(["%.2f" % sc, n, "`" + k.replace("|", "/")[:80] + "`", ", ".join(r["id"] for r, _ in mem[:2])])
    L.append(md_table(["rows/effort", "L1 rows", "family", "examples"], body))
    L.append("\nL1 rows total by id segment (the unit a single harness would cover):\n")
    body = [[k, len(v)] for k, v in sorted(segs.items(), key=lambda kv: -len(kv[1]))[:30]]
    L.append(md_table(["segment", "L1 rows"], body))
    L.append("\n**Step B: L2 single rows, by segment (1 row per unit; take the segments with the clearest closed-form oracles first)**\n")
    body = [[k, len(v)] for k, v in sorted(segs2.items(), key=lambda kv: -len(kv[1]))[:30]]
    L.append(md_table(["segment", "L2 rows"], body))
    L.append("")
    extra = os.path.join(os.path.dirname(path), "triage_validation.md")
    if os.path.exists(extra):
        with open(extra, encoding="utf-8") as fh:
            L.append(fh.read())
    with open(path, "w", encoding="utf-8") as fh:
        fh.write("\n".join(L) + "\n")


if __name__ == "__main__":
    sys.exit(main())
