#! python3
# Menu walk (own code): invoke every leaf item of Rhino's menu bar once, by its menu command id, in THIS Rhino window, and record which command ran
# (identifier), whether a dialog opened (window class only; titles stay in a local-only file), geometry/doc changes. Runs in a background thread so the UI stays live.
import json, os, re, time, threading, ctypes, ctypes.wintypes, traceback
import Rhino
import Rhino.Geometry as rg
import scriptcontext as sc
import System

TSV = r"C:\Dino8Observer\fresh\out\menu_dump.tsv"
OUT = r"C:\Dino8Observer\fresh\out\menu_walk4.jsonl"
LOCAL = r"C:\Dino8Observer\fresh\out\menu_walk4_local_titles.jsonl"
u = ctypes.windll.user32
doc = sc.doc
PID = os.getpid()
WNDENUM = ctypes.WINFUNCTYPE(ctypes.c_bool, ctypes.wintypes.HWND, ctypes.wintypes.LPARAM)


def find_main():
    res = []

    def cb(h, _):
        if u.IsWindowVisible(h):
            p = ctypes.wintypes.DWORD(); u.GetWindowThreadProcessId(h, ctypes.byref(p))
            if p.value == PID:
                cl = ctypes.create_unicode_buffer(100); u.GetClassNameW(h, cl, 100)
                tt = ctypes.create_unicode_buffer(300); u.GetWindowTextW(h, tt, 300)
                if cl.value.startswith("Afx:") and "Rhino 8" in tt.value:
                    res.append(h)
        return True
    u.EnumWindows(WNDENUM(cb), 0)
    return res[0] if res else 0


MAIN = find_main()
DENY = re.compile(r"(Exit|Close|Help|Update|Sign|Licen|Web ?Browser|Account|Learn|Forum|Tutorial|Cloud|Feedback|Install|Package|Customize|Toolbar|Reset|Restore|Default|Save|Open|Revert|New\.\.\.|Print|Import|Export|Insert\.\.\.|Plug-?in|Script|Python|Enscape|Grasshopper|Check for|About|Support|Report|Worksession|Recent)", re.I)
INPUT_PTS = ["1,1,0", "6,2,0", "4", "8,7,0", "2.5", "0,5,0", "3"]


def clean(s):
    return re.sub(r"\t.*$", "", s.replace("&", "")).strip()


def top_windows():
    out = []

    def cb(h, _):
        if u.IsWindowVisible(h) and h != MAIN:
            p = ctypes.wintypes.DWORD()
            u.GetWindowThreadProcessId(h, ctypes.byref(p))
            if p.value == PID:
                buf = ctypes.create_unicode_buffer(300); u.GetWindowTextW(h, buf, 300)
                cl = ctypes.create_unicode_buffer(100); u.GetClassNameW(h, cl, 100)
                if buf.value and buf.value not in ("Default IME", "MSCTFIME UI", "Rhinoceros") and not cl.value.startswith("Afx:") and not buf.value.startswith("Untitled -") and " - Rhino 8" not in buf.value:
                    out.append((h, buf.value, cl.value))
        return True
    u.EnumWindows(WNDENUM(cb), 0)
    return out


def esc():
    kids = []
    u.EnumChildWindows(MAIN, WNDENUM(lambda c, _: (kids.append(c) or True)), 0)
    for h in [MAIN] + kids:
        u.PostMessageW(h, 0x100, 0x1B, 0x00010001)
        u.PostMessageW(h, 0x101, 0x1B, 0xC0010001)


def fixtures_select():
    for o in list(doc.Objects):
        doc.Objects.Delete(o.Id, True)
    A = doc.Objects
    ids = [A.AddCurve(rg.Circle(rg.Plane.WorldXY, 5.0).ToNurbsCurve()),
           A.AddBrep(rg.Brep.CreateFromBox(rg.BoundingBox(20, 0, 0, 30, 10, 10))),
           A.AddSurface(rg.PlaneSurface(rg.Plane.WorldXY, rg.Interval(40, 50), rg.Interval(0, 10))),
           A.AddMesh(rg.Mesh.CreateFromBox(rg.BoundingBox(60, 0, 0, 70, 10, 10), 2, 2, 2))]
    for i in ids:
        doc.Objects.Select(i)


def counts():
    d = {}
    for o in doc.Objects:
        t = type(o.Geometry).__name__
        d[t] = d.get(t, 0) + 1
    return d


def worker():
    rows = []
    for l in open(TSV, encoding="utf-8"):
        p = l.rstrip("\n").split("\t")
        if len(p) == 4 and p[1] == "item" and p[2] not in ("0", "4294967295"):
            rows.append((int(p[2]), p[3]))
    done = set()
    if os.path.exists(OUT):
        for l in open(OUT, encoding="utf-8"):
            if l.strip():
                done.add(json.loads(l)["menu_id"])
    fo = open(OUT, "a", encoding="utf-8", newline="\n")
    STATE = OUT + ".state"
    if os.path.exists(STATE):
        cr = open(STATE).read().strip()
        if cr.startswith("RUN "):
            cid = int(cr[4:])
            if cid not in done:
                fo.write(json.dumps({"id": "RHN-MENU-CRASH", "menu_id": cid, "ok": False, "error": "RhinoCrashedOrExited", "out": {}}, sort_keys=True) + "\n"); fo.flush()
                done.add(cid)
    fl = open(LOCAL, "a", encoding="utf-8", newline="\n")
    build = str(Rhino.RhinoApp.Version)
    for idx, (mid, path) in enumerate(rows, 1):
        if mid in done:
            continue
        label = path
        rec = {"id": "RHN-MENU-%04d" % idx, "menu_id": mid, "depth": path.count("/"), "build": build, "ok": True, "out": {}}
        if DENY.search(label):
            rec["out"] = {"skipped": 1}
        else:
            open(STATE, "w").write("RUN %d" % mid)
            try:
                try:
                    doc.Modified = False
                except Exception:
                    pass
                fixtures_select()
                try:
                    doc.Modified = False
                except Exception:
                    pass
                n0 = counts()
                h0 = Rhino.RhinoApp.CommandHistoryWindowText or ""
                wins0 = {w[0] for w in top_windows()}
                t0 = time.time()
                u.PostMessageW(MAIN, 0x111, mid, 0)  # WM_COMMAND: choose this menu item
                time.sleep(0.5)
                dlgs = {}
                fed = 0
                while time.time() - t0 < 1.3:
                    new = [w for w in top_windows() if w[0] not in wins0]
                    for w in new:
                        dlgs[w[2]] = dlgs.get(w[2], 0) + 1
                        fl.write(json.dumps({"menu_id": mid, "path": path, "dialog_title": w[1]}) + "\n")
                        u.PostMessageW(w[0], 0x10, 0, 0)
                    if not Rhino.Commands.Command.InCommand() and not new:
                        break
                    time.sleep(0.25)
                if Rhino.Commands.Command.InCommand():
                    esc(); time.sleep(0.5)
                h1 = Rhino.RhinoApp.CommandHistoryWindowText or ""
                newtext = h1[len(h0):] if h1.startswith(h0) else h1[-600:]
                cmds = re.findall(r"(?:^|\n)\s*Command:\s*(-?_?[A-Za-z][A-Za-z0-9_]*)", newtext)
                n1 = counts()
                delta = {k: n1.get(k, 0) - n0.get(k, 0) for k in set(n0) | set(n1) if n1.get(k, 0) != n0.get(k, 0)}
                rec["out"] = {"commands": cmds[:6], "dialogs": dlgs, "fed": fed, "delta": delta, "ms": int((time.time() - t0) * 1000)}
                if not cmds:
                    rec["out"]["no_command_echo"] = 1
            except Exception as e:
                rec["ok"] = False
                rec["error"] = type(e).__name__
        fo.write(json.dumps(rec, sort_keys=True, separators=(",", ":")) + "\n")
        fo.flush(); fl.flush()
    open(OUT + ".done", "w").write("done")


try:
    threading.Thread(target=worker, daemon=True).start()
except BaseException:
    open(OUT + ".err", "a").write(traceback.format_exc())



