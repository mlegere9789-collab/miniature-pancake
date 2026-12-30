#!/usr/bin/env python3
"""Run the Revit corpus: install our add-in manifest, start Revit with D8_CASES / D8_OUT set, wait for the output. The one-time unsigned add-in security prompt is a security control and is answered by the OWNER, never by this script.
Usage: python run_revit.py OUT.jsonl [ONLY_PREFIX]      Needs the add-in built into C:\\Dino8Observer\\revit_addin (see D8Observer/).
"""
import os, shutil, subprocess, sys, time

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "archicad"))
import ctypes, ctypes.wintypes
ctypes.windll.shcore.SetProcessDpiAwareness(2)

OUT = os.path.abspath(sys.argv[1])
ONLY = sys.argv[2] if len(sys.argv) > 2 else ""
HERE = os.path.dirname(os.path.abspath(__file__))
REVIT = r"C:\Program Files\Autodesk\Revit 2026\Revit.exe"
ADDIN_DIR = os.path.join(os.environ["APPDATA"], "Autodesk", "Revit", "Addins", "2026")
os.makedirs(ADDIN_DIR, exist_ok=True)
shutil.copy(os.path.join(HERE, "D8Observer", "D8Observer.addin"), ADDIN_DIR)
env = dict(os.environ, D8_CASES=os.path.join(HERE, "cases.jsonl"), D8_OUT=OUT, D8_ONLY=ONLY)
if os.path.exists(OUT):
    os.remove(OUT)
p = subprocess.Popen([REVIT], env=env)
print("revit started", p.pid, flush=True)


def snap_right():
    """keep this chat visible: put the Revit window on the right-hand part of the screen"""
    u = ctypes.windll.user32
    found = []

    def cb(h, _):
        if u.IsWindowVisible(h):
            pid = ctypes.wintypes.DWORD()
            u.GetWindowThreadProcessId(h, ctypes.byref(pid))
            if pid.value == p.pid:
                buf = ctypes.create_unicode_buffer(300)
                u.GetWindowTextW(h, buf, 300)
                if "Revit" in buf.value:
                    found.append(h)
        return True
    proc = ctypes.WINFUNCTYPE(ctypes.c_bool, ctypes.wintypes.HWND, ctypes.wintypes.LPARAM)
    u.EnumWindows(proc(cb), 0)
    for h in found:
        u.ShowWindow(h, 9)
        u.MoveWindow(h, 1400, 0, 3840 - 1400, 2400, True)


t0 = time.time()
while p.poll() is None and time.time() - t0 < 1800:
    time.sleep(3)
    snap_right()
print("revit exited" if p.poll() is not None else "timeout", "output exists:", os.path.exists(OUT), flush=True)
