#! python3
# Observer tooling (own code). Runs the runs listed in a job file inside Rhino 8 (CPython 3), logs each outcome, then exits Rhino without a save prompt.
import json, os, runpy, traceback, datetime, sys

JOB = os.environ.get("D8_JOB", r"C:\Dino8Observer\work\job_rhino.json")
LOG = os.environ.get("D8_JOB_LOG", r"C:\Dino8Observer\work\job_rhino.log")
with open(JOB, encoding="utf-8") as f:
    job = json.load(f)
for run in job["runs"]:
    for k, v in run.get("env", {}).items():
        os.environ[k] = str(v)
    status = "ok"
    try:
        if "command" in run:
            import Rhino
            ok = Rhino.RhinoApp.RunScript(run["command"], False)
            status = "ok" if ok else "command returned false"
        else:
            runpy.run_path(run["runner"], run_name="__main__")
    except BaseException:
        status = "error\n" + traceback.format_exc()
    with open(LOG, "a", encoding="utf-8") as f:
        f.write("%s %s %s\n" % (datetime.datetime.now().isoformat(), run.get("name", ""), status))
with open(LOG, "a", encoding="utf-8") as f:
    f.write("JOB DONE\n")
if job.get("exit_when_done", True):
    import Rhino
    try:
        Rhino.RhinoDoc.ActiveDoc.Modified = False
    except Exception:
        pass
    Rhino.RhinoApp.Exit()
