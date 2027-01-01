#! python3
# Fresh Observer prompt-walk (own code). For every Rhino command: start it with fixtures selected, then step through its prompts feeding standard
# inputs; record per stage ONLY the option NAMES shown (identifiers), whether a numeric default is shown, and the geometry/doc change at the end.
# Vendor prompt sentences are never stored. env: D8_OUT, D8_SHARD="i/n", D8_ONLY, D8_STAGE_S (seconds per stage, default 0.45)
import json, os, re, time, threading, ctypes, ctypes.wintypes, traceback
import Rhino
import Rhino.Geometry as rg
import scriptcontext as sc
import System

OUT = os.environ["D8_OUT"]
STATE = OUT + ".state"
SHARD_I, SHARD_N = [int(x) for x in os.environ.get("D8_SHARD", "0/1").split("/")]
ONLY = [s for s in os.environ.get("D8_ONLY", "").split(",") if s]
STAGE_S = float(os.environ.get("D8_STAGE_S", "0.45"))
MAXSTAGES = 9
DENY = re.compile(r"^(Exit|Quit|Restart.*|CrashRhino|Shutdown.*|.*Crash.*|.*Hang.*|New|NewFile.*|Open.*|Save.*|Revert|Import.*|Export.*|Insert|Print.*|Worksession.*|Attach.*|Detach.*|"
                  r"LoadFile.*|Screenshot.*|RunScript|RunPythonScript|ScriptEditor|EditPythonScript|Python.*Editor|Grasshopper.*|Help.*|About.*|Check.*Update.*|Sign.*|Login|Logout|Cloud.*|.*Upload.*|"
                  r"SendFeedback|Feedback|.*Web.*|PackageManager|Install.*|Uninstall.*|Plug.*|Rhino.*Account.*|Licen.*|.*Support.*|Tutorial.*|.*Forum.*|Options|Toolbar.*|Alias.*|Customize.*|Reset.*|Restore.*|"
                  r".*Settings.*|.*Toolbar|StartPageSettings|CommandHistory.*|Test.*|.*Debug.*|Enscape.*)$", re.I)
u = ctypes.windll.user32
doc = sc.doc
st = {"cmd": False, "stages": [], "stop": False, "dlg": 0, "feed": 0}
MAIN = System.Diagnostics.Process.GetCurrentProcess().MainWindowHandle.ToInt64()
PID = os.getpid()
WM_CLOSE, WM_KEYDOWN, WM_KEYUP = 0x10, 0x100, 0x101
WNDENUM = ctypes.WINFUNCTYPE(ctypes.c_bool, ctypes.wintypes.HWND, ctypes.wintypes.LPARAM)
INPUTS = ["1,1,0", "6,2,0", "4", "8,7,0", "2.5", "0,5,0", "3", "_Enter", "_Enter"]
OPT_RX = re.compile(r"\(([^()]*)\)\s*:?\s*$")


def _escape():
    kids = []
    u.EnumChildWindows(MAIN, WNDENUM(lambda c, _: (kids.append(c) or True)), 0)
    for h in [MAIN] + kids:
        u.PostMessageW(h, WM_KEYDOWN, 0x1B, 0x00010001)
        u.PostMessageW(h, WM_KEYUP, 0x1B, 0xC0010001)


def _close_dialogs():
    def cb(h, _):
        if u.IsWindowVisible(h) and h != MAIN:
            p = ctypes.wintypes.DWORD()
            u.GetWindowThreadProcessId(h, ctypes.byref(p))
            if p.value == PID:
                buf = ctypes.create_unicode_buffer(300)
                u.GetWindowTextW(h, buf, 300)
                if buf.value and "Rhino 8" not in buf.value and buf.value not in ("Default IME", "MSCTFIME UI"):
                    u.PostMessageW(h, WM_CLOSE, 0, 0)
                    st["dlg"] += 1
        return True
    u.EnumWindows(WNDENUM(cb), 0)


def parse(prompt):
    opts, dflt = [], None
    m = OPT_RX.search(prompt or "")
    if m:
        opts = [re.sub(r"=.*$", "", t) for t in m.group(1).split() if t]
    d = re.search(r"<([-0-9.,]+)>", prompt or "")
    if d:
        dflt = d.group(1)
    return opts, dflt


def walker():
    i = 0
    last = None
    while not st["stop"]:
        time.sleep(STAGE_S)
        if not st["cmd"]:
            continue
        try:
            p = Rhino.RhinoApp.CommandPrompt
        except Exception:
            continue
        opts, dflt = parse(p)
        key = (tuple(opts), dflt, p[:12] if p else "")
        if len(st["stages"]) < MAXSTAGES:
            st["stages"].append({"opts": opts, "default": dflt, "repeat": key == last})
        last = key
        if len(st["stages"]) >= MAXSTAGES:
            _close_dialogs(); _escape(); time.sleep(0.4)
            continue
        _close_dialogs()
        try:
            Rhino.RhinoApp.SendKeystrokes(INPUTS[i % len(INPUTS)], True)
            st["feed"] += 1
        except Exception:
            pass
        i += 1


threading.Thread(target=walker, daemon=True).start()


def fixtures():
    for o in list(doc.Objects):
        doc.Objects.Delete(o.Id, True)
    f = {}
    A = doc.Objects
    f["circle"] = A.AddCurve(rg.Circle(rg.Plane.WorldXY, 5.0).ToNurbsCurve())
    f["open"] = A.AddCurve(rg.Curve.CreateInterpolatedCurve([rg.Point3d(0, 12, 0), rg.Point3d(3, 14, 2), rg.Point3d(7, 12, 1), rg.Point3d(10, 15, 0)], 3))
    f["box"] = A.AddBrep(rg.Brep.CreateFromBox(rg.BoundingBox(20, 0, 0, 30, 10, 10)))
    f["srf"] = A.AddSurface(rg.PlaneSurface(rg.Plane.WorldXY, rg.Interval(40, 50), rg.Interval(0, 10)))
    f["mesh"] = A.AddMesh(rg.Mesh.CreateFromBox(rg.BoundingBox(60, 0, 0, 70, 10, 10), 2, 2, 2))
    return f


CONTEXTS = [("c0", []), ("c1", ["circle", "open"]), ("c2", ["box"]), ("c3", ["srf"]), ("c4", ["mesh"])]


def count_by_type():
    d = {}
    for o in doc.Objects:
        t = type(o.Geometry).__name__
        d[t] = d.get(t, 0) + 1
    return d


def walk_one(name, sel):
    fx = fixtures()
    for k in sel:
        doc.Objects.Select(fx[k])
    n0 = count_by_type()
    st["stages"] = []
    st["dlg"] = st["feed"] = 0
    st["cmd"] = True
    t = time.time()
    try:
        ran = Rhino.RhinoApp.RunScript("-_" + name, False)
    except Exception:
        ran = None
    st["cmd"] = False
    dt = time.time() - t
    n1 = count_by_type()
    delta = {k: n1.get(k, 0) - n0.get(k, 0) for k in set(n0) | set(n1) if n1.get(k, 0) != n0.get(k, 0)}
    stages = st["stages"]
    # drop trailing repeated stages
    while len(stages) > 1 and stages[-1]["repeat"]:
        stages.pop()
    return {"ran": 1 if ran else 0, "ms": int(dt * 1000), "stages": [{"o": s["opts"], "d": s["default"]} for s in stages], "fed": st["feed"], "delta": delta, **({"dlg": st["dlg"]} if st["dlg"] else {})}


def main():
    names = sorted(set(Rhino.Commands.Command.GetCommandNames(True, False)))
    idx = {n: i + 1 for i, n in enumerate(names)}
    done = set()
    import glob
    for pth in glob.glob(os.path.join(os.path.dirname(OUT), os.environ.get("D8_DONEGLOB", "walk*.jsonl"))):
        for l in open(pth, encoding="utf-8"):
            if l.strip():
                try:
                    done.add(json.loads(l)["name"])
                except Exception:
                    pass
    crashed = None
    if os.path.exists(STATE):
        s = open(STATE, encoding="utf-8").read().strip()
        if s.startswith("RUN "):
            crashed = s[4:]
    build = str(Rhino.RhinoApp.Version)
    mine = [n for i, n in enumerate(names) if i % SHARD_N == SHARD_I and (not ONLY or any(n.lower().startswith(p.lower()) for p in ONLY))]
    with open(OUT, "a", encoding="utf-8", newline="\n") as f:
        if crashed and crashed not in done:
            f.write(json.dumps({"id": "RHN-WLK-%04d" % idx[crashed], "name": crashed, "build": build, "ok": False, "error": "RhinoCrashed", "out": {}, "ms": 0}, sort_keys=True) + "\n")
            done.add(crashed)
        for name in mine:
            if name in done:
                continue
            rec = {"id": "RHN-WLK-%04d" % idx[name], "name": name, "build": build, "tolerance": doc.ModelAbsoluteTolerance, "ok": True, "out": {}, "ms": 0}
            t0 = time.time()
            if DENY.match(name):
                rec["out"] = {"skipped": 1}
            else:
                open(STATE, "w", encoding="utf-8").write("RUN " + name)
                res = {}
                try:
                    for cid, sel in CONTEXTS:
                        res[cid] = walk_one(name, sel)
                        if cid == "c0" and res[cid]["ran"] == 1 and not res[cid]["stages"] and not res[cid]["delta"]:
                            pass
                except Exception as e:
                    rec["ok"] = False
                    rec["error"] = type(e).__name__
                rec["out"] = {"ctx": res}
                open(STATE, "w", encoding="utf-8").write("IDLE")
            rec["ms"] = int((time.time() - t0) * 1000)
            f.write(json.dumps(rec, sort_keys=True, separators=(",", ":")) + "\n")
            f.flush()
    st["stop"] = True
    open(OUT + ".done", "w").write("done")


try:
    main()
except BaseException:
    open(OUT + ".err", "a", encoding="utf-8").write(traceback.format_exc())
    st["stop"] = True

