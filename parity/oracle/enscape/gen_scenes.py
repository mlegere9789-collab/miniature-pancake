#!/usr/bin/env python3
"""Deterministic generator of the Enscape Phase B scene corpus (cases_enscape.jsonl). Observer-side planning data, no vendor material.

Every scene is OUR OWN analytic geometry (planes, boxes, spheres, bars) with parameter sweeps and a closed-form expectation computed here
from textbook formulas (solar position, pinhole camera, inverse square law, Fresnel equations, Snell's law, cavity energy balance).
Nothing comes from the program's samples, assets, materials, sky maps or help text. Units: metres, Rhino document set to metres.

Record:
  id, family, title (our words),
  scene   : list of primitives {type: plane|box|sphere|cylinder|bars|panel, ...dims..., material: {albedo, roughness, metallic, emissive, ior, opacity}}
  lights  : list of {type: point|spot|photometric, pos, ...}   (photometric: file = <id>.ies, written by --write-ies)
  cameras : list of {name, pos, target, fov_deg | ortho_width, aspect, res:[w,h]}   (FOV is the Rhino 35 mm horizontal definition)
  settings: values the OWNER enters in the program's own UI because no public script reaches them (abstract names only)
  rois    : [{name, x0,y0,x1,y1}] normalised image rectangles (0..1, origin top-left), per camera name via "cam"
  edges   : [{name, cam, axis: "x"|"y", at, a, b}] scan lines (normalised) along which an edge position / width is measured
  transects: same shape as edges, for peak / FWHM measurements
  frames  : N frames per camera for the run-to-run spread
  expect  : closed-form numbers for the analysis report (never used to adjust anything)
"""
import argparse, json, math, os, sys

RES = [960, 540]
FRAMES = 5


def r6(x):
    return float("%.6g" % x)


def srgb_enc(l):
    return 12.92 * l if l <= 0.0031308 else 1.055 * l ** (1 / 2.4) - 0.055


def srgb_dec(c):
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def quant_albedo(a):
    """Albedo as it survives an 8-bit sRGB colour in the host: (code, linear value actually applied)."""
    code = int(round(srgb_enc(a) * 255.0))
    return code, srgb_dec(code / 255.0)


def mat(albedo=0.5, roughness=1.0, metallic=0.0, emissive=0.0, ior=1.5, opacity=1.0):
    code, lin = quant_albedo(albedo)
    return {"albedo": r6(albedo), "albedo_srgb8": code, "albedo_applied": r6(lin), "roughness": roughness, "metallic": metallic,
            "emissive": emissive, "ior": ior, "opacity": opacity}


def cam(name, pos, target, fov=50.0, aspect=16 / 9, res=None, ortho=None):
    c = {"name": name, "pos": list(pos), "target": list(target), "aspect": r6(aspect),
         "res": res or [int(round(540 * aspect)) // 2 * 2, 540]}
    if ortho:
        c["ortho_width"] = ortho
    else:
        c["fov_deg"] = fov
    return c


def roi(name, cx, cy, half=0.02, cam_name="main"):
    return {"name": name, "cam": cam_name, "x0": r6(cx - half), "y0": r6(cy - half), "x1": r6(cx + half), "y1": r6(cy + half)}


# ---------------------------------------------------------------------------------------------- textbook closed forms
def sun_position(lat_deg, month, day, solar_hour):
    """Elevation and azimuth (degrees, azimuth from north through east) for LOCAL SOLAR time, simple declination model."""
    doy = [0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334][month - 1] + day
    decl = math.radians(23.44) * math.sin(2 * math.pi * (284 + doy) / 365.0)
    h = math.radians(15.0 * (solar_hour - 12.0))
    lat = math.radians(lat_deg)
    sin_el = math.sin(lat) * math.sin(decl) + math.cos(lat) * math.cos(decl) * math.cos(h)
    el = math.asin(max(-1.0, min(1.0, sin_el)))
    cos_az = (math.sin(decl) - math.sin(el) * math.sin(lat)) / max(1e-12, math.cos(el) * math.cos(lat)) if abs(math.cos(lat)) > 1e-9 else 0.0
    az = math.acos(max(-1.0, min(1.0, cos_az)))
    if h > 0:
        az = 2 * math.pi - az
    return math.degrees(el), math.degrees(az), math.degrees(decl)


def fresnel_unpolarised(n, theta_deg):
    ti = math.radians(theta_deg)
    st = math.sin(ti) / n
    if st >= 1.0:
        return 1.0
    tt = math.asin(st)
    ci, ct = math.cos(ti), math.cos(tt)
    rs = ((ci - n * ct) / (ci + n * ct)) ** 2
    rp = ((n * ci - ct) / (n * ci + ct)) ** 2
    return 0.5 * (rs + rp)


def slab_shift(t, n, theta_deg):
    """Lateral displacement of a ray through a parallel slab of thickness t and index n at incidence theta."""
    ti = math.radians(theta_deg)
    tr = math.asin(math.sin(ti) / n)
    return t * math.sin(ti - tr) / math.cos(tr)


def spot_cos_power(n_pow, theta_deg):
    return math.cos(math.radians(theta_deg)) ** n_pow


# ---------------------------------------------------------------------------------------------- photometric files (public LM-63 text format, our own numbers)
def photometric_distribution(kind):
    """(vertical angles 0..180 in degrees, candela values) for our own closed-form distributions."""
    va = [float(a) for a in range(0, 181, 5)]
    def f(a):
        c = math.cos(math.radians(a))
        if kind == "isotropic":
            return 1000.0
        if kind == "lambert":
            return 1000.0 * max(c, 0.0)
        if kind.startswith("cos"):
            return 1000.0 * max(c, 0.0) ** int(kind[3:])
        if kind.startswith("gauss"):
            s = float(kind[5:])
            return 1000.0 * math.exp(-0.5 * (a / s) ** 2) if a <= 90 else 0.0
        if kind == "batwing":
            return 1000.0 * (max(c, 0.0) * (1.0 + 2.0 * math.sin(math.radians(2 * a)) ** 2) if a <= 90 else 0.0)
        raise ValueError(kind)
    return va, [f(a) for a in va]


def write_ies(path, kind):
    va, cd = photometric_distribution(kind)
    lines = ["IESNA:LM-63-2002", "[TEST] dino8-analytic-" + kind, "[MANUFAC] LegeLabs generated", "TILT=NONE",
             "1 -1 1 %d 1 1 2 0 0 0" % len(va), "1 1 100", " ".join("%g" % a for a in va), "0", " ".join("%.4f" % c for c in cd)]
    with open(path, "w", encoding="ascii", newline="\n") as f:
        f.write("\n".join(lines) + "\n")


def plane_illuminance(kind, d, x):
    """Illuminance (lux per 1 candela multiplier) on a horizontal plane at distance d below a downward-pointing source, at lateral offset x."""
    th = math.degrees(math.atan2(abs(x), d))
    va, cd = photometric_distribution(kind)
    i = min(range(len(va)), key=lambda k: abs(va[k] - th))
    lo = max(0, min(len(va) - 2, int(th // 5)))
    t = (th - va[lo]) / 5.0
    cdv = cd[lo] * (1 - t) + cd[lo + 1] * t
    r2 = d * d + x * x
    return cdv * (d / math.sqrt(r2)) / r2


# ---------------------------------------------------------------------------------------------- cases
def cases():
    out = []
    ctr = {}

    def add(code, family, title, **kw):
        ctr[code] = ctr.get(code, 0) + 1
        rec = {"id": f"ENS-{code}-{ctr[code]:04d}", "family": family, "title": title, "scene": [], "lights": [], "cameras": [], "settings": {},
               "rois": [], "edges": [], "transects": [], "frames": FRAMES, "expect": {}}
        rec.update(kw)
        out.append(rec)

    ground = {"type": "plane", "size": [60.0, 60.0], "origin": [0, 0, 0], "material": mat(0.5)}

    # --- sky and sun by latitude / date / local solar time (shadow of a 2 m pole on a grey ground; sky patch)
    for lat in (-45.0, 0.0, 35.0, 60.0, 70.0):
        for (mo, dy, label) in ((3, 20, "march equinox"), (6, 21, "june solstice"), (12, 21, "december solstice")):
            for hour in (6.0, 9.0, 12.0, 15.0, 18.0):
                el, az, de = sun_position(lat, mo, dy, hour)
                exp = {"sun_elevation_deg": r6(el), "sun_azimuth_deg": r6(az), "declination_deg": r6(de), "sun_above_horizon": el > 0}
                if el > 0.5:
                    exp["shadow_length_m"] = r6(2.0 / math.tan(math.radians(el)))
                add("SKY", "sky_sun", f"sun at latitude {lat}, {label}, solar hour {hour}",
                    scene=[ground, {"type": "box", "origin": [-0.05, -0.05, 0], "size": [0.1, 0.1, 2.0], "material": mat(0.8)}],
                    cameras=[cam("down", [0, -0.01, 30.0], [0, 0, 0], fov=40.0, aspect=16 / 9), cam("sky", [0, 0, 1.6], [0, 0, 60.0], fov=60.0)],
                    settings={"latitude_deg": lat, "month": mo, "day": dy, "solar_time_h": hour, "north_direction_deg": 0.0,
                              "note": "if the program uses clock time, longitude and UTC offset, enter longitude 0 and offset 0 (clock = solar time within the equation of time)"},
                    rois=[roi("sky_zenith", 0.5, 0.5, 0.05, "sky"), roi("ground_far", 0.1, 0.1, 0.03, "down")],
                    edges=[{"name": "pole_shadow_tip", "cam": "down", "axis": "x", "at": 0.5, "a": 0.0, "b": 1.0}], expect=exp)
    # --- exposure and tone response: 21 grey patches under fixed light, exposure steps
    albedos = [0.0, 0.01, 0.02, 0.03, 0.05, 0.08, 0.1, 0.13, 0.18, 0.25, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9, 0.95, 0.98, 1.0]
    half_w = 14.0 * math.tan(math.radians(35.0))  # half width of the view at the card distance
    for ev in (-3.0, -2.0, -1.0, 0.0, 1.0, 2.0, 3.0):
        scene, rois, exp = [], [], {}
        for i, a in enumerate(albedos):
            x = -7.6 + i * 0.8  # patch centre
            scene.append({"type": "panel", "origin": [x - 0.35, 0, 0.1], "size": [0.7, 0.7], "normal": [0, -1, 0], "material": mat(a)})
            rois.append(roi(f"patch{i:02d}", 0.5 + x / (2.0 * half_w), 0.5, 0.012))
            exp[f"patch{i:02d}_albedo_applied"] = mat(a)["albedo_applied"]
        add("EXP", "exposure_ramp", f"grey ramp, exposure {ev:+.0f} EV", scene=scene, lights=[{"type": "sun_only"}],
            cameras=[cam("main", [0.0, -14.0, 0.45], [0.0, 0.0, 0.45], fov=70.0)], settings={"exposure_ev": ev, "auto_exposure": False, "sun_elevation_deg": 50.0, "sun_azimuth_deg": 0.0},
            rois=rois, expect=exp)
    # --- camera: FOV and aspect, edge positions of bars on a wall; orthographic scale
    for fov in (20.0, 30.0, 45.0, 60.0, 75.0, 90.0, 110.0):
        for aspect in (1.0, 4 / 3, 16 / 9, 21 / 9):
            d = 6.0
            res = [int(round(540 * aspect)) // 2 * 2, 540]
            xs = [-3.0, -2.0, -1.0, 0.0, 1.0, 2.0, 3.0]
            bars = {"type": "bars", "origin": [0, d, 0], "xs": xs, "bar_width": 0.04, "height": 6.0, "material": mat(0.0)}
            f_h = (res[0] / 2.0) / math.tan(math.radians(fov / 2.0))
            f_v = (res[1] / 2.0) / math.tan(math.radians(fov / 2.0))
            add("FOV", "camera_fov", f"bars on a wall at 6 m, fov {fov} deg, aspect {aspect:.3f}",
                scene=[{"type": "plane", "size": [40.0, 40.0], "origin": [0, d, 0], "normal": [0, -1, 0], "material": mat(0.9, emissive=0.0)}, bars],
                cameras=[cam("main", [0, 0, 0], [0, d, 0], fov=fov, aspect=aspect, res=res)],
                settings={"note": "lens set through the host's 35 mm lens length; if the program takes its own FOV field, enter the same horizontal FOV"},
                edges=[{"name": "bars_row", "cam": "main", "axis": "x", "at": 0.5, "a": 0.0, "b": 1.0}],
                expect={"bar_x_px_if_horizontal_fov": [r6(res[0] / 2.0 + f_h * x / d) for x in xs], "bar_x_px_if_vertical_fov": [r6(res[0] / 2.0 + f_v * x / d) for x in xs], "res": res})
    for ow in (2.0, 5.0, 10.0, 20.0):
        res = [960, 540]
        xs = [-0.4 * ow, -0.2 * ow, 0.0, 0.2 * ow, 0.4 * ow]
        add("FOV", "camera_ortho", f"orthographic width {ow} m",
            scene=[{"type": "plane", "size": [80.0, 80.0], "origin": [0, 6.0, 0], "normal": [0, -1, 0], "material": mat(0.9)},
                   {"type": "bars", "origin": [0, 6.0, 0], "xs": xs, "bar_width": 0.01 * ow, "height": 40.0, "material": mat(0.0)}],
            cameras=[cam("main", [0, 0, 0], [0, 6.0, 0], aspect=16 / 9, res=res, ortho=ow)],
            edges=[{"name": "bars_row", "cam": "main", "axis": "x", "at": 0.5, "a": 0.0, "b": 1.0}],
            expect={"bar_x_px": [r6(res[0] / 2.0 + res[0] / ow * x) for x in xs]})
    # --- point and spot lights, inverse square on a plane (sun and sky off by the owner's setting)
    for kind, pars in [("point", {}), ("spot", {"cone_deg": 40.0})]:
        for inten in (500.0, 2000.0):
            for d in (1.0, 1.5, 2.0, 3.0, 4.0, 6.0, 8.0):
                add("LGT", "light_inverse_square", f"{kind} light {inten} cd at {d} m above a grey plane",
                    scene=[{"type": "plane", "size": [40.0, 40.0], "origin": [0, 0, 0], "material": mat(0.5)}],
                    lights=[dict({"type": kind, "pos": [0, 0, d], "dir": [0, 0, -1], "intensity_cd": inten}, **pars)],
                    cameras=[cam("main", [0.0, -0.001, 12.0], [0, 0, 0], fov=30.0)], settings={"sun": "off", "sky": "off", "bounce_note": "owner records which GI / ambient settings were on"},
                    rois=[roi("under_light", 0.5, 0.5, 0.01)],
                    expect={"illuminance_lux_direct": r6(inten / (d * d)), "radiance_ratio_vs_1m": r6(1.0 / (d * d)), "plane_albedo_applied": mat(0.5)["albedo_applied"]})
    for cone in (20.0, 40.0, 60.0):
        for d in (2.0, 4.0):
            add("LGT", "spot_cone", f"spot cone {cone} deg at {d} m",
                scene=[{"type": "plane", "size": [40.0, 40.0], "origin": [0, 0, 0], "material": mat(0.5)}],
                lights=[{"type": "spot", "pos": [0, 0, d], "dir": [0, 0, -1], "intensity_cd": 2000.0, "cone_deg": cone}],
                cameras=[cam("main", [0.0, -0.001, 12.0], [0, 0, 0], fov=30.0)], settings={"sun": "off", "sky": "off"},
                transects=[{"name": "cone_profile", "cam": "main", "axis": "x", "at": 0.5, "a": 0.0, "b": 1.0}],
                expect={"cone_radius_on_plane_m": r6(d * math.tan(math.radians(cone / 2.0)))})
    # --- photometric files in the public LM-63 text format, generated by write_ies
    for kind in ("isotropic", "lambert", "cos2", "cos4", "cos8", "gauss20", "gauss40", "batwing"):
        for d in (2.0, 3.0):
            xs = [0.0, 0.5, 1.0, 1.5, 2.0, 3.0, 4.0, 6.0]
            add("IES", "photometric_plane", f"photometric file {kind}, plane at {d} m",
                scene=[{"type": "plane", "size": [40.0, 40.0], "origin": [0, 0, 0], "material": mat(0.5)}],
                lights=[{"type": "photometric", "pos": [0, 0, d], "dir": [0, 0, -1], "file": "ies/" + kind + ".ies", "kind": kind}],
                cameras=[cam("main", [0.0, -0.001, 20.0], [0, 0, 0], fov=40.0)], settings={"sun": "off", "sky": "off"},
                rois=[roi(f"x{x:g}", 0.5 + x / (2.0 * 20.0 * math.tan(math.radians(20.0))), 0.5, 0.008) for x in xs],
                expect={"x_m": xs, "relative_illuminance_vs_x0": [r6(plane_illuminance(kind, d, x) / max(1e-12, plane_illuminance(kind, d, 0.0))) for x in xs]})
    # --- material parameter sweeps
    for a in (0.0, 0.05, 0.1, 0.2, 0.35, 0.5, 0.7, 0.9, 1.0):
        add("MAT", "material_albedo", f"diffuse albedo {a}", scene=[{"type": "panel", "origin": [-1, 0, -1], "size": [2.0, 2.0], "normal": [0, -1, 0], "material": mat(a)}],
            cameras=[cam("main", [0, -4.0, 0], [0, 0, 0], fov=40.0)], settings={"sun_elevation_deg": 50.0, "sun_azimuth_deg": 0.0},
            rois=[roi("card", 0.5, 0.5, 0.05)], expect={"albedo_applied": mat(a)["albedo_applied"]})
    for rg in (0.0, 0.1, 0.25, 0.4, 0.6, 1.0):
        add("MAT", "material_roughness", f"sphere roughness {rg}", scene=[ground, {"type": "sphere", "origin": [0, 0, 1.0], "r": 1.0, "material": mat(0.05, roughness=rg, metallic=0.0)}],
            cameras=[cam("main", [0, -8.0, 1.0], [0, 0, 1.0], fov=25.0)], settings={"sun_elevation_deg": 40.0, "sun_azimuth_deg": 180.0},
            transects=[{"name": "highlight", "cam": "main", "axis": "x", "at": 0.5, "a": 0.0, "b": 1.0}], expect={"roughness": rg})
    for n in (1.0, 1.33, 1.5, 1.8, 2.4):
        for th in (0.0, 30.0, 50.0):
            t = 0.2
            add("MAT", "material_glass_ior", f"glass slab index {n}, incidence {th} deg, thickness {t} m",
                scene=[{"type": "plane", "size": [40.0, 40.0], "origin": [0, 6.0, 0], "normal": [0, -1, 0], "material": mat(0.9)},
                       {"type": "bars", "origin": [0, 6.0, 0], "xs": [0.0], "bar_width": 0.1, "height": 20.0, "material": mat(0.0)},
                       {"type": "box", "origin": [-3, 3.0, -3], "size": [6.0, t, 6.0], "material": mat(0.0, roughness=0.0, ior=n, opacity=0.0)}],
                cameras=[cam("main", [6.0 * math.tan(math.radians(th)) * 0.0, 0.0, 0.0], [0, 6.0, 0], fov=20.0)],
                settings={"slab_tilt_deg": th, "note": "owner tilts the slab about the vertical axis by this angle if it is not zero"},
                edges=[{"name": "bar_through_slab", "cam": "main", "axis": "x", "at": 0.5, "a": 0.0, "b": 1.0}],
                expect={"lateral_shift_m": r6(slab_shift(t, n, th)) if n > 1.0 else 0.0})
    for e in (0.0, 0.5, 1.0, 2.0, 5.0, 10.0):
        add("MAT", "material_emissive", f"emissive intensity {e}", scene=[{"type": "panel", "origin": [-1, 0, -1], "size": [2.0, 2.0], "normal": [0, -1, 0], "material": mat(0.0, emissive=e)}],
            cameras=[cam("main", [0, -4.0, 0], [0, 0, 0], fov=40.0)], settings={"sun": "off", "sky": "off", "emissive_units_note": "owner records the unit the field uses"},
            rois=[roi("card", 0.5, 0.5, 0.05)], expect={"emissive": e})
    for m in (0.0, 0.25, 0.5, 0.75, 1.0):
        add("MAT", "material_metallic", f"metallic {m}", scene=[ground, {"type": "sphere", "origin": [0, 0, 1.0], "r": 1.0, "material": mat(0.6, roughness=0.3, metallic=m)}],
            cameras=[cam("main", [0, -8.0, 1.0], [0, 0, 1.0], fov=25.0)], settings={"sun_elevation_deg": 40.0, "sun_azimuth_deg": 180.0},
            rois=[roi("sphere_front", 0.5, 0.5, 0.02), roi("sphere_edge", 0.57, 0.5, 0.01)], expect={"metallic": m})
    # --- global illumination: white furnace box (cavity energy balance L = E / (1 - a)), colour bleeding, corner darkening
    for a in (0.0, 0.25, 0.5, 0.75, 0.9):
        for E in (1.0, 4.0):
            add("FUR", "white_furnace", f"closed box, inner walls albedo {a} and emission {E}",
                scene=[{"type": "room", "size": [4.0, 4.0, 4.0], "inside": True, "material": mat(a, emissive=E)}],
                cameras=[cam("main", [0, -1.9, 0.0], [0, 1.0, 0.0], fov=80.0)], settings={"sun": "off", "sky": "off", "gi": "highest quality available", "accumulate_frames": 64},
                rois=[roi("back_wall", 0.5, 0.5, 0.05), roi("side_wall", 0.05, 0.5, 0.02), roi("ceiling", 0.5, 0.05, 0.02)],
                expect={"albedo_applied": mat(a)["albedo_applied"], "emissive": E, "radiance_if_balance": r6(E / (1.0 - mat(a)["albedo_applied"])), "all_rois_equal": True})
    for a in (0.2, 0.5, 0.8):
        add("FUR", "colour_bleeding", f"white floor next to a red wall of albedo {a}",
            scene=[{"type": "plane", "size": [20.0, 20.0], "origin": [0, 0, 0], "material": mat(0.9)},
                   {"type": "panel", "origin": [-10, 0, 0], "size": [20.0, 6.0], "normal": [0, -1, 0], "material": dict(mat(a), tint=[1.0, 0.1, 0.1])}],
            cameras=[cam("main", [0, -8.0, 6.0], [0, 0, 0], fov=45.0)], settings={"sun": "off", "sky": "uniform if available, else overcast", "gi": "highest quality available"},
            transects=[{"name": "floor_toward_wall", "cam": "main", "axis": "y", "at": 0.5, "a": 0.3, "b": 0.9}], expect={"wall_albedo_applied": mat(a)["albedo_applied"]})
    add("FUR", "corner_occlusion", "inner corner under a uniform sky",
        scene=[{"type": "plane", "size": [20.0, 20.0], "origin": [0, 0, 0], "material": mat(0.8)},
               {"type": "panel", "origin": [-10, 0, 0], "size": [20.0, 6.0], "normal": [0, -1, 0], "material": mat(0.8)}],
        cameras=[cam("main", [0, -8.0, 6.0], [0, 0, 0], fov=45.0)], settings={"sun": "off", "sky": "uniform if available, else overcast"},
        transects=[{"name": "floor_toward_corner", "cam": "main", "axis": "y", "at": 0.5, "a": 0.3, "b": 0.9}], expect={})
    # --- shadow penumbra: occluder edge at height h above ground
    sun_delta = 0.00931  # angular diameter of the solar disc, radians (astronomical constant)
    for h in (0.5, 1.0, 2.0, 4.0):
        for el in (20.0, 35.0, 50.0, 70.0):
            add("SHD", "shadow_penumbra", f"half-plane occluder at {h} m, sun elevation {el} deg",
                scene=[ground, {"type": "box", "origin": [-20, -20, h], "size": [40.0, 20.0, 0.05], "material": mat(0.5)}],
                cameras=[cam("main", [0, 0.0, 30.0], [0, -0.5, 0], fov=30.0)], settings={"sun_elevation_deg": el, "sun_azimuth_deg": 0.0, "sky": "off if possible"},
                edges=[{"name": "shadow_edge", "cam": "main", "axis": "y", "at": 0.5, "a": 0.0, "b": 1.0}],
                expect={"shadow_offset_m": r6(h / math.tan(math.radians(el))), "penumbra_width_m_physical_sun": r6(h * sun_delta / math.sin(math.radians(el)) ** 2)})
    # --- mirror / Fresnel: smooth dielectric floor and metal floor reflecting a uniform emissive panel
    for ang in (0.0, 15.0, 30.0, 45.0, 60.0, 70.0, 78.0, 84.0, 87.0, 89.0):
        for kind, ior, metallic in (("dielectric", 1.5, 0.0), ("metal", 1.5, 1.0)):
            d = 6.0
            ca = math.cos(math.radians(ang))
            sa = math.sin(math.radians(ang))
            add("FRE", "fresnel_angle", f"{kind} mirror, view {ang} deg from the normal",
                scene=[{"type": "plane", "size": [80.0, 80.0], "origin": [0, 0, 0], "material": mat(0.9 if metallic else 0.05, roughness=0.0, metallic=metallic, ior=ior)},
                       {"type": "dome", "r": 50.0, "material": mat(0.0, emissive=5.0)}],
                cameras=[cam("main", [0, -d * sa, d * ca], [0, 0, 0], fov=10.0), cam("direct", [0, 0, 1.0], [0, 0, 50.0], fov=10.0)],
                settings={"sun": "off", "sky": "off", "note": "dielectric reading = F*L + diffuse part of the base colour; the dome emission is the reference L"},
                rois=[roi("reflection", 0.5, 0.5, 0.01), roi("direct_panel", 0.5, 0.5, 0.01, "direct")],
                expect={"fresnel_reflectance_unpolarised": r6(fresnel_unpolarised(ior, ang)) if not metallic else None, "view_deg": ang, "ior": ior, "metallic": metallic})
    # --- post effects: bloom response and vignette
    for e in (1.0, 4.0, 16.0, 64.0, 256.0):
        add("PST", "bloom", f"emissive disc on black, intensity {e}",
            scene=[{"type": "panel", "origin": [-10, 10.0, -10], "size": [20.0, 20.0], "normal": [0, -1, 0], "material": mat(0.0)},
                   {"type": "disc", "origin": [0, 9.99, 0], "r": 0.5, "normal": [0, -1, 0], "material": mat(0.0, emissive=e)}],
            cameras=[cam("main", [0, 0, 0], [0, 10.0, 0], fov=30.0)], settings={"sun": "off", "sky": "off", "bloom": "on at its default, then off"},
            transects=[{"name": "disc_profile", "cam": "main", "axis": "x", "at": 0.5, "a": 0.0, "b": 1.0}], expect={"emissive": e})
    for v in (0.0, 0.5, 1.0):
        add("PST", "vignette", f"uniform emissive wall, vignette {v}",
            scene=[{"type": "panel", "origin": [-30, 5.0, -30], "size": [60.0, 60.0], "normal": [0, -1, 0], "material": mat(0.0, emissive=2.0)}],
            cameras=[cam("main", [0, 0, 0], [0, 5.0, 0], fov=60.0)], settings={"sun": "off", "sky": "off", "vignette_strength": v},
            rois=[roi("centre", 0.5, 0.5, 0.03), roi("mid", 0.75, 0.5, 0.03), roi("edge", 0.95, 0.5, 0.02), roi("corner", 0.95, 0.9, 0.02)], expect={"vignette": v})
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default="cases_enscape.jsonl")
    ap.add_argument("--write-ies", metavar="DIR", help="write the generated photometric files (LM-63 text) into DIR")
    a = ap.parse_args()
    cs = cases()
    ids = [c["id"] for c in cs]
    assert len(ids) == len(set(ids)), "duplicate ids"
    with open(a.out, "w", encoding="utf-8", newline="\n") as f:
        for c in cs:
            f.write(json.dumps(c, sort_keys=True, separators=(",", ":")) + "\n")
    fam = {}
    for c in cs:
        fam[c["family"]] = fam.get(c["family"], 0) + 1
    print(f"wrote {len(cs)} scenes to {a.out}: {fam}")
    if a.write_ies:
        os.makedirs(a.write_ies, exist_ok=True)
        kinds = sorted({l["kind"] for c in cs for l in c["lights"] if l.get("type") == "photometric"})
        for k in kinds:
            write_ies(os.path.join(a.write_ies, k + ".ies"), k)
        print(f"wrote {len(kinds)} photometric files to {a.write_ies}")


if __name__ == "__main__":
    sys.exit(main())
