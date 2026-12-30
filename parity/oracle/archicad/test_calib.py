import subprocess, time
import arc_gui as g
from archicad import ACConnection


def shot(name):
    subprocess.run(["powershell", "-NoProfile", "-File", "shot.ps1", "-Out", rf"C:\Dino8Observer\work\{name}.png", "-X", "1400", "-Y", "0", "-W", "2440", "-H", "2400", "-OutW", "900"], capture_output=True)


g.focus()
c = ACConnection.connect()
n0 = len(c.commands.GetElementsByType("Wall"))
g.select_tool("wall")
shot("c1_tool")
g.click(130, 700)
shot("c2_click")
g.move(155, 700)
g.typ("1000")
shot("c3_typed")
g.key("tab")
g.typ("0")
shot("c4_angle")
g.key("return")
shot("c5_return")
g.key("return")
shot("c6_return2")
g.key("escape")
g.clear_dialogs()
g.escape_to_arrow()
time.sleep(1.5)
c = ACConnection.connect()
print("walls before", n0, "after", len(c.commands.GetElementsByType("Wall")))
