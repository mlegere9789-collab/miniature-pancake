import subprocess, sys, time
import arc_gui as g
from archicad import ACConnection


def shot(name):
    subprocess.run(["powershell", "-NoProfile", "-File", "shot.ps1", "-Out", rf"C:\Dino8Observer\work\{name}.png"], capture_output=True)


g.layout()
g.close_learning_center()
g.focus()
shot("p0")
g.select_tool("wall")
shot("p1_tool")
g.move(600, 400)
g.key("tab")
g.typ("10000")
shot("p2_x")
g.key("tab")
g.typ("5000")
shot("p3_y")
g.key("return")
shot("p4_node1")
g.move(700, 400)
g.typ("4000")
shot("p5_dist")
g.key("return")
shot("p6_after")
g.key("escape")
print("dialogs", g.clear_dialogs())
c = ACConnection.connect()
print(len(c.commands.GetAllElements()), "elements")
