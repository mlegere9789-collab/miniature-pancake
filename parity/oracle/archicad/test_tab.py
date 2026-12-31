import subprocess, time
import arc_gui as g


def shot(name):
    subprocess.run(["powershell", "-NoProfile", "-File", "shot.ps1", "-Out", rf"C:\Dino8Observer\work\{name}.png", "-X", "1400", "-Y", "1700", "-W", "1000", "-H", "500", "-OutW", "700"], capture_output=True)


g.focus()
g.select_tool("wall")
g.click(130, 700)
g.move(155, 700)
g.typ("1000")
g.key("tab")
shot("d1_after_tab")
g.typ("60")
shot("d2_typed60")
g.key("tab")
shot("d3_tab2")
g.key("escape")
g.key("escape")
g.select_tool("arrow")
print("done")
