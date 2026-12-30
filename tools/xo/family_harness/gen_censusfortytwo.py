#!/usr/bin/env python3
"""Generator of the censusfortytwo family: 60 census rows of render, project, physics and preference settings, each rewritten into the measurable clause set of one typed setting of the Dino 8 settings model (kernel census42_models.h).

Writes dino8-kernel/tests/extra/data/fam_censusfortytwo_data.h, dino8-kernel/tests/extra/fam_censusfortytwo_tests.cpp and
tools/xo/family_harness/censusfortytwo_rows.json.  The spec table below is written from the row texts in this script's own words (names, kinds, ranges,
names of choices and defaults are Dino 8's own declarations, no values of any reference application); the oracle (regular expressions, decimal text,
a list based undo model) is a separate Python implementation that never calls or reads the C++.  Standard library only.
Run from the repository root:  python3 tools/xo/family_harness/gen_censusfortytwo.py
"""
import json
import math
import os
import re
from decimal import Decimal

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
NS = "fam_censusfortytwo"

# --------------------------------------------------------------------------------------------------------- the spec table
# (row id, key, kind, lo, hi, names, default, what the row's setting is for, in our own words)
B, I, R, A, E, T = "bool", "int", "real", "angle", "enum", "text"
EN, FO, BL = "D8-ENSCAPE-CENSUS-", "D8-FORMA-CENSUS-", "D8-BLENDER-CENSUS-"
SPEC = [
    (EN + "0005", "mouse_sensitivity", R, 0.1, 10, None, "1", "how far the view turns for a given mouse movement"),
    (EN + "0006", "invert_vertical_look", B, 0, 0, None, "false", "whether up and down mouse looking is reversed"),
    (EN + "0007", "controls_overlay_visible", B, 0, 0, None, "false", "whether the list of navigation controls is drawn over the scene"),
    (EN + "0008", "hide_screen_controls", B, 0, 0, None, "false", "whether the on-screen controls of the render window are hidden"),
    (EN + "0009", "interface_language", E, 0, 0, ["english", "french", "german", "spanish", "italian", "japanese"], "english", "language of the render window interface"),
    (EN + "0012", "material_type", E, 0, 0, ["standard", "glass", "water", "foliage", "emissive"], "standard", "shading model of a material"),
    (EN + "0013", "transparency_amount", R, 0, 1, None, "0", "fraction by which a standard material is see-through"),
    (EN + "0014", "texture_offset_u", R, -100, 100, None, "0", "slide of a texture along its first axis"),
    (FO + "0005", "default_member_role", E, 0, 0, ["viewer", "commenter", "editor", "administrator"], "viewer", "role given to a new project member"),
    (FO + "0008", "layer_terrain_visible", B, 0, 0, None, "true", "whether the terrain layer of a proposal is shown"),
    (FO + "0009", "tint_buildings_by_function", B, 0, 0, None, "true", "whether buildings take the colour of their function"),
    (FO + "0022", "snap_distance_pixels", R, 1, 50, None, "10", "how close the cursor must be for snapping to pull it"),
    (FO + "0041", "section_plane_offset", R, -10000, 10000, None, "0", "distance of a section plane from its origin"),
    (FO + "0042", "explode_amount", R, 0, 10, None, "0", "how far model parts are spread apart"),
    (FO + "0046", "notification_channel", E, 0, 0, ["none", "in_app", "email", "in_app_and_email"], "in_app", "where event notifications are delivered"),
    (FO + "0054", "invitation_role", E, 0, 0, ["viewer", "editor", "administrator"], "viewer", "role given to a person invited by email"),
    (BL + "0296", "wind_force_strength", R, -1000, 1000, None, "1", "strength of a wind force field"),
    (BL + "0297", "vortex_force_strength", R, -1000, 1000, None, "1", "strength of a force field that spins around an axis"),
    (BL + "0299", "harmonic_force_stiffness", R, 0, 1000, None, "1", "pull of a spring-like force field toward its origin"),
    (BL + "0300", "charge_force_strength", R, -1000, 1000, None, "1", "strength of a force field acting on charged particles"),
    (BL + "0305", "turbulence_noise_size", R, 0.01, 100, None, "1", "size of the noise of a turbulence force field"),
    (BL + "0306", "drag_linear_coefficient", R, 0, 1, None, "0.1", "share of the speed a drag force field removes"),
    (BL + "0308", "collision_damping", R, 0, 1, None, "0.1", "share of the speed lost in a collision"),
    (BL + "0309", "cloth_quality_steps", I, 1, 80, None, "5", "solver steps of a cloth per frame"),
    (BL + "0310", "cloth_pin_stiffness", R, 0, 50, None, "1", "stiffness of the pinning of cloth vertices"),
    (BL + "0313", "cloth_pressure", R, -1000, 1000, None, "0", "inflation of a closed cloth"),
    (BL + "0314", "cloth_self_collision_distance", R, 0.001, 0.1, None, "0.015", "distance at which parts of a cloth collide with each other"),
    (BL + "0316", "soft_body_goal_strength", R, 0, 1, None, "0.7", "pull of a soft body toward its original shape"),
    (BL + "0317", "soft_body_edge_stiffness", R, 0, 1, None, "0.5", "stiffness of the edge springs of a soft body"),
    (BL + "0319", "fluid_domain_resolution", I, 8, 1024, None, "64", "cells along the longest side of a fluid domain"),
    (BL + "0322", "fluid_domain_type", E, 0, 0, ["gas", "liquid"], "gas", "kind of fluid a domain simulates"),
    (BL + "0325", "fluid_viscosity", R, 0, 1000, None, "0.05", "thickness of a fluid"),
    (BL + "0328", "fluid_noise_scale", I, 1, 10, None, "2", "scale factor of the added detail of a gas"),
    (BL + "0332", "fluid_border_collision", E, 0, 0, ["closed", "open", "vertical_open", "horizontal_open"], "closed", "behaviour of the walls of a fluid domain"),
    (BL + "0333", "fluid_surface_tension", R, 0, 100, None, "0", "surface tension of a liquid"),
    (BL + "0334", "rigid_body_world_substeps", I, 1, 1000, None, "10", "simulation steps per frame of the rigid body world"),
    (BL + "0335", "rigid_body_enabled", B, 0, 0, None, "true", "whether an object takes part in the rigid body simulation"),
    (BL + "0336", "rigid_body_type", E, 0, 0, ["active", "passive"], "active", "whether a rigid body moves or stays fixed"),
    (BL + "0338", "rigid_body_mass", R, 0.001, 10000, None, "1", "mass of a rigid body"),
    (BL + "0339", "rigid_body_friction", R, 0, 1, None, "0.5", "friction of a rigid body"),
    (BL + "0340", "rigid_body_bounciness", R, 0, 1, None, "0", "share of the speed a rigid body keeps in a bounce"),
    (BL + "0341", "rigid_body_collision_shape", E, 0, 0, ["box", "sphere", "capsule", "cylinder", "cone", "convex_hull", "mesh"], "convex_hull", "shape used for rigid body collisions"),
    (BL + "0342", "rigid_body_margin", R, 0, 1, None, "0.04", "margin of the collision shape"),
    (BL + "0343", "rigid_body_linear_damping", R, 0, 1, None, "0.04", "share of the translation speed a rigid body loses each second"),
    (BL + "0344", "rigid_body_deactivation", B, 0, 0, None, "false", "whether resting bodies go to sleep"),
    (BL + "0348", "hinge_limit_angle", A, -1000000, 1000000, None, "0", "limit of the turn of a hinge joint"),
    (BL + "0353", "motor_target_velocity", R, -1000, 1000, None, "1", "speed a motor joint drives"),
    (BL + "0358", "particle_count", I, 1, 10000000, None, "1000", "number of particles an emitter makes"),
    (BL + "0361", "particle_initial_speed", R, 0, 1000, None, "1", "speed with which particles start"),
    (BL + "0364", "particle_gravity_factor", R, -100, 100, None, "1", "weight of gravity on newtonian particles"),
    (BL + "0368", "particle_render_as", E, 0, 0, ["none", "halo", "line", "path", "object", "collection", "billboard"], "halo", "how particles are drawn"),
    (BL + "0374", "particle_child_count", I, 0, 100000, None, "10", "number of simple children per particle"),
    (BL + "0382", "point_cache_frame_start", I, 0, 1000000, None, "1", "first frame of a simulation cache"),
    (BL + "1174", "undo_memory_limit_mb", I, 0, 65536, None, "0", "memory the undo steps may use, 0 meaning no limit"),
    (BL + "1175", "sequencer_disk_cache", B, 0, 0, None, "false", "whether sequencer frames are cached on disk"),
    (BL + "1178", "audio_sample_rate", E, 0, 0, ["44100", "48000", "96000", "192000"], "48000", "sample rate of the audio output"),
    (BL + "1180", "graphics_backend", E, 0, 0, ["opengl", "vulkan"], "opengl", "graphics interface used to draw"),
    (BL + "1181", "viewport_antialiasing", E, 0, 0, ["off", "fxaa", "2x", "4x", "8x"], "fxaa", "smoothing of edges in the viewport"),
    (BL + "1182", "anisotropic_filtering", E, 0, 0, ["off", "2x", "4x", "8x", "16x"], "2x", "texture filtering level"),
    (BL + "1186", "allow_online_access", B, 0, 0, None, "false", "whether the program may reach the network"),
]
assert len(SPEC) == 60 and len({s[0] for s in SPEC}) == 60 and len({s[1] for s in SPEC}) == 60


def num(x):  # C and Python agree on %g
    return "%g" % x


def describe(s):
    _, key, kind, lo, hi, names, de, _ = s
    d = "kind=%s;default=%s" % (kind, de)
    if kind in (I, R, A):
        d += ";lo=%s;hi=%s" % (num(lo), num(hi))
    if kind == T:
        d += ";max=%s" % num(lo)
    if kind == E:
        d += ";names=" + "|".join(names)
    return d


# ---------------------------------------------------------------------------------------------------------------- the oracle
def refuse(s, got):
    _, key, kind, lo, hi, names, de, _ = s
    k = "%s: expected " % key
    if kind == B:
        return k + "true, false, 1 or 0, got '%s'" % got
    if kind == I:
        return k + "a whole number from %s to %s, got '%s'" % (num(lo), num(hi), got)
    if kind in (R, A):
        return k + "a number from %s to %s, got '%s'" % (num(lo), num(hi), got)
    if kind == E:
        return k + "one of: %s; got '%s'" % (", ".join(names), got)
    return k + "1 to %s characters without control characters" % num(lo)


def shortest(v):
    for places in range(0, 18):
        t = "%.*f" % (places, v)
        if float(t) == v:
            return t
    return t


def canon(s, text):
    """-> (True, canonical) or (False, message)"""
    _, key, kind, lo, hi, names, de, _ = s
    if kind == B:
        if text in ("true", "1"):
            return True, "true"
        if text in ("false", "0"):
            return True, "false"
    elif kind == I:
        if re.fullmatch(r"-?[0-9]{1,15}", text):
            v = int(text)
            if lo <= v <= hi:
                return True, str(v)
    elif kind in (R, A):
        if re.fullmatch(r"-?[0-9]{1,15}(\.[0-9]{1,15})?", text):
            v = float(text)
            if lo <= v <= hi:
                if kind == A:
                    v = math.fmod(v, 360.0)
                    if v < 0:
                        v += 360.0
                    v = math.floor(v * 1e9 + 0.5) / 1e9
                    if v >= 360.0:
                        v = 0.0
                if v == 0:
                    v = 0.0
                return True, shortest(v)
    elif kind == E:
        if text in names:
            return True, text
    else:
        if 1 <= len(text) <= lo and all(0x20 <= ord(c) != 0x7F for c in text):
            return True, text
    return False, refuse(s, text)


def dec(x):
    return format(Decimal(repr(float(x))), "f") if isinstance(x, float) else str(x)


def step_text(x, delta):
    """decimal text of x + delta computed in decimal arithmetic (exact)"""
    d = Decimal(dec(x)) + Decimal(delta)
    t = format(d, "f")
    return t


def pad_frac(t, n):
    """the decimal text t with zeros added after the point up to n fraction digits (the same value)"""
    ip, _, fp = t.partition(".")
    return ip + "." + fp + "0" * (n - len(fp))


def pad_int(t, n):
    """the decimal text t with zeros added in front up to n integer digits (the same value)"""
    ip, _, fp = t.partition(".")
    return "0" * (n - len(ip)) + ip + ("." + fp if fp else "")


def probes(s):
    """-> (accepts, rejects): lists of (label, input text)"""
    _, key, kind, lo, hi, names, de, _ = s
    acc, rej = [], []
    if kind == B:
        acc = [("true", "true"), ("false", "false"), ("one", "1"), ("zero", "0")]
        rej = [("empty", ""), ("capitalised", "True"), ("upper", "FALSE"), ("yes", "yes"), ("two", "2"), ("leading blank", " true"), ("trailing blank", "false "), ("padded one", "01"), ("on", "on")]
    elif kind == I:
        mid = int((lo + hi) // 2)
        acc = [("lowest", dec(int(lo))), ("highest", dec(int(hi))), ("middle", str(mid)), ("lowest plus one", str(int(lo) + 1)), ("highest minus one", str(int(hi) - 1)),
               ("fifteen digits with zeros", "0" * (15 - len(str(mid))) + str(mid)), ("default", de)]
        if lo <= 0 <= hi:
            acc.append(("minus zero", "-0"))
        if lo < 0:
            acc.append(("negative", str(int(lo) + 1)))
        rej = [("below lowest", str(int(lo) - 1)), ("above highest", str(int(hi) + 1)), ("empty", ""), ("word", "abc"), ("fraction", "%d.5" % mid), ("plus sign", "+%d" % mid),
               ("leading blank", " %d" % mid), ("trailing blank", "%d " % mid), ("exponent", "1e1"), ("lone minus", "-"), ("double minus", "--%d" % mid),
               ("sixteen digits with zeros", "0" * (16 - len(str(mid))) + str(mid)), ("far above", str(int(hi) * 1000 + 7)), ("thousands comma", "1,5")]
        if lo > 0:
            rej.append(("zero", "0"))
    elif kind in (R, A):
        mid = (lo + hi) / 2.0
        midt = dec(mid) if kind == R else "7.25"
        if kind == R:
            acc = [("lowest", dec(lo)), ("highest", dec(hi)), ("middle", midt), ("just above lowest", step_text(lo, "0.000001")), ("just below highest", step_text(hi, "-0.000001")),
                   ("default", de), ("trailing zeros", dec(mid) + "000"),
                   ("fifteen fraction digits", pad_frac(dec(mid), 15)),
                   ("fifteen integer digits", pad_int(dec(mid), 15))]
            if lo <= 0 <= hi:
                acc += [("minus zero", "-0"), ("minus zero point zero", "-0.0")]
            for base in (int(math.ceil(lo)), 0, int(mid)):
                cand = "%d.000000000000001" % base
                ok_, ct = canon(s, cand)
                if ok_ and len(ct.partition(".")[2]) == 15:
                    acc.append(("a value that needs fifteen places", cand))
                    break
            for lab, cand in (("above highest at the last digit, read as a double", step_text(hi, "0.000000000000001")),
                              ("below lowest at the last digit, read as a double", step_text(lo, "-0.000000000000001"))):
                ok_, ct = canon(s, cand)
                if ok_:
                    acc.append((lab, cand))
            rej = [("below lowest", step_text(lo, "-0.000001")), ("above highest", step_text(hi, "0.000001")), ("far below", step_text(lo, "-1")), ("far above", step_text(hi, "1")),
                   ("empty", ""), ("word", "abc"), ("exponent", "1e1"), ("plus sign", "+1"), ("no integer digits", ".5"), ("no fraction digits", "1."), ("leading blank", " 1"),
                   ("trailing blank", "1 "), ("double minus", "--1"), ("not a number word", "nan"), ("infinity word", "inf"), ("decimal comma", "1,5"),
                   ("sixteen fraction digits", pad_frac(dec(mid), 16)), ("sixteen integer digits", pad_int(dec(mid), 16))]
        else:
            acc = [("zero", "0"), ("one half", "0.5"), ("just below one", "0.999999"), ("ninety", "90"), ("a full turn", "360"), ("a full turn and a bit", "450.5"), ("two turns", "720"), ("minus ninety", "-90"), ("minus a full turn", "-360"),
                   ("minus a quarter and a bit", "-0.25"), ("just below a full turn", "359.9999999994"), ("rounds up to a full turn, so to zero", "359.9999999996"), ("digits beyond nine places are rounded", "1.2345678906"), ("lowest", "-1000000"), ("highest", "1000000"),
                   ("above highest at the last digit, read as a double", "1000000.000000000000001"), ("below lowest at the last digit, read as a double", "-1000000.000000000000001"), ("minus zero", "-0"), ("tiny negative", "-0.000000000000001"), ("tiny positive", "0.000000000000001"), ("middle", midt), ("default", de)]
            rej = [("below lowest", "-1000000.5"), ("above highest", "1000001"), ("empty", ""), ("word", "abc"), ("exponent", "1e3"), ("plus sign", "+5"), ("no integer digits", ".5"),
                   ("no fraction digits", "5."), ("leading blank", " 5"), ("trailing blank", "5 "), ("sixteen integer digits", "0" * 16)]
    elif kind == E:
        acc = [("name %s" % n, n) for n in names]
        rej = [("empty", ""), ("upper case first letter", names[0].capitalize()), ("all upper case", names[-1].upper()), ("trailing blank", names[0] + " "), ("leading blank", " " + names[0]),
               ("first letters only", names[0][:-1]), ("a longer name", names[0] + "x"), ("other word", "unknown"), ("number", "0"), ("two names", names[0] + "," + names[-1])]
    else:
        n = int(lo)
        acc = [("one character", "a"), ("longest", "x" * n), ("with blanks", "my style 2"), ("default", de), ("one short of longest", "y" * (n - 1)), ("with symbols", "A-b_c.d")]
        rej = [("empty", ""), ("one too long", "x" * (n + 1)), ("tab", "a\tb"), ("new line", "a\nb"), ("unit separator", "a\x1fb"), ("delete char", "a\x7fb"), ("only a control", "\x01"),
               ("long with control", "x" * (n - 1) + "\x1f")]
    if kind == E:
        rej = [(l, x) for l, x in rej if not canon(s, x)[0]]
    # drop accepts that the oracle refuses (none expected) and rejects that it accepts (none expected)
    for lab, t in acc:
        assert canon(s, t)[0], (key, lab, t)
    for lab, t in rej:
        assert not canon(s, t)[0], (key, lab, t)
    return acc, rej


def default_save(row_values=None):
    return "".join("%s=%s\n" % (s[1], (row_values or {}).get(s[1], s[6])) for s in SPEC)


def other_key(i):
    return SPEC[(i + 1) % len(SPEC)]


# the undo model: lists, written separately from the C++
def simulate(s, ops):
    ok_, key = None, s[1]
    cur = s[6]
    undo, redo, out = [], [], []
    for op, arg in ops:
        if op == "set" or op == "reset":
            text = s[6] if op == "reset" else arg
            good, c = canon(s, text)
            if not good:
                out.append((False, cur))
                continue
            if c != cur:
                undo.append((cur, c))
                redo = []
                cur = c
            out.append((True, cur))
        elif op == "undo":
            if undo:
                b, a = undo.pop()
                redo.append((b, a))
                cur = b
                out.append((True, cur))
            else:
                out.append((False, cur))
        else:
            if redo:
                b, a = redo.pop()
                undo.append((b, a))
                cur = a
                out.append((True, cur))
            else:
                out.append((False, cur))
    return out


def distinct_values(s, acc):
    seen, res = [], []
    for lab, t in acc:
        c = canon(s, t)[1]
        if c not in seen:
            seen.append(c)
            res.append(t)
    return res, seen


# closed-form helpers: key -> (name, C++ runner, clause text, oracle function of three numbers); the oracle formulas are written here from the clause text
def _wrap(c, o, _):
    r = math.fmod(c + o, 1.0)
    r = r + 1.0 if r < 0 else r
    return 0.0 if r >= 1.0 else r


HELPERS = {
    "mouse_sensitivity": ("turn", "RunTurn", "the view turns by movement * sensitivity / 10 degrees, reversed in sign when the vertical look is inverted (third number: 1 inverted, 0 not)",
                          lambda px, sens, inv: -(px * sens / 10.0) if inv else px * sens / 10.0),
    "transparency_amount": ("opacity", "RunOpacity", "the opacity of a surface is one minus the transparency amount", lambda t, _a, _b: 1.0 - t),
    "texture_offset_u": ("wrap", "RunWrap", "a texture coordinate moved by the offset is wrapped back into the range from 0 up to below 1", _wrap),
    "rigid_body_linear_damping": ("damp", "RunDamp", "the speed left after some seconds is the speed times (1 - damping) to the power of the seconds",
                                  lambda v, d, s: math.exp(s * math.log(1.0 - d)) * v),
    "explode_amount": ("explode", "RunExplode", "a coordinate of a part moves away from the centre of the model to centre + (part - centre) * (1 + amount)",
                       lambda part, centre, a: part * (1.0 + a) - centre * a),
    "snap_distance_pixels": ("snap", "RunSnap", "a cursor at a distance from a snap target is pulled onto it exactly when the distance does not exceed the limit (1 snaps, 0 does not)",
                             lambda d, lim, _: 1.0 if d <= lim else 0.0),
}
HELPER_INPUTS = {
    "turn": [(100, 1, 0), (100, 1, 1), (-35, 2.5, 0), (-35, 2.5, 1), (0, 5, 1), (12, 0.1, 0), (250, 10, 0), (7, 0.3, 1), (1000, 0.1, 0), (-1, 1, 1)],
    "opacity": [(0, 0, 0), (1, 0, 0), (0.25, 0, 0), (0.75, 0, 0), (0.5, 0, 0), (0.001, 0, 0), (0.999, 0, 0), (0.6, 0, 0)],
    "wrap": [(0.0, -1e-17, 0), (0.0, -1e-300, 0), (0.5, -0.5 - 1e-17, 0), (0.25, 0.5, 0), (0.75, 0.5, 0), (0.5, -0.75, 0), (0.0, 0.0, 0), (0.3, 3.0, 0), (0.3, -3.0, 0), (0.9, 0.2, 0), (0.1, -0.2, 0), (0.5, 0.5, 0), (0.125, 100.0, 0), (0.625, -99.5, 0)],
    "damp": [(10, 0.5, 1), (10, 0.5, 2), (10, 0.5, 0), (8, 0.25, 3), (8, 0.04, 2.5), (100, 0.9, 1), (3, 0.1, 10), (2, 0.0, 5), (50, 0.2, 0.5)],
    "explode": [(5, 2, 0), (5, 2, 1), (5, 2, 0.5), (-4, 2, 1), (2, 2, 3), (0, 10, 0.25), (7, -3, 2), (1.5, 0.5, 10), (-6, -2, 0.1)],
    "snap": [(10, 10, 0), (10.000001, 10, 0), (9.999999, 10, 0), (0, 1, 0), (1, 1, 0), (1.5, 1, 0), (50, 50, 0), (50.5, 50, 0), (3, 25, 0), (26, 25, 0)],
}


# ---------------------------------------------------------------------------------------------------------------- the rows
def cstr(t):
    out = []
    for ch in t:
        o = ord(ch)
        if ch == "\\":
            out.append("\\\\")
        elif ch == '"':
            out.append('\\"')
        elif o < 0x20 or o == 0x7F:
            out.append("\\%03o" % o)
        else:
            out.append(ch)
    return '"' + "".join(out) + '"'


KIND_TEXT = {
    B: "a yes or no setting (true, false, 1 or 0) with the default %s",
    I: "a whole number from %s to %s (at most 15 digits) with the default %s",
    R: "a plain decimal number from %s to %s (at most 15 digits before and after the point, the bounds checked on the value read as a double) with the default %s",
    A: "an angle in degrees, a plain decimal number from %s to %s (the bounds checked on the value read as a double) with the default %s, stored turned into the range from 0 up to below 360 and rounded to nine places",
    E: "one of the names %s with the default %s",
    T: "a text of 1 to %s characters without control characters with the default %s",
}


def kind_text(s):
    _, key, kind, lo, hi, names, de, _ = s
    if kind == B:
        return KIND_TEXT[B] % de
    if kind == I or kind == R or kind == A:
        return KIND_TEXT[kind] % (num(lo), num(hi), de)
    if kind == E:
        return KIND_TEXT[E] % (", ".join(names), de)
    return KIND_TEXT[T] % (num(lo), de)


def emit():
    data = ["// GENERATED by tools/xo/family_harness/gen_censusfortytwo.py - do not edit; regenerate with the script.",
            "// Expected values come from the independent Python oracle in that script (regular expressions, decimal text, a list based undo model); nothing is taken from the code under test.",
            "#pragma once", "", '#include "../fam_censusfortytwo_support.h"', "", "namespace %s {" % NS, ""]
    dflt = ["// GENERATED by tools/xo/family_harness/gen_censusfortytwo.py - do not edit; regenerate with the script.",
            "// The settings text of a store in which every setting has its declared default (from the spec table of the Python oracle).",
            "#pragma once", "", "namespace %s {" % NS, "", "inline const char* DefaultSaveText() {", "  return"]
    for s_ in SPEC:
        dflt.append("    %s" % cstr("%s=%s\n" % (s_[1], s_[6])))
    dflt[-1] += ";"
    dflt += ["}", "", "}  // namespace %s" % NS]
    open(os.path.join(ROOT, "dino8-kernel/tests/extra/data/fam_censusfortytwo_defaults.h"), "w").write("\n".join(dflt) + "\n")
    tests = ["// GENERATED by tools/xo/family_harness/gen_censusfortytwo.py - do not edit; regenerate with the script.",
             "// One registered test per Register row; each runs only its own row's clauses from data/fam_censusfortytwo_data.h through fam_censusfortytwo_support.h.",
             '#include "data/fam_censusfortytwo_data.h"', '#include "fam_censusfortytwo_support.h"', '#include "test_registry.h"', ""]
    rows_out = []
    for idx, s in enumerate(SPEC):
        rid, key, kind, lo, hi, names, de, what = s
        prog = rid.split("-")[1]
        short = prog.lower() + rid.split("-")[3]
        acc, rej = probes(s)
        vals, canons = distinct_values(s, acc)
        nondef = [v for v in vals if canon(s, v)[1] != de]
        nk = other_key(idx)
        npr_acc, _ = probes(nk)
        nvals, _ = distinct_values(nk, npr_acc)
        n_in = [v for v in nvals if canon(nk, v)[1] != nk[6]][0]
        n_can = canon(nk, n_in)[1]
        preset = nondef[0]
        preset_c = canon(s, preset)[1]
        clauses = []
        body = []

        def add(cid, text, func, var):
            clauses.append({"id": cid, "text": text})
            body.append("  // clause: %s %s" % (rid, cid))
            body.append('  %s::%s("%s", "%s", %s::%s);' % (NS, func, rid, cid, NS, var))

        # c1 declaration
        v1 = "k_%s_c1" % short
        data.append("inline const std::vector<DescCase> %s = {" % v1)
        data.append('    {"declaration", "%s", %s},' % (key, cstr(describe(s))))
        data.append("};")
        add("c1", "the setting %s is declared with its kind, default and %s" % (key, "names" if kind == E else ("limit" if kind == T else ("range" if kind != B else "two values"))), "RunDescribe", v1)
        # c2 accepts
        v2 = "k_%s_c2" % short
        data.append("inline const std::vector<AcceptCase> %s = {" % v2)
        for lab, t in acc:
            data.append('    {"%s", "%s", %s, %s},' % (lab, key, cstr(t), cstr(canon(s, t)[1])))
        data.append("};")
        add("c2", "%d accepted spellings give the canonical value, change only this setting and show in the saved text" % len(acc), "RunAccept", v2)
        # c3 refuses
        v3 = "k_%s_c3" % short
        data.append("inline const std::vector<RefuseCase> %s = {" % v3)
        for lab, t in rej:
            data.append('    {"%s", "%s", %s, %s, %s, %s},' % (lab, key, cstr(t), cstr(canon(s, t)[1]), cstr(preset), cstr(preset_c)))
        data.append("};")
        add("c3", "%d refused texts give the message that names the setting and leave the held value and the saved text unchanged" % len(rej), "RunRefuse", v3)
        # c4 save and reload
        v4 = "k_%s_c4" % short
        data.append("inline const std::vector<TripCase> %s = {" % v4)
        trips = []
        for j in range(min(3, len(vals))):
            trips.append((["%s" % vals[j]], vals[j]))
        trips.append((vals[:2] if len(vals) >= 2 else vals[:1], vals[1] if len(vals) >= 2 else vals[0]))
        for k2, (ins, fin) in enumerate(trips):
            ins_c = "{" + ", ".join(cstr(x) for x in ins) + "}"
            data.append('    {"trip %d", "%s", %s, %s, "%s", %s, %s},' % (k2, key, ins_c, cstr(canon(s, fin)[1]), nk[1], cstr(n_in), cstr(n_can)))
        data.append("};")
        add("c4", "after %d change sequences (and a change of another setting) the saved text is the declared lines in order, and loading it into a fresh store gives the same values and the same saved text" % len(trips), "RunTrip", v4)
        # c5 load
        v5 = "k_%s_c5" % short
        data.append("inline const std::vector<LoadCase> %s = {" % v5)
        bad = rej[0][1]
        good_v = nondef[-1]
        goodc = canon(s, good_v)[1]
        lcs = [
            ("bad value", "%s=%s\n" % (key, bad), 0, "line 1: " + canon(s, bad)[1], ""),
            ("no equals sign", "%s\n" % key, 0, "line 1: expected key=value", ""),
            ("unknown key", "NOSUCH=1\n", 0, "line 1: unknown setting 'NOSUCH'", ""),
            ("repeated key", "%s=%s\n%s=%s\n" % (key, good_v, key, good_v), 0, "line 2: duplicate setting '%s'" % key, ""),
            ("unknown key after a good line", "%s=%s\n%s=%s\n" % (nk[1], n_in, "NOSUCH", "1"), 0, "line 2: unknown setting 'NOSUCH'", ""),
            ("empty line", "%s=%s\n\n" % (key, good_v), 0, "line 2: expected key=value", ""),
            ("bad value after a good line", "%s=%s\n%s=%s\n" % (nk[1], n_in, key, bad), 0, "line 2: " + canon(s, bad)[1], ""),
        ]
        if kind == T:
            lcs.append(("equals sign inside the value", "%s=a=b\n" % key, 1, "a=b", nk[1]))
        else:
            lcs.append(("second equals sign belongs to the value", "%s=%s=1\n" % (key, good_v), 0, "line 1: " + canon(s, good_v + "=1")[1], ""))
        lcs += [
            ("named setting only", "%s=%s\n" % (key, good_v), 1, goodc, nk[1]),
            ("no final line break", "%s=%s" % (key, good_v), 1, goodc, nk[1]),
            ("empty text resets all", "", 1, de, nk[1]),
            ("spelling is canonicalised", "%s=%s\n" % (key, vals[0]), 1, canon(s, vals[0])[1], nk[1]),
        ]
        for lab, text, mode, want, nkey in lcs:
            data.append('    {"%s", "%s", %s, %s, %d, %s, "%s", %s},' % (lab, key, cstr(text), cstr(preset_c), mode, cstr(want), nkey, cstr(n_in)))
        data.append("};")
        add("c5", "loading a text with a bad value, no equals sign, an unknown or repeated key or an empty line fails with the line number and changes nothing; a good text replaces all values (unnamed settings take their defaults)", "RunLoad", v5)
        # c6 undo and redo
        v6 = "k_%s_c6" % short
        data.append("inline const std::vector<UndoCase> %s = {" % v6)
        pool = vals + [x for x in vals]
        a1 = nondef[0]
        a2 = [v for v in vals if canon(s, v)[1] != canon(s, a1)[1]][0]
        a3 = ([v for v in vals if canon(s, v)[1] not in (canon(s, a1)[1], canon(s, a2)[1])] or [v for v in vals if canon(s, v)[1] != canon(s, a2)[1]])[0]
        badtext = rej[0][1]
        ops = [("set", a1), ("set", a2), ("set", a2), ("undo", ""), ("undo", ""), ("undo", ""), ("redo", ""), ("redo", ""), ("redo", ""), ("undo", ""), ("set", a3), ("redo", ""),
               ("reset", ""), ("undo", ""), ("set", badtext), ("undo", ""), ("undo", ""), ("undo", "")]
        sim = simulate(s, ops)
        data.append('    {"history", "%s", {%s}, {%s}},' % (key, ", ".join("{%d, %s}" % ({"set": 0, "undo": 1, "redo": 2, "reset": 3}[o], cstr(a)) for o, a in ops),
                                                          ", ".join("{%s, %s}" % ("true" if ok else "false", cstr(v)) for ok, v in sim)))
        # a second history: refused value first, redo first, set to the default is no step
        ops2 = [("set", badtext), ("undo", ""), ("redo", ""), ("set", de), ("undo", ""), ("set", a1), ("reset", ""), ("undo", ""), ("redo", ""), ("undo", ""), ("undo", "")]
        sim2 = simulate(s, ops2)
        data.append('    {"first steps", "%s", {%s}, {%s}},' % (key, ", ".join("{%d, %s}" % ({"set": 0, "undo": 1, "redo": 2, "reset": 3}[o], cstr(a)) for o, a in ops2),
                                                              ", ".join("{%s, %s}" % ("true" if ok else "false", cstr(v)) for ok, v in sim2)))
        data.append("};")
        add("c6", "each accepted change is one undo step (a value equal to the held one and a refused one are not), redo repeats it, a new change drops the redo steps, reset to the default is a step", "RunUndo", v6)
        # c7 closed form helper of the rows that have one
        extra_cases = 0
        if key in HELPERS:
            hname, runner, ctext, fn = HELPERS[key]
            v7 = "k_%s_c7" % short
            data.append("inline const std::vector<FnCase> %s = {" % v7)
            for k3, (x, y, z) in enumerate(HELPER_INPUTS[hname]):
                want = fn(x, y, z)
                data.append('    {"case %d", %r, %r, %r, %r, 1e-12},' % (k3, x, y, z, float(want)))
            data.append("};")
            extra_cases = len(HELPER_INPUTS[hname])
            add("c7", ctext, runner, v7)
        data.append("")
        tests.append("D8_EXTRA_TEST(FamCensusFortyTwo%s) {" % (prog.capitalize() + rid.split("-")[3]))
        tests += body
        tests.append("}")
        tests.append("")
        ncases = len(acc) + len(rej) + len(trips) + len(lcs) + 2 + extra_cases
        rows_out.append({"id": rid, "test": "extra::FamCensusFortyTwo" + prog.capitalize() + rid.split("-")[3], "key": key, "what": what, "kind": kind,
                         "statement": ("Dino 8 holds the setting %s (%s) in its typed settings model (kernel census42_models.h): declared as %s; it accepts exactly the declared values (in the spellings the table lists) "
                                       "and refuses every other text with a message that names the setting and what is allowed, leaving the held value unchanged; the settings text (one key=value line per setting) "
                                       "saves and loads back to the same values, a load with a bad, unknown or repeated line fails as a whole with the line number, and every accepted change is one undo step that redo repeats%s. "
                                       "What the setting does to the rest of the program, and equality with the reference application, are not claimed here."
                                       % (key, what, kind_text(s), "; " + HELPERS[key][2] if key in HELPERS else "")),
                         "rest": "what the %s setting does to the rest of the program (%s), its place in the dialogs, palettes and command line, and the reference application's own range, default and spelling" % (key, what),
                         "clauses": clauses, "cases": ncases,
                         "corpus": "tables of %d cases in tools/xo/family_harness/gen_censusfortytwo.py (independent Python oracle: regular expressions, decimal text, list based undo model), grouped into %d clauses" % (ncases, len(clauses)),
                         "tolerance": {"class": "EXACT", "threshold": "texts and messages compared byte for byte; the closed-form helpers within ABS 1e-12"},
                         "split_id": None, "notes": None})
    data.append("}  // namespace %s" % NS)
    open(os.path.join(ROOT, "dino8-kernel/tests/extra/data/fam_censusfortytwo_data.h"), "w").write("\n".join(data) + "\n")
    open(os.path.join(ROOT, "dino8-kernel/tests/extra/fam_censusfortytwo_tests.cpp"), "w").write("\n".join(tests) + "\n")
    n = 9601
    for ro in rows_out:
        ro["split_id"] = "D8-%s-SPLITB-%d" % (ro["id"].split("-")[1], n)
        n += 1
        ro["notes"] = ("P2 census42 2026-12-30: census row rewritten into a measurable clause set and pinned by a table-driven family test (tests/extra/fam_censusfortytwo_tests.cpp, data from "
                       "tools/xo/family_harness/gen_censusfortytwo.py) of the typed settings model in kernel census42_models.h; statement narrowed to what the table pins; the part not pinned lives in %s; "
                       "comparison with the reference application's own results is not claimed." % ro["split_id"])
    json.dump(rows_out, open(os.path.join(ROOT, "tools/xo/family_harness/censusfortytwo_rows.json"), "w"), indent=1)
    print("rows %d cases %d" % (len(rows_out), sum(r["cases"] for r in rows_out)))


if __name__ == "__main__":
    emit()
