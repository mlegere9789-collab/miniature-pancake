#! python3
# Fresh Observer sweep (own code). Runs EVERY Rhino command against standard fixtures with standard inputs and records what changed.
# Numbers and flags only; command names are public identifiers. Sharded across Rhino instances. Resumable (crash marker + per-command records).
#   env: D8_OUT (jsonl, per shard)  D8_SHARD="i/n"  D8_ONLY (comma name prefixes, optional)  D8_TIMEOUT (seconds, default 1.5)
import json, os, re, time, threading, ctypes, ctypes.wintypes, traceback, math
import Rhino
import Rhino.Geometry as rg
import scriptcontext as sc
import System
from System.Drawing import Color

OUT = os.environ["D8_OUT"]
STATE = OUT + ".state"
SHARD_I, SHARD_N = [int(x) for x in os.environ.get("D8_SHARD", "0/1").split("/")]
ONLY = [s for s in os.environ.get("D8_ONLY", "").split(",") if s]
TIMEOUT = float(os.environ.get("D8_TIMEOUT", "1.5"))
FORCE = set(s for s in os.environ.get("D8_FORCE", "").split(",") if s)

DENY_OLD = [
    ("exit", r"Exit|Quit|Restart.*|CrashRhino|Shutdown.*|.*Crash.*|.*Hang.*"),
    ("files", r"New|NewFile.*|Open.*|Save.*|Revert|Import.*|Export.*|Insert|Print.*|Worksession.*|Attach.*|Detach.*|LoadFile.*|Screenshot.*|RunScript|RunPythonScript|ScriptEditor|EditPythonScript|Python.*Editor|Grasshopper.*"),
    ("network", r"Help.*|About.*|Check.*Update.*|Sign.*|Login|Logout|Cloud.*|.*Upload.*|SendFeedback|Feedback|.*Web.*|PackageManager|Install.*|Uninstall.*|Plug.*|Rhino.*Account.*|Licen.*|.*Support.*|Tutorial.*|.*Forum.*"),
    ("settings", r"Options|Toolbar.*|Alias.*|Customize.*|Reset.*|Restore.*|.*Settings.*|.*Toolbar|Lock.*Toolbar.*|StartPageSettings|CommandHistory.*|Test.*|.*Debug.*"),
    ("enscape", r"Enscape.*"),
]
DENY = []
u = ctypes.windll.user32
doc = sc.doc
state = {"t0": None, "stop": False, "dlg": 0, "esc": 0}
MAIN = System.Diagnostics.Process.GetCurrentProcess().MainWindowHandle.ToInt64()
PID = os.getpid()
WM_CLOSE, WM_KEYDOWN, WM_KEYUP = 0x10, 0x100, 0x101
WNDENUM = ctypes.WINFUNCTYPE(ctypes.c_bool, ctypes.wintypes.HWND, ctypes.wintypes.LPARAM)


def _children(h):
    out = []
    u.EnumChildWindows(h, WNDENUM(lambda c, _: (out.append(c) or True)), 0)
    return out


def _escape():
    for h in [MAIN] + _children(MAIN):
        u.PostMessageW(h, WM_KEYDOWN, 0x1B, 0x00010001)
        u.PostMessageW(h, WM_KEYUP, 0x1B, 0xC0010001)
    state["esc"] += 1


def _close_dialogs():
    def cb(h, _):
        if u.IsWindowVisible(h) and h != MAIN:
            p = ctypes.wintypes.DWORD()
            u.GetWindowThreadProcessId(h, ctypes.byref(p))
            if p.value == PID and not u.GetWindow(h, 4) == 0 or (p.value == PID and h != MAIN):
                buf = ctypes.create_unicode_buffer(300)
                u.GetWindowTextW(h, buf, 300)
                if buf.value and "Rhino 8" not in buf.value and buf.value not in ("Default IME", "MSCTFIME UI"):
                    u.PostMessageW(h, WM_CLOSE, 0, 0)
                    state["dlg"] += 1
        return True
    u.EnumWindows(WNDENUM(cb), 0)


def watchdog():
    while not state["stop"]:
        time.sleep(0.25)
        t0 = state["t0"]
        if t0 and time.time() - t0 > TIMEOUT:
            _close_dialogs()
            _escape()
            time.sleep(0.4)


threading.Thread(target=watchdog, daemon=True).start()


# ---------------------------------------------------------------- fixtures
def fixtures():
    for o in list(doc.Objects):
        doc.Objects.Delete(o.Id, True)
    f = {}
    add = doc.Objects
    f["circle"] = add.AddCurve(rg.Circle(rg.Plane.WorldXY, 5.0).ToNurbsCurve())
    f["open"] = add.AddCurve(rg.Curve.CreateInterpolatedCurve([rg.Point3d(0, 12, 0), rg.Point3d(3, 14, 2), rg.Point3d(7, 12, 1), rg.Point3d(10, 15, 0)], 3))
    f["line"] = add.AddLine(rg.Point3d(-10, -10, 0), rg.Point3d(-2, -6, 3))
    f["point"] = add.AddPoint(rg.Point3d(3, 3, 3))
    f["box"] = add.AddBrep(rg.Brep.CreateFromBox(rg.BoundingBox(20, 0, 0, 30, 10, 10)))
    f["box2"] = add.AddBrep(rg.Brep.CreateFromBox(rg.BoundingBox(25, 5, 5, 35, 15, 15)))
    f["srf"] = add.AddSurface(rg.PlaneSurface(rg.Plane.WorldXY, rg.Interval(40, 50), rg.Interval(0, 10)))
    f["mesh"] = add.AddMesh(rg.Mesh.CreateFromBox(rg.BoundingBox(60, 0, 0, 70, 10, 10), 2, 2, 2))
    try:
        sd = rg.SubD.CreateFromMesh(rg.Mesh.CreateFromBox(rg.BoundingBox(80, 0, 0, 90, 10, 10), 1, 1, 1))
        f["subd"] = add.AddSubD(sd)
    except Exception:
        pass
    return f


RECIPES = [
    ("r01", [], ""),
    ("r02", ["circle", "open"], "_Enter"),
    ("r03", ["circle", "open"], "0,0,0 5,0,0 _Enter"),
    ("r04", ["box"], "_Enter"),
    ("r05", ["box"], "0,0,0 5,0,0 _Enter"),
    ("r06", ["box", "box2"], "_Enter"),
    ("r07", ["srf"], "_Enter"),
    ("r08", ["mesh"], "_Enter"),
    ("r09", ["point"], "_Enter"),
    ("r10", ["subd"], "_Enter"),
    ("r11", [], "0,0,0 10,0,0 10,10,0 0,10,0 0,0,0 _Enter"),
    ("r12", [], "0,0,0 10,10,0 _Enter"),
]


def sig(o):
    g = o.Geometry
    bb = g.GetBoundingBox(True)
    s = [type(g).__name__, round(bb.Min.X, 6), round(bb.Min.Y, 6), round(bb.Min.Z, 6), round(bb.Max.X, 6), round(bb.Max.Y, 6), round(bb.Max.Z, 6)]
    if isinstance(g, rg.Brep):
        s.append(g.Faces.Count)
    elif isinstance(g, rg.Mesh):
        s.append(g.Vertices.Count)
    elif isinstance(g, rg.Curve):
        s.append(g.SpanCount)
    s.append(o.Attributes.LayerIndex)
    return tuple(s)


def rnd(x):
    return float("%.6g" % x) if x == x and abs(x) != float("inf") else None


def meas(g, acc):
    t = type(g).__name__
    d = acc.setdefault(t, {"n": 0})
    d["n"] += 1
    try:
        if isinstance(g, rg.Extrusion):
            g = g.ToBrep()
        if isinstance(g, rg.Curve):
            d["len"] = d.get("len", 0.0) + g.GetLength()
        elif isinstance(g, rg.Brep):
            ap = rg.AreaMassProperties.Compute(g)
            if ap:
                d["area"] = d.get("area", 0.0) + ap.Area
            if g.IsSolid:
                vp = rg.VolumeMassProperties.Compute(g)
                if vp:
                    d["vol"] = d.get("vol", 0.0) + vp.Volume
            d["faces"] = d.get("faces", 0) + g.Faces.Count
        elif isinstance(g, rg.Mesh):
            ap = rg.AreaMassProperties.Compute(g)
            if ap:
                d["area"] = d.get("area", 0.0) + ap.Area
            d["verts"] = d.get("verts", 0) + g.Vertices.Count
            d["faces"] = d.get("faces", 0) + g.Faces.Count
        elif isinstance(g, rg.Point):
            d["sum"] = d.get("sum", 0.0) + g.Location.X + g.Location.Y + g.Location.Z
    except Exception:
        pass


def docsig():
    d = {}
    try:
        d["layers"] = doc.Layers.Count
        d["groups"] = doc.Groups.Count
        d["blocks"] = doc.InstanceDefinitions.Count
        d["views"] = doc.Views.Count
        d["named_views"] = doc.NamedViews.Count
        d["materials"] = doc.Materials.Count
        d["linetypes"] = doc.Linetypes.Count
        d["dimstyles"] = doc.DimStyles.Count
        d["named_cplanes"] = doc.NamedConstructionPlanes.Count
        d["units"] = str(doc.ModelUnitSystem)
        d["tol"] = doc.ModelAbsoluteTolerance
        d["angtol"] = doc.ModelAngleToleranceDegrees
        d["strings"] = doc.Strings.Count
        v = doc.Views.ActiveView.ActiveViewport
        d["cam"] = [round(v.CameraLocation.X, 4), round(v.CameraLocation.Y, 4), round(v.CameraLocation.Z, 4), v.IsParallelProjection, v.Name]
        d["layout"] = [vv.MainViewport.Name for vv in doc.Views][:12]
    except Exception:
        pass
    return d


def run_recipe(name, sel, tail, recipe):
    fx = fixtures()
    for k in sel:
        if k in fx:
            doc.Objects.Select(fx[k])
    before = {o.Id: sig(o) for o in doc.Objects}
    ds0 = docsig()
    state["dlg"] = state["esc"] = 0
    state["t0"] = time.time()
    t = time.time()
    try:
        ran = Rhino.RhinoApp.RunScript(("-_" + name + " " + tail).strip(), False)
    except Exception as e:
        ran = None
    dt = time.time() - t
    state["t0"] = None
    after_objs = list(doc.Objects)
    after = {o.Id: o for o in after_objs}
    added, removed = {}, {}
    mod = 0
    for oid, o in after.items():
        if oid not in before:
            meas(o.Geometry, added)
        elif sig(o) != before[oid]:
            mod += 1
    for oid in before:
        if oid not in after:
            removed["n"] = removed.get("n", 0) + 1
    ds1 = docsig()
    dchg = sorted(k for k in set(ds0) | set(ds1) if ds0.get(k) != ds1.get(k))
    rec = {"ran": 1 if ran else 0, "ms": int(dt * 1000)}
    if added:
        rec["add"] = {k: {kk: (rnd(vv) if isinstance(vv, float) else vv) for kk, vv in v.items()} for k, v in added.items()}
    if removed:
        rec["rem"] = removed["n"]
    if mod:
        rec["mod"] = mod
    if dchg:
        rec["doc"] = dchg
    if state["dlg"]:
        rec["dlg"] = state["dlg"]
    if state["esc"]:
        rec["esc"] = state["esc"]
    if dt >= TIMEOUT:
        rec["waited"] = 1
    return rec


def main():
    names = sorted(set(Rhino.Commands.Command.GetCommandNames(True, False)))
    allnames = names
    idx = {n: i + 1 for i, n in enumerate(allnames)}
    if os.environ.get("D8_NAMES"):
        allow = set(os.environ["D8_NAMES"].split(","))
    done = set()
    if os.path.exists(OUT):
        for l in open(OUT, encoding="utf-8"):
            if l.strip():
                done.add(json.loads(l)["name"])
    crashed = None
    if os.path.exists(STATE):
        s = open(STATE, encoding="utf-8").read().strip()
        if s.startswith("RUN "):
            crashed = s[4:]
    build = str(Rhino.RhinoApp.Version)
    sel_names = [n for n in allnames if not os.environ.get("D8_NAMES") or n in set(os.environ["D8_NAMES"].split(","))]
    mine = [n for i, n in enumerate(sel_names) if i % SHARD_N == SHARD_I and (not ONLY or any(n.lower().startswith(p.lower()) for p in ONLY))]
    with open(OUT, "a", encoding="utf-8", newline="\n") as f:
        if crashed and crashed.split(":")[0] not in done:
            crashed, crashed_recipe = crashed.split(":")[0], (crashed.split(":")[1] if ":" in crashed else None)
            f.write(json.dumps({"id": "RHN-CMD-%04d" % idx[crashed], "name": crashed, "build": build, "tolerance": doc.ModelAbsoluteTolerance, "ok": False, "error": "RhinoCrashed", "out": {"recipe": crashed_recipe}, "ms": 0}, sort_keys=True) + "\n")
            f.flush(); done.add(crashed)
        for name in mine:
            if name in done:
                continue
            rec = {"id": "RHN-CMD-%04d" % idx[name], "name": name, "build": build, "tolerance": doc.ModelAbsoluteTolerance, "ok": True, "out": {}, "ms": 0}
            reason = None if name in FORCE else next((k for k, rx in DENY if rx.match(name)), None)
            t0 = time.time()
            if reason:
                rec["out"] = {"skipped": reason}
            else:
                open(STATE, "w", encoding="utf-8").write("RUN " + name)
                recs = {}
                try:
                    for rid, sel, tail in RECIPES:
                        open(STATE, "w", encoding="utf-8").write("RUN " + name + ":" + rid)
                        recs[rid] = run_recipe(name, sel, tail, rid)
                except Exception as e:
                    rec["ok"] = False
                    rec["error"] = type(e).__name__
                eff = [k for k, v in recs.items() if len(v) > 2 or v.get("add") or v.get("rem") or v.get("mod") or v.get("doc")]
                rec["out"] = {"recipes": recs, "effective": eff}
                open(STATE, "w", encoding="utf-8").write("IDLE")
            rec["ms"] = int((time.time() - t0) * 1000)
            f.write(json.dumps(rec, sort_keys=True, separators=(",", ":")) + "\n")
            f.flush()
    state["stop"] = True
    open(OUT + ".done", "w").write("done")


try:
    main()
except BaseException:
    open(OUT + ".err", "a", encoding="utf-8").write(traceback.format_exc())
    state["stop"] = True


