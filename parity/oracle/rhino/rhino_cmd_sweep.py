#! python3
# Observer tooling (own code): run EVERY Rhino command once in a scratch document and record what it did. Numbers and flags only.
# Skips only commands that would exit, open or save files, install things or need a vendor sign-in (listed with the reason).
import json, os, re, time, threading, ctypes, ctypes.wintypes
import Rhino
import scriptcontext as sc

OUT = os.environ.get("D8_OUT", r"C:\Dino8Observer\work\rhino_cmd_sweep.jsonl")
NAMES = json.load(open(r"C:\Dino8Observer\work\rhino_commands.json"))["names"]
DENY = re.compile(r"^(Exit|Quit|Restart.*|Open.*|New|NewFile.*|Save.*|Import.*|Export.*|Print.*|Install.*|Uninstall.*|PackageManager|Plug.*|Options|Enscape.*|ScriptEditor|EditPythonScript|"
                  r"RunPythonScript|RunScript|Help|About.*|Check.*Update|Sign.*|Login|Logout|Cloud.*|.*Upload.*|SendFeedback|Feedback|Close.*|CrashRhino|Test.*|.*Debug.*|Purge.*|ShowFolder.*|Shutdown.*)$", re.I)
u = ctypes.windll.user32
state = {"t0": None, "name": None, "stop": False}


def watchdog():
    pid = os.getpid()
    while not state["stop"]:
        time.sleep(2)
        # close stray dialogs of this process
        def cb(h, _):
            if u.IsWindowVisible(h):
                p = ctypes.wintypes.DWORD(); u.GetWindowThreadProcessId(h, ctypes.byref(p))
                if p.value == pid:
                    buf = ctypes.create_unicode_buffer(256); u.GetClassNameW(h, buf, 256)
                    if buf.value == "#32770":
                        u.PostMessageW(h, 0x10, 0, 0)  # WM_CLOSE
            return True
        u.EnumWindows(ctypes.WINFUNCTYPE(ctypes.c_bool, ctypes.wintypes.HWND, ctypes.wintypes.LPARAM)(cb), 0)
        if state["t0"] and time.time() - state["t0"] > 20:
            ctypes.windll.user32.keybd_event(0x1B, 0, 0, 0); ctypes.windll.user32.keybd_event(0x1B, 0, 2, 0)  # Escape


threading.Thread(target=watchdog, daemon=True).start()
doc = sc.doc
kinds = {"curves": 0, "breps": 0, "meshes": 0, "points": 0, "extrusions": 0, "surfaces": 0, "subd": 0, "annotations": 0, "other": 0}
done = skipped = errors = 0
with open(OUT, "w", encoding="utf-8", newline="\n") as f:
    for i, name in enumerate(NAMES, 1):
        rec = {"id": "RHN-CMD-%04d" % i, "build": str(Rhino.RhinoApp.Version), "tolerance": doc.ModelAbsoluteTolerance, "ok": True, "out": {}, "ms": 0}
        if DENY.match(name):
            rec["ok"] = False; rec["error"] = "SkippedDeny"; skipped += 1
        else:
            before = {o.Id for o in doc.Objects}
            state["t0"] = time.time(); state["name"] = name
            try:
                ran = Rhino.RhinoApp.RunScript("-_" + name + " _Enter _Enter", False)
            except Exception as e:
                ran = False; rec["error"] = type(e).__name__[:60]
            state["t0"] = None
            new = [o for o in doc.Objects if o.Id not in before]
            c = {k: 0 for k in kinds}
            for o in new:
                g = o.Geometry
                t = type(g).__name__
                k = "curves" if "Curve" in t else "breps" if t == "Brep" else "meshes" if t == "Mesh" else "points" if t == "Point" else "extrusions" if t == "Extrusion" else "surfaces" if "Surface" in t else "subd" if "SubD" in t else "annotations" if ("Dim" in t or "Text" in t or "Leader" in t) else "other"
                c[k] += 1
            rec["out"] = {"returned_true": 1 if ran else 0, "objects_added": len(new)}
            rec["out"].update({k: v for k, v in c.items() if v})
            rec["ms"] = round((time.time() - (state["t0"] or time.time())) * 1000)
            if not ran and "error" not in rec:
                rec["ok"] = False; rec["error"] = "CommandReturnedFalse"; errors += 1
            for o in new:
                doc.Objects.Delete(o.Id, True)
            done += 1
        f.write(json.dumps(rec) + "\n"); f.flush()
state["stop"] = True
print("commands: %d run, %d skipped, %d returned false" % (done, skipped, errors))
