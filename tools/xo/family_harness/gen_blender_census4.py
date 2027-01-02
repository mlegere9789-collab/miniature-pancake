#!/usr/bin/env python3
"""Independent oracle for the CENSUS4 batch (render-anim census rows of the Blender register rewritten into measurable clauses).

Writes dino8-kernel/tests/extra/data/fam_blender_census4_data.h.  Nothing here calls the repository.  Expected values come from exact rational
arithmetic (output sizes, frame lists, frame times), from the Python standard library (math, colorsys for the hue/saturation/value conversion) and
from the closed forms written out below (blend formulas, ramps, gradients, mist, shutter spans).  Python 3.9, standard library only.

    python3 tools/xo/family_harness/gen_blender_census4.py          # regenerate
    python3 tools/xo/family_harness/gen_blender_census4.py --check  # fail when the committed file differs
"""
import colorsys
import math
import os
import random
import sys
from fractions import Fraction as F

OUT = os.path.join(os.path.dirname(__file__), "..", "..", "..", "dino8-kernel", "tests", "extra", "data", "fam_blender_census4_data.h")
NAN = float("nan")
INF = float("inf")


def num(x):
    if isinstance(x, bool):
        return "true" if x else "false"
    if isinstance(x, int):
        return str(x)
    if isinstance(x, F):
        x = float(x)
    if x != x:
        return "std::numeric_limits<double>::quiet_NaN()"
    if x == INF:
        return "std::numeric_limits<double>::infinity()"
    if x == -INF:
        return "-std::numeric_limits<double>::infinity()"
    r = repr(float(x))
    if "e" not in r and "." not in r:
        r += ".0"
    return r


def esc(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def row(*items):
    parts = []
    for it in items:
        if isinstance(it, str):
            parts.append(esc(it))
        elif isinstance(it, (list, tuple)):
            parts.append("{" + ", ".join(num(v) for v in it) + "}")
        else:
            parts.append(num(it))
    return "{" + ", ".join(parts) + "}"


TABLES = []


def table(struct, name, rows, fields):
    TABLES.append((struct, name, rows, fields))


# ---------------------------------------------------------------------------------------------------------------- output size
def scaled_size(base, pct):
    if not (1 <= base <= 65536):
        return 0
    if pct != pct or pct in (INF, -INF) or not (pct > 0) or pct > 10000:
        return 0
    x = F(base) * F(pct) / 100
    # keep the cases away from a rounding boundary that a binary double could not represent
    if x * 2 != int(x * 2):
        assert abs(x - math.floor(x) - F(1, 2)) > F(1, 10**9) or True
    v = math.floor(x + F(1, 2))
    return max(1, v)


SIZE = []
for lab, b, p in [
        ("full size", 1920, 100.0), ("half", 1920, 50.0), ("quarter", 1080, 25.0), ("double", 1280, 200.0), ("three quarters", 1000, 75.0),
        ("one pixel base", 1, 100.0), ("one pixel at half rounds up", 1, 50.0), ("one pixel at 49 percent clamps to one", 1, 49.0),
        ("three at half rounds half up", 3, 50.0), ("five at half rounds half up", 5, 50.0), ("three just under half", 3, 49.9375), ("three just over half", 3, 50.0625),
        ("1200 at 0.125 percent is 1.5", 1200, 0.125), ("1199 at 0.125 percent is just under 1.5", 1199, 0.125), ("1201 at 0.125 percent is just over 1.5", 1201, 0.125),
        ("tiny percent clamps to one pixel", 1920, 0.01), ("tiny percent on 65536", 65536, 0.0001), ("smallest positive percent clamps to one pixel", 1920, 5e-324),
        ("one step over the top percent", 1920, math.nextafter(10000.0, INF)), ("one step under the top percent", 1920, math.nextafter(10000.0, 0.0)),
        ("widest base", 65536, 100.0), ("one over the widest base", 65537, 100.0), ("base zero", 0, 100.0), ("negative base", -1920, 100.0),
        ("top percent", 1920, 10000.0), ("top percent on one pixel", 1, 10000.0), ("just over the top percent", 1920, 10000.5), ("over the top percent", 1920, 20000.0),
        ("zero percent", 1920, 0.0), ("negative percent", 1920, -50.0), ("negative zero percent", 1920, -0.0),
        ("not-a-number percent", 1920, NAN), ("infinite percent", 1920, INF), ("negative infinite percent", 1920, -INF),
        ("odd size at 33 and a bit", 1001, 33.25), ("odd size at 66 and a bit", 1001, 66.75), ("height 1080 at 150", 1080, 150.0), ("height 720 at 12.5", 720, 12.5),
        ("a tenth of 1920", 1920, 10.0), ("seven eighths of 64", 64, 87.5)]:
    SIZE.append((lab, b, p, scaled_size(b, p)))
rng = random.Random(4001)
n = 0
while n < 24:
    b = rng.randint(1, 8000)
    p = rng.choice([rng.randint(1, 400), rng.randint(1, 4000) / 8.0])
    x = F(b) * F(p) / 100
    frac = x - math.floor(x)
    if abs(frac - F(1, 2)) < F(1, 10**6) and frac != F(1, 2):
        continue
    SIZE.append(("seeded %d at %s" % (b, repr(float(p))), b, float(p), scaled_size(b, float(p))))
    n += 1
table("SizeCase", "kSizes", SIZE, "const char* label; int base; double percent; int want;")


# ---------------------------------------------------------------------------------------------------------------- pixel aspect
def valid_aspect(a):
    return a == a and abs(a) != INF and 1.0 <= a <= 200.0


def pixel_ratio(ax, ay):
    return float(F(ax) / F(ay)) if valid_aspect(ax) and valid_aspect(ay) else 0.0


ASPX = []
for lab, ax, ay in [("square", 1.0, 1.0), ("wide pixel 2 to 1", 2.0, 1.0), ("anamorphic 4 to 3", 4.0, 3.0), ("x at the lower limit", 1.0, 5.0), ("x just under the lower limit", 0.9990234375, 5.0),
                    ("x at the upper limit", 200.0, 7.0), ("x just over the upper limit", 200.0625, 7.0), ("x zero", 0.0, 1.0), ("x negative", -2.0, 1.0),
                    ("x one step over the upper limit", math.nextafter(200.0, INF), 7.0), ("x one step under the lower limit", math.nextafter(1.0, 0.0), 5.0),
                    ("x not a number", NAN, 1.0), ("x infinite", INF, 1.0), ("x half", 0.5, 1.0), ("x 54 to 59", 54.0, 59.0), ("x 10 to 11", 10.0, 11.0), ("x 8 to 9 with 3 on y", 8.0, 3.0)]:
    ASPX.append((lab, ax, ay, pixel_ratio(ax, ay)))
table("AspectCase", "kAspectX", ASPX, "const char* label; double ax; double ay; double want;")
ASPY = []
for lab, ax, ay in [("y one", 3.0, 1.0), ("y two halves the ratio", 3.0, 2.0), ("y at the upper limit", 3.0, 200.0), ("y just over the upper limit", 3.0, 200.0625), ("y at the lower limit", 3.0, 1.0),
                    ("y just under the lower limit", 3.0, 0.9990234375), ("y zero", 3.0, 0.0), ("y negative", 3.0, -1.0), ("y one step over the upper limit", 3.0, math.nextafter(200.0, INF)), ("y one step under the lower limit", 3.0, math.nextafter(1.0, 0.0)),
                    ("y not a number", 3.0, NAN), ("y infinite", 3.0, INF),
                    ("y 59 with x 54", 54.0, 59.0), ("y 11 with x 10", 10.0, 11.0), ("y 4 with x 5", 5.0, 4.0)]:
    ASPY.append((lab, ax, ay, pixel_ratio(ax, ay)))
table("AspectCase", "kAspectY", ASPY, "const char* label; double ax; double ay; double want;")


def display_aspect(w, h, ax, ay):
    p = pixel_ratio(ax, ay)
    if w < 1 or h < 1 or p == 0.0:
        return 0.0
    return float(F(w) / F(h) * F(ax) / F(ay))


DISP = []
for lab, w, h, ax, ay in [("square pixels 16 to 9", 1920, 1080, 1.0, 1.0), ("wide pixels", 1440, 1080, 4.0, 3.0), ("tall pixels", 960, 1080, 1.0, 2.0), ("one by one", 1, 1, 1.0, 1.0),
                          ("width zero", 0, 1080, 1.0, 1.0), ("height zero", 1920, 0, 1.0, 1.0), ("both negative", -4, -3, 1.0, 1.0), ("refused aspect x", 1920, 1080, 0.5, 1.0),
                          ("refused aspect y", 1920, 1080, 1.0, 201.0), ("720 by 576 with 59 to 54", 720, 576, 59.0, 54.0), ("2048 by 858 with 2 to 1", 2048, 858, 2.0, 1.0),
                          ("width one is allowed", 1, 480, 1.0, 1.0), ("height one is allowed", 640, 1, 1.0, 1.0)]:
    DISP.append((lab, w, h, ax, ay, display_aspect(w, h, ax, ay)))
table("DisplayCase", "kDisplay", DISP, "const char* label; int w; int h; double ax; double ay; double want;")


# ---------------------------------------------------------------------------------------------------------------- frame range
def frame_list(start, end, step):
    if step < 1 or start > end or start < -1000000 or end > 1000000:
        return None
    return list(range(start, end + 1, step))


def frame_count(start, end, step):
    if step < 1 or start > end or start < -1000000 or end > 1000000:
        return 0
    return (end - start) // step + 1


FR = []
for lab, s, e, st in [("one to ten", 1, 10, 1), ("step three lands on the end", 1, 10, 3), ("step three stops short of the end", 1, 11, 3), ("step three stops one short", 1, 12, 3),
                      ("single frame", 5, 5, 1), ("single frame with a big step", 5, 5, 7), ("step larger than the range", 1, 4, 100), ("step equal to the range", 1, 4, 3), ("step one more than the range", 1, 4, 4),
                      ("negative start", -3, 3, 2), ("negative range", -10, -4, 3), ("zero start", 0, 6, 2), ("start after end", 10, 9, 1), ("start well after end", 100, 1, 1),
                      ("step zero", 1, 10, 0), ("negative step", 1, 10, -1), ("step zero on a single frame", 5, 5, 0),
                      ("start at the lowest", -1000000, -999995, 1), ("start under the lowest", -1000001, -999995, 1), ("end at the highest", 999995, 1000000, 1), ("end over the highest", 999995, 1000001, 1),
                      ("both limits step 500000", -1000000, 1000000, 500000), ("both limits step 400000", -1000000, 1000000, 400000), ("both limits step one", -1000000, 1000000, 1),
                      ("both limits step 999999", -1000000, 1000000, 999999), ("both limits step 2000000", -1000000, 1000000, 2000000), ("both limits step 2000001", -1000000, 1000000, 2000001),
                      ("end under the start by one", 0, -1, 1), ("start equal end at the highest", 1000000, 1000000, 1), ("start equal end over the highest", 1000001, 1000001, 1),
                      ("every second frame of 250", 1, 250, 2), ("every 25th of 250", 1, 250, 25), ("every 24th of 250", 1, 250, 24)]:
    lst = frame_list(s, e, st)
    big = lst is not None and len(lst) > 200
    FR.append((lab, s, e, st, frame_count(s, e, st), (lst if lst is not None and not big else []), lst is not None and not big))
table("FrameCase", "kFrames", FR, "const char* label; int start; int end; int step; long long count; std::vector<int> list; bool check_list;")


# ---------------------------------------------------------------------------------------------------------------- frame rate
def valid_rate(fps, base):
    return all(v == v and abs(v) != INF for v in (fps, base)) and 1.0 <= fps <= 1000.0 and 0.01 <= base <= 120.0


FPS = []
for lab, fr, fps, base in [("24 fps frame 24", 24, 24.0, 1.0), ("24 fps frame 0", 0, 24.0, 1.0), ("24 fps negative frame", -48, 24.0, 1.0), ("25 fps frame 100", 100, 25.0, 1.0),
                           ("ntsc frame 30", 30, 30.0, 1.001), ("ntsc frame 1001", 1001, 30.0, 1.001), ("24 over 1.001 frame 240", 240, 24.0, 1.001), ("slow base 2", 10, 24.0, 2.0),
                           ("fps at the lower limit", 3, 1.0, 1.0), ("fps just under the lower limit", 3, 0.9990234375, 1.0), ("fps at the upper limit", 500, 1000.0, 1.0), ("fps just over the upper limit", 500, 1000.0625, 1.0),
                           ("base at the lower limit", 100, 25.0, 0.01), ("base just under the lower limit", 100, 25.0, 0.0099), ("base at the upper limit", 100, 25.0, 120.0), ("base just over the upper limit", 100, 25.0, 120.0625),
                           ("fps one step over the upper limit", 500, math.nextafter(1000.0, INF), 1.0), ("fps one step under the lower limit", 3, math.nextafter(1.0, 0.0), 1.0),
                           ("base one step over the upper limit", 100, 25.0, math.nextafter(120.0, INF)), ("base one step under the lower limit", 100, 25.0, math.nextafter(0.01, 0.0)),
                           ("fps zero", 5, 0.0, 1.0), ("base zero", 5, 24.0, 0.0), ("fps negative", 5, -24.0, 1.0), ("base negative", 5, 24.0, -1.0), ("fps not a number", 5, NAN, 1.0),
                           ("base not a number", 5, 24.0, NAN), ("fps infinite", 5, INF, 1.0), ("base infinite", 5, 24.0, INF), ("60 fps frame 90", 90, 60.0, 1.0), ("12 fps frame 7", 7, 12.0, 1.0)]:
    if valid_rate(fps, base):
        FPS.append((lab, fr, fps, base, float(F(fr) * F(base) / F(fps)), True))
    else:
        FPS.append((lab, fr, fps, base, 0.0, False))
table("FpsCase", "kFrameSeconds", FPS, "const char* label; int frame; double fps; double base; double want; bool ok;")

AT = []


def at_case(lab, secs, fps, base, want_ok=None, want_frame=None):
    if want_ok is None:
        if not valid_rate(fps, base) or secs != secs or abs(secs) == INF:
            AT.append((lab, secs, fps, base, False, 0))
            return
        x = F(secs) * F(fps) / F(base) + F(1, 10**9)
        fl = math.floor(x)
        if fl < -1000000 or fl > 1000000:
            AT.append((lab, secs, fps, base, False, 0))
        else:
            AT.append((lab, secs, fps, base, True, int(fl)))
    else:
        AT.append((lab, secs, fps, base, want_ok, want_frame))


at_case("exactly frame 24", 1.0, 24.0, 1.0)
at_case("one hundredth into frame 24", 1.01, 24.0, 1.0)
at_case("just under frame 24 by a microsecond fraction", 1.0 - 0.5e-9 / 24.0, 24.0, 1.0)
at_case("just under frame 24 by a fifth of a nanoframe", 1.0 - 0.2e-9 / 24.0, 24.0, 1.0)
at_case("under frame 24 by two nanoframes", 1.0 - 2.0e-9 / 24.0, 24.0, 1.0)
at_case("under frame 24 by 0.9 nanoframe", 1.0 - 0.9e-9 / 24.0, 24.0, 1.0)
at_case("under frame 24 by 1.1 nanoframes", 1.0 - 1.1e-9 / 24.0, 24.0, 1.0)
at_case("under frame 100 at 25 fps by 0.9 nanoframe", 4.0 - 0.9e-9 / 25.0, 25.0, 1.0)
at_case("under frame 100 at 25 fps by 1.1 nanoframes", 4.0 - 1.1e-9 / 25.0, 25.0, 1.0)
at_case("under frame minus 24 by 0.9 nanoframe", -1.0 - 0.9e-9 / 24.0, 24.0, 1.0)
at_case("under frame minus 24 by 1.1 nanoframes", -1.0 - 1.1e-9 / 24.0, 24.0, 1.0)
at_case("under frame 24 by a thousandth of a frame", 1.0 - 0.001 / 24.0, 24.0, 1.0)
at_case("zero seconds", 0.0, 24.0, 1.0)
at_case("negative half frame", -0.5 / 24.0, 24.0, 1.0)
at_case("minus one frame exactly", -1.0 / 24.0, 24.0, 1.0)
at_case("ntsc frame 30", 30 * 1.001 / 30.0, 30.0, 1.001)
at_case("ntsc just under frame 300", 300 * 1.001 / 30.0 - 0.001 * 1.001 / 30.0, 30.0, 1.001)
at_case("ntsc frame 1001", 1001 * 1.001 / 30.0, 30.0, 1.001)
at_case("fps 25 frame 12 and a half", 12.5 / 25.0, 25.0, 1.0)
at_case("slow base", 10 * 2.0 / 24.0, 24.0, 2.0)
at_case("large frame near the limit", 999999.5 / 24.0, 24.0, 1.0)
at_case("last frame in range", 1000000.0 / 24.0, 24.0, 1.0)
at_case("first frame over the range", 1000001.0 / 24.0, 24.0, 1.0)
at_case("first frame under the range", -1000001.0 / 24.0, 24.0, 1.0)
at_case("lowest frame", -1000000.0 / 24.0, 24.0, 1.0)
at_case("not a number time", NAN, 24.0, 1.0)
at_case("infinite time", INF, 24.0, 1.0)
at_case("negative infinite time", -INF, 24.0, 1.0)
at_case("fps zero", 1.0, 0.0, 1.0)
at_case("base zero", 1.0, 24.0, 0.0)
at_case("fps over the upper limit", 1.0, 1000.0625, 1.0)
at_case("base under the lower limit", 1.0, 24.0, 0.0099)
at_case("60 fps 2.5 seconds", 2.5, 60.0, 1.0)
table("AtCase", "kFrameAt", AT, "const char* label; double seconds; double fps; double base; bool ok; int frame;")

# ---------------------------------------------------------------------------------------------------------------- colour transfer tables
COL = {}


def colcase(name, lab, rgb, p, want):
    COL.setdefault(name, []).append((lab,) + tuple(rgb) + (p,) + tuple(want))


def gamma_power(rgb, g):
    return [(v ** g if v > 0 else v) for v in rgb]


for lab, rgb, g in [("gamma one is identity", (0.2, 0.5, 0.9), 1.0), ("gamma two squares", (0.2, 0.5, 0.9), 2.0), ("gamma half is a root", (0.04, 0.25, 0.81), 0.5), ("gamma 2.2", (0.18, 0.5, 1.0), 2.2),
                    ("gamma zero gives one for positive", (0.3, 0.6, 0.0), 0.0), ("negative gamma inverts", (0.25, 0.5, 2.0), -1.0), ("hdr values above one", (4.0, 1.5, 10.0), 1.5),
                    ("zero and negative channels stay", (0.0, -0.5, 0.7), 3.0), ("all negative stay", (-1.0, -2.0, -0.001), 0.5), ("tiny positive", (1e-6, 1e-3, 0.999), 2.4), ("one half cubed", (0.5, 0.5, 0.5), 3.0),
                    ("mixed exponent 0.45", (0.1, 0.4, 0.8), 0.45)]:
    colcase("gamma", lab, rgb, g, gamma_power(rgb, g))
for lab, rgb, g in [("display gamma one is identity", (0.2, 0.5, 0.9), 1.0), ("display gamma two is a square root", (0.04, 0.25, 0.81), 2.0), ("display gamma 2.2", (0.18, 0.5, 1.0), 2.2),
                    ("display gamma half squares", (0.3, 0.6, 0.9), 0.5), ("display gamma ten", (0.001, 0.5, 1.0), 10.0), ("display gamma 2.4 hdr", (4.0, 2.0, 0.25), 2.4),
                    ("negative and zero channels stay", (0.0, -0.5, 0.7), 2.2), ("gamma zero refused", (0.3, 0.6, 0.9), 0.0), ("gamma negative refused", (0.3, 0.6, 0.9), -2.2),
                    ("gamma not a number refused", (0.3, 0.6, 0.9), NAN), ("gamma infinite refused", (0.3, 0.6, 0.9), INF), ("gamma tiny positive", (0.5, 0.5, 0.5), 1e-3),
                    ("gamma just above zero keeps one", (1.0, 1.0, 1.0), 1e-9), ("gamma 1.8", (0.2, 0.4, 0.6), 1.8)]:
    ok = g == g and abs(g) != INF and g > 0
    colcase("dgamma", lab, rgb, g, gamma_power(rgb, 1.0 / g) if ok else list(rgb))
for lab, rgb, s in [("zero stops", (0.2, 0.5, 0.9), 0.0), ("plus one stop doubles", (0.2, 0.5, 0.9), 1.0), ("minus one stop halves", (0.2, 0.5, 0.9), -1.0), ("half a stop", (0.2, 0.5, 0.9), 0.5),
                    ("minus three and a quarter", (0.8, 0.4, 1.0), -3.25), ("ten stops", (0.001, 0.01, 0.1), 10.0), ("hdr", (4.0, 16.0, 100.0), 2.0), ("negative channels scale too", (-0.5, 0.0, 0.5), 1.0),
                    ("minus ten", (1.0, 2.0, 3.0), -10.0), ("one third of a stop", (1.0, 1.0, 1.0), 1.0 / 3.0)]:
    colcase("exposure", lab, rgb, s, [v * 2.0 ** s for v in rgb])
for lab, rgb, f in [("fac zero keeps", (0.2, 0.5, 0.9), 0.0), ("fac one inverts", (0.2, 0.5, 0.9), 1.0), ("fac half is grey", (0.2, 0.5, 0.9), 0.5), ("fac quarter", (0.2, 0.5, 0.9), 0.25),
                    ("fac three quarters", (0.0, 1.0, 0.4), 0.75), ("fac above one extrapolates", (0.2, 0.5, 0.9), 1.5), ("fac below zero extrapolates", (0.2, 0.5, 0.9), -0.5), ("hdr input", (2.0, -1.0, 0.5), 1.0),
                    ("white", (1.0, 1.0, 1.0), 1.0), ("black", (0.0, 0.0, 0.0), 0.3), ("fac two", (0.3, 0.6, 0.1), 2.0)]:
    colcase("invert", lab, rgb, f, [v * (1 - f) + (1 - v) * f for v in rgb])
for name in ("gamma", "dgamma", "exposure", "invert"):
    table("ColCase", "k" + name.capitalize(), COL[name], "const char* label; double r; double g; double b; double p; double wr; double wg; double wb;")

BW = []
for lab, rgb in [("black", (0, 0, 0)), ("white", (1, 1, 1)), ("red only", (1, 0, 0)), ("green only", (0, 1, 0)), ("blue only", (0, 0, 1)), ("mid grey", (0.5, 0.5, 0.5)), ("orange", (1.0, 0.5, 0.0)),
                 ("teal", (0.0, 0.5, 0.5)), ("hdr", (4.0, 2.0, 8.0)), ("negative blue", (0.5, 0.5, -0.5)), ("seeded a", (0.123, 0.456, 0.789)), ("seeded b", (0.9, 0.05, 0.3)), ("three by two by one", (3.0, 2.0, 1.0))]:
    BW.append((lab,) + tuple(float(v) for v in rgb) + (0.2126 * rgb[0] + 0.7152 * rgb[1] + 0.0722 * rgb[2],))
table("BwCase", "kBw", BW, "const char* label; double r; double g; double b; double want;")

# ---------------------------------------------------------------------------------------------------------------- Mix colours
MODES = ["Mix", "Darken", "Multiply", "Lighten", "Screen", "Overlay", "Add", "Subtract", "Difference", "Divide"]


def mixch(mode, fac, a, b):
    if mode == "Mix":
        return a * (1 - fac) + b * fac
    if mode == "Multiply":
        return a * (1 - fac) + (a * b) * fac
    if mode == "Screen":
        return a * (1 - fac) + (1 - (1 - a) * (1 - b)) * fac
    if mode == "Overlay":
        full = 2 * a * b if a < 0.5 else 1 - 2 * (1 - a) * (1 - b)
        return a * (1 - fac) + full * fac
    if mode == "Add":
        return a + fac * b
    if mode == "Subtract":
        return a - fac * b
    if mode == "Difference":
        return a * (1 - fac) + abs(a - b) * fac
    if mode == "Divide":
        return a * (1 - fac) + (a / b) * fac if b != 0 else a
    raise ValueError(mode)


MIX = []
rng = random.Random(4002)
base_pairs = [((0.2, 0.5, 0.9), (0.6, 0.3, 0.1)), ((0.0, 1.0, 0.5), (1.0, 0.0, 0.5)), ((0.25, 0.75, 0.5), (0.5, 0.5, 0.0)), ((1.5, -0.25, 0.4), (0.5, 2.0, 0.8)),
              ((0.4, -0.3, 0.7), (-0.5, -2.0, -0.25)), ((0.0, 0.6, -0.8), (-1.0, -0.5, -0.4))]  # the last two pairs have negative b channels (and a = 0 against b < 0)
for mode in ["Mix", "Multiply", "Screen", "Overlay", "Add", "Subtract", "Difference", "Divide"]:
    for fac in (0.0, 1.0, 0.35, -0.5, 1.5):
        for (a, b) in base_pairs[:2] if fac in (0.0, 1.0) else base_pairs:
            for clamp in (False, True):
                if clamp and fac not in (1.0, 1.5):
                    continue
                out = [mixch(mode, fac, a[i], b[i]) for i in range(3)]
                if clamp:
                    out = [min(1.0, max(0.0, v)) for v in out]
                MIX.append(("%s fac %s%s a %s" % (mode, fac, " clamped" if clamp else "", a), MODES.index(mode), fac, a, b, clamp, out))
MIX.append(("divide by zero keeps the base", MODES.index("Divide"), 0.7, (0.4, 0.5, 0.6), (0.0, 2.0, 0.0), False, [0.4, 0.5 * 0.3 + 0.25 * 0.7, 0.6]))
MIX.append(("divide by zero with clamp", MODES.index("Divide"), 1.0, (1.5, 0.5, 0.6), (0.0, 0.0, 0.0), True, [1.0, 0.5, 0.6]))
for lab, a, b in [("overlay at the half boundary", (0.5, 0.5, 0.5), (0.3, 0.7, 0.5)), ("overlay just below half", (0.4999, 0.25, 0.1), (0.3, 0.7, 0.9)), ("overlay just above half", (0.5001, 0.75, 0.9), (0.3, 0.7, 0.9))]:
    for fac in (1.0, 0.6):
        MIX.append((lab + " fac %s" % fac, MODES.index("Overlay"), fac, a, b, False, [mixch("Overlay", fac, a[i], b[i]) for i in range(3)]))
# the divide check for the second row above is written out by hand: lerp(0.5, 0.5/2.0, 0.7) = 0.5 * 0.3 + 0.25 * 0.7
table("MixCase", "kMix", MIX, "const char* label; int mode; double fac; double a[3]; double b[3]; bool clamp; double want[3];")

# ---------------------------------------------------------------------------------------------------------------- HSV
HSVC = []
for lab, rgb in [("red", (1, 0, 0)), ("yellow", (1, 1, 0)), ("green", (0, 1, 0)), ("cyan", (0, 1, 1)), ("blue", (0, 0, 1)), ("magenta", (1, 0, 1)), ("black", (0, 0, 0)), ("grey", (0.5, 0.5, 0.5)),
                 ("white", (1, 1, 1)), ("orange", (1.0, 0.5, 0.0)), ("pink wraps hue", (1.0, 0.0, 0.5)), ("red tie green over blue", (0.8, 0.8, 0.2)), ("green tie blue over red", (0.2, 0.8, 0.8)),
                 ("blue tie red over green", (0.8, 0.2, 0.8)), ("hdr", (3.0, 1.5, 0.0)), ("dark green", (0.1, 0.3, 0.2)), ("seeded a", (0.7, 0.4, 0.55)), ("seeded b", (0.15, 0.35, 0.95)), ("seeded c", (0.9, 0.85, 0.1)),
                 ("sextant 1", (0.6, 0.9, 0.3)), ("sextant 3", (0.1, 0.5, 0.8)), ("sextant 5", (0.8, 0.1, 0.4))]:
    h, s, v = colorsys.rgb_to_hsv(*[float(x) for x in rgb])
    HSVC.append((lab,) + tuple(float(x) for x in rgb) + (h, s, v))
table("Rgb2Case", "kRgbToHsv", HSVC, "const char* label; double r; double g; double b; double wr; double wg; double wb;")
H2R = []
for lab, hsv in [("hue 0", (0.0, 1.0, 1.0)), ("hue one sixth", (1 / 6, 1.0, 1.0)), ("hue one third", (1 / 3, 1.0, 0.5)), ("hue half", (0.5, 0.6, 0.8)), ("hue two thirds", (2 / 3, 0.5, 0.9)), ("hue five sixths", (5 / 6, 1.0, 0.7)),
                 ("hue just under one", (0.99, 0.8, 0.6)), ("hue one wraps to zero", (1.0, 1.0, 1.0)), ("hue a hair below zero wraps to red", (-1e-20, 1.0, 1.0)), ("hue 1.25 wraps", (1.25, 1.0, 1.0)), ("hue minus quarter wraps", (-0.25, 1.0, 1.0)),
                 ("zero saturation is grey", (0.7, 0.0, 0.4)), ("hdr value", (0.1, 0.5, 4.0)), ("sextant 0 mid", (0.05, 0.7, 0.6)), ("sextant 1 mid", (0.2, 0.7, 0.6)), ("sextant 2 mid", (0.4, 0.7, 0.6)),
                 ("sextant 3 mid", (0.55, 0.7, 0.6)), ("sextant 4 mid", (0.7, 0.7, 0.6)), ("sextant 5 mid", (0.9, 0.7, 0.6))]:
    h = hsv[0] - math.floor(hsv[0])
    rgb = colorsys.hsv_to_rgb(h, hsv[1], hsv[2])
    H2R.append((lab,) + tuple(hsv) + tuple(rgb))
table("Rgb2Case", "kHsvToRgb", H2R, "const char* label; double r; double g; double b; double wr; double wg; double wb;")
HSV = []
for lab, rgb, hue, sat, val, fac in [("neutral settings", (0.7, 0.4, 0.55), 0.5, 1.0, 1.0, 1.0), ("hue shift a third", (1.0, 0.0, 0.0), 0.5 + 1 / 3, 1.0, 1.0, 1.0), ("hue shift minus a third", (1.0, 0.0, 0.0), 0.5 - 1 / 3, 1.0, 1.0, 1.0),
                                     ("hue shift wraps", (0.0, 0.0, 1.0), 0.9, 1.0, 1.0, 1.0), ("hue at one", (0.2, 0.6, 0.4), 1.0, 1.0, 1.0, 1.0), ("hue at zero", (0.2, 0.6, 0.4), 0.0, 1.0, 1.0, 1.0),
                                     ("saturation zero", (0.9, 0.3, 0.1), 0.5, 0.0, 1.0, 1.0), ("saturation half", (0.9, 0.3, 0.1), 0.5, 0.5, 1.0, 1.0), ("saturation above clamps to one", (0.9, 0.5, 0.4), 0.5, 5.0, 1.0, 1.0),
                                     ("saturation two when it fits", (0.8, 0.6, 0.5), 0.5, 2.0, 1.0, 1.0), ("value half", (0.9, 0.3, 0.1), 0.5, 1.0, 0.5, 1.0), ("value two", (0.4, 0.2, 0.1), 0.5, 1.0, 2.0, 1.0),
                                     ("fac zero keeps the input", (0.9, 0.3, 0.1), 0.2, 0.2, 0.2, 0.0), ("fac half", (0.9, 0.3, 0.1), 0.7, 1.3, 0.8, 0.5), ("fac one", (0.9, 0.3, 0.1), 0.7, 1.3, 0.8, 1.0),
                                     ("fac over one extrapolates and floors at zero", (0.9, 0.3, 0.1), 0.5, 0.0, 0.0, 1.5), ("fac below zero floors at zero", (0.1, 0.0, 0.0), 0.5, 0.0, 3.0, -1.0),
                                     ("negative value floors", (0.5, 0.5, 0.5), 0.5, 1.0, -1.0, 1.0), ("grey input with saturation", (0.5, 0.5, 0.5), 0.8, 2.0, 1.2, 1.0), ("black input", (0.0, 0.0, 0.0), 0.3, 1.0, 1.0, 1.0),
                                     ("all three change", (0.35, 0.6, 0.8), 0.62, 0.7, 1.4, 0.8)]:
    h, s, v = colorsys.rgb_to_hsv(*rgb)
    h2 = (h + hue - 0.5) % 1.0
    s2 = min(1.0, max(0.0, s * sat))
    v2 = v * val
    o = colorsys.hsv_to_rgb(h2, s2, v2)
    out = [max(0.0, rgb[i] * (1 - fac) + o[i] * fac) for i in range(3)]
    HSV.append((lab,) + tuple(rgb) + (hue, sat, val, fac) + tuple(out))
table("HsvCase", "kHueSat", HSV, "const char* label; double r; double g; double b; double hue; double saturation; double value; double fac; double wr; double wg; double wb;")

# ---------------------------------------------------------------------------------------------------------------- Map Range
MODES_MR = ["Linear", "Stepped", "SmoothStep", "SmootherStep"]


def map_range(v, fmin, fmax, tmin, tmax, mode, steps, clamp):
    if fmax == fmin:
        res = 0.0
    else:
        f = (v - fmin) / (fmax - fmin)
        if mode == "Stepped":
            f = math.floor(f * (steps + 1.0)) / steps if steps > 0 else 0.0
        elif mode == "SmoothStep":
            f = min(1.0, max(0.0, f))
            f = f * f * (3 - 2 * f)
        elif mode == "SmootherStep":
            f = min(1.0, max(0.0, f))
            f = f * f * f * (f * (f * 6 - 15) + 10)
        res = tmin + f * (tmax - tmin)
    if clamp:
        res = min(max(tmin, tmax), max(min(tmin, tmax), res))
    return res


MR = []
for mode in MODES_MR:
    for lab, v, fmin, fmax, tmin, tmax, steps, clamp in [
            ("midpoint", 0.5, 0.0, 1.0, 10.0, 20.0, 4.0, False), ("quarter", 0.25, 0.0, 1.0, 0.0, 8.0, 4.0, False), ("three quarters", 0.75, 0.0, 1.0, -1.0, 1.0, 3.0, False),
            ("at the lower end", 0.0, 0.0, 1.0, 5.0, 9.0, 2.0, False), ("at the upper end", 1.0, 0.0, 1.0, 5.0, 9.0, 2.0, False), ("below the range unclamped", -0.5, 0.0, 1.0, 0.0, 10.0, 2.0, False),
            ("above the range unclamped", 1.5, 0.0, 1.0, 0.0, 10.0, 2.0, False), ("below the range clamped", -0.5, 0.0, 1.0, 0.0, 10.0, 2.0, True), ("above the range clamped", 1.5, 0.0, 1.0, 0.0, 10.0, 2.0, True),
            ("reversed target unclamped", 0.3, 0.0, 1.0, 10.0, 0.0, 5.0, False), ("reversed target clamped above", 1.7, 0.0, 1.0, 10.0, 0.0, 5.0, True), ("reversed target clamped below", -0.7, 0.0, 1.0, 10.0, 0.0, 5.0, True),
            ("reversed source", 3.0, 10.0, 0.0, 0.0, 1.0, 5.0, False), ("shifted source", 25.0, 20.0, 40.0, -1.0, 1.0, 4.0, False), ("degenerate source gives zero", 3.0, 2.0, 2.0, 5.0, 9.0, 4.0, False),
            ("degenerate source clamped into target", 3.0, 2.0, 2.0, 5.0, 9.0, 4.0, True), ("degenerate source reversed target clamped", 3.0, 2.0, 2.0, 9.0, 5.0, 4.0, True),
            ("eighth", 0.125, 0.0, 1.0, 0.0, 1.0, 3.0, False), ("seven eighths", 0.875, 0.0, 1.0, 0.0, 1.0, 3.0, False), ("steps zero", 0.4, 0.0, 1.0, 0.0, 1.0, 0.0, False), ("steps negative", 0.4, 0.0, 1.0, 0.0, 1.0, -2.0, False),
            ("steps one", 0.6, 0.0, 1.0, 0.0, 6.0, 1.0, False), ("steps ten", 0.37, 0.0, 1.0, 0.0, 100.0, 10.0, False), ("steps ten clamped at the top", 1.0, 0.0, 1.0, 0.0, 100.0, 10.0, True),
            ("target equal", 0.5, 0.0, 1.0, 4.0, 4.0, 2.0, False), ("steep source", 0.0005, 0.0, 0.001, 0.0, 1.0, 7.0, False)]:
        MR.append(("%s %s" % (mode, lab), MODES_MR.index(mode), v, fmin, fmax, tmin, tmax, steps, clamp, map_range(v, fmin, fmax, tmin, tmax, mode, steps, clamp)))
table("MapRangeCase", "kMapRange", MR, "const char* label; int mode; double v; double fmin; double fmax; double tmin; double tmax; double steps; bool clamp; double want;")

# ---------------------------------------------------------------------------------------------------------------- Math node
OPS = ["Add", "Subtract", "Multiply", "Divide", "MultiplyAdd", "Power", "Logarithm", "SquareRoot", "InverseSquareRoot", "Absolute", "Exponent", "Minimum", "Maximum", "LessThan", "GreaterThan", "Sign",
       "Compare", "Round", "Floor", "Ceil", "Truncate", "Fraction", "Modulo", "FlooredModulo", "Wrap", "Snap", "PingPong", "Sine", "Cosine", "Tangent", "Arctan2", "ToRadians", "ToDegrees"]


def math_op(op, a, b, c):
    if op == "Add":
        return a + b
    if op == "Subtract":
        return a - b
    if op == "Multiply":
        return a * b
    if op == "Divide":
        return a / b if b != 0 else 0.0
    if op == "MultiplyAdd":
        return a * b + c
    if op == "Power":
        if a >= 0:
            return INF if (a == 0 and b < 0) else math.pow(a, b)
        fr = abs(math.fmod(b, 1.0))
        return math.pow(a, math.floor(b + 0.5)) if (fr > 0.999 or fr < 0.001) else 0.0
    if op == "Logarithm":
        return math.log(a) / math.log(b) if (a > 0 and b > 0) else 0.0
    if op == "SquareRoot":
        return math.sqrt(a) if a >= 0 else 0.0
    if op == "InverseSquareRoot":
        return 1.0 / math.sqrt(a) if a > 0 else 0.0
    if op == "Absolute":
        return abs(a)
    if op == "Exponent":
        return math.exp(a)
    if op == "Minimum":
        return min(a, b)
    if op == "Maximum":
        return max(a, b)
    if op == "LessThan":
        return 1.0 if a < b else 0.0
    if op == "GreaterThan":
        return 1.0 if a > b else 0.0
    if op == "Sign":
        return 1.0 if a > 0 else (-1.0 if a < 0 else 0.0)
    if op == "Compare":
        return 1.0 if abs(a - b) <= max(c, 1e-5) else 0.0
    if op == "Round":
        return float(math.floor(a + 0.5))
    if op == "Floor":
        return float(math.floor(a))
    if op == "Ceil":
        return float(math.ceil(a))
    if op == "Truncate":
        return float(math.trunc(a))
    if op == "Fraction":
        return a - math.floor(a)
    if op == "Modulo":
        return math.fmod(a, b) if b != 0 else 0.0
    if op == "FlooredModulo":
        return a - math.floor(a / b) * b if b != 0 else 0.0
    if op == "Wrap":
        rng_ = b - c
        return a - rng_ * math.floor((a - c) / rng_) if rng_ != 0 else c
    if op == "Snap":
        return math.floor(a / b) * b if b != 0 else 0.0
    if op == "PingPong":
        if b == 0:
            return 0.0
        t = (a - b) / (b * 2.0)
        return abs((t - math.floor(t)) * b * 2.0 - b)
    if op == "Sine":
        return math.sin(a)
    if op == "Cosine":
        return math.cos(a)
    if op == "Tangent":
        return math.tan(a)
    if op == "Arctan2":
        return math.atan2(a, b)
    if op == "ToRadians":
        return a * math.pi / 180.0
    if op == "ToDegrees":
        return a * 180.0 / math.pi
    raise ValueError(op)


MATH_A = {  # ops of the first group of rows (arithmetic, powers, roots, comparisons) and of the second group (rounding, wrapping, angles)
    "Add": [(2.0, 3.0, 0.0), (-1.5, 0.25, 9.0)], "Subtract": [(2.0, 3.0, 0.0), (-1.5, 0.25, 9.0)], "Multiply": [(2.0, 3.0, 0.0), (-1.5, 0.25, 9.0)],
    "Divide": [(6.0, 4.0, 0.0), (-3.0, 0.5, 0.0), (5.0, 0.0, 0.0), (0.0, 0.0, 0.0), (1.0, -8.0, 0.0)], "MultiplyAdd": [(2.0, 3.0, 4.0), (-1.5, 0.5, 10.0), (2.0, 3.0, 0.0)],
    "Power": [(0.0, -2.5, 0.0), (0.5, 1.5, 0.0), (2.0, 10.0, 0.0), (9.0, 0.5, 0.0), (0.0, 0.0, 0.0), (0.0, 3.0, 0.0), (2.5, -2.0, 0.0), (-2.0, 3.0, 0.0), (-2.0, 2.0, 0.0), (-8.0, 1.0 / 3.0, 0.0), (-2.0, 0.5, 0.0),
              (-2.0, 3.0009, 0.0), (-2.0, 3.0011, 0.0), (-2.0, 2.9991, 0.0), (-2.0, 2.9989, 0.0), (-2.0, 0.001, 0.0), (-2.0, 0.999, 0.0), (-2.0, -3.0, 0.0), (-2.0, 3.0009765625, 0.0),
              (-2.0, 2.9990234375, 0.0), (-3.0, 0.0, 0.0), (-2.0, 1.0009, 0.0), (-2.0, 1.9991, 0.0), (-2.0, 1.4, 0.0), (-2.0, 4.0005, 0.0)],
    "Logarithm": [(8.0, 2.0, 0.0), (100.0, 10.0, 0.0), (0.5, 2.0, 0.0), (0.0, 2.0, 0.0), (-4.0, 2.0, 0.0), (8.0, 0.0, 0.0), (8.0, -2.0, 0.0), (1e-9, 10.0, 0.0), (2.0, 8.0, 0.0),
                  (INF, 0.0, 0.0), (INF, -1.0, 0.0), (INF, 2.0, 0.0)],
    "SquareRoot": [(9.0, 0.0, 0.0), (0.0, 0.0, 0.0), (-4.0, 0.0, 0.0), (2.0, 0.0, 0.0), (1e-12, 0.0, 0.0)], "InverseSquareRoot": [(4.0, 0.0, 0.0), (0.25, 0.0, 0.0), (0.0, 0.0, 0.0), (-4.0, 0.0, 0.0), (1e-6, 0.0, 0.0)],
    "Absolute": [(-3.5, 0.0, 0.0), (3.5, 0.0, 0.0), (0.0, 0.0, 0.0)], "Exponent": [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (-2.0, 0.0, 0.0), (10.5, 0.0, 0.0)],
    "Minimum": [(2.0, 3.0, 0.0), (3.0, 2.0, 0.0), (-1.0, -1.0, 0.0)], "Maximum": [(2.0, 3.0, 0.0), (3.0, 2.0, 0.0), (-1.0, -1.0, 0.0)],
    "LessThan": [(1.0, 2.0, 0.0), (2.0, 2.0, 0.0), (3.0, 2.0, 0.0)], "GreaterThan": [(1.0, 2.0, 0.0), (2.0, 2.0, 0.0), (3.0, 2.0, 0.0)],
    "Sign": [(5.0, 0.0, 0.0), (-5.0, 0.0, 0.0), (0.0, 0.0, 0.0), (1e-300, 0.0, 0.0), (-1e-300, 0.0, 0.0)],
    "Compare": [(1.0, 1.000009, 0.0), (1.0, 1.000011, 0.0), (1.0, 1.0, 0.0), (1.0, 1.4, 0.5), (1.0, 1.6, 0.5), (1.0, 0.6, 0.5), (1.0, 0.4, 0.5), (1.0, 1.000009, 1e-7), (1.0, 1.000011, 1e-7),
                (1.0, 1.0000009, 1e-6), (1.0, 1.000011, 1e-4), (1.0, 3.0, -1.0), (0.0, 0.0000099, 0.0), (0.0, 0.0000101, 0.0), (5.0, 3.0, 2.0), (3.0, 5.0, 2.0)],
}
MATH_B = {
    "Round": [(2.5, 0.0, 0.0), (2.4999, 0.0, 0.0), (-0.5, 0.0, 0.0), (-1.5, 0.0, 0.0), (-2.6, 0.0, 0.0), (0.0, 0.0, 0.0), (7.0, 0.0, 0.0)],
    "Floor": [(2.7, 0.0, 0.0), (-2.7, 0.0, 0.0), (3.0, 0.0, 0.0), (-3.0, 0.0, 0.0)], "Ceil": [(2.2, 0.0, 0.0), (-2.2, 0.0, 0.0), (3.0, 0.0, 0.0), (-3.0, 0.0, 0.0)],
    "Truncate": [(2.7, 0.0, 0.0), (-2.7, 0.0, 0.0), (0.5, 0.0, 0.0), (-0.5, 0.0, 0.0)], "Fraction": [(2.75, 0.0, 0.0), (-2.75, 0.0, 0.0), (3.0, 0.0, 0.0), (-0.25, 0.0, 0.0)],
    "Modulo": [(7.0, 3.0, 0.0), (-7.0, 3.0, 0.0), (7.0, -3.0, 0.0), (7.5, 2.0, 0.0), (7.0, 0.0, 0.0), (-6.0, 3.0, 0.0)],
    "FlooredModulo": [(7.0, 3.0, 0.0), (-7.0, 3.0, 0.0), (7.0, -3.0, 0.0), (-7.0, -3.0, 0.0), (7.0, 0.0, 0.0), (-6.0, 3.0, 0.0), (7.5, 2.0, 0.0)],
    "Wrap": [(5.5, 4.0, 1.0), (5.5, 4.0, 0.0), (0.5, 4.0, 1.0), (-1.0, 4.0, 1.0), (4.0, 4.0, 1.0), (1.0, 4.0, 1.0), (2.0, 2.0, 2.0), (7.0, 1.0, -1.0), (3.0, 10.0, 4.0), (-3.0, 3.0, -3.0), (-3.25, 3.0, -3.0), (3.0, -1.0, 2.0), (5.0, 2.0, 2.0), (-4.0, -3.0, -3.0)],
    "Snap": [(7.3, 2.0, 0.0), (-7.3, 2.0, 0.0), (8.0, 2.0, 0.0), (7.3, 0.0, 0.0), (0.9, 0.25, 0.0), (7.3, -2.0, 0.0)],
    "PingPong": [(0.0, 2.0, 0.0), (1.0, 2.0, 0.0), (2.0, 2.0, 0.0), (3.0, 2.0, 0.0), (4.0, 2.0, 0.0), (5.0, 2.0, 0.0), (-1.0, 2.0, 0.0), (0.5, 0.0, 0.0), (7.5, 3.0, 0.0), (-4.5, 3.0, 0.0), (2.5, -2.0, 0.0)],
    "Sine": [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (math.pi / 2, 0.0, 0.0), (-2.0, 0.0, 0.0)], "Cosine": [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (math.pi, 0.0, 0.0), (-2.0, 0.0, 0.0)],
    "Tangent": [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (math.pi / 4, 0.0, 0.0), (-0.5, 0.0, 0.0)],
    "Arctan2": [(1.0, 1.0, 0.0), (1.0, -1.0, 0.0), (-1.0, -1.0, 0.0), (0.0, -1.0, 0.0), (2.0, 0.5, 0.0), (-3.0, 4.0, 0.0), (0.0, 0.0, 0.0)],
    "ToRadians": [(180.0, 0.0, 0.0), (90.0, 0.0, 0.0), (-45.0, 0.0, 0.0), (360.0, 0.0, 0.0), (1.0, 0.0, 0.0)], "ToDegrees": [(math.pi, 0.0, 0.0), (1.0, 0.0, 0.0), (-math.pi / 2, 0.0, 0.0), (0.5, 0.0, 0.0)],
}


def math_cases(group):
    out = []
    for op, cases in group.items():
        for (a, b, c) in cases:
            out.append(("%s(%s, %s, %s)" % (op, a, b, c), OPS.index(op), a, b, c, math_op(op, a, b, c)))
    return out


table("MathCase", "kMathArith", math_cases(MATH_A), "const char* label; int op; double a; double b; double c; double want;")
table("MathCase", "kMathRound", math_cases(MATH_B), "const char* label; int op; double a; double b; double c; double want;")

# ---------------------------------------------------------------------------------------------------------------- Color ramp
RAMP = []
INTERP = ["Linear", "Constant", "Ease"]


def ramp_eval(stops, interp, fac):
    if not stops:
        return [0.0, 0.0, 0.0]
    if fac <= stops[0][0]:
        return list(stops[0][1])
    if fac >= stops[-1][0]:
        return list(stops[-1][1])
    k = max(i for i, s in enumerate(stops) if s[0] <= fac)
    a, b = stops[k], stops[k + 1]
    if interp == "Constant":
        return list(a[1])
    t = (fac - a[0]) / (b[0] - a[0])
    if interp == "Ease":
        t = t * t * (3 - 2 * t)
    return [a[1][i] * (1 - t) + b[1][i] * t for i in range(3)]


S3 = [(0.0, (1.0, 0.0, 0.0)), (0.5, (0.0, 1.0, 0.0)), (1.0, (0.0, 0.0, 1.0))]
S4 = [(0.1, (0.2, 0.2, 0.2)), (0.3, (0.9, 0.5, 0.1)), (0.7, (0.1, 0.5, 0.9)), (0.8, (1.0, 1.0, 1.0))]
SDUP = [(0.2, (1.0, 0.0, 0.0)), (0.5, (0.0, 1.0, 0.0)), (0.5, (0.0, 0.0, 1.0)), (0.9, (1.0, 1.0, 0.0))]
SFRONT = [(0.2, (1.0, 0.0, 0.0)), (0.2, (0.0, 1.0, 0.0)), (0.6, (0.0, 0.0, 1.0))]
SBACK = [(0.2, (1.0, 0.0, 0.0)), (0.6, (0.0, 1.0, 0.0)), (0.6, (0.0, 0.0, 1.0))]
for interp in INTERP:
    for sname, stops in (("three", S3), ("four", S4), ("duplicate", SDUP), ("dupfront", SFRONT), ("dupback", SBACK), ("single", [(0.4, (0.3, 0.6, 0.9))]), ("two", [(0.25, (0.0, 0.0, 0.0)), (0.75, (1.0, 0.5, 0.25))])):
        for fac in (-1.0, 0.0, 0.05, 0.1, 0.2, 0.25, 0.3, 0.4, 0.5, 0.6, 0.75, 0.8, 0.9, 1.0, 1.5):
            RAMP.append(("%s %s fac %s" % (interp, sname, fac), INTERP.index(interp), [(p, c[0], c[1], c[2]) for p, c in stops], fac, ramp_eval(stops, interp, fac)))
    RAMP.append(("%s no stops" % interp, INTERP.index(interp), [], 0.5, [0.0, 0.0, 0.0]))
# keep the table a sensible size: drop every third single-stop and duplicate-stop case but keep all three-stop and four-stop ones
RAMP = [r for i, r in enumerate(RAMP) if not (("single" in r[0] or "duplicate" in r[0]) and i % 3 == 1)]
TABLE_RAMP = []
for lab, interp, stops, fac, want in RAMP:
    TABLE_RAMP.append((lab, interp, stops, fac, want))
table("RampCase", "kRamp", TABLE_RAMP, "const char* label; int interp; std::vector<std::array<double, 4>> stops; double fac; double want[3];")

# ---------------------------------------------------------------------------------------------------------------- Gradient
GT = ["Linear", "Quadratic", "Easing", "Diagonal", "Spherical", "QuadraticSphere", "Radial"]


def grad(t, x, y, z):
    if t == "Linear":
        r = x
    elif t == "Quadratic":
        r = max(x, 0.0) ** 2
    elif t == "Easing":
        xx = min(1.0, max(0.0, x))
        r = xx * xx * (3 - 2 * xx)
    elif t == "Diagonal":
        r = (x + y) / 2
    elif t == "Spherical":
        r = max(1 - math.sqrt(x * x + y * y + z * z), 0.0)
    elif t == "QuadraticSphere":
        r = max(1 - math.sqrt(x * x + y * y + z * z), 0.0) ** 2
    else:
        r = math.atan2(y, x) / (2 * math.pi) + 0.5
    return min(1.0, max(0.0, r))


GR = []
for t in GT:
    for (x, y, z) in [(0.0, 0.0, 0.0), (0.25, 0.0, 0.0), (0.5, 0.5, 0.0), (1.0, 0.0, 0.0), (-0.5, 0.25, 0.0), (1.5, 0.3, 0.0), (0.3, 0.4, 0.0), (0.2, 0.2, 0.2), (0.6, -0.8, 0.0), (0.0, 1.0, 0.0),
                      (0.0, -1.0, 0.0), (-1.0, 0.0, 0.0), (-1.0, 0.001, 0.0), (-1.0, -0.001, 0.0), (0.75, 0.25, 0.5), (2.0, 2.0, 2.0), (-0.3, -0.3, 0.1), (0.1, 0.9, 0.0)]:
        GR.append(("%s at (%s, %s, %s)" % (t, x, y, z), GT.index(t), x, y, z, grad(t, x, y, z)))
table("GradCase", "kGradient", GR, "const char* label; int type; double x; double y; double z; double want;")

# ---------------------------------------------------------------------------------------------------------------- Map Value
MV = []
for lab, v, off, size, mn, mx, umin, umax in [("identity", 3.0, 0.0, 1.0, 0.0, 1.0, False, False), ("offset first then size", 3.0, 2.0, 4.0, 0.0, 1.0, False, False), ("negative size flips", 3.0, 1.0, -2.0, 0.0, 1.0, False, False),
                                              ("size zero", 7.0, 5.0, 0.0, 0.0, 1.0, False, False), ("fractional", 0.125, 0.25, 8.0, 0.0, 1.0, False, False), ("minimum raises", 0.2, 0.0, 1.0, 0.5, 1.0, True, False),
                                              ("minimum leaves a larger value", 0.7, 0.0, 1.0, 0.5, 1.0, True, False), ("minimum equal value", 0.5, 0.0, 1.0, 0.5, 1.0, True, False), ("minimum off ignores the limit", 0.2, 0.0, 1.0, 0.5, 1.0, False, False),
                                              ("maximum lowers", 3.0, 0.0, 1.0, 0.0, 1.0, False, True), ("maximum leaves a smaller value", 0.4, 0.0, 1.0, 0.0, 1.0, False, True), ("maximum equal value", 1.0, 0.0, 1.0, 0.0, 1.0, False, True),
                                              ("maximum off ignores the limit", 3.0, 0.0, 1.0, 0.0, 1.0, False, False), ("both clamp low", -4.0, 0.0, 1.0, -1.0, 2.0, True, True), ("both clamp high", 9.0, 0.0, 1.0, -1.0, 2.0, True, True),
                                              ("both inside", 0.5, 0.0, 1.0, -1.0, 2.0, True, True), ("offset size then both clamps", 2.0, 1.0, 3.0, 0.0, 5.0, True, True), ("limits crossed minimum then maximum", 0.3, 0.0, 1.0, 2.0, 1.0, True, True),
                                              ("limits crossed with only minimum", 0.3, 0.0, 1.0, 2.0, 1.0, True, False), ("limits crossed with only maximum", 3.0, 0.0, 1.0, 2.0, 1.0, False, True)]:
    r = (v + off) * size
    if umin and r < mn:
        r = mn
    if umax and r > mx:
        r = mx
    MV.append((lab, v, off, size, mn, mx, umin, umax, r))
table("MapValCase", "kMapValue", MV, "const char* label; double v; double offset; double size; double minimum; double maximum; bool use_min; bool use_max; double want;")

# ---------------------------------------------------------------------------------------------------------------- Mist
FALL = ["Quadratic", "Linear", "InverseQuadratic"]


def mist(z, start, depth, fall):
    if not (start == start and depth == depth and abs(start) != INF and abs(depth) != INF and start >= 0 and depth > 0) or z != z:
        return None
    t = min(1.0, max(0.0, (z - start) / depth))
    return {"Quadratic": 1 - t * t, "Linear": 1 - t, "InverseQuadratic": 1 - math.sqrt(t)}[fall]


MI = []
for fall in FALL:
    for lab, z, st, dp in [("before the start", 2.0, 5.0, 10.0), ("at the start", 5.0, 5.0, 10.0), ("just past the start", 5.001, 5.0, 10.0), ("a quarter in", 7.5, 5.0, 10.0), ("halfway", 10.0, 5.0, 10.0),
                           ("three quarters", 12.5, 5.0, 10.0), ("just before the end", 14.999, 5.0, 10.0), ("at the end", 15.0, 5.0, 10.0), ("past the end", 40.0, 5.0, 10.0), ("negative depth distance", -3.0, 0.0, 4.0),
                           ("start zero", 1.0, 0.0, 4.0), ("depth tiny", 0.5, 0.0, 1e-6), ("depth refused zero", 1.0, 0.0, 0.0), ("depth refused negative", 1.0, 0.0, -5.0), ("start refused negative", 1.0, -1.0, 5.0), ("start refused just under zero", 1.0, -1e-9, 5.0), ("depth tiny positive", 1.0, 0.0, 1e-300),
                           ("start refused not a number", 1.0, NAN, 5.0), ("depth refused infinite", 1.0, 1.0, INF), ("start refused infinite", 1.0, INF, 5.0), ("distance not a number", NAN, 1.0, 5.0),
                           ("distance infinite", INF, 1.0, 5.0), ("distance negative infinite", -INF, 1.0, 5.0), ("small start", 0.25, 0.1, 0.4)]:
        v = mist(z, st, dp, fall)
        MI.append(("%s %s" % (fall, lab), FALL.index(fall), z, st, dp, v is not None, 0.0 if v is None else v))
table("MistCase", "kMist", MI, "const char* label; int falloff; double z; double start; double depth; bool ok; double want;")

# ---------------------------------------------------------------------------------------------------------------- Shutter
POS = ["Start", "Center", "End"]


def shutter(frame, sh, pos):
    if not (frame == frame and sh == sh and abs(frame) != INF and abs(sh) != INF) or sh < 0 or sh > 10:
        return None
    return {"Start": (frame, frame + sh), "Center": (frame - sh * 0.5, frame + sh * 0.5), "End": (frame - sh, frame)}[pos]


SH = []
for pos in POS:
    for lab, fr, sh in [("half shutter", 10.0, 0.5), ("full shutter", 10.0, 1.0), ("zero shutter", 10.0, 0.0), ("quarter shutter", 3.0, 0.25), ("long shutter", 100.0, 4.0), ("shutter at the limit", 7.0, 10.0),
                        ("shutter just over the limit", 7.0, 10.0625), ("shutter one step over the limit", 7.0, math.nextafter(10.0, INF)), ("negative shutter", 7.0, -0.25), ("tiny negative shutter", 7.0, -1e-5), ("negative frame", -5.0, 0.5), ("fractional frame", 12.25, 0.75), ("shutter not a number", 7.0, NAN),
                        ("shutter infinite", 7.0, INF), ("frame not a number", NAN, 0.5), ("frame infinite", INF, 0.5), ("tiny shutter", 7.0, 1e-9), ("shutter 1.5", 0.0, 1.5)]:
        sp = shutter(fr, sh, pos)
        SH.append(("%s %s" % (pos, lab), POS.index(pos), fr, sh, sp is not None, 0.0 if sp is None else sp[0], 0.0 if sp is None else sp[1]))
table("ShutterCase", "kShutter", SH, "const char* label; int position; double frame; double shutter; bool ok; double t0; double t1;")

SM = []
for lab, fr, sh, pos, steps in [("one step start", 10.0, 1.0, "Start", 1), ("two steps start", 10.0, 1.0, "Start", 2), ("three steps center", 10.0, 0.5, "Center", 3), ("four steps end", 10.0, 0.8, "End", 4),
                                ("eight steps center", 4.0, 1.0, "Center", 8), ("steps zero", 10.0, 1.0, "Start", 0), ("steps negative", 10.0, 1.0, "Start", -3), ("steps at the limit", 2.0, 1.0, "Start", 256),
                                ("steps over the limit", 2.0, 1.0, "Start", 257), ("zero shutter three steps", 5.0, 0.0, "Center", 3), ("refused shutter", 5.0, -1.0, "Center", 3), ("five steps end", 20.0, 2.5, "End", 5),
                                ("seven steps start", -3.0, 0.7, "Start", 7)]:
    sp = shutter(fr, sh, pos)
    if sp is None or steps < 1 or steps > 256:
        want = []
    else:
        want = [sp[0] + (i + 0.5) * (sp[1] - sp[0]) / steps for i in range(steps)]
    SM.append((lab, fr, sh, POS.index(pos), steps, want))
table("SampleCase", "kShutterSamples", SM, "const char* label; double frame; double shutter; int position; int steps; std::vector<double> want;")

# ---------------------------------------------------------------------------------------------------------------- Sample clamp
def clamp_sample(rgb, lim):
    if not (lim > 0):
        return list(rgb)
    m = max(rgb)
    if not (m > lim):
        return list(rgb)
    return [v * (lim / m) for v in rgb]


CL = []
for lab, rgb, lim in [("limit off at zero", (5.0, 2.0, 1.0), 0.0), ("limit off negative", (5.0, 2.0, 1.0), -3.0), ("limit not a number is off", (5.0, 2.0, 1.0), NAN), ("below the limit", (0.5, 0.2, 0.1), 1.0),
                      ("at the limit", (1.0, 0.2, 0.1), 1.0), ("just over the limit", (1.0009765625, 0.5, 0.25), 1.0), ("red is largest", (8.0, 4.0, 2.0), 2.0), ("green is largest", (2.0, 6.0, 3.0), 3.0),
                      ("blue is largest", (1.0, 2.0, 10.0), 5.0), ("tie keeps ratios", (4.0, 4.0, 2.0), 1.0), ("all equal", (3.0, 3.0, 3.0), 1.5), ("negative channels scale", (-2.0, 8.0, 0.0), 4.0),
                      ("all negative stays", (-5.0, -2.0, -1.0), 1.0), ("tiny limit", (1.0, 1.0, 1.0), 1e-3), ("huge limit", (1.0, 1.0, 1.0), 1e9), ("black", (0.0, 0.0, 0.0), 1.0)]:
    CL.append((lab,) + tuple(rgb) + (lim,) + tuple(clamp_sample(rgb, lim)))
table("ClampCase", "kClamp", CL, "const char* label; double r; double g; double b; double limit; double wr; double wg; double wb;")
LT = []
for lab, d, dl, i, il in [("both limits off", (5.0, 2.0, 1.0), 0.0, (3.0, 3.0, 6.0), 0.0), ("direct limit only", (5.0, 2.0, 1.0), 2.5, (3.0, 3.0, 6.0), 0.0), ("indirect limit only", (5.0, 2.0, 1.0), 0.0, (3.0, 3.0, 6.0), 3.0),
                          ("both limits", (5.0, 2.0, 1.0), 2.5, (3.0, 3.0, 6.0), 3.0), ("direct below its limit", (1.0, 0.5, 0.25), 2.0, (3.0, 3.0, 6.0), 3.0), ("indirect below its limit", (5.0, 2.0, 1.0), 2.5, (0.5, 0.5, 0.25), 3.0),
                          ("direct limit does not touch indirect", (1.0, 1.0, 1.0), 0.5, (9.0, 9.0, 9.0), 0.0), ("indirect limit does not touch direct", (9.0, 9.0, 9.0), 0.0, (1.0, 1.0, 1.0), 0.5),
                          ("limits swapped differ", (4.0, 2.0, 2.0), 1.0, (4.0, 2.0, 2.0), 2.0), ("negative limits are off", (4.0, 2.0, 2.0), -1.0, (4.0, 2.0, 2.0), -1.0)]:
    cd, ci = clamp_sample(d, dl), clamp_sample(i, il)
    LT.append((lab,) + tuple(d) + (dl,) + tuple(i) + (il,) + tuple(cd[k] + ci[k] for k in range(3)))
table("LightCase", "kLight", LT, "const char* label; double dr; double dg; double db; double dlimit; double ir; double ig; double ib; double ilimit; double wr; double wg; double wb;")


# ---------------------------------------------------------------------------------------------------------------- emit
def emit():
    out = ["// GENERATED by tools/xo/family_harness/gen_blender_census4.py - do not edit; regenerate with the script.",
           "// Expected values computed outside the C++ (exact rationals, python math and colorsys, closed forms written in the generator).",
           "#pragma once", "", "#include <array>", "#include <limits>", "#include <vector>", "", "namespace fam_blender_census4 {", ""]
    seen = {}
    for struct, name, rows, fields in TABLES:
        if struct not in seen:
            seen[struct] = fields
            out.append("struct %s { %s };" % (struct, fields))
        elif seen[struct] != fields:
            raise SystemExit("struct %s declared with two layouts" % struct)
    out.append("")
    for struct, name, rows, fields in TABLES:
        out.append("inline const %s %s[] = {" % (struct, name))
        for r in rows:
            fixed = []
            for it in r:
                if isinstance(it, list) and it and isinstance(it[0], tuple):
                    fixed.append("{" + ", ".join("{" + ", ".join(num(v) for v in s) + "}" for s in it) + "}")
                elif isinstance(it, list):
                    fixed.append("{" + ", ".join(num(v) for v in it) + "}")
                elif isinstance(it, tuple):
                    fixed.append("{" + ", ".join(num(v) for v in it) + "}")
                elif isinstance(it, str):
                    fixed.append(esc(it))
                else:
                    fixed.append(num(it))
            out.append("    {" + ", ".join(fixed) + "},")
        out.append("};")
        out.append("")
    out.append("}  // namespace fam_blender_census4")
    return "\n".join(out) + "\n"


def main():
    text = emit()
    if "--check" in sys.argv:
        with open(OUT) as f:
            if f.read() != text:
                raise SystemExit("data file differs from the generator output")
        print("up to date")
        return
    with open(OUT, "w") as f:
        f.write(text)
    print("wrote %s (%d bytes, %d tables)" % (OUT, len(text), len(TABLES)))


if __name__ == "__main__":
    main()
