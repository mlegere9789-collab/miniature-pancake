"""Observer tooling: drives the Archicad window (screen automation) so cases can be drawn without a person at the mouse.
Used only to CREATE input elements; every number in the golden file is read back over the JSON interface (run_archicad.py / observe_archicad.py).
Coordinates passed to P() are in the 1389x868 frame used in the Observer's notes; they are scaled to the physical screen.
"""
import ctypes, ctypes.wintypes, os, subprocess, time

ctypes.windll.shcore.SetProcessDpiAwareness(2)
import pyautogui, socket
socket.setdefaulttimeout(25)
from pywinauto import Desktop

pyautogui.FAILSAFE = False
pyautogui.PAUSE = 0.04
EXE = r"C:\Program Files\GRAPHISOFT\Archicad 29\Archicad.exe"
SW, SH = pyautogui.size()
SCALE = SW / 1389.0

# toolbox positions in the 1389x868 frame
TOOL = {"arrow": (16, 109), "wall": (16, 149), "slab": (47, 149), "column": (16, 170), "beam": (47, 170), "roof": (16, 233),
        "zone": (47, 338), "door": (16, 191), "window": (47, 191), "stair": (16, 254), "curtainwall": (16, 275)}


ORIGIN = [0, 0]


def P(x, y):
    return int(ORIGIN[0] + x * SCALE), int(ORIGIN[1] + y * SCALE)


def visible_origin(hwnd):
    """top-left of the visible frame of a window (without the invisible resize border)"""
    r = ctypes.wintypes.RECT()
    ctypes.windll.dwmapi.DwmGetWindowAttribute(hwnd, 9, ctypes.byref(r), ctypes.sizeof(r))
    return r.left, r.top


def claude_hwnd():
    out = subprocess.run(["powershell", "-NoProfile", "-Command",
                          "(Get-Process claude -ErrorAction SilentlyContinue | Where-Object MainWindowHandle -ne 0 | Select-Object -First 1).MainWindowHandle"],
                         capture_output=True, text=True).stdout.strip()
    return int(out) if out else None


def layout(left_width=1400):
    """chat window on the left, Archicad on the right: neither covers the other, so the chat stays visible while Archicad is driven"""
    u = ctypes.windll.user32
    ch = claude_hwnd()
    aw = main_window()
    if ch:
        u.ShowWindow(ch, 9)
        u.MoveWindow(ch, 0, 0, left_width, SH, True)
    if aw is not None:
        u.ShowWindow(aw.handle, 9)
        u.MoveWindow(aw.handle, left_width, 0, SW - left_width, SH, True)
        time.sleep(1.0)
        ORIGIN[0], ORIGIN[1] = visible_origin(aw.handle)


def d():
    return Desktop(backend="uia")


def pid_of(name):
    out = subprocess.run(["powershell", "-NoProfile", "-Command", f"(Get-Process {name} -ErrorAction SilentlyContinue | Select-Object -First 1).Id"],
                         capture_output=True, text=True).stdout.strip()
    return int(out) if out else None


_HW = {}


def find_hwnd():
    """top-level visible window titled '... Archicad 29' that belongs to Archicad.exe (plain Win32, no UI Automation)"""
    u, k = ctypes.windll.user32, ctypes.windll.kernel32
    found = []

    def cb(h, _):
        if u.IsWindowVisible(h):
            buf = ctypes.create_unicode_buffer(300)
            u.GetWindowTextW(h, buf, 300)
            if buf.value.endswith("Archicad 29"):
                pid = ctypes.wintypes.DWORD()
                u.GetWindowThreadProcessId(h, ctypes.byref(pid))
                hp = k.OpenProcess(0x1000, False, pid.value)
                n = ctypes.create_unicode_buffer(520)
                sz = ctypes.wintypes.DWORD(520)
                k.QueryFullProcessImageNameW(hp, 0, n, ctypes.byref(sz))
                k.CloseHandle(hp)
                if n.value.lower().endswith("archicad.exe"):
                    found.append(h)
        return True

    proc = ctypes.WINFUNCTYPE(ctypes.c_bool, ctypes.wintypes.HWND, ctypes.wintypes.LPARAM)
    u.EnumWindows(proc(cb), 0)
    return found[0] if found else None


def get_hwnd():
    h = _HW.get("h")
    if h and ctypes.windll.user32.IsWindow(h):
        return h
    h = find_hwnd()
    if h:
        _HW["h"] = h
    return h


def main_window():
    h = get_hwnd()
    return d().window(handle=h).wrapper_object() if h else None


def click_button(w, title):
    """click the first element named `title` inside window wrapper w (native UIA query)"""
    root = w.element_info.element
    for b in _find_all(root, 30005, title):
        r = b.CurrentBoundingRectangle
        if r.right > r.left:
            pyautogui.moveTo((r.left + r.right) // 2, (r.top + r.bottom) // 2, duration=0.15)
            time.sleep(0.2)
            pyautogui.mouseDown()
            time.sleep(0.1)
            pyautogui.mouseUp()
            return True
    return False


user32 = ctypes.windll.user32
kernel32 = ctypes.windll.kernel32


def fg():
    h = user32.GetForegroundWindow()
    buf = ctypes.create_unicode_buffer(300)
    user32.GetWindowTextW(h, buf, 300)
    return h, buf.value


def focus(strict=True):
    """bring the Archicad main window to the foreground and verify; raises if another window keeps focus"""
    hwnd = get_hwnd()
    if hwnd is None:
        raise RuntimeError("Archicad main window not found")
    if user32.GetForegroundWindow() == hwnd:
        ORIGIN[0], ORIGIN[1] = visible_origin(hwnd)
        return hwnd
    for _ in range(6):
        if user32.IsIconic(hwnd):
            user32.ShowWindow(hwnd, 9)
        cur = kernel32.GetCurrentThreadId()
        fgt = user32.GetWindowThreadProcessId(user32.GetForegroundWindow(), None)
        tgt = user32.GetWindowThreadProcessId(hwnd, None)
        user32.AttachThreadInput(cur, fgt, True)
        user32.AttachThreadInput(cur, tgt, True)
        pyautogui.press("alt")
        user32.SetForegroundWindow(hwnd)
        user32.BringWindowToTop(hwnd)
        user32.AttachThreadInput(cur, fgt, False)
        user32.AttachThreadInput(cur, tgt, False)
        time.sleep(0.3)
        if user32.GetForegroundWindow() == hwnd:
            ORIGIN[0], ORIGIN[1] = visible_origin(hwnd)
            return hwnd
    if strict:
        raise RuntimeError("could not bring Archicad to the foreground; foreground is: " + fg()[1])
    return hwnd


def assert_fg():
    if user32.GetForegroundWindow() != get_hwnd():
        focus()


PREFER = {"Information": ["Continue"], "Warning": ["OK", "Continue", "Cancel"], "Question": ["Yes", "OK"], "Error": ["OK"], "Log in to BIMcloud": ["Cancel"]}


def _root():
    hwnd = get_hwnd()
    if not hwnd:
        return None
    return d().window(handle=hwnd).wrapper_object().element_info.element


def clear_dialogs(max_rounds=4):
    """click the preferred button of any modal Archicad dialog (native UIA lookups, fast when none is open); returns what was handled"""
    handled = []
    for _ in range(max_rounds):
        root = _root()
        if root is None:
            return handled
        found = False
        for title, btns in PREFER.items():
            labs = _find_all(root, 30005, title)
            if not labs:
                continue
            lr = labs[0].CurrentBoundingRectangle
            for name in btns:
                cands = []
                for b in _find_all(root, 30005, name):
                    r = b.CurrentBoundingRectangle
                    if lr.top - 20 <= r.top <= lr.top + 900 and lr.left - 900 <= r.left <= lr.right + 900:
                        cands.append(r)
                if cands:
                    r = cands[0]
                    pyautogui.moveTo((r.left + r.right) // 2, (r.top + r.bottom) // 2, duration=0.1)
                    time.sleep(0.15)
                    pyautogui.mouseDown()
                    time.sleep(0.08)
                    pyautogui.mouseUp()
                    handled.append(f"{title}:{name}")
                    found = True
                    time.sleep(0.5)
                    break
            if found:
                break
        if not found:
            break
    return handled


def ensure_project():
    """start Archicad if needed, create a new project from the default template, close the Learning Center; returns when the JSON port answers"""
    if not pid_of("Archicad"):
        subprocess.Popen([EXE])
        for _ in range(60):
            time.sleep(2)
            for w in d().windows():
                try:
                    if w.window_text() == "Start Archicad 29":
                        raise StopIteration
                except StopIteration:
                    break
                except Exception:
                    pass
            else:
                continue
            break
        st = [w for w in d().windows() if w.window_text() == "Start Archicad 29"]
        if st:
            st[0].set_focus()
            click_button(st[0], "New...")
        for _ in range(60):
            time.sleep(2)
            mw = main_window()
            if mw is not None and click_button(mw, "New"):
                break
    from archicad import ACConnection
    for _ in range(90):
        time.sleep(2)
        clear_dialogs()
        if ACConnection.connect() is not None:
            break
    layout()
    close_learning_center()
    focus()


def _uia():
    from pywinauto.uia_defines import IUIA
    return IUIA()


def _find_all(root, prop_id, value):
    u = _uia()
    cond = u.iuia.CreatePropertyCondition(prop_id, value)
    arr = root.FindAll(4, cond)  # TreeScope_Descendants, evaluated inside the UI Automation provider: fast
    return [arr.GetElement(i) for i in range(arr.Length)]


def close_learning_center(tries=3):
    """close the Learning Center (tutorial and tours) palette: find its title and the nearest Close button with native UIA queries (about a second), click it, verify"""
    u = _uia()
    for _ in range(tries):
        w = main_window()
        if w is None:
            return False
        root = w.element_info.element
        labels = _find_all(root, 30005, "Learning Center")  # UIA_NamePropertyId
        if not labels:
            return True
        lr = labels[0].CurrentBoundingRectangle
        best = None
        for b in _find_all(root, 30005, "Close"):
            r = b.CurrentBoundingRectangle
            if abs(r.top - lr.top) < 150 and r.left > lr.left and (best is None or r.left < best.left):
                best = r
        if best is not None:
            pyautogui.click((best.left + best.right) // 2, (best.top + best.bottom) // 2)
        else:
            focus()
            pyautogui.press("escape")
        time.sleep(0.6)
    return not _find_all(main_window().element_info.element, 30005, "Learning Center")


def hclick(x, y):
    """hover, press, hold briefly, release: Archicad ignores instantaneous clicks"""
    pyautogui.moveTo(x, y, duration=0.15)
    time.sleep(0.2)
    pyautogui.mouseDown()
    time.sleep(0.1)
    pyautogui.mouseUp()
    time.sleep(0.3)


def select_tool(name):
    focus()
    assert_fg()
    hclick(*P(*TOOL[name]))
    pyautogui.moveTo(*P(700, 790))
    time.sleep(0.2)


def click(x, y):
    assert_fg()
    hclick(*P(x, y))


def move(x, y):
    pyautogui.moveTo(*P(x, y))
    time.sleep(0.25)


def typ(text):
    assert_fg()
    pyautogui.write(str(text), interval=0.06)
    time.sleep(0.3)


def key(k, n=1):
    for _ in range(n):
        assert_fg()
        pyautogui.press(k)
        time.sleep(0.25)


def escape_to_arrow():
    key("escape")
    key("escape")
    select_tool("arrow")

