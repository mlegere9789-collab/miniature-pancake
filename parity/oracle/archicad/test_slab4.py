import subprocess, time
import arc_gui as g
from archicad import ACConnection


def shot(name):
    subprocess.run(["powershell", "-NoProfile", "-File", "shot.ps1", "-Out", rf"C:\Dino8Observer\work\{name}.png", "-X", "1400", "-Y", "0", "-W", "2440", "-H", "2400", "-OutW", "900"], capture_output=True)


g.focus()
g.close_learning_center()
g.select_tool("slab")
g.click(500, 300)
g.move(540, 340)
shot("m1_moved")
g.typ("x")
g.typ("4000")
g.typ("y")
g.typ("3000")
shot("m2_xy")
g.key("return")
shot("m3_ret")
time.sleep(0.6)
g.key("escape")
g.clear_dialogs()
g.select_tool("arrow")
time.sleep(1.0)
c = ACConnection.connect()
import run_archicad as R
rows = R.read_type(c, "Slab")
print("slabs", len(rows), [round(r["area_top"], 3) for r in rows], "perimeter", [round(r["perimeter"], 3) for r in rows])
