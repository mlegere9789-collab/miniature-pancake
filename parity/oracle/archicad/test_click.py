import subprocess, time, sys
import arc_gui as g
import pyautogui


def shot(name):
    subprocess.run(["powershell", "-NoProfile", "-File", "shot.ps1", "-Out", rf"C:\Dino8Observer\work\{name}.png", "-X", "1400", "-Y", "0", "-W", "700", "-H", "700", "-OutW", "700"], capture_output=True)


w = g.focus()
print("fg", g.fg(), "origin", g.ORIGIN, flush=True)
x, y = g.P(*g.TOOL["wall"])
print("target", x, y, flush=True)
pyautogui.moveTo(x, y, duration=0.3)
time.sleep(0.4)
pyautogui.mouseDown()
time.sleep(0.12)
pyautogui.mouseUp()
time.sleep(0.6)
shot("t1_after_click")
print("done", flush=True)
