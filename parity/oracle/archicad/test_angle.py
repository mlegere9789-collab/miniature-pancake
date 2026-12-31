import subprocess, time
import arc_gui as g
import pyautogui
from archicad import ACConnection


def shot(name):
    subprocess.run(["powershell", "-NoProfile", "-File", "shot.ps1", "-Out", rf"C:\Dino8Observer\work\{name}.png", "-X", "1400", "-Y", "1700", "-W", "1000", "-H", "500", "-OutW", "700"], capture_output=True)


g.focus()
c = ACConnection.connect()
n0 = len(c.commands.GetElementsByType("Wall"))
g.select_tool("wall")
g.click(130, 700)
g.move(155, 700)
mx, my = pyautogui.position()
g.typ("1000")
g.hclick(mx + 136, my + 71)
shot("e1_clicked_angle")
g.typ("60")
shot("e2_typed_angle")
g.key("return")
time.sleep(0.5)
shot("e3_return")
g.key("escape")
g.clear_dialogs()
g.select_tool("arrow")
time.sleep(1.0)
c = ACConnection.connect()
ws = c.commands.GetElementsByType("Wall")
print("walls", n0, "->", len(ws))
bb = [b.boundingBox2D for b in c.commands.Get2DBoundingBoxes(ws)]
for x in bb:
    print(round(x.xMin, 3), round(x.yMin, 3), round(x.xMax, 3), round(x.yMax, 3))
