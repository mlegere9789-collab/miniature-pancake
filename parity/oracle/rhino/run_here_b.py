# One-click launcher for corpus B (cases_b.jsonl), to run inside Rhino 8's Script Editor (Python 3). Observer side.
# Same procedure as run_here.py: 1) edit REPO; 2) run once with LIMIT = 5 (smoke); 3) set LIMIT = 0 and run for the full corpus.
# The full run does a second pass into the temp folder and lists every record that differs between the two passes (those are
# quarantined, not averaged). Output: <REPO>\parity\oracle\rhino\golden\rhino8b-<build>-<date>[-smoke].jsonl (numbers and flags only).
# Records with error "RunnerApiError" are defects of run_rhino_b.py (a wrong public-API call): fix the call, re-run; never keep them.
import os, re, json, datetime, tempfile, runpy
import Rhino

REPO = r"C:\path\to\miniature-pancake"   # EDIT THIS
LIMIT = 5                                 # 5 = first smoke test, 0 = full corpus
PER_OP = False                            # True = second smoke: the first case of EVERY operation (about 50 cases), finds wrong API calls fast

here = os.path.join(REPO, "parity", "oracle", "rhino")
build = re.sub(r"[^0-9A-Za-z.]+", "-", str(Rhino.RhinoApp.Version))
stamp = datetime.date.today().isoformat()
name = "rhino8b-%s-%s%s.jsonl" % (build, stamp, "-smoke" if (LIMIT or PER_OP) else "")
out1 = os.path.join(here, "golden", name)
os.environ["D8_HERE"] = here
os.environ["D8_CASES"] = os.path.join(here, "cases_b.jsonl")
os.environ["D8_LIMIT"] = str(LIMIT)
os.environ["D8_PER_OP"] = "1" if PER_OP else ""
os.environ["D8_OUT"] = out1
runpy.run_path(os.path.join(here, "run_rhino_b.py"))

def load(p):
    d = {}
    for line in open(p, encoding="utf-8"):
        if line.strip():
            r = json.loads(line)
            r.pop("ms", None)  # wall-clock differs by nature
            d[r["id"]] = r
    return d

bad = [k for k, r in load(out1).items() if r.get("error") == "RunnerApiError"]
print("runner defects (RunnerApiError): %d" % len(bad))
for k in bad[:30]:
    print("  DEFECT:", k)
if not LIMIT and not PER_OP:
    out2 = os.path.join(tempfile.gettempdir(), "d8b_pass2_" + name)
    os.environ["D8_OUT"] = out2
    runpy.run_path(os.path.join(here, "run_rhino_b.py"))
    a, b = load(out1), load(out2)
    diff = sorted(k for k in a if a[k] != b.get(k))
    print("determinism: %d cases, %d differ between pass 1 and pass 2" % (len(a), len(diff)))
    for k in diff[:50]:
        print("  DIFFERS:", k)
print("Done. Golden file:", out1)
