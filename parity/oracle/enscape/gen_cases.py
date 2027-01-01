"""Enscape Phase B kit: deterministic case generator (our own analytic scenes only; no vendor content).

Run:  python gen_cases.py  ->  cases.jsonl (one case per line).
Each case = one scene built by scene_build.py in Rhino, rendered through the plug-in's normal image export,
measured by analyse_enscape.py (statistics only; images are never kept in the repository).
Dimensions are metres. sRGB triples are the diffuse colours WE assign to our own materials.
"""
import json, os

GROUND_BLACK = [0, 0, 0]
GREYS = [26, 51, 77, 102, 128, 153, 179, 204, 230]  # nine evenly spaced sRGB grey levels (about 0.10 .. 0.90 of full scale)
FRAMES = 3  # frames exported per case per pass


def top_down(h, lens=35):
    return {"lens_mm": lens, "location": [0, -0.05, h], "target": [0, 0, 0], "up": [0, 0, 1]}  # tilted 0.3 degrees off vertical: an exactly vertical view is a degenerate camera for yaw/pitch cameras


def front(d, z, lens):
    return {"lens_mm": lens, "location": [0, -d, z], "target": [0, 0, z], "up": [0, 0, 1]}


def cases():
    out = []
    # ALB: albedo ramp, order and colour variations; ratios between tiles inside one frame
    ramp = [[g, g, g] for g in GREYS]
    out.append({"id": "ENS-ALB-0001", "family": "albedo", "scene": {"kind": "tiles", "tile": 0.8, "ground_srgb": GROUND_BLACK, "tiles": ramp}, "camera": top_down(10)})
    out.append({"id": "ENS-ALB-0002", "family": "albedo", "scene": {"kind": "tiles", "tile": 0.8, "ground_srgb": GROUND_BLACK, "tiles": ramp[::-1]}, "camera": top_down(10)})
    colour = [[200, 40, 40], [40, 200, 40], [40, 40, 200], [200, 200, 40], [200, 40, 200], [40, 200, 200], [128, 128, 128], [230, 230, 230], [26, 26, 26]]
    out.append({"id": "ENS-ALB-0003", "family": "albedo", "scene": {"kind": "tiles", "tile": 0.8, "ground_srgb": GROUND_BLACK, "tiles": colour}, "camera": top_down(10)})
    # CAM: stripe wall seen head-on at known distance; stripe pitch in pixels gives the effective focal length in pixels
    for i, lens in enumerate((20, 35, 50), start=1):
        out.append({"id": "ENS-CAM-%04d" % i, "family": "camera",
                    "scene": {"kind": "wall", "stripes": 40, "stripe_w": 0.5, "height": 6.0, "stripe_a": [20, 20, 20], "stripe_b": [235, 235, 235], "ground_srgb": [128, 128, 128]},
                    "camera": front(10, 2.0, lens)})
    # SKY: ground slab only; camera at eye height looking at the horizon and pitched up
    for i, (tz, ty) in enumerate(((1.7, 100.0), (101.7, 100.0), (1701.7, 100.0)), start=1):
        out.append({"id": "ENS-SKY-%04d" % i, "family": "sky", "scene": {"kind": "empty", "ground_srgb": [128, 128, 128]},
                    "camera": {"lens_mm": 35, "location": [0, 0, 1.7], "target": [0, ty, tz], "up": [0, 0, 1]}})
    # SHD: a post and a reference tile seen from above; shadow extent against post height gives the sun elevation
    out.append({"id": "ENS-SHD-0001", "family": "shadow",
                "scene": {"kind": "post", "ground_srgb": [128, 128, 128], "post_w": 0.4, "post_h": 2.0, "post_srgb": [230, 230, 230]},
                "camera": top_down(14)})
    for c in out:
        c["frames"] = FRAMES
        c["op"] = "enscape_render"
    return out


if __name__ == "__main__":
    here = os.path.dirname(os.path.abspath(__file__))
    with open(os.path.join(here, "cases.jsonl"), "w", encoding="utf-8", newline="\n") as f:
        for c in cases():
            f.write(json.dumps(c, sort_keys=True, separators=(",", ":")) + "\n")
    print("wrote", len(cases()), "cases")
