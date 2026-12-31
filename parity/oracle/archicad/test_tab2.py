import subprocess, time
import arc_gui as g
from archicad import ACConnection


def shot(name):
    subprocess.run(["powershell", "-NoProfile", "-File", "shot.ps1", "-Out", rf"C:\Dino8Observer\work\{name}.png", "-X", "1400", "-Y", "1700", "-W", "1000", "-H", "500", "-OutW", "700"], capture_output=True)


g.focus()
c = ACConnection.connect()
n0 = len(c.commands.GetElementsByType("Wall"))
g.select_tool("wall")
g.click(300, 650)
g.move(330, 650)
g.key("tab")
shot("f1_tab_first")
g.typ("60")
shot("f2_typed")
g.key("tab")
shot("f3_tab_again")
g.typ("1000")
shot("f4_typed_dist")
g.key("return")
time.sleep(0.5)
g.key("escape")
g.clear_dialogs()
g.select_tool("arrow")
time.sleep(1.0)
c = ACConnection.connect()
ws = c.commands.GetElementsByType("Wall")
print("walls", n0, "->", len(ws))
import run_archicad as R
rows = R.read_type(c, "Wall")
print([round(r["length"], 3) for r in rows])
bb = [b.boundingBox2D for b in c.commands.Get2DBoundingBoxes(ws)]
for x in bb[-1:]:
    print("last bbox dx dy", round(x.xMax - x.xMin, 3), round(x.yMax - x.yMin, 3))
