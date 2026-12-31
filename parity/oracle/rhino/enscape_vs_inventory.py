"""Walk the tabs of Enscape's Visual Settings window and record, per tab, the number of controls by type and the numeric range of every slider (numbers only; no labels or identifiers kept)."""
import json, sys, time, pyautogui, rh
from pywinauto import Desktop

h = rh._titles(lambda t: "Visual Settings" in t)[0][0]
win = Desktop(backend="uia").window(handle=h)
TYPES = {"Button": 50000, "CheckBox": 50002, "ComboBox": 50003, "Edit": 50004, "Slider": 50015, "TabItem": 50019, "Text": 50020, "RadioButton": 50013}


def click_rect(r):
    pyautogui.moveTo((r.left + r.right) // 2, (r.top + r.bottom) // 2, duration=0.15); time.sleep(0.25); pyautogui.mouseDown(); time.sleep(0.1); pyautogui.mouseUp(); time.sleep(1.2)


def snapshot():
    w = win.wrapper_object()
    counts = {}
    sliders = []
    for c in w.descendants():
        try:
            ct = c.element_info.control_type
            counts[ct] = counts.get(ct, 0) + 1
            if ct == "Slider":
                rv = c.iface_range_value
                sliders.append([round(rv.CurrentMinimum, 6), round(rv.CurrentMaximum, 6), round(rv.CurrentValue, 6)])
        except Exception:
            pass
    return counts, sliders


rh.front(h)
w = win.wrapper_object()
items = sorted((c for c in w.descendants(control_type="TabItem") if c.rectangle().right > c.rectangle().left), key=lambda c: c.rectangle().left)
order = list(range(1, len(items) + 1))
tabs = {i: items[i - 1] for i in order}
out = {}
for i, name in enumerate(order, 1):
    x = [408, 447, 502, 552, 590][name - 1]
    pyautogui.moveTo(1400 + x * 2.44, 265 * 2.44, duration=0.15); time.sleep(0.3); pyautogui.mouseDown(); time.sleep(0.1); pyautogui.mouseUp(); time.sleep(1.5)
    rh.shot(f"enui\\vs{name}", x=1400, y=300, w=1700, h=1500, outw=700)
    c, s = snapshot()
    out[f"tab{i}"] = {"controls_by_type": c, "slider_min_max_value": s}
    print(i, c.get("Slider", 0), "sliders", c.get("ComboBox", 0), "combos", c.get("CheckBox", 0), "checks", c.get("Edit", 0), "edits", c.get("Button", 0), "buttons", flush=True)
json.dump(out, open(r"C:\Dino8Observer\work\enscape_vs_inventory.json", "w"))
print("tabs found:", len(order))
