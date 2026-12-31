import subprocess, time
import arc_gui as g
from archicad import ACConnection


def shot(name):
    subprocess.run(["powershell", "-NoProfile", "-File", "shot.ps1", "-Out", rf"C:\Dino8Observer\work\{name}.png", "-X", "1400", "-Y", "1100", "-W", "2400", "-H", "1300", "-OutW", "900"], capture_output=True)


g.focus()
c = ACConnection.connect()
n0 = len(c.commands.GetElementsByType("Slab"))
g.select_tool("slab")
shot("s1_tool")
g.click(500, 300)
g.move(540, 340)
shot("s2_moved")
g.typ("4000")
shot("s3_w")
g.key("tab")
g.typ("3000")
shot("s4_h")
g.key("return")
time.sleep(0.6)
g.key("escape")
g.clear_dialogs()
g.select_tool("arrow")
time.sleep(1.0)
c = ACConnection.connect()
import run_archicad as R
rows = R.read_type(c, "Slab")
print("slabs", n0, "->", len(rows), [round(r["area_top"], 3) for r in rows][-1:])
