#!/usr/bin/env python3
"""Statistics-only analysis of Enscape export images (Observer side, our own tooling, standard library only).

Reads the images named <case id>__<camera>__f<k>.<ext> that run_enscape_here.py exported into an image folder OUTSIDE the repository,
and writes ONE JSON record per case and camera with numbers only: region-of-interest mean and spread in linear light, run-to-run spread over
the N frames, sub-pixel edge crossings with 10-90 percent transition widths, and peak / full-width-at-half-maximum of line transects.
No image, thumbnail or pixel dump is ever written. Refuses to read a folder that is inside a git working tree.

Readers: PNG (8 and 16 bit, grey/RGB/RGBA, not interlaced), binary PPM (P6), PFM (float). OpenEXR through the optional `OpenEXR` module if present.
Encoding: 8/16-bit files are decoded with the sRGB transfer function and the record says encoding="srgb_assumed" together with the mean raw
code, so that the tone curve can be measured from the grey ramp instead of assumed. Float files are taken as linear.

  python3 -I analyse_enscape.py --cases cases_enscape.jsonl --images D:\\d8_enscape_images --out golden/enscape-<build>-<date>.jsonl --build "<version typed by the owner>"
"""
import argparse, json, math, os, struct, sys, zlib

REC709 = (0.2126, 0.7152, 0.0722)


# ---------------------------------------------------------------------------------------------- image readers
class Image:
    """Width, height, channel count, and a pixel getter returning raw floats in 0..1 (codes) or linear floats (float files)."""
    def __init__(self, w, h, ch, getter, encoding):
        self.w, self.h, self.ch, self.get, self.encoding = w, h, ch, getter, encoding


def _unfilter(raw, w, h, bpp, stride):
    rows, prev = [], bytearray(stride)
    pos = 0
    for _ in range(h):
        ft = raw[pos]
        cur = bytearray(raw[pos + 1:pos + 1 + stride])
        pos += 1 + stride
        if ft == 1:
            for i in range(bpp, stride):
                cur[i] = (cur[i] + cur[i - bpp]) & 255
        elif ft == 2:
            for i in range(stride):
                cur[i] = (cur[i] + prev[i]) & 255
        elif ft == 3:
            for i in range(stride):
                left = cur[i - bpp] if i >= bpp else 0
                cur[i] = (cur[i] + ((left + prev[i]) >> 1)) & 255
        elif ft == 4:
            for i in range(stride):
                a = cur[i - bpp] if i >= bpp else 0
                b = prev[i]
                c = prev[i - bpp] if i >= bpp else 0
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                pr = a if (pa <= pb and pa <= pc) else (b if pb <= pc else c)
                cur[i] = (cur[i] + pr) & 255
        elif ft != 0:
            raise ValueError("bad PNG filter type %d" % ft)
        rows.append(cur)
        prev = cur
    return rows


def read_png(path):
    data = open(path, "rb").read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("not a PNG")
    pos, idat, hdr = 8, b"", None
    while pos < len(data):
        ln, typ = struct.unpack(">I4s", data[pos:pos + 8])
        body = data[pos + 8:pos + 8 + ln]
        pos += 12 + ln
        if typ == b"IHDR":
            hdr = struct.unpack(">IIBBBBB", body)
        elif typ == b"IDAT":
            idat += body
        elif typ == b"IEND":
            break
    w, h, depth, ctype, _, _, interlace = hdr
    if interlace or ctype == 3 or depth not in (8, 16):
        raise ValueError("unsupported PNG variant (need non-interlaced, non-palette, 8 or 16 bit)")
    ch = {0: 1, 2: 3, 4: 2, 6: 4}[ctype]
    bps = depth // 8
    bpp = ch * bps
    rows = _unfilter(zlib.decompress(idat), w, h, bpp, w * bpp)
    maxv = 255.0 if depth == 8 else 65535.0

    def get(x, y):
        r = rows[y]
        o = x * bpp
        if bps == 1:
            vals = [r[o + k] for k in range(ch)]
        else:
            vals = [(r[o + 2 * k] << 8) | r[o + 2 * k + 1] for k in range(ch)]
        vals = [v / maxv for v in vals]
        if ch == 1:
            return (vals[0], vals[0], vals[0])
        if ch == 2:
            return (vals[0], vals[0], vals[0])
        return (vals[0], vals[1], vals[2])
    return Image(w, h, ch, get, "srgb_assumed")


def read_ppm(path):
    d = open(path, "rb").read()
    toks, pos = [], 2
    while len(toks) < 3:
        while d[pos:pos + 1].isspace():
            pos += 1
        if d[pos:pos + 1] == b"#":
            while d[pos:pos + 1] != b"\n":
                pos += 1
            continue
        e = pos
        while not d[e:e + 1].isspace():
            e += 1
        toks.append(int(d[pos:e]))
        pos = e
    pos += 1
    w, h, mx = toks
    bps = 1 if mx < 256 else 2

    def get(x, y):
        o = pos + (y * w + x) * 3 * bps
        if bps == 1:
            return tuple(d[o + k] / float(mx) for k in range(3))
        return tuple(((d[o + 2 * k] << 8) | d[o + 2 * k + 1]) / float(mx) for k in range(3))
    return Image(w, h, 3, get, "srgb_assumed")


def read_pfm(path):
    d = open(path, "rb").read()
    parts, pos = [], 0
    while len(parts) < 4:
        e = pos
        while not d[e:e + 1].isspace():
            e += 1
        parts.append(d[pos:e])
        pos = e + 1
    kind, w, h, scale = parts[0], int(parts[1]), int(parts[2]), float(parts[3])
    ch = 3 if kind == b"PF" else 1
    fmt = ("<" if scale < 0 else ">") + "f"

    def get(x, y):
        o = pos + (((h - 1 - y) * w + x) * ch) * 4
        v = [struct.unpack_from(fmt, d, o + 4 * k)[0] for k in range(ch)]
        return (v[0], v[0], v[0]) if ch == 1 else (v[0], v[1], v[2])
    return Image(w, h, ch, get, "linear_float")


def read_exr(path):
    try:
        import OpenEXR, Imath  # noqa: F401
    except ImportError:
        raise ValueError("EXR needs the optional OpenEXR module; export PNG 16 bit or PFM instead, or install the module")
    f = OpenEXR.InputFile(path)
    dw = f.header()["dataWindow"]
    w, h = dw.max.x - dw.min.x + 1, dw.max.y - dw.min.y + 1
    import array
    pt = Imath.PixelType(Imath.PixelType.FLOAT)
    chans = [array.array("f", f.channel(c, pt)) for c in ("R", "G", "B")]
    return Image(w, h, 3, lambda x, y: tuple(c[y * w + x] for c in chans), "linear_float")


def read_image(path):
    ext = os.path.splitext(path)[1].lower()
    return {".png": read_png, ".ppm": read_ppm, ".pfm": read_pfm, ".exr": read_exr}[ext](path)


# ---------------------------------------------------------------------------------------------- statistics
def srgb_dec(c):
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def lin_luma(img, x, y):
    r, g, b = img.get(x, y)
    if img.encoding == "srgb_assumed":
        r, g, b = srgb_dec(r), srgb_dec(g), srgb_dec(b)
    return REC709[0] * r + REC709[1] * g + REC709[2] * b


def code_luma(img, x, y):
    r, g, b = img.get(x, y)
    return REC709[0] * r + REC709[1] * g + REC709[2] * b


def mean_std(xs):
    n = len(xs)
    m = sum(xs) / n
    v = sum((x - m) ** 2 for x in xs) / (n - 1) if n > 1 else 0.0
    return m, math.sqrt(v)


def roi_stats(img, r):
    x0, x1 = max(0, int(math.floor(r["x0"] * img.w))), min(img.w, int(math.ceil(r["x1"] * img.w)))
    y0, y1 = max(0, int(math.floor(r["y0"] * img.h))), min(img.h, int(math.ceil(r["y1"] * img.h)))
    if x1 <= x0 or y1 <= y0:
        raise ValueError("empty ROI " + r["name"])
    lin = [lin_luma(img, x, y) for y in range(y0, y1) for x in range(x0, x1)]
    code = [code_luma(img, x, y) for y in range(y0, y1) for x in range(x0, x1)]
    ml, sl = mean_std(lin)
    mc, _ = mean_std(code)
    return {"mean": ml, "spatial_std": sl, "mean_code": mc, "pixels": len(lin)}


def line_profile(img, t, thickness=3):
    """Mean linear luma along a scan line; t = {axis, at, a, b} in normalised coordinates."""
    if t["axis"] == "x":
        y = int(round(t["at"] * (img.h - 1)))
        ys = [min(img.h - 1, max(0, y + k)) for k in range(-(thickness // 2), thickness // 2 + 1)]
        xs = range(int(round(t["a"] * (img.w - 1))), int(round(t["b"] * (img.w - 1))) + 1)
        return [sum(lin_luma(img, x, yy) for yy in ys) / len(ys) for x in xs], xs.start
    x = int(round(t["at"] * (img.w - 1)))
    xs_ = [min(img.w - 1, max(0, x + k)) for k in range(-(thickness // 2), thickness // 2 + 1)]
    ys = range(int(round(t["a"] * (img.h - 1))), int(round(t["b"] * (img.h - 1))) + 1)
    return [sum(lin_luma(img, xx, y) for xx in xs_) / len(xs_) for y in ys], ys.start


def crossings(p, start):
    """Sub-pixel positions where the profile crosses the mid level between its low and high plateaus, with 10-90 percent transition widths."""
    lo, hi = min(p), max(p)
    if hi - lo < 1e-12:
        return []
    mid, l10, l90 = lo + 0.5 * (hi - lo), lo + 0.1 * (hi - lo), lo + 0.9 * (hi - lo)
    out = []
    for i in range(len(p) - 1):
        a, b = p[i], p[i + 1]
        if (a - mid) * (b - mid) < 0 or (a == mid and b != mid):
            pos = i + (mid - a) / (b - a)
            # walk outwards to the 10 and 90 percent levels
            rising = b > a
            lo_lvl, hi_lvl = (l10, l90) if rising else (l90, l10)
            j = i
            while j > 0 and (p[j] > lo_lvl if rising else p[j] < lo_lvl):
                j -= 1
            k = i + 1
            while k < len(p) - 1 and (p[k] < hi_lvl if rising else p[k] > hi_lvl):
                k += 1
            out.append((start + pos, float(k - j)))
    return out


def transect_stats(p, start):
    base = min(p)
    peak = max(p)
    i = p.index(peak)
    half = base + 0.5 * (peak - base)
    l = i
    while l > 0 and p[l] > half:
        l -= 1
    r = i
    while r < len(p) - 1 and p[r] > half:
        r += 1
    fwhm = float(r - l) if peak > base else 0.0
    return {"peak": peak, "peak_pos": start + i, "base": base, "fwhm_px": fwhm}


def across(vals):
    m, s = mean_std(vals)
    return {"mean": m, "run_std": s}


def analyse_group(case, cam, files):
    imgs = [read_image(f) for f in files]
    rec = {"id": case["id"], "camera": cam, "frames": len(imgs), "res": [imgs[0].w, imgs[0].h], "encoding": imgs[0].encoding, "rois": {}, "edges": {}, "transects": {}}
    for r in case["rois"]:
        if r["cam"] != cam:
            continue
        per = [roi_stats(im, r) for im in imgs]
        m = across([p["mean"] for p in per])
        rec["rois"][r["name"]] = {"mean": m["mean"], "run_std": m["run_std"], "spatial_std": sum(p["spatial_std"] for p in per) / len(per),
                                  "mean_code": sum(p["mean_code"] for p in per) / len(per), "pixels": per[0]["pixels"]}
    for e in case["edges"]:
        if e["cam"] != cam:
            continue
        per = [crossings(*line_profile(im, e)) for im in imgs]
        n = min(len(p) for p in per)
        rec["edges"][e["name"]] = {"count_per_frame": [len(p) for p in per],
                                   "positions_px": [across([p[i][0] for p in per]) for i in range(n)],
                                   "width_10_90_px": [across([p[i][1] for p in per]) for i in range(n)]}
    for t in case["transects"]:
        if t["cam"] != cam:
            continue
        per = [transect_stats(*line_profile(im, t)) for im in imgs]
        rec["transects"][t["name"]] = {k: across([p[k] for p in per]) for k in ("peak", "peak_pos", "base", "fwhm_px")}
    return rec


def round_floats(o):
    if isinstance(o, float):
        return float("%.9g" % o) if math.isfinite(o) else None
    if isinstance(o, list):
        return [round_floats(x) for x in o]
    if isinstance(o, dict):
        return {k: round_floats(v) for k, v in o.items()}
    return o


def inside_git_tree(path):
    p = os.path.abspath(path)
    while True:
        if os.path.exists(os.path.join(p, ".git")):
            return True
        q = os.path.dirname(p)
        if q == p:
            return False
        p = q


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument("--cases", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "cases_enscape.jsonl"))
    ap.add_argument("--images", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--build", required=True, help="program version string, typed by the owner")
    ap.add_argument("--only", default="")
    a = ap.parse_args(argv)
    if inside_git_tree(a.images):
        print("refusing: the image folder is inside a git working tree; images must never be committed", file=sys.stderr)
        return 2
    only = [s for s in a.only.split(",") if s]
    names = sorted(os.listdir(a.images))
    n_rec = n_missing = 0
    with open(a.out, "w", encoding="utf-8", newline="\n") as fout:
        for line in open(a.cases, encoding="utf-8"):
            if not line.strip():
                continue
            case = json.loads(line)
            if only and not any(case["id"].startswith(p) for p in only):
                continue
            for cm in case["cameras"]:
                pre = "%s__%s__f" % (case["id"], cm["name"])
                files = [os.path.join(a.images, n) for n in names if n.startswith(pre) and os.path.splitext(n)[1].lower() in (".png", ".ppm", ".pfm", ".exr")]
                if not files:
                    n_missing += 1
                    continue
                rec = analyse_group(case, cm["name"], files)
                rec["build"] = a.build[:200]
                fout.write(json.dumps(round_floats(rec), sort_keys=True, separators=(",", ":")) + "\n")
                n_rec += 1
    print("wrote %d statistic records to %s; %d case/camera groups had no images" % (n_rec, a.out, n_missing))
    return 0


if __name__ == "__main__":
    sys.exit(main())
