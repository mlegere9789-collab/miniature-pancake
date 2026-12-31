import subprocess, time
import arc_gui as g
from archicad import ACConnection


def shot(name):
    subprocess.run(["powershell", "-NoProfile", "-File", "shot.ps1", "-Out", rf"C:\Dino8Observer\work\{name}.png", "-X", "1400", "-Y", "300", "-W", "2400", "-H", "1700", "-OutW", "900"], capture_output=True)


g.focus()
c = ACConnection.connect()
n0 = len(c.commands.GetElementsByType("Wall"))
g.select_tool("wall")
g.key("g")
g.click(300, 600)
g.move(330, 590)
g.typ("a"); g.typ("0"); g.typ("d"); g.typ("2000")
shot("k1_seg1_typed")
g.key("return")
shot("k2_seg1_return")
g.move(340, 400)
g.move(345, 398)
shot("k3_moved")
g.typ("a"); g.typ("90")
shot("k4_a90")
g.typ("d"); g.typ("1000")
shot("k5_d1000")
g.key("return")
shot("k6_return2")
g.key("escape")
g.clear_dialogs()
g.select_tool("arrow")
time.sleep(1.0)
c = ACConnection.connect()
import run_archicad as R
rows = R.read_type(c, "Wall")
print("walls", n0, "->", len(rows), [round(r["length"], 3) for r in rows][-3:])
