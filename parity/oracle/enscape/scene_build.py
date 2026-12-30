#! python3
# Enscape Phase B kit, Rhino side (Observer tooling; public RhinoCommon only; no vendor content).
# Builds ONE of our own analytic scenes in the active Rhino document, with our own materials (plain diffuse colours we choose)
# and a camera we set, so Enscape (which follows the Rhino view) renders it.
#   env: D8_CASES (cases.jsonl)   D8_CASE_ID (one case id)
# Units: scene dimensions in cases.jsonl are metres; the document is switched to metres so Enscape sees real-world sizes.
import json, os, math
import Rhino
import Rhino.Geometry as rg
import scriptcontext as sc
from System.Drawing import Color


def load_case():
    want = os.environ["D8_CASE_ID"]
    with open(os.environ["D8_CASES"], encoding="utf-8") as f:
        for line in f:
            if line.strip():
                c = json.loads(line)
                if c["id"] == want:
                    return c
    raise KeyError(want)


def material_index(doc, rgb255):
    m = Rhino.DocObjects.Material()
    m.DiffuseColor = Color.FromArgb(255, rgb255[0], rgb255[1], rgb255[2])
    m.AmbientColor = m.DiffuseColor
    m.Reflectivity = 0.0
    m.Transparency = 0.0
    m.Shine = 0.0
    return doc.Materials.Add(m)


def add_box(doc, x0, y0, z0, x1, y1, z1, rgb255, name):
    brep = rg.Brep.CreateFromBox(rg.BoundingBox(x0, y0, z0, x1, y1, z1))
    a = Rhino.DocObjects.ObjectAttributes()
    a.Name = name
    a.MaterialIndex = material_index(doc, rgb255)
    a.MaterialSource = Rhino.DocObjects.ObjectMaterialSource.MaterialFromObject
    a.ColorSource = Rhino.DocObjects.ObjectColorSource.ColorFromObject
    a.ObjectColor = Color.FromArgb(255, rgb255[0], rgb255[1], rgb255[2])
    doc.Objects.AddBrep(brep, a)


def main():
    c = load_case()
    doc = sc.doc
    doc.ModelUnitSystem = Rhino.UnitSystem.Meters
    for o in list(doc.Objects):
        doc.Objects.Delete(o, True)
    s = c["scene"]
    kind = s["kind"]
    if kind == "tiles":
        # a strip of equal square tiles lying on the ground (top face at z=0), on a large ground slab of one colour
        n, w = len(s["tiles"]), s["tile"]
        x0 = -n * w / 2.0
        add_box(doc, -200, -200, -1, 200, 200, -0.001, s["ground_srgb"], "ground")
        for i, rgb in enumerate(s["tiles"]):
            add_box(doc, x0 + i * w, -w / 2.0, -0.001, x0 + (i + 1) * w, w / 2.0, 0.0, rgb, "tile%d" % i)
    elif kind == "wall":
        # a flat wall of alternating vertical stripes of known width at distance d (for camera field-of-view and framing checks)
        n, w, h = s["stripes"], s["stripe_w"], s["height"]
        x0 = -n * w / 2.0
        add_box(doc, -200, -200, -1, 200, 200, -0.001, s["ground_srgb"], "ground")
        for i in range(n):
            g = s["stripe_a"] if i % 2 == 0 else s["stripe_b"]
            add_box(doc, x0 + i * w, 0, 0, x0 + (i + 1) * w, 0.1, h, g, "stripe%d" % i)
    elif kind == "post":
        # a vertical post of known height on the ground (shadow length gives the sun elevation seen from above)
        add_box(doc, -200, -200, -1, 200, 200, -0.001, s["ground_srgb"], "ground")
        r, h = s["post_w"] / 2.0, s["post_h"]
        add_box(doc, -r, -r, 0, r, r, h, s["post_srgb"], "post")
        add_box(doc, 3.0, -0.5, -0.001, 4.0, 0.5, 0.0, s["post_srgb"], "reference_tile")  # 1 m square: pixel scale
    elif kind == "empty":
        add_box(doc, -200, -200, -1, 200, 200, -0.001, s["ground_srgb"], "ground")
    else:
        raise ValueError(kind)

    cam = c["camera"]
    view = doc.Views.ActiveView
    vp = view.ActiveViewport
    vp.ChangeToPerspectiveProjection(True, cam["lens_mm"])
    loc = rg.Point3d(*cam["location"])
    tgt = rg.Point3d(*cam["target"])
    vp.SetCameraLocations(tgt, loc)
    vp.CameraUp = rg.Vector3d(*cam.get("up", [0, 0, 1]))
    vp.Camera35mmLensLength = cam["lens_mm"]
    doc.Views.Redraw()
    print("scene %s built" % c["id"])


main()
