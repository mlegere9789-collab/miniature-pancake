#!/usr/bin/env python3
"""The spec table of the CENSUS30 batch (a typed data-model registry, written in our own words) and the Register rows built from it.
Shared by gen_datamodel_census30.py (which writes the kernel table and the oracle data), apply_register_census30.py and make_manifest_census30.py.
Python 3.9, standard library only."""

# --- property constructors: (kind, name, ...) -------------------------------------------------------------------------------------------------
def B(name, d): return {"kind": "bool", "name": name, "def": d}
def I(name, lo, hi, d): return {"kind": "int", "name": name, "lo": lo, "hi": hi, "def": d}
def F(name, lo, hi, d): return {"kind": "float", "name": name, "lo": lo, "hi": hi, "def": d}
def E(name, items, d): return {"kind": "enum", "name": name, "items": items.split(","), "def": d}
def S(name, n, d): return {"kind": "text", "name": name, "max": n, "def": d}


# name, base ('' = root), is_id, abstract, props
TYPES = [
    ("ID", "", True, True, [S("note", 120, "")]),
    ("Brush", "ID", True, False, [I("size", 1, 500, 50), F("strength", 0, 1, 0.5), E("blend", "mix,add,subtract,multiply,erase", "mix"), B("smooth_stroke", False)]),
    ("CacheFile", "ID", True, False, [S("filepath", 200, ""), F("scale", 0.0001, 1000, 1), F("frame_offset", -10000, 10000, 0), B("is_sequence", False)]),
    ("Camera", "ID", True, False, [F("focal_length", 1, 5000, 50), F("sensor_width", 1, 100, 36), E("projection", "perspective,orthographic,panoramic", "perspective")]),
    ("Collection", "ID", True, False, [B("hide_viewport", False), B("hide_render", False), E("color_tag", "none,red,orange,yellow,green,blue,violet,pink,brown", "none"), F("offset_x", -10000, 10000, 0)]),
    ("FreestyleLineStyle", "ID", True, False, [F("thickness", 0, 10000, 3), F("alpha", 0, 1, 1), B("use_chaining", True), E("chain_mode", "plain,sketchy", "plain")]),
    ("GreasePencil", "ID", True, False, [E("depth_order", "view2d,view3d", "view3d"), F("pixel_factor", 0.001, 5000, 1)]),
    ("Image", "ID", True, False, [S("filepath", 255, ""), E("source", "file,sequence,movie,generated,viewer", "file"), E("alpha_mode", "straight,premultiplied,channel_packed,none", "straight"), B("half_float", False)]),
    ("Key", "ID", True, False, [B("relative", True), F("eval_time", -100000, 100000, 0)]),
    ("Library", "ID", True, False, [S("filepath", 255, ""), B("indirect", False)]),
    ("Light", "ID", True, False, [F("energy", 0, 1000000, 1000), F("soft_size", 0, 100, 0.25), B("casts_shadow", True)]),
    ("AreaLight", "Light", True, False, [E("shape", "square,rectangle,disk,ellipse", "square"), F("size", 0, 1000, 0.25)]),
    ("PointLight", "Light", True, False, [F("bulb_radius", 0, 1000, 0.1)]),
    ("SpotLight", "Light", True, False, [F("cone_angle", 1, 180, 45), F("edge_blend", 0, 1, 0.15)]),
    ("SunLight", "Light", True, False, [F("disc_angle", 0, 180, 0.5), F("strength", 0, 1000, 1)]),
    ("LightProbe", "ID", True, False, [F("influence", 0, 10000, 1), B("custom_parallax", False), E("shape", "sphere,volume,plane", "sphere")]),
    ("Material", "ID", True, False, [F("opacity", 0, 1, 1), F("roughness", 0, 1, 0.5), F("metallic", 0, 1, 0), E("blend_mode", "opaque,clip,hashed,blend", "opaque")]),
    ("Mesh", "ID", True, False, [F("smooth_angle", 0, 180, 30), B("auto_texture_space", True)]),
    ("MetaBall", "ID", True, False, [F("resolution", 0.005, 10000, 0.4), F("threshold", 0, 5, 0.6), E("update_mode", "always,half,fast,never", "always")]),
    ("MovieClip", "ID", True, False, [S("filepath", 255, ""), I("start_frame", 1, 1048574, 1), I("frame_offset", -1048574, 1048574, 0), B("use_proxy", False)]),
    ("NodeTree", "ID", True, False, [S("description", 200, ""), B("embedded", False), E("colour_tag", "none,colour,geometry,shader", "none")]),
    ("ShaderNodeTree", "NodeTree", True, False, [B("viewport_preview", True)]),
    ("GeometryNodeTree", "NodeTree", True, False, [B("is_modifier", False), B("is_tool", False)]),
    ("Object", "ID", True, False, [B("camera_visible", True), B("selectable", True), E("display_type", "bounds,wire,solid,textured", "textured"), F("empty_size", 0.0001, 1000, 1), I("pass_index", 0, 32767, 0)]),
    ("Palette", "ID", True, False, [I("columns", 1, 64, 8)]),
    ("ParticleSettings", "ID", True, False, [I("count", 0, 10000000, 1000), F("start", -1048574, 1048574, 1), F("end", -1048574, 1048574, 200), E("emit_from", "vertex,face,volume", "face")]),
    ("PointCloud", "ID", True, False, [F("point_radius", 0, 1000, 0.05)]),
    ("Scene", "ID", True, False, [I("frame_start", 0, 1048574, 1), I("frame_end", 0, 1048574, 250), I("frame_step", 1, 100, 1), B("use_gravity", True)]),
    ("Sound", "ID", True, False, [S("filepath", 255, ""), B("mono", False)]),
    ("Speaker", "ID", True, False, [F("volume", 0, 1, 1), F("pitch", 0.1, 10, 1), F("distance_max", 0, 1000, 100)]),
    ("Text", "ID", True, False, [B("is_module", False), E("indent", "tabs,spaces", "tabs")]),
    ("Texture", "ID", True, False, [F("intensity", 0, 2, 1), F("contrast", 0, 5, 1), F("noise_scale", 0.0001, 2, 0.25)]),
    ("Volume", "ID", True, False, [I("start_frame", -1048574, 1048574, 0), F("velocity_scale", 0, 1000, 1)]),
    ("World", "ID", True, False, [B("use_nodes", False), F("exposure", -10, 10, 0), F("mist_start", 0, 10000, 5)]),
    # records that are not datablocks
    ("MeshVertex", "", False, False, [I("index", 0, 2147483647, 0), B("select", False), B("hide", False), F("bevel_weight", 0, 1, 0)]),
    ("MeshEdge", "", False, False, [I("vertex_a", 0, 2147483647, 0), I("vertex_b", 0, 2147483647, 0), B("seam", False), B("loose", False)]),
    ("MeshPolygon", "", False, False, [I("material_index", 0, 32766, 0), B("smooth", False), B("select", False), B("hide", False)]),
    ("ColorRampElement", "", False, False, [F("position", 0, 1, 0), F("alpha", 0, 1, 1)]),
    ("CurveMapPoint", "", False, False, [F("x", -100, 100, 0), F("y", -100, 100, 0), E("handle", "auto,vector,clamped", "auto")]),
    ("TimelineMarker", "", False, False, [I("frame", -1048574, 1048574, 1), S("label", 63, "F_01"), B("select", False)]),
    ("UnitSettings", "", False, False, [E("system", "none,metric,imperial", "metric"), F("scale_length", 0.0001, 100000, 1), B("separate_units", False),
                                        E("length_unit", "adaptive,millimeters,centimeters,meters,kilometers", "meters")]),
    ("DisplaySafeAreas", "", False, False, [F("title_x", 0, 1, 0.1), F("title_y", 0, 1, 0.05), F("action_x", 0, 1, 0.035), F("action_y", 0, 1, 0.035)]),
    ("PaletteColor", "", False, False, [F("red", 0, 1, 0), F("green", 0, 1, 0), F("blue", 0, 1, 0), F("weight", 0, 1, 0)]),
    ("SequenceCrop", "", False, False, [I("min_x", 0, 1048576, 0), I("max_x", 0, 1048576, 0), I("min_y", 0, 1048576, 0), I("max_y", 0, 1048576, 0)]),
    ("CameraDOFSettings", "", False, False, [B("enabled", False), F("focus_distance", 0, 10000, 10), F("fstop", 0.1, 128, 2.8), I("blade_count", 0, 16, 0)]),
    ("WorldMistSettings", "", False, False, [B("enabled", False), F("start", 0, 10000, 5), F("depth", 0, 10000, 25), E("falloff", "quadratic,linear,inverse_quadratic", "quadratic")]),
]

MANAGERS = [  # collection name, element type
    ("BlendDataBrushes", "Brush"), ("BlendDataCameras", "Camera"), ("BlendDataCollections", "Collection"), ("BlendDataImages", "Image"), ("BlendDataLights", "Light"),
    ("BlendDataMaterials", "Material"), ("BlendDataMeshes", "Mesh"), ("BlendDataObjects", "Object"), ("BlendDataPalettes", "Palette"), ("BlendDataParticles", "ParticleSettings"),
    ("BlendDataScenes", "Scene"), ("BlendDataSounds", "Sound"), ("BlendDataTexts", "Text"), ("BlendDataTextures", "Texture"), ("BlendDataVolumes", "Volume"), ("BlendDataWorlds", "World"),
]

# row number -> (kind, type or collection, short description in our words)
ROWSPEC = {
    "1218": ("id", "Brush", "a paint and sculpt brush"), "1219": ("id", "CacheFile", "a reference to a baked geometry cache file"), "1220": ("id", "Camera", "a camera"),
    "1221": ("id", "Collection", "a group of objects"), "1222": ("id", "FreestyleLineStyle", "a line style for outline rendering"), "1223": ("id", "GreasePencil", "a stroke drawing"),
    "1224": ("id", "Image", "an image"), "1225": ("id", "Key", "a set of shape keys"), "1226": ("id", "Library", "a reference to a linked file"), "1227": ("id", "Light", "a light"),
    "1228": ("id", "AreaLight", "an area light"), "1229": ("id", "PointLight", "a point light"), "1230": ("id", "SpotLight", "a spot light"), "1231": ("id", "SunLight", "a sun light"),
    "1232": ("id", "LightProbe", "a light probe"), "1233": ("id", "Material", "a surface material"), "1234": ("id", "Mesh", "a polygon mesh"), "1235": ("id", "MetaBall", "a metaball"),
    "1236": ("id", "MovieClip", "a movie clip"), "1238": ("id", "ShaderNodeTree", "a shader node tree"), "1239": ("id", "GeometryNodeTree", "a geometry node tree"),
    "1242": ("id", "Object", "an object"), "1244": ("id", "Palette", "a colour palette"), "1245": ("id", "ParticleSettings", "particle settings"), "1246": ("id", "PointCloud", "a point cloud"),
    "1247": ("id", "Scene", "a scene"), "1249": ("id", "Sound", "a sound"), "1250": ("id", "Speaker", "a speaker"), "1251": ("id", "Text", "a text document"),
    "1252": ("id", "Texture", "a texture"), "1254": ("id", "Volume", "a volume"), "1257": ("id", "World", "a world"),
    "1265": ("mgr", "BlendDataBrushes", "brushes"), "1266": ("mgr", "BlendDataCameras", "cameras"), "1267": ("mgr", "BlendDataCollections", "collections"),
    "1271": ("mgr", "BlendDataImages", "images"), "1274": ("mgr", "BlendDataLights", "lights"), "1276": ("mgr", "BlendDataMaterials", "materials"), "1277": ("mgr", "BlendDataMeshes", "meshes"),
    "1281": ("mgr", "BlendDataObjects", "objects"), "1282": ("mgr", "BlendDataPalettes", "palettes"), "1283": ("mgr", "BlendDataParticles", "particle settings"),
    "1284": ("mgr", "BlendDataScenes", "scenes"), "1285": ("mgr", "BlendDataSounds", "sounds"), "1286": ("mgr", "BlendDataTexts", "text documents"),
    "1287": ("mgr", "BlendDataTextures", "textures"), "1288": ("mgr", "BlendDataVolumes", "volumes"), "1289": ("mgr", "BlendDataWorlds", "worlds"),
    "1301": ("rec", "MeshVertex", "a mesh vertex"), "1302": ("rec", "MeshEdge", "a mesh edge"), "1303": ("rec", "MeshPolygon", "a mesh face"), "1345": ("rec", "ColorRampElement", "a stop of a colour gradient"),
    "1343": ("rec", "CurveMapPoint", "a point of a response curve"), "1415": ("rec", "TimelineMarker", "a timeline marker"), "1406": ("rec", "UnitSettings", "unit settings"),
    "1426": ("rec", "DisplaySafeAreas", "safe-area settings"), "1617": ("rec", "PaletteColor", "a colour of a palette"), "1465": ("rec", "SequenceCrop", "the crop of a strip"),
    "1600": ("rec", "CameraDOFSettings", "depth-of-field settings"), "1614": ("rec", "WorldMistSettings", "mist settings of a world"),
}
SCENARIOS = 3      # scripted bank scenarios per datablock or collection row
RANDOM_OPS = 40    # seeded random operations after the fixed battery of every scenario

DATA = "fam_datamodel_census30_tests.cpp with data/fam_datamodel_census30_data.h (gen_datamodel_census30.py)"
T = "extra::DatamodelCensus30Row"
P = "D8-BLENDER-CENSUS-"
SP = "D8-BLENDER-SPLITB-"
TOL = "every stored text, message, state hash and count is equal exactly; the probes sit on both sides of every bound so a bound that is off by one step is caught"

CLAUSES_ID = [
    "the type is declared as a datablock type with the base type, the properties, their kinds and their defaults of the spec table",
    "a property accepts exactly the values of its declared kind and range and refuses the rest with a message that names the type and the property; a refusal leaves the value as it was",
    "the name of a datablock is unique inside its family of types, a clash adds .001, .002, ... and the base is cut so that the name stays within 63 characters; empty, overlong and non-printable names are refused",
    "the user count is the fake-user flag plus the references that point at the datablock, a datablock with users is refused removal, an unused one is removed together with its own references",
    "a copy has equal properties and references, no fake user and a new unique name, and later changes of the copy do not change the original",
    "saving to text and loading it back gives a bank with the same content (Instance and Bank save text equal, handles kept), and malformed saved text is refused with a message that names the line and leaves the bank unchanged",
]
CLAUSES_MGR = [
    "the collection is declared with its element type and holds the datablocks of that type and the types derived from it",
    "creating a datablock in the collection adds exactly one to its count and a type the collection does not hold is refused with a message naming the collection",
    "names are unique inside the collection (a clash adds .001, .002, ...) and empty, overlong and non-printable names are refused",
    "removing a datablock with users is refused and changes no count, removing an unused one takes the count down by one and releases the references it held",
    "a copy of an element adds one to the count and is independent of the original",
    "saving and loading keeps the count and the content of the collection, and malformed saved text is refused with a message that names the line",
]
CLAUSES_REC = [
    "the record type is declared with the properties, kinds and defaults of the spec table",
    "a property accepts exactly the values of its declared kind and range and refuses the rest with a message that names the type and the property; a refusal leaves the value as it was",
    "whole numbers outside the range are refused, decimals are limited to the range and kept to four places, enum values must be one of the declared items, text has a length and character limit",
    "resetting a property restores its default and every other property keeps its value",
    "saving to text and loading it back gives the same values, and a property that the text leaves out gets its default",
    "malformed saved text (wrong header, unknown property, bad value, duplicated property, missing end, text after end) is refused with a message that names the line and leaves the record unchanged",
]


def props_text(tname):
    ps = []
    for n, b, i, a, pr in TYPES:
        if n == tname:
            ps = pr
    allp = []
    chain = type_chain(tname)
    for t in reversed(chain):
        allp += t[4]
    return allp


def type_chain(tname):
    out = []
    cur = tname
    while cur:
        t = [x for x in TYPES if x[0] == cur][0]
        out.append(t)
        cur = t[1]
    return out


def prop_phrase(p):
    k = p["kind"]
    if k == "bool": return "%s (true or false)" % p["name"]
    if k == "int": return "%s (whole number %d to %d)" % (p["name"], p["lo"], p["hi"])
    if k == "float": return "%s (decimal %s to %s)" % (p["name"], fmt(p["lo"]), fmt(p["hi"]))
    if k == "enum": return "%s (one of %s)" % (p["name"], ", ".join(p["items"]))
    return "%s (text of up to %d characters)" % (p["name"], p["max"])


def fmt(v):
    return ("%g" % v) if abs(v) < 1e15 else str(v)


def build_rows():
    rows = []
    rem = 8401
    for num in sorted(ROWSPEC):
        kind, name, desc = ROWSPEC[num]
        if kind == "id":
            own = [t for t in TYPES if t[0] == name][0]
            base = own[1]
            own_props = ", ".join(prop_phrase(p) for p in own[4])
            inh = "" if base == "ID" else " and the properties of its base type \"%s\"" % base
            st = ("The Dino 8 data model declares the datablock type \"%s\" (%s) with the properties %s%s, and the data model pins: new datablocks start with the declared defaults; a property accepts only a value of its kind and range "
                  "and refuses the rest with a message naming the type and the property; datablock names are unique inside the family of types they share (a clash adds .001, .002, ...); the user count is the fake-user flag plus "
                  "the references to the datablock and a datablock with users cannot be removed; a copy is independent of the original; and the bank saves to text and loads back to the same content." % (name, desc, own_props, inh))
            clauses = CLAUSES_ID
            corpus = "per-row probes of every property of the type (both sides of every bound, malformed text, every enum item and a wrong one) and %d scripted bank scenarios of a fixed battery plus %d seeded random operations, with the expected state hash after every operation, against the Python oracle" % (SCENARIOS, RANDOM_OPS)
            rtext = ("The part of the statement of D8-BLENDER-CENSUS-%s that the data-model test leaves unpinned: the full field list of the bpy.types.%s data-API type of the Blender program, "
                     "the behaviour of the fields in the editors, operators and renderers, and the exposure through a scripting interface with versioned migration; the same result as that program for %s." % (num, name, desc))
        elif kind == "mgr":
            elem = [m for m in MANAGERS if m[0] == name][0][1]
            st = ("The Dino 8 data model declares the datablock collection \"%s\" for %s: it holds the datablocks of the type \"%s\" and of the types derived from it, creating a datablock with a name adds exactly one to its count and any other type "
                  "is refused with a message naming the collection, names inside are unique (a clash adds .001, .002, ...), a datablock with users is refused removal and an unused one is removed and takes the count down by one, a copy adds one, "
                  "and the content survives saving to text and loading." % (name, desc, elem))
            clauses = CLAUSES_MGR
            corpus = "%d scripted bank scenarios per collection (a fixed battery of creations, refusals, clashing names, references, removals, copies and reloads plus %d seeded random operations through the collection), with the expected state hash after every operation, against the Python oracle" % (SCENARIOS, RANDOM_OPS)
            rtext = ("The part of the statement of D8-BLENDER-CENSUS-%s that the data-model test leaves unpinned: the full method set of the bpy.types.%s collection of the Blender program (loading from files, removal options, "
                     "orphan purging, the exact argument lists), undo and redo of changes to the collection, the exposure of the collection and its elements through a typed scripting interface with versioned migration so that a script reads and writes the fields and its values survive a save and reload, and the same result as that program for %s." % (num, name, desc))
        else:
            own = [t for t in TYPES if t[0] == name][0]
            own_props = ", ".join(prop_phrase(p) for p in own[4])
            st = ("The Dino 8 data model declares the record type \"%s\" (%s) with the properties %s, and the data model pins: defaults; a property accepts only a value of its kind and range and refuses the rest with a message naming the "
                  "type and the property (whole numbers outside the range are refused, decimals are limited to the range and kept to four places); a property can be reset to its default; and the record saves to text and loads back to "
                  "the same values, with malformed text refused." % (name, desc, own_props))
            clauses = CLAUSES_REC
            corpus = "per-row probes of every property of the record (both sides of every bound, malformed text, every enum item and a wrong one), the reset of every property, a save and load round trip and 11 malformed saved texts, against the Python oracle"
            rtext = ("The part of the statement of D8-BLENDER-CENSUS-%s that the data-model test leaves unpinned: the full field list of the bpy.types.%s data-API type of the Blender program, the behaviour of its fields "
                     "in the editors and operators, undo and redo of changes to the record, the exposure of its fields through a typed scripting interface with versioned migration so that a script reads and writes the fields and its values survive a save and reload, and the same result as that program for %s." % (num, name, desc))
        rows.append({"id": P + num, "num": num, "kind": kind, "name": name, "remainder": SP + str(rem), "test": T + num, "tests": [T + num], "statement": st,
                     "corpus": DATA + ": " + corpus, "tolerance": {"class": "EXACT", "threshold": TOL}, "clauses": clauses, "remainder_text": rtext,
                     "note": "narrowed to the data-model clauses of the spec table (declared type, typed properties, name, user-count and copy rules, text round trip); the rest is in " + SP + str(rem) + "."})
        rem += 1
    return rows


ROWS = build_rows()
