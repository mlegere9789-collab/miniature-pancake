#!/usr/bin/env python3
"""Run the Revit corpus: install our add-in manifest, start Revit with D8_CASES / D8_OUT set, answer the one-time add-in security prompt, wait for the output.
Usage: python run_revit.py OUT.jsonl [ONLY_PREFIX]      Needs the add-in built into C:\\Dino8Observer\\revit_addin (see D8Observer/).
"""
import os, shutil, subprocess, sys, time

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "archicad"))
import ctypes, ctypes.wintypes
ctypes.windll.shcore.SetProcessDpiAwareness(2)
import pyautogui
from pywinauto import Desktop
from pywinauto.uia_defines import IUIA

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


def click_named(names):
    """native UIA lookup over top-level windows of the Revit process for a button with one of these names"""
    u = IUIA()
    for w in Desktop(backend="uia").windows(process=p.pid):
        try:
            root = w.element_info.element
            for n in names:
                arr = root.FindAll(4, u.iuia.CreatePropertyCondition(30005, n))
                for i in range(arr.Length):
                    r = arr.GetElement(i).CurrentBoundingRectangle
                    if r.right > r.left:
                        pyautogui.moveTo((r.left + r.right) // 2, (r.top + r.bottom) // 2, duration=0.15)
                        time.sleep(0.2)
                        pyautogui.mouseDown(); time.sleep(0.1); pyautogui.mouseUp()
                        return n
        except Exception:
            pass
    return None


t0 = time.time()
while p.poll() is None and time.time() - t0 < 1800:
    time.sleep(3)
    hit = click_named(["Always Load", "Load Once", "Always load", "Load once"])
    if hit:
        print("add-in prompt answered:", hit, flush=True)
print("revit exited" if p.poll() is not None else "timeout", "output exists:", os.path.exists(OUT), flush=True)
