#! python3
# Scene server (own code, runs inside Rhino): watches next_case.txt; builds that case's scene on the UI thread using the kit's scene_build.py; writes scene_ack.txt.
import os, time, threading, runpy, traceback
import System
import Rhino

NEXT = r"C:\Dino8Observer\work\next_case.txt"
ACK = r"C:\Dino8Observer\work\scene_ack.txt"
CASES = r"C:\Dino8Observer\observer-wt\parity\oracle\enscape\cases.jsonl"
BUILD = r"C:\Dino8Observer\observer-wt\parity\oracle\enscape\scene_build.py"
state = {"last": None}


def build(cid):
    try:
        os.environ["D8_CASES"] = CASES
        os.environ["D8_CASE_ID"] = cid
        runpy.run_path(BUILD, run_name="__main__")
        import scriptcontext as sc
        v = sc.doc.Views.ActiveView.ActiveViewport
        msg = "ok %s cam=%s tgt=%s up=%s name=%s par=%s lens=%s units=%s views=%d" % (cid, v.CameraLocation, v.CameraTarget, v.CameraUp, v.Name, v.IsParallelProjection, v.Camera35mmLensLength, sc.doc.ModelUnitSystem, len(sc.doc.Views.GetViewList(True, False)))
    except BaseException:
        msg = "error " + cid + " " + traceback.format_exc()[-400:]
    open(ACK, "w").write(msg)


def loop():
    while True:
        time.sleep(0.4)
        try:
            if os.path.exists(NEXT):
                cid = open(NEXT).read().strip()
                if cid and cid != state["last"]:
                    state["last"] = cid
                    Rhino.RhinoApp.InvokeOnUiThread(System.Action(lambda c=cid: build(c)))
        except Exception:
            pass


threading.Thread(target=loop, daemon=True).start()
open(ACK, "w").write("server started")


