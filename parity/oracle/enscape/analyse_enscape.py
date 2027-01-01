"""Enscape Phase B kit: frame analyser (Observer tooling). Reads exported frames, keeps STATISTICS ONLY.

  python analyse_enscape.py --cases cases.jsonl --frames DIR --out golden.jsonl --gpu "NAME" --build "STRING"
  python analyse_enscape.py --determinism pass1.jsonl pass2.jsonl          (G5 check: flags values that move more than the run spread)
  python analyse_enscape.py --check golden.jsonl cases.jsonl               (schema check, no images needed)

Frames are DIR/<case id>_f<k>.png (k = 1..frames). Pixel values are 8-bit sRGB exports; they are decoded to linear light with the
standard sRGB transfer function (assumption recorded in every record as "decode": "srgb8"). Images are never copied into the repository.
Spread = standard deviation of the per-frame statistic over the frames of one pass.
"""
import argparse, json, math, os, sys
import numpy as np
from PIL import Image

ALLOWED = {"id", "build", "gpu", "frames", "decode", "ok", "error", "out", "ms", "tolerance"}


def to_linear(img):
    """8-bit sRGB arrays are decoded to linear light; floating-point arrays (OpenEXR) are already linear and pass through."""
    if np.issubdtype(img.dtype, np.floating):
        return img.astype(np.float64)
    c = img.astype(np.float64) / 255.0
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)


def luma(lin):
    return 0.2126 * lin[..., 0] + 0.7152 * lin[..., 1] + 0.0722 * lin[..., 2]


def load_frames(dirp, cid, n):
    out = []
    for k in range(1, n + 1):
        pe = os.path.join(dirp, "%s_f%d.exr" % (cid, k))
        if os.path.exists(pe):
            import OpenEXR
            out.append(np.asarray(OpenEXR.File(pe).channels()["RGB"].pixels))
            continue
        p = os.path.join(dirp, "%s_f%d.png" % (cid, k))
        im = Image.open(p).convert("RGB")
        out.append(np.asarray(im))
    return out


def agg(vals):
    a = np.asarray(vals, dtype=np.float64)
    return a.mean(axis=0), (a.std(axis=0, ddof=1) if len(a) > 1 else np.zeros_like(a.mean(axis=0)))


def r(x):
    if isinstance(x, (list, tuple)):
        return [r(v) for v in x]
    if isinstance(x, np.ndarray):
        return r(x.tolist())
    if isinstance(x, (np.floating, float)):
        return float("%.6g" % float(x))
    if isinstance(x, (np.integer,)):
        return int(x)
    return x


# ---------------------------------------------------------------- families
def tiles(c, frames):
    n = len(c["scene"].get("tiles") or c["scene"].get("mats"))
    H, W = frames[0].shape[:2]
    per_frame = []
    ext = []
    for fr in frames:
        L = luma(to_linear(fr))
        band = L[int(H * 0.45):int(H * 0.55), :].mean(axis=0)
        edge = max(8, int(W * 0.03))
        gc = np.concatenate([band[:edge], band[-edge:]])
        g0 = np.median(gc)
        mad = np.median(np.abs(gc - g0)) + 1e-6
        mask = band > g0 + max(6 * mad, 0.004)
        idx = np.nonzero(mask)[0]
        if len(idx) < n * 6:
            raise RuntimeError("NoStrip")
        left, right = int(idx[0]), int(idx[-1]) + 1
        ext.append((left, right))
        tw = (right - left) / float(n)
        cx0 = np.array([left + (i + 0.25) * tw for i in range(n)])
        cx1 = np.array([left + (i + 0.75) * tw for i in range(n)])
        ry0, ry1 = int(H / 2 - 0.25 * tw), int(H / 2 + 0.25 * tw)
        lin = to_linear(fr)
        rows = []
        for i in range(n):
            roi = lin[ry0:ry1, int(cx0[i]):int(cx1[i]), :].reshape(-1, 3)
            rows.append((roi.mean(axis=0), roi.std(axis=0)))
        per_frame.append(rows)
    tiles_out = []
    for i in range(n):
        m, s = agg([pf[i][0] for pf in per_frame])
        ps = np.mean([pf[i][1] for pf in per_frame], axis=0)
        y = float(0.2126 * m[0] + 0.7152 * m[1] + 0.0722 * m[2])
        tiles_out.append({"mean": r(m), "spread": r(s), "roi_std": r(ps), "luma": r(y)})
    return {"width": W, "height": H, "strip_px": r(np.mean(ext, axis=0)), "tile_px": r((np.mean(ext, axis=0)[1] - np.mean(ext, axis=0)[0]) / n), "tiles": tiles_out}


def wall(c, frames):
    s = c["scene"]
    d = -c["camera"]["location"][1]
    H, W = frames[0].shape[:2]
    pitches, counts = [], []
    for fr in frames:
        L = luma(to_linear(fr))
        # band across the stripe wall at image centre height
        band = L[int(H * 0.45):int(H * 0.55), :].mean(axis=0)
        lo, hi = float(np.percentile(band, 5)), float(np.percentile(band, 95))
        if hi - lo < 0.02:
            raise RuntimeError("NoContrast")
        bw = band > 0.5 * (lo + hi)
        t = np.nonzero(bw[1:] != bw[:-1])[0] + 1  # transition columns
        if len(t) < 8:
            raise RuntimeError("FewEdges")
        widths = np.diff(t)
        mid = widths[len(widths) // 2 - 4:len(widths) // 2 + 4]
        pitches.append(float(np.median(mid)))
        counts.append(len(t))
    m, sp = agg(pitches)
    stripe_px = float(m)
    f_px = stripe_px * d / s["stripe_w"]
    return {"width": W, "height": H, "edges": r(np.mean(counts)), "stripe_px": r(stripe_px), "stripe_px_spread": r(sp), "focal_px": r(f_px),
            "hfov_deg": r(math.degrees(2 * math.atan(W / (2.0 * f_px)))), "sensor_mm_equiv": r(c["camera"]["lens_mm"] * W / f_px)}


def sky(c, frames):
    H, W = frames[0].shape[:2]
    fr_rows = [0.05, 0.15, 0.25, 0.35, 0.45, 0.55, 0.65, 0.75, 0.85, 0.95]
    prof, rgbs = [], []
    for fr in frames:
        lin = to_linear(fr)
        cols = lin[:, int(W * 0.25):int(W * 0.75), :]
        prof.append([float(luma(cols[int(H * f) - 4:int(H * f) + 4]).mean()) for f in fr_rows])
        rgbs.append(cols[int(H * 0.04):int(H * 0.12)].reshape(-1, 3).mean(axis=0))
    m, sp = agg(prof)
    rm, rs = agg(rgbs)
    prof_m = np.asarray(m)
    g = np.abs(np.diff(prof_m))
    return {"width": W, "height": H, "row_fracs": fr_rows, "row_luma": r(m), "row_luma_spread": r(sp), "top_rgb": r(rm), "top_rgb_spread": r(rs),
            "steepest_between_row_idx": int(np.argmax(g))}


def shadow(c, frames):
    from scipy import ndimage
    H, W = frames[0].shape[:2]
    res = []
    for fr in frames:
        L = luma(to_linear(fr))
        ground = float(np.median(L))
        bright = L > 1.25 * ground
        lab, n = ndimage.label(bright)
        if n == 0:
            raise RuntimeError("NoBright")
        sizes = ndimage.sum(bright, lab, range(1, n + 1))
        objs = ndimage.find_objects(lab)
        order = np.argsort(sizes)[::-1]
        # reference tile = the blob whose centre is right of the image centre (tile lies at +x); post = the blob nearest the image centre
        blobs = []
        for k in order[:6]:
            sl = objs[k]
            cy, cx = (sl[0].start + sl[0].stop) / 2.0, (sl[1].start + sl[1].stop) / 2.0
            blobs.append((int(sizes[k]), sl, cx, cy))
        ref = max(blobs, key=lambda b: b[2])
        post = min(blobs, key=lambda b: abs(b[2] - W / 2.0) + abs(b[3] - H / 2.0))
        scale = float(ref[1][1].stop - ref[1][1].start)  # px per metre (tile is 1 m wide)
        dark = L < 0.7 * ground
        dl, dn = ndimage.label(dark)
        if dn == 0:
            raise RuntimeError("NoShadow")
        dsz = ndimage.sum(dark, dl, range(1, dn + 1))
        dobj = ndimage.find_objects(dl)
        kk = int(np.argmax(dsz))
        sl = dobj[kk]
        res.append([scale, float(dsz[kk]), sl[1].start, sl[1].stop, sl[0].start, sl[0].stop, ground,
                    (post[1][1].start + post[1][1].stop) / 2.0, (post[1][0].start + post[1][0].stop) / 2.0])
    m, sp = agg(res)
    names = ["scale_px_per_m", "shadow_area_px", "shadow_x0", "shadow_x1", "shadow_y0", "shadow_y1", "ground_luma", "post_cx", "post_cy"]
    return {"width": W, "height": H, **{k: r(v) for k, v in zip(names, m)}, "spread": {k: r(v) for k, v in zip(names, sp)},
            "shadow_len_m_x": r((m[3] - m[2]) / m[0]), "shadow_len_m_y": r((m[5] - m[4]) / m[0])}


def compare_to(dirp, base_id, frames):
    """Global comparison of this frame against the baseline frame (same camera): linear-light statistics only."""
    bf = load_frames(dirp, base_id, 1)[0]
    a, b = to_linear(frames[0]), to_linear(bf)
    la, lb = luma(a), luma(b)
    d = np.abs(a - b).mean(axis=2)
    scale = np.maximum(np.maximum(la, lb), 1e-4)
    return {"mean_ratio_rgb": r(a.reshape(-1, 3).mean(axis=0) / np.maximum(b.reshape(-1, 3).mean(axis=0), 1e-9)), "mean_abs_diff": r(float(d.mean())),
            "rms_diff": r(float(np.sqrt((d ** 2).mean()))), "frac_pixels_changed_over_1pct": r(float((d / scale > 0.01).mean())),
            "luma_p05": r(float(np.percentile(la, 5))), "luma_p50": r(float(np.percentile(la, 50))), "luma_p95": r(float(np.percentile(la, 95))),
            "baseline_luma_p50": r(float(np.percentile(lb, 50)))}


def light(c, frames):
    """Radial luminance profile around the image centre (a light hangs above it): mean linear luma in 12 equal-width rings, plus the global mean."""
    H, W = frames[0].shape[:2]
    yy, xx = np.mgrid[0:H, 0:W]
    rr = np.hypot(xx - W / 2.0, yy - H / 2.0)
    rmax = H / 2.0
    bins = np.linspace(0, rmax, 13)
    prof = []
    for fr in frames:
        L = luma(to_linear(fr))
        prof.append([float(L[(rr >= bins[k]) & (rr < bins[k + 1])].mean()) for k in range(12)])
    m, sp = agg(prof)
    return {"width": W, "height": H, "ring_px": r(bins[1] - bins[0]), "ring_luma": r(m), "ring_luma_spread": r(sp), "centre_over_edge": r(m[0] / max(m[-1], 1e-9))}


FAMILY = {"light": light, "albedo": tiles, "camera": wall, "sky": sky, "shadow": shadow}


def analyse(args):
    n_out = 0
    with open(args.cases, encoding="utf-8") as fc, open(args.out, "w", encoding="utf-8", newline="\n") as fo:
        for line in fc:
            if not line.strip():
                continue
            c = json.loads(line)
            if args.only and not any(c["id"].startswith(p) for p in args.only.split(",")):
                continue
            rec = {"id": c["id"], "build": args.build, "gpu": args.gpu, "frames": c["frames"], "decode": "exr-linear" if os.path.exists(os.path.join(args.frames, c["id"] + "_f1.exr")) else "srgb8"}
            try:
                frames = load_frames(args.frames, c["id"], c["frames"])
                try:
                    rec["out"] = FAMILY[c["family"]](c, frames)
                except Exception as fe:
                    rec["out"] = {"family_error": str(fe)[:60]}
                if c.get("baseline"):
                    rec["out"]["vs_baseline"] = compare_to(args.frames, c["baseline"], frames)
                rec["out"]["image_mean_rgb"] = r(to_linear(frames[0]).reshape(-1, 3).mean(axis=0))
                rec["ok"] = True
            except Exception as e:
                rec["ok"] = False
                rec["error"] = type(e).__name__ if not isinstance(e, RuntimeError) else str(e)
                rec["out"] = {}
            rec["ms"] = 0
            fo.write(json.dumps(rec, sort_keys=True, separators=(",", ":")) + "\n")
            n_out += 1
    print("wrote %d records to %s" % (n_out, args.out))


def flat(o, pre=""):
    if isinstance(o, dict):
        for k, v in o.items():
            yield from flat(v, pre + "." + k if pre else k)
    elif isinstance(o, list) and o and isinstance(o[0], (dict, list)):
        for i, v in enumerate(o):
            yield from flat(v, "%s[%d]" % (pre, i))
    elif isinstance(o, list):
        for i, v in enumerate(o):
            yield "%s[%d]" % (pre, i), v
    else:
        yield pre, o


def determinism(a, b):
    def load(p):
        return {json.loads(l)["id"]: json.loads(l) for l in open(p, encoding="utf-8") if l.strip()}
    A, B = load(a), load(b)
    flagged = []
    for cid, ra in A.items():
        rb = B.get(cid)
        if rb is None or ra["ok"] != rb["ok"]:
            flagged.append((cid, "ok-differs"))
            continue
        fa, fb = dict(flat(ra["out"])), dict(flat(rb["out"]))
        for k, va in fa.items():
            vb = fb.get(k)
            if not isinstance(va, (int, float)) or isinstance(va, bool) or not isinstance(vb, (int, float)) or ".spread" in "." + k or "spread" in k or "roi_std" in k:
                continue
            sa = fa.get(k.replace("mean", "spread"), 0.0) if "mean" in k else 0.0
            sb = fb.get(k.replace("mean", "spread"), 0.0) if "mean" in k else 0.0
            tol = 4.0 * (abs(sa) + abs(sb)) + 0.01 * max(abs(va), abs(vb)) + 1e-4
            if abs(va - vb) > tol:
                flagged.append((cid, "%s %g vs %g" % (k, va, vb)))
    print("determinism: %d cases, %d flagged values" % (len(A), len(flagged)))
    for f in flagged[:80]:
        print("  FLAG", f)
    return flagged


def check(golden, cases):
    ids = {json.loads(l)["id"] for l in open(cases, encoding="utf-8") if l.strip()}
    bad = 0
    for l in open(golden, encoding="utf-8"):
        if not l.strip():
            continue
        r_ = json.loads(l)
        probs = []
        if set(r_) - ALLOWED:
            probs.append("fields")
        if r_["id"] not in ids:
            probs.append("unknown id")
        for k, v in flat(r_.get("out", {})):
            if isinstance(v, str) and len(v) > 200:
                probs.append("long string")
        if probs:
            bad += 1
            print("REJECT", r_.get("id"), probs)
    print("checked; rejected", bad)


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--cases"); ap.add_argument("--frames"); ap.add_argument("--out"); ap.add_argument("--gpu", default="unknown")
    ap.add_argument("--build", default="unknown"); ap.add_argument("--only", default="")
    ap.add_argument("--determinism", nargs=2); ap.add_argument("--check", nargs=2)
    a = ap.parse_args()
    if a.determinism:
        determinism(*a.determinism)
    elif a.check:
        check(*a.check)
    else:
        analyse(a)
