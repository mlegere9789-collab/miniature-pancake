#!/usr/bin/env python3
"""Self-test of analyse_enscape.py and gen_scenes.py on synthetic images made here (no Enscape, no vendor material).
Run: python3 -I parity/oracle/enscape/test_analyse_enscape.py"""
import json, math, os, struct, subprocess, sys, tempfile, zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import analyse_enscape as an  # noqa: E402
import gen_scenes as gs  # noqa: E402

fails = 0


def check(cond, what):
    global fails
    print(("ok: " if cond else "FAILED: ") + what)
    fails += 0 if cond else 1


def write_png(path, w, h, pix, depth=8):
    """pix(x, y) -> (r, g, b) in 0..1 codes; RGB PNG with filter 0 or 1 rows (exercises the unfilter)."""
    mx = 255 if depth == 8 else 65535
    raw = bytearray()
    for y in range(h):
        row = bytearray()
        for x in range(w):
            for v in pix(x, y):
                c = int(round(v * mx))
                row += bytes([c]) if depth == 8 else struct.pack(">H", c)
        bpp = 3 * (depth // 8)
        if y % 2:  # Sub filter on odd rows
            f = bytearray(row)
            for i in range(len(row) - 1, bpp - 1, -1):
                f[i] = (row[i] - row[i - bpp]) & 255
            raw += b"\x01" + f
        else:
            raw += b"\x00" + row
    def chunk(t, b):
        return struct.pack(">I", len(b)) + t + b + struct.pack(">I", zlib.crc32(t + b) & 0xFFFFFFFF)
    open(path, "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, depth, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(bytes(raw))) + chunk(b"IEND", b""))


W, H = 64, 36
case = {"id": "ENS-TEST-0001", "cameras": [{"name": "main"}],
        "rois": [{"name": "patch", "cam": "main", "x0": 0.125, "y0": 16 / 36.0, "x1": 0.25, "y1": 20 / 36.0}],
        "edges": [{"name": "step", "cam": "main", "axis": "x", "at": 0.5, "a": 0.0, "b": 1.0}],
        "transects": [{"name": "peak", "cam": "main", "axis": "y", "at": 0.8, "a": 0.0, "b": 1.0}]}
with tempfile.TemporaryDirectory() as td:
    for k in range(3):
        lin_patch = 0.18 + 0.01 * k  # frame-to-frame variation of the patch
        code_patch = an_enc = (12.92 * lin_patch if lin_patch <= 0.0031308 else 1.055 * lin_patch ** (1 / 2.4) - 0.055)

        def pix(x, y, code_patch=code_patch):
            if 8 <= x < 16 and 16 <= y < 20:
                return (code_patch,) * 3
            v = 0.2 if x < 40 else 0.8   # step edge between pixel 39 and 40
            if abs(x - 50) <= 1 and y == 18:
                v = 1.0
            return (v, v, v)
        write_png(os.path.join(td, f"ENS-TEST-0001__main__f{k:02d}.png"), W, H, pix, 8 if k < 2 else 16)
    rec = an.analyse_group(case, "main", sorted(os.path.join(td, n) for n in os.listdir(td)))
    patch = rec["rois"]["patch"]
    exp_mean = 0.18 + 0.01  # mean of 0.18, 0.19, 0.20
    check(rec["frames"] == 3 and rec["res"] == [W, H], "three frames read, 8 and 16 bit mixed, filtered rows decoded")
    check(abs(patch["mean"] - exp_mean) < 2e-3, f"ROI mean in linear light {patch['mean']:.4f} ~ {exp_mean}")
    check(0.007 < patch["run_std"] < 0.014, f"run-to-run std over 3 frames {patch['run_std']:.4f} ~ 0.01")
    check(patch["spatial_std"] < 1e-6, "flat patch has zero spatial spread")
    e = rec["edges"]["step"]
    check(e["count_per_frame"] == [1, 1, 1] and abs(e["positions_px"][0]["mean"] - 39.5) < 0.6, f"edge position {e['positions_px'][0]['mean']:.2f} ~ 39.5 px")
    check(e["positions_px"][0]["run_std"] < 1e-6, "identical edge in every frame: zero run-to-run spread")
    t = rec["transects"]["peak"]
    check(abs(t["peak"]["mean"] - 1.0) < 1e-6 and abs(t["base"]["mean"] - ((0.8 + 0.055) / 1.055) ** 2.4) < 1e-6 and t["peak_pos"]["mean"] == 18, "transect peak value and row found")
    # guard: a folder inside a git working tree is refused
    here_repo_dir = os.path.join(HERE, "images_should_not_exist")
    os.makedirs(here_repo_dir, exist_ok=True)
    try:
        check(an.main(["--images", here_repo_dir, "--out", os.path.join(td, "o.jsonl"), "--build", "x"]) == 2, "image folder inside the repository is refused")
    finally:
        os.rmdir(here_repo_dir)
    # end to end through main(): output has numbers only, no image data
    out = os.path.join(td, "stats.jsonl")
    cases_file = os.path.join(td, "cases.jsonl")
    open(cases_file, "w").write(json.dumps(dict(case, id="ENS-TEST-0001", cameras=[{"name": "main"}])) + "\n")
    check(an.main(["--cases", cases_file, "--images", td, "--out", out, "--build", "test"]) == 0 and len(open(out).read().splitlines()) == 1, "main() writes one record")
    check(len(open(out).read()) < 4000, "statistics record is small (no pixel data)")
    # PFM reader
    pfm = os.path.join(td, "x.pfm")
    with open(pfm, "wb") as f:
        f.write(b"PF\n2 2\n-1.0\n")
        for _ in range(4):
            f.write(struct.pack("<fff", 0.5, 0.5, 0.5))
    im = an.read_image(pfm)
    check(im.encoding == "linear_float" and abs(an.lin_luma(im, 1, 1) - 0.5) < 1e-6, "PFM linear float read")

# generator
cs = gs.cases()
check(len(cs) >= 200 and len({c["id"] for c in cs}) == len(cs), f"{len(cs)} scenes, unique ids")
check(abs(gs.fresnel_unpolarised(1.5, 0.0) - 0.04) < 1e-9, "Fresnel normal incidence (n-1)^2/(n+1)^2 = 0.04")
check(abs(gs.fresnel_unpolarised(1.5, 89.9) - 1.0) < 0.05, "Fresnel grazing angle tends to 1")
el, az, de = gs.sun_position(0.0, 3, 20, 12.0)
check(abs(el - 90.0) < 1.5, f"equinox noon at the equator: sun near the zenith ({el:.2f})")
el, az, de = gs.sun_position(35.0, 6, 21, 12.0)
check(abs(el - (90 - 35 + 23.44)) < 0.6, f"solstice noon elevation {el:.2f}")
check(abs(gs.slab_shift(0.2, 1.5, 0.0)) < 1e-12 and gs.slab_shift(0.2, 1.5, 50.0) > 0.0, "slab shift zero at normal incidence")
with tempfile.TemporaryDirectory() as td:
    gs.write_ies(os.path.join(td, "t.ies"), "cos2")
    txt = open(os.path.join(td, "t.ies")).read().splitlines()
    check(txt[0].startswith("IESNA:LM-63") and "TILT=NONE" in txt and len(txt[-1].split()) == 37, "photometric file has the public header, tilt line and 37 candela values")
    p = os.path.join(td, "c.jsonl")
    subprocess.run([sys.executable, "-I", os.path.join(HERE, "gen_scenes.py"), "--out", p], check=True, capture_output=True)
    check(open(p, "rb").read() == open(os.path.join(HERE, "cases_enscape.jsonl"), "rb").read(), "gen_scenes.py output equals the committed cases_enscape.jsonl")
sys.exit(1 if fails else 0)
