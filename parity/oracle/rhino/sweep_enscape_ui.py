"""Click every toolbar button of the Enscape window once and capture the window after each click. Own code; screenshots stay on this machine."""
import os, time, subprocess, sys, json
import rh, pyautogui
XS = [2095, 2175, 2255, 2335, 2415, 2467, 2531, 2583, 2647, 2699, 2763, 2913, 3071, 3151, 3249, 3365, 3463, 3545, 3625, 3705, 3787]
Y = 98
d = r"C:\Dino8Observer\work\enui"
os.makedirs(d, exist_ok=True)
for f in os.listdir(d):
    os.remove(os.path.join(d, f))
h = rh._titles(lambda t: t.startswith("Enscape"))[0][0]
rh.front(h)
for i, x in enumerate(XS, 1):
    rh.front(h)
    pyautogui.moveTo(x, Y, duration=0.2); time.sleep(0.3); pyautogui.mouseDown(); time.sleep(0.1); pyautogui.mouseUp(); time.sleep(1.6)
    rh.shot(f"enui\\{i:02d}", x=1400, y=0, w=2440, h=2400, outw=700)
    pyautogui.press("escape"); time.sleep(0.3)
print("captured", len(XS))
