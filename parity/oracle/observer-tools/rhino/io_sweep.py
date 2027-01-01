#! python3
# File I/O sweep (own code). Exports a standard fixture set to every format Rhino will write, re-imports each file into a clean document and records
# numbers only (file size, whether written, object counts and totals after re-import). Files stay in the work folder, never in the repo.
import json, os, re, time, threading, ctypes, ctypes.wintypes, traceback
import Rhino
import Rhino.Geometry as rg
import scriptcontext as sc
import System

OUT = os.environ.get("D8_OUT", r"C:\Dino8Observer\fresh\out\io_sweep.jsonl")
WORK = r"C:\Dino8Observer\fresh\iofiles"
os.makedirs(WORK, exist_ok=True)
u = ctypes.windll.user32
doc = sc.doc
MAIN = System.Diagnostics.Process.GetCurrentProcess().MainWindowHandle.ToInt64()
PID = os.getpid()
st = {"t0": None, "stop": False, "dlg": 0, "esc": 0}
WNDENUM = ctypes.WINFUNCTYPE(ctypes.c_bool, ctypes.wintypes.HWND, ctypes.wintypes.LPARAM)
VK_RETURN = 0x0D


def _dialogs():
    def cb(h, _):
        if u.IsWindowVisible(h) and h != MAIN:
            p = ctypes.wintypes.DWORD()
            u.GetWindowThreadProcessId(h, ctypes.byref(p))
            if p.value == PID:
                buf = ctypes.create_unicode_buffer(300)
                u.GetWindowTextW(h, buf, 300)
                if buf.value and "Rhino 8" not in buf.value and buf.value not in ("Default IME", "MSCTFIME UI"):
                    # accept the dialog with its default button (Enter), as a user would for default export options
                    u.PostMessageW(h, 0x100, VK_RETURN, 0x001C0001)
                    u.PostMessageW(h, 0x101, VK_RETURN, 0xC01C0001)
                    st["dlg"] += 1
        return True
    u.EnumWindows(WNDENUM(cb), 0)


def watchdog():
    while not st["stop"]:
        time.sleep(0.6)
        if st["t0"] is not None:
            _dialogs()
            if time.time() - st["t0"] > 25:
                kids = []
                u.EnumChildWindows(MAIN, WNDENUM(lambda c, _: (kids.append(c) or True)), 0)
                for h in [MAIN] + kids:
                    u.PostMessageW(h, 0x100, 0x1B, 0x00010001)
                    u.PostMessageW(h, 0x101, 0x1B, 0xC0010001)
                st["esc"] += 1


threading.Thread(target=watchdog, daemon=True).start()


def clear():
    for o in list(doc.Objects):
        doc.Objects.Delete(o.Id, True)


def fixtures():
    clear()
    A = doc.Objects
    A.AddBrep(rg.Brep.CreateFromBox(rg.BoundingBox(0, 0, 0, 10, 10, 10)))
    A.AddBrep(rg.Sphere(rg.Point3d(25, 5, 5), 5).ToBrep())
    A.AddSurface(rg.PlaneSurface(rg.Plane.WorldXY, rg.Interval(40, 50), rg.Interval(0, 10)))
    A.AddCurve(rg.Curve.CreateInterpolatedCurve([rg.Point3d(0, 20, 0), rg.Point3d(3, 22, 2), rg.Point3d(7, 20, 1), rg.Point3d(10, 23, 0)], 3))
    A.AddCurve(rg.Circle(rg.Plane.WorldXY, 4.0).ToNurbsCurve())
    A.AddMesh(rg.Mesh.CreateFromBox(rg.BoundingBox(60, 0, 0, 70, 10, 10), 2, 2, 2))
    A.AddPoint(rg.Point3d(3, 3, 3))


def summary():
    d = {}
    area = vol = length = 0.0
    bb = rg.BoundingBox.Empty
    for o in doc.Objects:
        g = o.Geometry
        t = type(g).__name__
        d[t] = d.get(t, 0) + 1
        try:
            if isinstance(g, rg.Extrusion):
                g = g.ToBrep()
            if isinstance(g, rg.Brep):
                ap = rg.AreaMassProperties.Compute(g)
                area += ap.Area if ap else 0
                if g.IsSolid:
                    vp = rg.VolumeMassProperties.Compute(g)
                    vol += vp.Volume if vp else 0
            elif isinstance(g, rg.Mesh):
                ap = rg.AreaMassProperties.Compute(g)
                area += ap.Area if ap else 0
            elif isinstance(g, rg.Curve):
                length += g.GetLength()
            bb.Union(g.GetBoundingBox(True))
        except Exception:
            pass
    r6 = lambda x: float("%.6g" % x)
    return {"types": d, "area": r6(area), "volume": r6(vol), "length": r6(length), "bbox": [r6(bb.Min.X), r6(bb.Min.Y), r6(bb.Min.Z), r6(bb.Max.X), r6(bb.Max.Y), r6(bb.Max.Z)] if bb.IsValid else None}


def run(macro):
    st["dlg"] = st["esc"] = 0
    st["t0"] = time.time()
    try:
        ok = Rhino.RhinoApp.RunScript(macro, False)
    except Exception as e:
        ok = None
    st["t0"] = None
    return ok


EXTS = ["3dm", "3ds", "3mf", "ai", "amf", "dwg", "dxf", "dgn", "dwf", "dwfx", "fbx", "gdf", "gts", "igs", "iges", "kml", "lwo", "obj", "off", "pdf", "ply", "pov", "raw", "rib", "sat", "skp", "slc", "step", "stp", "stl", "svg", "txt", "u3d", "vda", "vrml", "wrl", "x_t", "x_b", "xgl", "zpr", "cgm", "csv", "gh", "gha", "glb", "gltf", "usd", "usdz", "e57", "las", "laz", "xyz", "pts", "ifc", "dae", "3dxml", "hdr"]


def main():
    done = set()
    if os.path.exists(OUT):
        for l in open(OUT, encoding="utf-8"):
            if l.strip():
                done.add(json.loads(l)["name"])
    build = str(Rhino.RhinoApp.Version)
    with open(OUT, "a", encoding="utf-8", newline="\n") as f:
        for ext in EXTS:
            if ext in done:
                continue
            path = os.path.join(WORK, "fixture." + ext)
            if os.path.exists(path):
                os.remove(path)
            fixtures()
            before = summary()
            run("-_SelAll")
            t0 = time.time()
            ok_exp = run('-_Export "%s" _Enter _Enter _Enter' % path)
            written = os.path.exists(path)
            size = os.path.getsize(path) if written else 0
            exp_dlg = st["dlg"]
            rec = {"id": "RHN-IO-%s" % ext.upper(), "name": ext, "build": build, "tolerance": doc.ModelAbsoluteTolerance, "ok": True,
                   "out": {"export_ran": 1 if ok_exp else 0, "written": 1 if written else 0, "bytes": size, "export_dialogs": exp_dlg, "export_ms": int((time.time() - t0) * 1000), "source": before}}
            if written and size > 0:
                clear()
                t1 = time.time()
                ok_imp = run('-_Import "%s" _Enter _Enter _Enter' % path)
                rec["out"]["import_ran"] = 1 if ok_imp else 0
                rec["out"]["import_dialogs"] = st["dlg"]
                rec["out"]["import_ms"] = int((time.time() - t1) * 1000)
                rec["out"]["reimported"] = summary()
            else:
                rec["ok"] = False
                rec["error"] = "NotWritten"
            f.write(json.dumps(rec, sort_keys=True, separators=(",", ":")) + "\n")
            f.flush()
        # Rhino-native save family into the work folder
        for nm, mac, fn in (("SaveAs3dm", '-_SaveAs "%s"', "saveas.3dm"), ("SaveSmall", '-_SaveSmall "%s"', "small.3dm"), ("SaveACopy", '-_SaveAs "%s"', "copy.3dm")):
            if nm in done:
                continue
            fixtures()
            p = os.path.join(WORK, fn)
            if os.path.exists(p):
                os.remove(p)
            ok = run(mac % p)
            f.write(json.dumps({"id": "RHN-IO-" + nm.upper(), "name": nm, "build": build, "ok": True, "out": {"ran": 1 if ok else 0, "written": 1 if os.path.exists(p) else 0, "bytes": os.path.getsize(p) if os.path.exists(p) else 0, "dialogs": st["dlg"]}}, sort_keys=True) + "\n")
            f.flush()
    st["stop"] = True
    open(OUT + ".done", "w").write("done")


try:
    main()
except BaseException:
    open(OUT + ".err", "a", encoding="utf-8").write(traceback.format_exc())
    st["stop"] = True
