import subprocess, time
import arc_gui as g
from archicad import ACConnection


def shot(name):
    subprocess.run(["powershell", "-NoProfile", "-File", "shot.ps1", "-Out", rf"C:\Dino8Observer\work\{name}.png", "-X", "1400", "-Y", "1400", "-W", "1400", "-H", "1000", "-OutW", "800"], capture_output=True)


g.focus()
c = ACConnection.connect()
n0 = len(c.commands.GetElementsByType("Wall"))
g.select_tool("wall")
g.click(300, 560)
g.move(330, 560)
g.typ("a")
g.typ("60")
shot("h1_a60")
g.key("return")
shot("h2_return1")
g.typ("1000")
shot("h3_dist")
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
print([round(r["length"], 3) for r in R.read_type(c, "Wall")])
bb = [b.boundingBox2D for b in c.commands.Get2DBoundingBoxes(ws)]
x = bb[-1]
print("last bbox dx dy", round(x.xMax - x.xMin, 3), round(x.yMax - x.yMin, 3))
