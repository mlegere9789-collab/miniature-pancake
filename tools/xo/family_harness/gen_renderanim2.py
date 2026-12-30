#!/usr/bin/env python3
"""Generator of the render and animation settings family (renderanim2): case tables with an independent Python oracle, the generated
test file and the row records applied to the Register.  Standard library only.  Run from the repository root:
    python3 tools/xo/family_harness/gen_renderanim2.py
Writes dino8-kernel/tests/extra/data/fam_renderanim2_data.h, dino8-kernel/tests/extra/fam_renderanim2_tests.cpp and
tools/xo/family_harness/renderanim2_rows.json.  The oracle below shares no code with the C++ (it uses exact rational arithmetic for rounding)."""
import json
import math
import os
from fractions import Fraction

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
TOL = 1e-12


def half_away(x):
    f = Fraction(x)
    n = math.floor(abs(f) + Fraction(1, 2))
    return -n if f < 0 else n


def half_up(x):
    return math.floor(Fraction(x) + Fraction(1, 2))


# ---- oracle: one function per operation, numbers in, numbers out (flattened like the C++ side) ----------------------------------
def o_offset(p):
    r = p[0] + p[1]
    if abs(r) > 1000000000:
        raise ValueError
    return [r]


def o_jump_time(p):
    cur, sec, fps, base = p
    if fps <= 0 or not base > 0:
        raise ValueError
    if not math.isfinite(sec):
        raise ValueError  # the converted frame count is not a number
    return [cur + half_away(sec * fps / base)]


def o_endpoint(p):
    s, e, on, ps, pe, to_end = p
    lo, hi = (ps, pe) if on else (s, e)
    if lo > hi:
        raise ValueError
    return [hi if to_end else lo]


def o_step(p):
    cur, s, e, step, loop = p
    if step == 0 or s > e:
        raise ValueError
    n = cur + step
    if step > 0 and n > e:
        return [s, 1] if loop else [e, 0]
    if step < 0 and n < s:
        return [e, 1] if loop else [s, 0]
    return [n, 1]


def o_change(p):
    f, sub = p
    if not math.isfinite(f):
        raise ValueError
    if sub:
        fl = math.floor(f)
        if abs(fl) >= 1000000000:
            raise ValueError
        return [fl, f - fl]
    w = half_up(f)
    if abs(w) >= 1000000000:
        raise ValueError
    return [w, 0]


def o_set_end(p):
    s, e, c = p
    return [min(s, c), c, c]


def o_set_start(p):
    s, e, c = p
    return [c, max(e, c), c]


def o_set_preview(p):
    return [min(p), max(p), 1]


def o_clear_preview(p):
    if p[0] > p[1]:
        raise ValueError
    return [p[0], p[1], 0]


def o_next_frame(inp, prm):
    cur, fwd = prm
    cands = [f for f in inp if (f > cur if fwd else f < cur)]
    if not cands:
        return [cur]
    return [min(cands) if fwd else max(cands)]


def o_mean(inp):
    if not inp:
        raise ValueError
    return [half_away(Fraction(sum(Fraction(x) for x in inp)) / len(inp))]


def mk(flat, n):
    return [flat[i:i + n] for i in range(0, len(flat), n)]


def fl(rows):
    return [x for r in rows for x in r]


def o_sel_markers(inp, prm):
    cur, after, ext = prm
    out = []
    for f, s in mk(inp, 2):
        inside = f > cur if after else f < cur
        out.append([f, 1 if ((s or inside) if ext else inside) else 0])
    return fl(out)


def o_move_markers(inp, prm):
    out = []
    for f, s in mk(inp, 2):
        g = f + prm[0] if s else f
        if abs(g) > 1000000000:
            raise ValueError
        out.append([g, s])
    return fl(out)


def o_dup_markers(inp):
    rows = mk(inp, 2)
    return fl([[f, 0] for f, s in rows] + [[f, 1] for f, s in rows if s])


def o_set_key_field(inp, idx, lo, hi, prm):
    v = prm[0]
    if v < lo or v > hi:
        raise ValueError
    rows = mk(inp, 6)
    for r in rows:
        if r[5]:
            r[idx] = v
    return fl(rows)


def o_mirror(inp, prm):
    mode, pv = prm
    if mode not in (0, 1) or not math.isfinite(pv):
        raise ValueError
    rows = mk(inp, 6)
    for r in rows:
        if r[5]:
            r[0 if mode == 0 else 1] = 2 * pv - r[0 if mode == 0 else 1]
    return fl(sorted(rows, key=lambda r: r[0]))


def o_delete_keys(inp):
    return fl([r for r in mk(inp, 6) if not r[5]])


def o_dup_keys(inp):
    out = []
    for r in mk(inp, 6):
        if r[5]:
            out.append(r[:5] + [0])
            out.append(r[:5] + [1])
        else:
            out.append(r)
    return fl(out)


def o_prev_keys(inp):
    fr = [r[0] for r in mk(inp, 6) if r[5]]
    if not fr:
        raise ValueError
    return [math.floor(min(fr)), math.ceil(max(fr)), 1]


def strip_end(s):
    return s[0] + (s[3] - s[2]) * s[4] * s[5]


def chk_strip(s):
    if not (s[4] > 0 and s[5] > 0 and s[3] > s[2] and all(math.isfinite(x) for x in (s[0], s[2], s[3], s[4], s[5]))):
        raise ValueError


def o_sync(inp, prm):
    s = list(inp)
    s[2], s[3] = prm
    chk_strip(s)
    s[1] = strip_end(s)
    return s


def o_apply_scale(inp):
    s = list(inp)
    chk_strip(s)
    s[3] = s[2] + (s[3] - s[2]) * s[4]
    s[4] = 1
    s[1] = strip_end(s)
    return s


def o_clear_scale(inp):
    s = list(inp)
    chk_strip(s)
    s[4] = 1
    s[1] = strip_end(s)
    return s


def o_snap(inp):
    out = []
    for s in mk(inp, 7):
        if s[6]:
            d = half_up(s[0]) - s[0]
            s[0] += d
            s[1] += d
        out.append(s)
    return fl(out)


def o_split(inp, prm):
    s = list(inp)
    chk_strip(s)
    f = prm[0]
    if s[5] != 1 or not (s[0] < f < s[1]):
        raise ValueError
    cut = s[2] + (f - s[0]) / s[4]
    a = list(s)
    b = list(s)
    a[1] = f
    a[3] = cut
    a[6] = 1
    b[0] = f
    b[2] = cut
    b[6] = 1
    return a + b


def o_swap(inp, aux):
    a, b = list(inp), list(aux)
    if not (a[1] <= b[0] and a[0] < a[1] and b[0] < b[1]):
        raise ValueError
    gap = b[0] - a[1]
    la, lb = a[1] - a[0], b[1] - b[0]
    nb0 = a[0]
    nb1 = a[0] + lb
    na0 = nb1 + gap
    na1 = na0 + la
    b[0], b[1] = nb0, nb1
    a[0], a[1] = na0, na1
    return b + a


def o_prev_strips(inp):
    ss = [s for s in mk(inp, 7) if s[6]]
    if not ss:
        raise ValueError
    return [math.floor(min(s[0] for s in ss)), math.ceil(max(s[1] for s in ss)), 1]


def o_swapdim(inp):
    x, y, ax, ay = inp
    if x <= 0 or y <= 0 or ax <= 0 or ay <= 0:
        raise ValueError
    return [y, x, ay, ax]


# kind -> (oracle(inp, aux, prm), name)
KINDS = {
    0: lambda i, a, p: o_offset(p), 1: lambda i, a, p: o_jump_time(p), 2: lambda i, a, p: o_endpoint(p), 3: lambda i, a, p: o_step(p),
    4: lambda i, a, p: o_change(p), 5: lambda i, a, p: o_set_end(p), 6: lambda i, a, p: o_set_start(p), 7: lambda i, a, p: o_set_preview(p),
    8: lambda i, a, p: o_clear_preview(p), 9: lambda i, a, p: o_next_frame(i, p), 10: lambda i, a, p: o_next_frame(i, p),
    11: lambda i, a, p: o_mean(i), 12: lambda i, a, p: o_sel_markers(i, p), 13: lambda i, a, p: o_move_markers(i, p),
    14: lambda i, a, p: o_dup_markers(i), 15: lambda i, a, p: o_set_key_field(i, 2, 0, 12, p), 16: lambda i, a, p: o_set_key_field(i, 3, 0, 3, p),
    17: lambda i, a, p: o_set_key_field(i, 4, 0, 5, p), 18: lambda i, a, p: o_mirror(i, p), 19: lambda i, a, p: o_delete_keys(i),
    20: lambda i, a, p: o_dup_keys(i), 21: lambda i, a, p: o_prev_keys(i), 22: lambda i, a, p: o_sync(i, p), 23: lambda i, a, p: o_apply_scale(i),
    24: lambda i, a, p: o_clear_scale(i), 25: lambda i, a, p: o_snap(i), 26: lambda i, a, p: o_split(i, p), 27: lambda i, a, p: o_swap(i, a),
    28: lambda i, a, p: o_prev_strips(i), 29: lambda i, a, p: o_swapdim(i),
}


class Row:
    def __init__(self, rid, name, kind, op, stmt, rest, cons):
        self.id, self.name, self.kind, self.op, self.stmt, self.rest, self.cons = rid, name, kind, op, stmt, rest, cons
        self.cases = []

    def case(self, group, label, inp=(), aux=(), prm=(), refuse=False):
        self.cases.append((group, label, list(inp), list(aux), list(prm), refuse))


ROWS = []


def row(*a):
    r = Row(*a)
    ROWS.append(r)
    return r


def key(f, v, ip=1, ea=0, ty=0, s=0):
    return [f, v, ip, ea, ty, s]


INF = float("inf")


def strip(st, en, a0, a1, sc, rp, sel):
    return [st, en, a0, a1, sc, rp, sel]


# ---- the rows ----------------------------------------------------------------------------------------------------------------
r = row("D8-BLENDER-SCREEN-0005", "AnimationStep", 3, "AnimationStep",
        "Advancing playback by one step in the kernel's own timeline model: the current frame moves by the non-zero step; a step that would pass the scene end (or start) wraps to the first (or last) frame with playback still running when looping and otherwise stops on that end frame with playback stopped; a zero step or an empty range is refused",
        "the playback timer, frame dropping and sync modes, audio scrubbing, the wrap rule at the reference application's exact boundary and its undo behaviour",
        "AnimationStep")
r.case(1, "forward by one", prm=[10, 1, 100, 1, 0]); r.case(1, "forward by three", prm=[10, 1, 100, 3, 1])
r.case(1, "backward by two", prm=[10, 1, 100, -2, 0]); r.case(1, "forward onto the last frame", prm=[98, 1, 100, 2, 0])
r.case(1, "forward past the end stops", prm=[99, 1, 100, 5, 0]); r.case(1, "forward past the end loops", prm=[99, 1, 100, 5, 1])
r.case(1, "backward past the start stops", prm=[2, 1, 100, -5, 0]); r.case(1, "backward past the start loops", prm=[2, 1, 100, -5, 1])
r.case(2, "backward onto the first frame", prm=[3, 1, 100, -2, 1]); r.case(2, "one frame range, forward, loop", prm=[7, 7, 7, 1, 1])
r.case(2, "one frame range, backward, stop", prm=[7, 7, 7, -1, 0]); r.case(2, "negative frames", prm=[-5, -10, -3, 1, 0])
r.case(2, "forward past the end by exactly one", prm=[100, 1, 100, 1, 0])
r.case(4, "zero step", prm=[10, 1, 100, 0, 0], refuse=True); r.case(4, "start after end", prm=[10, 100, 1, 1, 0], refuse=True)

r = row("D8-BLENDER-SCREEN-0006", "JumpToEndpoint", 2, "JumpToEndpoint",
        "Jumping to an end of the timeline in the kernel's own model: the target is the first or last frame of the preview range when it is on and otherwise of the scene range; an empty effective range is refused",
        "the choice of the nearest end, the view update, subframe handling and the reference application's undo behaviour", "JumpToEndpoint")
r.case(1, "scene start", prm=[1, 250, 0, 5, 9, 0]); r.case(1, "scene end", prm=[1, 250, 0, 5, 9, 1])
r.case(1, "preview start", prm=[1, 250, 1, 5, 9, 0]); r.case(1, "preview end", prm=[1, 250, 1, 5, 9, 1])
r.case(1, "negative scene start", prm=[-40, 20, 0, 0, 0, 0]); r.case(1, "preview ignored when off, bad preview values", prm=[1, 10, 0, 9, 3, 1])
r.case(2, "one frame scene", prm=[4, 4, 0, 0, 0, 1]); r.case(2, "one frame preview", prm=[1, 250, 1, 7, 7, 0])
r.case(4, "scene range empty", prm=[10, 9, 0, 0, 0, 0], refuse=True); r.case(4, "preview range empty", prm=[1, 250, 1, 9, 5, 1], refuse=True)

r = row("D8-BLENDER-SCREEN-0007", "FrameOffset", 0, "FrameOffset",
        "Moving the current frame by a whole number of frames in the kernel's own model: the result is the current frame plus the offset, negative offsets allowed, and results beyond one billion frames either way are refused",
        "clamping to the scene range, wrapping, the animation-updating side effects and the reference application's undo behaviour", "FrameOffset")
r.case(1, "forward", prm=[10, 1]); r.case(1, "backward", prm=[10, -1]); r.case(1, "large forward", prm=[10, 5000]); r.case(1, "through zero", prm=[3, -10])
r.case(1, "no offset", prm=[42, 0])
r.case(2, "exactly one billion", prm=[999999999, 1]); r.case(2, "exactly minus one billion", prm=[-999999999, -1]); r.case(2, "offset undoes itself", prm=[7, 0])
r.case(4, "past one billion", prm=[1000000000, 1], refuse=True); r.case(4, "past minus one billion", prm=[-1000000000, -1], refuse=True)

r = row("D8-BLENDER-SCREEN-0010", "JumpTimeByDelta", 1, "JumpTimeByDelta",
        "Jumping by a time delta in the kernel's own model: the delta in seconds is converted with frames per second = fps / base and rounded half away from zero, and added to the current frame; a non-positive fps or base is refused",
        "the key bindings and step sizes of the reference application, subframes and its undo behaviour", "JumpTimeByDelta")
r.case(1, "one second at 24", prm=[10, 1, 24, 1]); r.case(1, "minus two seconds at 25", prm=[100, -2, 25, 1]); r.case(1, "ntsc style base", prm=[0, 10, 30, 1.001])
r.case(1, "half second at 24", prm=[5, 0.5, 24, 1]); r.case(1, "tenth of a second at 24 rounds down", prm=[5, 0.1, 24, 1])
r.case(1, "fraction rounds up", prm=[5, 0.7, 24, 1])
r.case(2, "tie rounds away from zero upwards", prm=[0, 1, 25, 2]); r.case(2, "tie rounds away from zero downwards", prm=[0, -1, 25, 2])
r.case(2, "tie from half second", prm=[0, 0.5, 25, 1]); r.case(2, "zero seconds", prm=[9, 0, 24, 1])
r.case(2, "just under a tie", prm=[0, 0.49, 25, 1])
r.case(1, "one frame per second", prm=[3, 4, 1, 1]); r.case(2, "base huge gives no jump", prm=[3, 4, 24, float("inf")])
r.case(4, "fps zero", prm=[0, 1, 0, 1], refuse=True); r.case(4, "fps negative", prm=[0, 1, -24, 1], refuse=True)
r.case(4, "base zero", prm=[0, 1, 24, 0], refuse=True); r.case(4, "base negative", prm=[0, 1, 24, -1], refuse=True)
r.case(4, "seconds not finite", prm=[0, float("inf"), 24, 1], refuse=True)

r = row("D8-BLENDER-ANIM-0001", "ChangeFrame", 4, "ChangeFrame",
        "Setting the current frame from a number in the kernel's own model: with subframes on the whole part is the floor and the rest the subframe; with subframes off the number is rounded half up to a whole frame and the subframe is zero; a number that is not finite, or whose resulting whole frame is a billion or more in size, is refused",
        "scrubbing from the pointer, snapping to keys or markers, the animation update that follows and the reference application's undo behaviour", "ChangeFrame")
r.case(1, "whole frame, subframes on", prm=[12, 1]); r.case(1, "fraction, subframes on", prm=[12.25, 1]); r.case(1, "negative fraction, subframes on", prm=[-3.75, 1])
r.case(1, "fraction rounds down, subframes off", prm=[12.25, 0]); r.case(1, "fraction rounds up, subframes off", prm=[12.75, 0])
r.case(2, "half rounds up, subframes off", prm=[12.5, 0]); r.case(2, "negative half rounds up, subframes off", prm=[-12.5, 0])
r.case(2, "just under half", prm=[12.49, 0]); r.case(2, "minus zero point one, subframes off", prm=[-0.1, 0])
r.case(2, "just under a billion", prm=[999999999.0, 1])
r.case(2, "just under half, rounding offset check", prm=[12.4999, 0]); r.case(2, "fraction just under a billion, subframes on", prm=[999999999.5, 1])
r.case(2, "negative just under a billion, subframes off", prm=[-999999999.5, 0])
r.case(4, "negative fraction past a billion, subframes on", prm=[-999999999.5, 1], refuse=True)
r.case(4, "fraction rounds up to a billion, subframes off", prm=[999999999.5, 0], refuse=True)
r.case(4, "nan", prm=[float("nan"), 1], refuse=True); r.case(4, "a billion", prm=[1e9, 0], refuse=True); r.case(4, "infinity", prm=[float("inf"), 0], refuse=True)

r = row("D8-BLENDER-ANIM-0028", "SetEndFrame", 5, "SetEndFrame",
        "Setting the scene end to the current frame in the kernel's own model: the end becomes the current frame and the start is pulled down to it when it would otherwise lie after the new end; nothing else changes",
        "the preview-range variant, the notification of dependent editors and the reference application's undo behaviour", "SetEndFrame")
r.case(1, "end moved earlier", prm=[1, 250, 100]); r.case(1, "end moved later", prm=[1, 250, 300]); r.case(1, "end unchanged", prm=[1, 250, 250])
r.case(1, "negative frames", prm=[-20, -5, -10])
r.case(2, "current before start pulls the start", prm=[10, 50, 4]); r.case(2, "current on the start", prm=[10, 50, 10]); r.case(2, "current one after the start", prm=[10, 50, 11])
r.case(2, "current one before the start", prm=[10, 50, 9])

r = row("D8-BLENDER-ANIM-0064", "SetStartFrame", 6, "SetStartFrame",
        "Setting the scene start to the current frame in the kernel's own model: the start becomes the current frame and the end is pushed up to it when it would otherwise lie before the new start; nothing else changes",
        "the preview-range variant, the notification of dependent editors and the reference application's undo behaviour", "SetStartFrame")
r.case(1, "start moved later", prm=[1, 250, 100]); r.case(1, "start moved earlier", prm=[50, 250, 20]); r.case(1, "start unchanged", prm=[1, 250, 1])
r.case(1, "negative frames", prm=[-20, -5, -10])
r.case(2, "current after end pushes the end", prm=[10, 50, 80]); r.case(2, "current on the end", prm=[10, 50, 50]); r.case(2, "current one before the end", prm=[10, 50, 49])
r.case(2, "current one after the end", prm=[10, 50, 51])

r = row("D8-BLENDER-ANIM-0052", "SetPreviewRange", 7, "SetPreviewRange",
        "Setting the preview range from two frames in the kernel's own model: the smaller becomes its start, the larger its end, and the preview range is switched on",
        "choosing the two frames by dragging in the editor, subframes and the reference application's undo behaviour", "SetPreviewRange")
r.case(1, "ordered", prm=[5, 20]); r.case(1, "reversed", prm=[20, 5]); r.case(1, "negative", prm=[-8, -2]); r.case(1, "straddling zero reversed", prm=[4, -4])
r.case(2, "equal frames", prm=[7, 7]); r.case(2, "adjacent frames", prm=[8, 7]); r.case(2, "zero and one", prm=[1, 0])

r = row("D8-BLENDER-ANIM-0051", "ClearPreviewRange", 8, "ClearPreviewRange",
        "Clearing the preview range in the kernel's own model: the preview range is switched off and its bounds are reset to the scene range; an empty scene range is refused",
        "the reference application's handling of the stored preview values, the playback range it falls back to and its undo behaviour", "ClearPreviewRange")
r.case(1, "default scene range", prm=[1, 250]); r.case(1, "negative scene range", prm=[-30, -10]); r.case(1, "range around zero", prm=[-5, 5])
r.case(2, "one frame scene", prm=[9, 9]); r.case(2, "two frame scene", prm=[9, 10])
r.case(4, "start after end", prm=[10, 9], refuse=True); r.case(4, "start far after end", prm=[250, 1], refuse=True)

r = row("D8-BLENDER-SCREEN-0008", "JumpToKeyframe", 9, "JumpToKeyframe",
        "Jumping to a neighbouring key in the kernel's own model: forward gives the smallest key frame strictly after the current frame, backward the largest strictly before it, and the current frame is kept when there is none; duplicates and unordered input do not matter",
        "which channels count as visible or selected, subframe keys, the cursor feedback and the reference application's undo behaviour", "JumpToKeyframe")
r.case(1, "forward", inp=[1, 10, 20, 30], prm=[12, 1]); r.case(1, "backward", inp=[1, 10, 20, 30], prm=[12, 0]); r.case(1, "unordered input forward", inp=[30, 1, 20, 10], prm=[12, 1])
r.case(1, "unordered input backward", inp=[30, 1, 20, 10], prm=[25, 0]); r.case(1, "fractional frames", inp=[2.5, 3.5, 4.25], prm=[3.5, 1])
r.case(2, "on a key forward", inp=[1, 10, 20], prm=[10, 1]); r.case(2, "on a key backward", inp=[1, 10, 20], prm=[10, 0]); r.case(2, "none after", inp=[1, 10, 20], prm=[20, 1])
r.case(2, "none before", inp=[1, 10, 20], prm=[1, 0]); r.case(2, "empty list", inp=[], prm=[5, 1]); r.case(2, "duplicates", inp=[10, 10, 15, 15], prm=[5, 1])
r.case(2, "only one key, current before it", inp=[8], prm=[7.5, 1]); r.case(2, "negative frames backward", inp=[-30, -20, -5], prm=[-6, 0])

r = row("D8-BLENDER-SCREEN-0009", "JumpToMarker", 10, "JumpToMarker",
        "Jumping to a neighbouring timeline marker in the kernel's own model: forward gives the smallest marker frame strictly after the current frame, backward the largest strictly before it, and the current frame is kept when there is none",
        "marker names and camera binding, the status message and the reference application's undo behaviour", "JumpToMarker")
r.case(1, "forward", inp=[5, 40, 90], prm=[10, 1]); r.case(1, "backward", inp=[5, 40, 90], prm=[10, 0]); r.case(1, "unordered forward", inp=[90, 5, 40], prm=[40, 1])
r.case(1, "unordered backward", inp=[90, 5, 40], prm=[40, 0])
r.case(2, "none after", inp=[5, 40], prm=[40, 1]); r.case(2, "none before", inp=[5, 40], prm=[5, 0]); r.case(2, "no markers", inp=[], prm=[3, 0])
r.case(2, "two markers on one frame", inp=[8, 8, 12], prm=[1, 1]); r.case(2, "negative frames", inp=[-8, -3], prm=[-2, 0])

r = row("D8-BLENDER-ACTION-0010", "JumpToSelectedMean", 11, "JumpToSelectedMean",
        "Jumping to the selected keys in the kernel's own model: the current frame becomes the mean of the selected key frames rounded half away from zero; an empty selection is refused",
        "the choice of which keys are selected across channels, the cursor feedback and the reference application's undo behaviour", "JumpToSelectedMean")
r.case(1, "two keys", inp=[10, 20]); r.case(1, "three keys", inp=[1, 2, 6]); r.case(1, "rounds down", inp=[1, 1, 2]); r.case(1, "rounds up", inp=[1, 2, 2])
r.case(1, "fractional frames", inp=[1.25, 2.5, 4.0])
r.case(2, "single key", inp=[17]); r.case(2, "tie rounds up", inp=[1, 2]); r.case(2, "negative tie rounds away from zero", inp=[-1, -2])
r.case(2, "mean of mixed signs", inp=[-10, 4]); r.case(2, "just below a tie", inp=[1, 1, 1, 2])
r.case(4, "no selected key", inp=[], refuse=True)

r = row("D8-BLENDER-MARKER-0011", "SelectMarkersAround", 12, "SelectMarkersAround",
        "Selecting markers around the current frame in the kernel's own model: markers strictly before (or strictly after) the current frame become selected; without extension all other markers are deselected, with extension existing selection is kept; marker frames never change",
        "marker names, the toggling behaviour of the reference application and its undo behaviour", "SelectMarkersAround")
M = [5, 0, 10, 1, 15, 0, 20, 0]
r.case(1, "before, replace", inp=M, prm=[12, 0, 0]); r.case(1, "after, replace", inp=M, prm=[12, 1, 0]); r.case(1, "before, extend", inp=M, prm=[12, 0, 1])
r.case(1, "after, extend", inp=M, prm=[12, 1, 1])
r.case(2, "marker on the current frame is excluded, before", inp=M, prm=[10, 0, 0]); r.case(2, "marker on the current frame is excluded, after", inp=M, prm=[10, 1, 0])
r.case(2, "nothing before", inp=M, prm=[5, 0, 0]); r.case(2, "nothing after extends keeps selection", inp=M, prm=[20, 1, 1]); r.case(2, "no markers", inp=[], prm=[0, 1, 0])
r.case(2, "nothing after replace clears selection", inp=M, prm=[20, 1, 0])

r = row("D8-BLENDER-MARKER-0006", "MoveSelectedMarkers", 13, "MoveSelectedMarkers",
        "Moving markers in the kernel's own model: the frame of every selected marker changes by the offset, unselected markers and the selection flags stay; a result beyond one billion frames either way is refused",
        "interactive dragging, snapping, marker names and the reference application's undo behaviour", "MoveSelectedMarkers")
r.case(1, "forward", inp=M, prm=[3]); r.case(1, "backward", inp=M, prm=[-7]); r.case(1, "no offset", inp=M, prm=[0]); r.case(1, "through zero", inp=[2, 1, 3, 1, 9, 0], prm=[-4])
r.case(2, "nothing selected", inp=[5, 0, 6, 0], prm=[10]); r.case(2, "no markers", inp=[], prm=[10]); r.case(2, "markers may cross unselected ones", inp=[5, 1, 6, 0], prm=[3])
r.case(2, "to exactly one billion", inp=[999999990, 1], prm=[10])
r.case(4, "past one billion", inp=[999999990, 1], prm=[11], refuse=True); r.case(4, "past minus one billion", inp=[-999999990, 1], prm=[-11], refuse=True)

r = row("D8-BLENDER-MARKER-0004", "DuplicateSelectedMarkers", 14, "DuplicateSelectedMarkers",
        "Duplicating markers in the kernel's own model: every marker is kept, selection is cleared on the originals, and one new selected marker per selected original is appended at the same frame in the original order",
        "the interactive move that follows the duplication, marker names and the reference application's undo behaviour", "DuplicateSelectedMarkers")
r.case(1, "one selected", inp=M); r.case(1, "two selected", inp=[1, 1, 2, 0, 3, 1]); r.case(1, "all selected", inp=[4, 1, 8, 1]); r.case(1, "two on one frame", inp=[6, 1, 6, 1, 7, 0])
r.case(2, "nothing selected", inp=[4, 0, 8, 0]); r.case(2, "no markers", inp=[]); r.case(2, "single selected", inp=[0, 1])

K = [key(1, 0, 0, 0, 0, 0), key(10, 2, 1, 1, 1, 1), key(20, 5, 2, 2, 2, 1), key(30, 3, 3, 3, 3, 0)]
KS = [key(1, 0, 1, 0, 0, 1), key(10, 2, 1, 1, 1, 0), key(20, 5, 2, 2, 2, 1), key(30, 3, 12, 3, 5, 0)]
r = row("D8-BLENDER-ACTION-0012", "SetSelectedInterpolation", 15, "SetSelectedInterpolation",
        "Setting the interpolation of keys in the kernel's own model: the mode (0 constant, 1 linear, 2 Bezier, 3 to 12 the easing curves) is stored on every selected key and nothing else changes; a mode outside 0 to 12 is refused",
        "the evaluation of the curve between keys, handle recalculation, the set of visible channels and the reference application's undo behaviour", "SetSelectedInterpolation")
r.case(1, "to constant", inp=fl(K), prm=[0]); r.case(1, "to bezier", inp=fl(K), prm=[2]); r.case(1, "to easing 7", inp=fl(KS), prm=[7])
r.case(1, "to linear", inp=fl(KS), prm=[1])
r.case(2, "lowest mode", inp=fl(K), prm=[0]); r.case(2, "highest mode", inp=fl(K), prm=[12]); r.case(2, "no selected key", inp=fl([key(1, 1, 1, 1, 1, 0)]), prm=[5])
r.case(2, "no keys", inp=[], prm=[3])
r.case(4, "mode below range", inp=fl(K), prm=[-1], refuse=True); r.case(4, "mode above range", inp=fl(K), prm=[13], refuse=True)

r = row("D8-BLENDER-ACTION-0008", "SetSelectedEasing", 16, "SetSelectedEasing",
        "Setting the easing side of keys in the kernel's own model: the mode (0 automatic, 1 in, 2 out, 3 in and out) is stored on every selected key and nothing else changes; a mode outside 0 to 3 is refused",
        "how each easing mode shapes the curve, handle recalculation and the reference application's undo behaviour", "SetSelectedEasing")
r.case(1, "to in", inp=fl(K), prm=[1]); r.case(1, "to out", inp=fl(KS), prm=[2]); r.case(1, "to in and out", inp=fl(K), prm=[3]); r.case(1, "to automatic", inp=fl(KS), prm=[0])
r.case(2, "no selected key", inp=fl([key(1, 1, 1, 1, 1, 0)]), prm=[2]); r.case(2, "no keys", inp=[], prm=[1]); r.case(2, "all selected", inp=fl([key(1, 1, 1, 2, 1, 1), key(2, 1, 1, 2, 1, 1)]), prm=[3])
r.case(4, "mode below range", inp=fl(K), prm=[-1], refuse=True); r.case(4, "mode above range", inp=fl(K), prm=[4], refuse=True)

r = row("D8-BLENDER-ACTION-0014", "SetSelectedType", 17, "SetSelectedType",
        "Setting the key type in the kernel's own model: the type (0 to 5) is stored on every selected key and nothing else changes; a type outside 0 to 5 is refused",
        "the display of the types in the editor, the meaning the reference application gives each type and its undo behaviour", "SetSelectedType")
r.case(1, "to type 1", inp=fl(K), prm=[1]); r.case(1, "to type 3", inp=fl(KS), prm=[3]); r.case(1, "to type 0", inp=fl(KS), prm=[0]); r.case(1, "to type 4", inp=fl(K), prm=[4])
r.case(2, "highest type", inp=fl(K), prm=[5]); r.case(2, "no selected key", inp=fl([key(1, 1, 1, 1, 1, 0)]), prm=[2]); r.case(2, "no keys", inp=[], prm=[2])
r.case(4, "type below range", inp=fl(K), prm=[-1], refuse=True); r.case(4, "type above range", inp=fl(K), prm=[6], refuse=True)

r = row("D8-BLENDER-ACTION-0016", "MirrorSelectedKeys", 18, "MirrorSelectedKeys",
        "Mirroring keys in the kernel's own model: mode 0 reflects the frames, mode 1 the values, of the selected keys about the pivot (new = 2 * pivot - old), the other fields are kept, and the list is ordered by frame with ties in their earlier order; any other mode is refused",
        "handle mirroring, the choice of pivot from the cursor or the selection and the reference application's undo behaviour", "MirrorSelectedKeys")
MK = [key(2, 1, 1, 0, 0, 1), key(5, 4, 2, 1, 1, 0), key(9, -2, 1, 2, 2, 1), key(14, 6, 0, 3, 3, 1)]
r.case(1, "frames about 10", inp=fl(MK), prm=[0, 10]); r.case(1, "frames about 0", inp=fl(MK), prm=[0, 0]); r.case(1, "values about 0", inp=fl(MK), prm=[1, 0])
r.case(1, "values about 2.5", inp=fl(MK), prm=[1, 2.5]); r.case(1, "frames about a fraction", inp=fl(MK), prm=[0, 7.25])
r.case(2, "frame mirror reorders only selected", inp=fl([key(1, 0, 1, 0, 0, 0), key(4, 1, 1, 0, 0, 1), key(6, 2, 1, 0, 0, 0)]), prm=[0, 5])
r.case(2, "ties keep the earlier order", inp=fl([key(3, 1, 1, 0, 0, 0), key(7, 2, 1, 0, 0, 1)]), prm=[0, 5]); r.case(2, "no selected key", inp=fl([key(3, 1, 1, 0, 0, 0)]), prm=[0, 5])
r.case(2, "no keys", inp=[], prm=[1, 0])
UK = [key(8, 1, 1, 0, 0, 0), key(3, 2, 2, 0, 0, 1), key(5, 3, 1, 0, 0, 0), key(3, 4, 3, 0, 0, 1), key(1, 5, 1, 0, 0, 0)]
r.case(2, "values mode orders unsorted input by frame, ties earlier first", inp=fl(UK), prm=[1, 10])
r.case(2, "values mode, unsorted, nothing selected", inp=fl([key(6, 1, 1, 0, 0, 0), key(2, 2, 1, 0, 0, 0)]), prm=[1, 0])
r.case(4, "mode 2", inp=fl(MK), prm=[2, 0], refuse=True); r.case(4, "mode minus one", inp=fl(MK), prm=[-1, 0], refuse=True)
r.case(4, "pivot not finite", inp=fl(MK), prm=[0, float("inf")], refuse=True)

r = row("D8-BLENDER-ACTION-0005", "DeleteSelectedKeys", 19, "DeleteSelectedKeys",
        "Deleting keys in the kernel's own model: every selected key is removed and the unselected keys remain in their order with all fields unchanged",
        "removing the curves and animation data that become empty, protected channels and the reference application's undo behaviour", "DeleteSelectedKeys")
r.case(1, "some selected", inp=fl(K)); r.case(1, "mixed", inp=fl(KS)); r.case(1, "first only", inp=fl([key(1, 1, 1, 0, 0, 1), key(2, 2, 2, 1, 1, 0)]))
r.case(1, "last only", inp=fl([key(1, 1, 1, 0, 0, 0), key(2, 2, 2, 1, 1, 1)]))
r.case(2, "none selected", inp=fl([key(1, 1, 1, 0, 0, 0)])); r.case(2, "all selected", inp=fl([key(1, 1, 1, 0, 0, 1), key(2, 3, 1, 0, 0, 1)])); r.case(2, "no keys", inp=[])

r = row("D8-BLENDER-ACTION-0006", "DuplicateSelectedKeys", 20, "DuplicateSelectedKeys",
        "Duplicating keys in the kernel's own model: each selected key is deselected and immediately followed by a selected copy with the same frame, value and modes; unselected keys are kept in place",
        "the interactive move that follows, replacement of keys on the same frame and the reference application's undo behaviour", "DuplicateSelectedKeys")
r.case(1, "some selected", inp=fl(K)); r.case(1, "mixed modes", inp=fl(KS)); r.case(1, "all selected", inp=fl([key(1, 1, 1, 0, 0, 1), key(4, 2, 2, 3, 4, 1)]))
r.case(2, "none selected", inp=fl([key(1, 1, 1, 0, 0, 0)])); r.case(2, "no keys", inp=[]); r.case(2, "single selected", inp=fl([key(6, -1.5, 12, 3, 5, 1)]))

r = row("D8-BLENDER-ACTION-0019", "PreviewRangeFromKeys", 21, "PreviewRangeFromKeys",
        "Setting the preview range from the selected keys in the kernel's own model: the start is the lowest selected frame rounded down, the end the highest rounded up, and the preview range is switched on; no selected key is refused",
        "the choice of channels, the scene range fallback of the reference application and its undo behaviour", "PreviewRangeFromKeys")
r.case(1, "whole frames", inp=fl([key(4, 0, 1, 0, 0, 1), key(9, 0, 1, 0, 0, 1)])); r.case(1, "ignores unselected", inp=fl([key(1, 0, 1, 0, 0, 0), key(6, 0, 1, 0, 0, 1), key(30, 0, 1, 0, 0, 0)]))
r.case(1, "fractions widen outward", inp=fl([key(4.25, 0, 1, 0, 0, 1), key(8.5, 0, 1, 0, 0, 1)])); r.case(1, "negative fractions", inp=fl([key(-3.5, 0, 1, 0, 0, 1), key(-1.25, 0, 1, 0, 0, 1)]))
r.case(2, "single selected key", inp=fl([key(7, 0, 1, 0, 0, 1)])); r.case(2, "single selected fractional key", inp=fl([key(7.5, 0, 1, 0, 0, 1)])); r.case(2, "unordered keys", inp=fl([key(20, 0, 1, 0, 0, 1), key(2, 0, 1, 0, 0, 1), key(11, 0, 1, 0, 0, 1)]))
r.case(4, "nothing selected", inp=fl([key(7, 0, 1, 0, 0, 0)]), refuse=True); r.case(4, "no keys", inp=[], refuse=True)

S1 = strip(10, 30, 0, 10, 2, 1, 1)
r = row("D8-BLENDER-NLA-0002", "SyncActionLength", 22, "SyncActionLength",
        "Syncing a strip with its action in the kernel's own model: the strip takes the given action frame range and its end becomes start + (action end - action start) * scale * repeat; an empty or reversed action range or a non-positive scale or repeat is refused",
        "reading the range from an action, the selection of strips to process, the reference application's rounding and its undo behaviour", "SyncActionLength, StripEnd")
r.case(1, "longer action", inp=S1, prm=[0, 20]); r.case(1, "shorter action", inp=S1, prm=[5, 8]); r.case(1, "action shifted", inp=S1, prm=[100, 110]); r.case(1, "repeat three", inp=strip(0, 6, 0, 2, 1, 3, 0), prm=[0, 4])
r.case(1, "scale half", inp=strip(4, 9, 0, 10, 0.5, 1, 1), prm=[2, 6]); r.case(1, "fractional action range", inp=S1, prm=[0.5, 3.75])
r.case(2, "same range", inp=S1, prm=[0, 10]); r.case(2, "negative frames", inp=strip(-10, 0, -5, 0, 2, 1, 1), prm=[-4, 1])
r.case(4, "empty action range", inp=S1, prm=[3, 3], refuse=True); r.case(4, "reversed action range", inp=S1, prm=[5, 2], refuse=True)
r.case(4, "scale zero", inp=strip(10, 30, 0, 10, 0, 1, 1), prm=[0, 10], refuse=True); r.case(4, "repeat zero", inp=strip(10, 30, 0, 10, 2, 0, 1), prm=[0, 10], refuse=True)
r.case(4, "scale negative", inp=strip(10, 30, 0, 10, -1, 1, 1), prm=[0, 10], refuse=True)

r = row("D8-BLENDER-NLA-0005", "ApplyScale", 23, "ApplyScale",
        "Applying a strip's scale in the kernel's own model: the scale is folded into the action range (action end = action start + (action end - action start) * scale), the scale becomes 1, and the end is recomputed as start + length * repeat; a non-positive scale or repeat or an empty action range is refused",
        "baking the scale into curves of the action itself, the selected-strip loop and the reference application's undo behaviour", "ApplyScale, StripEnd")
r.case(1, "scale two", inp=S1); r.case(1, "scale half", inp=strip(0, 5, 0, 10, 0.5, 1, 1)); r.case(1, "repeat two", inp=strip(0, 8, 0, 2, 2, 2, 1)); r.case(1, "scale one changes nothing", inp=strip(3, 13, 2, 12, 1, 1, 1))
r.case(2, "offset action start", inp=strip(5, 20, 10, 20, 1.5, 1, 0)); r.case(2, "fractional repeat", inp=strip(0, 3, 0, 2, 1, 1.5, 1))
r.case(1, "stored end is recomputed", inp=strip(0, 99, 0, 10, 2, 1, 1)); r.case(4, "reversed range with negative scale", inp=strip(0, 1, 5, 2, -1, 1, 1), refuse=True)
r.case(4, "start infinite", inp=strip(INF, 1, 0, 1, 1, 1, 1), refuse=True); r.case(4, "scale infinite", inp=strip(0, 1, 0, 1, INF, 1, 1), refuse=True)
r.case(4, "repeat infinite", inp=strip(0, 1, 0, 1, 1, INF, 1), refuse=True); r.case(4, "action start infinite", inp=strip(0, 1, -INF, 1, 1, 1, 1), refuse=True)
r.case(4, "action end infinite", inp=strip(0, 1, 0, INF, 1, 1, 1), refuse=True)
r.case(4, "scale zero", inp=strip(0, 1, 0, 1, 0, 1, 1), refuse=True); r.case(4, "repeat negative", inp=strip(0, 1, 0, 1, 1, -1, 1), refuse=True); r.case(4, "empty action range", inp=strip(0, 1, 4, 4, 1, 1, 1), refuse=True)

r = row("D8-BLENDER-NLA-0008", "ClearScale", 24, "ClearScale",
        "Clearing a strip's scale in the kernel's own model: the scale becomes 1 with the action range kept, and the end is recomputed as start + (action end - action start) * repeat; a non-positive scale or repeat or an empty action range is refused",
        "the selected-strip loop, the reference application's treatment of the strip end and its undo behaviour", "ClearScale, StripEnd")
r.case(1, "scale two", inp=S1); r.case(1, "scale half", inp=strip(0, 5, 0, 10, 0.5, 1, 1)); r.case(1, "repeat three", inp=strip(2, 20, 0, 3, 2, 3, 1)); r.case(1, "scale one keeps end", inp=strip(3, 13, 2, 12, 1, 1, 1))
r.case(2, "negative frames", inp=strip(-8, 4, -2, 4, 2, 1, 0)); r.case(2, "very small scale", inp=strip(0, 0.5, 0, 100, 0.005, 1, 1))
r.case(1, "stored end is recomputed", inp=strip(0, 99, 0, 10, 2, 1, 1)); r.case(4, "start infinite", inp=strip(-INF, 1, 0, 1, 1, 1, 1), refuse=True)
r.case(4, "scale zero", inp=strip(0, 1, 0, 1, 0, 1, 1), refuse=True); r.case(4, "repeat zero", inp=strip(0, 1, 0, 1, 1, 0, 1), refuse=True); r.case(4, "reversed action range", inp=strip(0, 1, 4, 3, 1, 1, 1), refuse=True)

r = row("D8-BLENDER-NLA-0028", "SnapStrips", 25, "SnapStrips",
        "Snapping strips in the kernel's own model: the start of every selected strip moves to the nearest whole frame (halves round up) and the end moves by the same amount, so the length is kept; unselected strips and all other fields are unchanged",
        "the other snap targets of the reference application (end, markers, current frame), the transition handling and its undo behaviour", "SnapStrips")
r.case(1, "down", inp=strip(10.25, 20.25, 0, 10, 1, 1, 1)); r.case(1, "up", inp=strip(10.75, 20.75, 0, 10, 1, 1, 1)); r.case(1, "two strips", inp=strip(1.4, 6.4, 0, 5, 1, 1, 1) + strip(8.6, 11.6, 0, 3, 1, 1, 1))
r.case(1, "unselected untouched", inp=strip(1.4, 6.4, 0, 5, 1, 1, 0) + strip(8.6, 11.6, 0, 3, 1, 1, 1))
r.case(2, "half rounds up", inp=strip(10.5, 12, 0, 1.5, 1, 1, 1)); r.case(2, "negative half rounds up", inp=strip(-10.5, -9, 0, 1.5, 1, 1, 1)); r.case(2, "already whole", inp=strip(4, 9, 0, 5, 1, 1, 1))
r.case(2, "just under half", inp=strip(10.49, 12, 0, 1.51, 1, 1, 1)); r.case(2, "no strips", inp=[])

r = row("D8-BLENDER-NLA-0030", "SplitStrip", 26, "SplitStrip",
        "Splitting a strip in the kernel's own model: at a frame strictly inside a strip with repeat 1 it becomes two selected strips, the first ending and the second starting on that frame, and the action frame at the cut, action start + (cut - start) / scale, ends the first action range and starts the second; cuts on or outside the ends, a repeat other than 1 and invalid strips are refused",
        "splitting several selected strips, transition and metastrip handling, the cut frame chosen from the current frame and the reference application's undo behaviour", "SplitStrip")
r.case(1, "middle", inp=S1, prm=[20]); r.case(1, "unit scale", inp=strip(0, 10, 0, 10, 1, 1, 0), prm=[4]); r.case(1, "scale half", inp=strip(0, 5, 0, 10, 0.5, 1, 1), prm=[2]); r.case(1, "fractional cut", inp=strip(2, 12, 5, 15, 1, 1, 1), prm=[5.5])
r.case(2, "just after the start", inp=S1, prm=[10.5]); r.case(2, "just before the end", inp=S1, prm=[29.5]); r.case(2, "negative frames", inp=strip(-10, 10, 0, 20, 1, 1, 1), prm=[-4])
r.case(4, "cut on the start", inp=S1, prm=[10], refuse=True); r.case(4, "cut on the end", inp=S1, prm=[30], refuse=True); r.case(4, "cut before", inp=S1, prm=[5], refuse=True)
r.case(4, "cut after", inp=S1, prm=[31], refuse=True); r.case(4, "repeat two", inp=strip(0, 8, 0, 2, 2, 2, 1), prm=[2], refuse=True); r.case(4, "scale zero", inp=strip(0, 8, 0, 2, 0, 1, 1), prm=[2], refuse=True)

r = row("D8-BLENDER-NLA-0031", "SwapStrips", 27, "SwapStrips",
        "Swapping two strips on one track in the kernel's own model: the second takes the first's start, the first follows it after the original gap, both keep their lengths and all other fields; strips that overlap, touch in the wrong order or have no length are refused",
        "swapping with transitions or across several tracks, the selection rule of the reference application and its undo behaviour", "SwapStrips")
r.case(1, "with a gap", inp=strip(0, 10, 0, 10, 1, 1, 1), aux=strip(15, 20, 0, 5, 1, 1, 1)); r.case(1, "touching", inp=strip(0, 10, 0, 10, 1, 1, 1), aux=strip(10, 14, 0, 4, 1, 1, 1))
r.case(1, "equal lengths", inp=strip(5, 10, 0, 5, 1, 1, 1), aux=strip(12, 17, 3, 8, 1, 1, 0)); r.case(1, "fractional frames", inp=strip(0.5, 3.25, 0, 3, 1, 1, 1), aux=strip(4, 9.5, 0, 5, 1, 1, 1))
r.case(2, "negative frames", inp=strip(-20, -10, 0, 10, 1, 1, 1), aux=strip(-6, -2, 0, 4, 1, 1, 1)); r.case(2, "other fields kept", inp=strip(1, 5, 2, 4, 2, 1, 1), aux=strip(7, 10, 8, 9, 3, 1, 0))
r.case(4, "overlapping", inp=strip(0, 10, 0, 10, 1, 1, 1), aux=strip(9, 12, 0, 3, 1, 1, 1), refuse=True); r.case(4, "wrong order", inp=strip(15, 20, 0, 5, 1, 1, 1), aux=strip(0, 10, 0, 10, 1, 1, 1), refuse=True)
r.case(4, "first without length", inp=strip(5, 5, 0, 1, 1, 1, 1), aux=strip(6, 9, 0, 3, 1, 1, 1), refuse=True); r.case(4, "second without length", inp=strip(0, 5, 0, 5, 1, 1, 1), aux=strip(6, 6, 0, 3, 1, 1, 1), refuse=True)

r = row("D8-BLENDER-NLA-0023", "PreviewRangeFromStrips", 28, "PreviewRangeFromStrips",
        "Setting the preview range from the selected strips in the kernel's own model: the start is the lowest selected strip start rounded down, the end the highest selected strip end rounded up, and the preview range is switched on; no selected strip is refused",
        "the strip choice across tracks, the scene range fallback of the reference application and its undo behaviour", "PreviewRangeFromStrips")
r.case(1, "two strips", inp=strip(5, 12, 0, 7, 1, 1, 1) + strip(20, 30, 0, 10, 1, 1, 1)); r.case(1, "unselected ignored", inp=strip(1, 2, 0, 1, 1, 1, 0) + strip(5, 12, 0, 7, 1, 1, 1) + strip(90, 99, 0, 9, 1, 1, 0))
r.case(1, "fractions widen outward", inp=strip(5.25, 12.5, 0, 7.25, 1, 1, 1)); r.case(1, "negative fractions", inp=strip(-8.5, -2.25, 0, 6.25, 1, 1, 1))
r.case(2, "single strip", inp=strip(3, 4, 0, 1, 1, 1, 1)); r.case(2, "overlapping strips", inp=strip(5, 20, 0, 15, 1, 1, 1) + strip(8, 10, 0, 2, 1, 1, 1)); r.case(2, "unordered strips", inp=strip(40, 50, 0, 10, 1, 1, 1) + strip(2, 6, 0, 4, 1, 1, 1))
r.case(4, "nothing selected", inp=strip(3, 4, 0, 1, 1, 1, 0), refuse=True); r.case(4, "no strips", inp=[], refuse=True)

r = row("D8-BLENDER-RENDER-0014", "SwapDimensions", 29, "SwapDimensions",
        "Swapping the output orientation in the kernel's own model: the horizontal and vertical resolution exchange values and so do the horizontal and vertical pixel aspect; a non-positive resolution or aspect is refused",
        "the render percentage, border and frame-size presets of the reference application, and its undo behaviour", "SwapDimensions")
r.case(1, "landscape to portrait", inp=[1920, 1080, 1, 1]); r.case(1, "portrait to landscape", inp=[1080, 1920, 1, 1]); r.case(1, "anamorphic", inp=[720, 576, 1.0925, 1]); r.case(1, "square", inp=[512, 512, 1, 1])
r.case(2, "one pixel", inp=[1, 4, 2, 0.5]); r.case(2, "large sizes", inp=[16384, 8192, 1, 2]); r.case(2, "aspects differ", inp=[640, 480, 0.75, 1.25])
r.case(2, "height one", inp=[5, 1, 1, 1]); r.case(4, "zero height", inp=[10, 0, 1, 1], refuse=True); r.case(4, "zero second aspect", inp=[10, 10, 1, 0], refuse=True)
r.case(4, "zero width", inp=[0, 10, 1, 1], refuse=True); r.case(4, "negative height", inp=[10, -1, 1, 1], refuse=True); r.case(4, "zero aspect", inp=[10, 10, 0, 1], refuse=True); r.case(4, "negative aspect", inp=[10, 10, 1, -1], refuse=True)


# ---- emit --------------------------------------------------------------------------------------------------------------------
def num(x):
    if isinstance(x, float):
        if math.isnan(x):
            return "std::numeric_limits<double>::quiet_NaN()"
        if math.isinf(x):
            return ("-" if x < 0 else "") + "std::numeric_limits<double>::infinity()"
        return repr(x)
    return str(x)


def lst(v):
    return "{" + ",".join(num(x) for x in v) + "}"


def main():
    hdr = ["// GENERATED by tools/xo/family_harness/gen_renderanim2.py - do not edit; regenerate with the script.",
           "// Expected values come from the Python oracle (exact closed forms of each operation), not from the C++ under test.",
           "#pragma once", "#include <limits>", '#include "../fam_renderanim2_types.h"', "", "namespace fam_renderanim2 {", ""]
    rows_json = []
    tests = ["// GENERATED by tools/xo/family_harness/gen_renderanim2.py - do not edit; regenerate with the script.",
             "// One registered test per Register row; each runs only its own row's cases from data/fam_renderanim2_data.h through fam_renderanim2_support.h.",
             '#include "data/fam_renderanim2_data.h"', '#include "fam_renderanim2_support.h"', '#include "test_registry.h"', ""]
    for r in ROWS:
        code = r.id.split("-")[-1]
        var = "k%s_%s_%s" % (r.id.split("-")[2], code, r.name)
        hdr.append("static const std::vector<Case> %s = {" % var)
        counts = {1: 0, 2: 0, 4: 0}
        for group, label, inp, aux, prm, refuse in r.cases:
            counts[group] += 1
            orc = KINDS[r.kind]
            if refuse:
                try:
                    orc(inp, aux, prm)
                except ValueError:
                    exp = []
                else:
                    raise SystemExit("oracle accepted a refusal case: %s %s" % (r.id, label))
            else:
                exp = [float(x) if isinstance(x, Fraction) else x for x in orc(inp, aux, prm)]
            hdr.append('    {"%s", %d, %d, %s, %s, %s, %s, %s},' % (label, group, r.kind, lst(inp), lst(aux), lst(prm), lst(exp), num(TOL)))
        hdr.append("};\n")
        has_refuse = counts[4] > 0
        clauses = [("c1", "the result equals the closed form on every main table case: " + r.stmt),
                   ("c2", "the same holds on the edge cases of the table: the boundaries of each rule, empty and single-element inputs and ties in rounding")]
        if has_refuse:
            clauses.append(("c3", "every invalid argument of the table is refused with an invalid-argument error and nothing else is returned"))
        rid_num = len(rows_json)
        n = sum(counts.values())
        corpus = "%d table cases (%d main, %d edge%s) on hand-built inputs, expected values from tools/xo/family_harness/gen_renderanim2.py" % (
            n, counts[1], counts[2], (", %d refusals" % counts[4]) if has_refuse else "")
        rows_json.append({"id": r.id, "split_id": "D8-BLENDER-SPLITB-%d" % (6001 + rid_num), "rest": r.rest, "op": r.op, "test": "extra::FamRenderanim2" + r.name,
                          "statement": "In the kernel's own render and animation settings model (renderanim2): " + r.stmt[0].lower() + r.stmt[1:] + ".",
                          "clauses": [{"id": a, "text": b} for a, b in clauses], "corpus": corpus,
                          "tolerance": {"class": "ABS", "threshold": "absolute difference at most 1e-12 on every returned number; integers and flags exact"},
                          "notes": "P2 renderanim2 2026-12-30: table-driven family test (tests/extra/fam_renderanim2_tests.cpp, data from tools/xo/family_harness/gen_renderanim2.py) of the kernel function %s in the render and animation settings model; statement narrowed to that model; equality with the reference application's result is not claimed and lives in D8-BLENDER-SPLITB-%d." % (r.op, 6001 + rid_num)})
        tests.append("D8_EXTRA_TEST(FamRenderanim2%s) {" % r.name)
        tests.append("  const std::vector<fam_renderanim2::Case>& cases = fam_renderanim2::%s;" % var)
        tests.append("  // clause: %s c1\n  fam_renderanim2::CheckMain(\"%s\", cases);" % (r.id, r.id))
        tests.append("  // clause: %s c2\n  fam_renderanim2::CheckEdge(\"%s\", cases);" % (r.id, r.id))
        if has_refuse:
            tests.append("  // clause: %s c3\n  fam_renderanim2::CheckRefused(\"%s\", cases);" % (r.id, r.id))
        tests.append("}\n")
    hdr.append("}  // namespace fam_renderanim2\n")
    open(os.path.join(ROOT, "dino8-kernel/tests/extra/data/fam_renderanim2_data.h"), "w").write("\n".join(hdr))
    open(os.path.join(ROOT, "dino8-kernel/tests/extra/fam_renderanim2_tests.cpp"), "w").write("\n".join(tests))
    json.dump(rows_json, open(os.path.join(ROOT, "tools/xo/family_harness/renderanim2_rows.json"), "w"), indent=1)
    print("rows", len(ROWS), "cases", sum(len(r.cases) for r in ROWS))


main()
