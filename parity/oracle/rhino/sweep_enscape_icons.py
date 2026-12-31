import os, time, pyautogui, rh
from pywinauto.uia_defines import IUIA
from pywinauto import Desktop
u = rh.u
h = rh._titles(lambda t: t.startswith("Enscape"))[0][0]
root = Desktop(backend="uia").window(handle=h).wrapper_object().element_info.element
ui = IUIA()
def toolbar_visible():
    arr = root.FindAll(4, ui.iuia.CreatePropertyCondition(30003, 50000))
    for i in range(min(arr.Length, 300)):
        r = arr.GetElement(i).CurrentBoundingRectangle
        if r.right > r.left and 60 < r.top < 140 and r.left > 2000:
            return True
    return False
def click(x, y):
    pyautogui.moveTo(x, y, duration=0.2); time.sleep(0.3); pyautogui.mouseDown(); time.sleep(0.1); pyautogui.mouseUp()
X = [228, 254, 280, 306, 332, 370, 408, 446, 474, 547, 574, 600, 646, 678, 703, 730, 756, 782]
d = r"C:\Dino8Observer\work\enui"
for f in os.listdir(d): os.remove(os.path.join(d, f))
res = []
for i, x in enumerate(X, 9):
    rh.cancel_dialogs(); rh.front(h)
    if not toolbar_visible():
        click(2620, 73); time.sleep(1.5)
    click(1400 + x * 3.05, 98); time.sleep(2.2)
    rh.shot(f"enui\\{i:02d}", x=1400, y=0, w=2440, h=2400, outw=800)
    n = rh.cancel_dialogs()
    res.append((i, n))
print("icons done; dialogs cancelled per icon:", res, flush=True)
