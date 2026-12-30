# Enscape Phase B export runner OUTLINE. Run inside Rhino 8's Script Editor (Python 3) on the Observer machine. Observer-side tooling.
#
#   *** OWNER-SUPERVISED ***  The image export is the program's normal licensed export function. Nothing here drives the vendor
#   program through an undocumented interface, and nothing here touches licensing. The owner (a) watches the first scene end to end,
#   (b) decides in advance whether screen automation may be used (ENSCAPE_EXPORT_COMMAND / AUTOMATION below), and (c) enters every
#   setting this script cannot set (listed per scene as "MANUAL SETTINGS") in the program's own UI. Credentials are typed only by the owner.
#
# What this script does for each scene of cases_enscape.jsonl (our own analytic geometry; nothing vendor-made is used):
#   1. clears the Rhino document, sets metres, builds the scene objects and (if the case has lights) Rhino light objects,
#   2. sets the camera of each view of the case (35 mm lens definition, or orthographic width),
#   3. prints the MANUAL SETTINGS table and waits for the owner,
#   4. for every camera and every frame k of N: exports one image named <case id>__<camera>__f<k>.png into IMAGE_DIR (OUTSIDE the repository),
#      by the owner's hand (default) or by the owner-configured command (AUTOMATION = True and ENSCAPE_EXPORT_COMMAND set by the owner at setup),
#   5. appends a line to IMAGE_DIR/manifest.jsonl (case id, camera, frame, file name, Enscape build string typed by the owner, timestamp).
# Then analyse_enscape.py reads IMAGE_DIR and writes statistics only. Images never go into the repository (.gitignore blocks them).
#
# Edit the CONFIG block, run with LIMIT = 3 first (smoke), then LIMIT = 0.
import json, math, os, time
import System
import Rhino
import Rhino.Geometry as rg
import Rhino.DocObjects as rdo
import scriptcontext as sc

# ----------------------------------------------------------------------------------------------- CONFIG (the owner edits)
REPO = r"C:\path\to\miniature-pancake"
IMAGE_DIR = r"C:\d8_enscape_images"          # must be OUTSIDE the repository
ENSCAPE_BUILD = ""                            # typed by the owner, e.g. the version string shown in the program's own About box
LIMIT = 3                                     # 3 = smoke test, 0 = every scene
ONLY = ""                                     # comma list of id prefixes, e.g. "ENS-FOV,ENS-EXP"
AUTOMATION = False                            # False = the owner exports each image by hand when asked. True only if the owner agreed.
ENSCAPE_EXPORT_COMMAND = ""                   # owner-provided Rhino command name that starts the normal image export, used only if AUTOMATION
EXPORT_WAIT_SECONDS = 20                      # how long to wait for the file to appear when AUTOMATION is on

CASES = os.path.join(REPO, "parity", "oracle", "enscape", "cases_enscape.jsonl")
P3, V3 = rg.Point3d, rg.Vector3d


def srgb_to_color(lin):
    c = lin * 12.92 if lin <= 0.0031308 else 1.055 * lin ** (1 / 2.4) - 0.055
    v = int(round(max(0.0, min(1.0, c)) * 255))
    return System.Drawing.Color.FromArgb(v, v, v)


def make_material(doc, m):
    """Rhino material from our parameter dict (public RhinoCommon only). Returns the material index, or -1."""
    mt = rdo.Material()
    base = srgb_to_color(m["albedo"]) if "tint" not in m else System.Drawing.Color.FromArgb(
        int(255 * min(1.0, srgb_to_color(m["albedo"]).R / 255.0 * m["tint"][0])), int(255 * min(1.0, srgb_to_color(m["albedo"]).G / 255.0 * m["tint"][1])),
        int(255 * min(1.0, srgb_to_color(m["albedo"]).B / 255.0 * m["tint"][2])))
    mt.DiffuseColor = base
    mt.Transparency = 1.0 - m.get("opacity", 1.0)
    mt.IndexOfRefraction = m.get("ior", 1.5)
    if m.get("emissive", 0.0) > 0:
        e = max(0, min(255, int(round(255 * min(1.0, m["emissive"] / 10.0)))))
        mt.EmissionColor = System.Drawing.Color.FromArgb(e, e, e)
    try:  # physically based block where the Rhino build has it
        pbr = mt.PhysicallyBased
        pbr.Roughness = m.get("roughness", 1.0)
        pbr.Metallic = m.get("metallic", 0.0)
    except Exception:
        pass
    return doc.Materials.Add(mt)


def add(doc, geo, m):
    attr = rdo.ObjectAttributes()
    idx = make_material(doc, m)
    if idx >= 0:
        attr.MaterialIndex = idx
        attr.MaterialSource = rdo.ObjectMaterialSource.MaterialFromObject
    if isinstance(geo, rg.Brep):
        return doc.Objects.AddBrep(geo, attr)
    if isinstance(geo, rg.Mesh):
        return doc.Objects.AddMesh(geo, attr)
    return doc.Objects.Add(geo, attr)


def frame_of(normal):
    n = V3(*normal)
    n.Unitize()
    ref = V3.ZAxis if abs(n.Z) < 0.99 else V3.XAxis
    x = V3.CrossProduct(ref, n)
    x.Unitize()
    return rg.Plane(P3.Origin, x, V3.CrossProduct(n, x))


def build_primitive(doc, p):
    t, m = p["type"], p["material"]
    o = p.get("origin", [0, 0, 0])
    if t in ("plane", "panel"):
        w, h = p["size"][0], p["size"][1]
        if t == "plane" and "normal" not in p:  # horizontal ground, centred on its origin
            pl = rg.Plane(P3(o[0], o[1], o[2]), V3.ZAxis)
            s = rg.PlaneSurface(pl, rg.Interval(-w / 2, w / 2), rg.Interval(-h / 2, h / 2))
        elif "normal" in p and t == "plane":  # wall centred on its origin
            pl = frame_of(p["normal"])
            pl.Origin = P3(o[0], o[1], o[2])
            s = rg.PlaneSurface(pl, rg.Interval(-w / 2, w / 2), rg.Interval(-h / 2, h / 2))
        else:  # panel: origin is the lower-left corner, extends along plane x (world x) and plane y (world z)
            pl = rg.Plane(P3(o[0], o[1], o[2]), V3.XAxis, V3.ZAxis)
            s = rg.PlaneSurface(pl, rg.Interval(0, w), rg.Interval(0, h))
        return [add(doc, s.ToBrep(), m)]
    if t == "box":
        sz = p["size"]
        return [add(doc, rg.Brep.CreateFromBox(rg.BoundingBox(o[0], o[1], o[2], o[0] + sz[0], o[1] + sz[1], o[2] + sz[2])), m)]
    if t == "sphere":
        return [add(doc, rg.Sphere(P3(*o), p["r"]).ToBrep(), m)]
    if t == "dome":
        return [add(doc, rg.Brep.CreateFromSphere(rg.Sphere(P3.Origin, p["r"])), m)]
    if t == "disc":
        pl = frame_of(p["normal"])
        pl.Origin = P3(*o)
        return [add(doc, rg.Brep.CreatePlanarBreps(rg.Circle(pl, p["r"]).ToNurbsCurve(), doc.ModelAbsoluteTolerance)[0], m)]
    if t == "bars":
        ids = []
        for x in p["xs"]:
            bw = p["bar_width"]
            ids.append(add(doc, rg.Brep.CreateFromBox(rg.BoundingBox(x - bw / 2, o[1] - 0.01, -p["height"] / 2, x + bw / 2, o[1], p["height"] / 2)), m))
        return ids
    if t == "room":  # inside-out box: six panels facing inwards
        w, d, h = p["size"]
        b = rg.Brep.CreateFromBox(rg.BoundingBox(-w / 2, -d / 2, -h / 2, w / 2, d / 2, h / 2))
        b.Flip()
        return [add(doc, b, m)]
    raise ValueError("scene primitive " + t)


def build_lights(doc, lights):
    for l in lights:
        if l["type"] not in ("point", "spot"):
            continue  # photometric and sun_only are handled by the owner's manual settings
        lt = rg.Light()
        lt.LightStyle = rg.LightStyle.WorldSpot if l["type"] == "spot" else rg.LightStyle.WorldPoint
        lt.Location = P3(*l["pos"])
        if l["type"] == "spot":
            lt.Direction = V3(*l["dir"])
            lt.SpotAngleRadians = math.radians(l["cone_deg"] / 2.0)
        lt.Intensity = 1.0  # the host's own intensity scale; the case's candela value is a MANUAL SETTING
        doc.Objects.AddLight(lt)


def set_camera(view, c):
    vp = view.ActiveViewport
    if "ortho_width" in c:
        vp.ChangeToParallelProjection(True)
    else:
        vp.ChangeToPerspectiveProjection(True, 50.0)
    vp.SetCameraLocations(P3(*c["target"]), P3(*c["pos"]))
    if "ortho_width" not in c:
        vp.Camera35mmLensLength = 18.0 / math.tan(math.radians(c["fov_deg"] / 2.0))  # 36 mm frame width, horizontal FOV
    w, h = c["res"]
    try:
        view.Size = System.Drawing.Size(int(w), int(h))
    except Exception:
        pass
    view.Redraw()


def wait_for_file(path, seconds):
    t0 = time.time()
    while time.time() - t0 < seconds:
        if os.path.exists(path) and os.path.getsize(path) > 0:
            return True
        Rhino.RhinoApp.Wait()
        time.sleep(0.5)
    return False


def main():
    doc = sc.doc
    if doc.Objects.Count != 0:
        raise RuntimeError("open a NEW EMPTY Rhino document first: this script clears the document before every scene")
    doc.ModelUnitSystem = Rhino.UnitSystem.Meters
    if os.path.abspath(IMAGE_DIR).lower().startswith(os.path.abspath(REPO).lower()):
        raise RuntimeError("IMAGE_DIR is inside the repository: images must never be committed")
    if not os.path.isdir(IMAGE_DIR):
        os.makedirs(IMAGE_DIR)
    only = [s for s in ONLY.split(",") if s]
    manifest = open(os.path.join(IMAGE_DIR, "manifest.jsonl"), "a")
    n = 0
    for line in open(CASES, encoding="utf-8"):
        if not line.strip():
            continue
        c = json.loads(line)
        if only and not any(c["id"].startswith(p) for p in only):
            continue
        if LIMIT and n >= LIMIT:
            break
        n += 1
        doc.Objects.Clear()
        for p in c["scene"]:
            build_primitive(doc, p)
        build_lights(doc, c["lights"])
        doc.Views.Redraw()
        print("=" * 78)
        print("SCENE %s: %s" % (c["id"], c["title"]))
        print("MANUAL SETTINGS (owner enters in the program's UI): " + json.dumps(c["settings"], sort_keys=True))
        for l in c["lights"]:
            if l["type"] in ("point", "spot", "photometric"):
                print("LIGHT: " + json.dumps(l, sort_keys=True))
                if l["type"] == "photometric":
                    print("   photometric file to load: %s (written by gen_scenes.py --write-ies)" % l["file"])
        print("OWNER-SUPERVISED: apply the settings above, then press Enter in the console (or click OK) to start the captures.")
        Rhino.UI.Dialogs.ShowMessage("Scene %s ready. Apply the manual settings printed in the console, then press OK." % c["id"], "Observer", Rhino.UI.ShowMessageButton.OK, Rhino.UI.ShowMessageIcon.Information)
        view = doc.Views.ActiveView
        for cm in c["cameras"]:
            set_camera(view, cm)
            for k in range(c["frames"]):
                name = "%s__%s__f%02d.png" % (c["id"], cm["name"], k)
                path = os.path.join(IMAGE_DIR, name)
                if AUTOMATION and ENSCAPE_EXPORT_COMMAND:
                    Rhino.RhinoApp.RunScript('-_' + ENSCAPE_EXPORT_COMMAND if not ENSCAPE_EXPORT_COMMAND.startswith("-") else ENSCAPE_EXPORT_COMMAND, False)
                    ok = wait_for_file(path, EXPORT_WAIT_SECONDS)
                else:
                    Rhino.UI.Dialogs.ShowMessage("OWNER-SUPERVISED: export one image of camera '%s' (frame %d of %d) as\n%s\nthen press OK." % (cm["name"], k + 1, c["frames"], path),
                                                 "Observer", Rhino.UI.ShowMessageButton.OK, Rhino.UI.ShowMessageIcon.Information)
                    ok = os.path.exists(path)
                manifest.write(json.dumps({"id": c["id"], "camera": cm["name"], "frame": k, "file": name, "found": ok, "build": ENSCAPE_BUILD,
                                           "rhino": str(Rhino.RhinoApp.Version), "t": time.strftime("%Y-%m-%dT%H:%M:%S")}) + "\n")
                manifest.flush()
    manifest.close()
    print("done: %d scenes; images are in %s (not in the repository)" % (n, IMAGE_DIR))


main()
