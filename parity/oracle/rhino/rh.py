"""Observer tooling: keep a Rhino 8 session open beside the chat and type commands into its command line; screenshots to files. Own code, screen automation only."""
import ctypes, ctypes.wintypes, os, subprocess, sys, time
ctypes.windll.shcore.SetProcessDpiAwareness(2)
import pyautogui
pyautogui.FAILSAFE = False
u = ctypes.windll.user32
EXE = r"C:\Program Files\Rhino 8\System\Rhino.exe"


def _titles(match):
    out = []

    def cb(h, _):
        if u.IsWindowVisible(h):
            buf = ctypes.create_unicode_buffer(300)
            u.GetWindowTextW(h, buf, 300)
            if match(buf.value):
                out.append((h, buf.value))
        return True
    u.EnumWindows(ctypes.WINFUNCTYPE(ctypes.c_bool, ctypes.wintypes.HWND, ctypes.wintypes.LPARAM)(cb), 0)
    return out


def rhino_hwnd():
    w = _titles(lambda t: "Rhino 8" in t and ("Untitled" in t or ".3dm" in t))
    return w[0][0] if w else None


def front(h):
    cur = ctypes.windll.kernel32.GetCurrentThreadId()
    fgt = u.GetWindowThreadProcessId(u.GetForegroundWindow(), None)
    tgt = u.GetWindowThreadProcessId(h, None)
    u.AttachThreadInput(cur, fgt, True); u.AttachThreadInput(cur, tgt, True)
    pyautogui.press("alt"); u.SetForegroundWindow(h)
    u.AttachThreadInput(cur, fgt, False); u.AttachThreadInput(cur, tgt, False)
    time.sleep(0.4)


def start(left=1400):
    h = rhino_hwnd()
    if h is None:
        subprocess.Popen([EXE, "/nosplash"])
        for _ in range(120):
            time.sleep(2)
            h = rhino_hwnd()
            if h:
                break
        time.sleep(10)
    u.ShowWindow(h, 9)
    u.MoveWindow(h, left, 0, 3840 - left, 2400, True)
    time.sleep(1)
    return h


def cmd(text, wait=3.0):
    """type a command into Rhino's command line (click the line first)"""
    h = rhino_hwnd()
    front(h)
    r = ctypes.wintypes.RECT()
    u.GetWindowRect(h, ctypes.byref(r))
    pyautogui.moveTo(r.left + 400, r.top + 187, duration=0.2)
    time.sleep(0.3)
    pyautogui.mouseDown(); time.sleep(0.1); pyautogui.mouseUp(); time.sleep(0.5)
    pyautogui.write(text, interval=0.05)
    time.sleep(0.4)
    pyautogui.press("enter")
    time.sleep(wait)


def shot(name, x=0, y=0, w=3840, h=2400, outw=1500):
    here = os.path.dirname(os.path.abspath(__file__))
    ps = os.path.join(here, "..", "archicad", "shot.ps1")
    subprocess.run(["powershell", "-NoProfile", "-File", ps, "-Out", rf"C:\Dino8Observer\work\{name}.png", "-X", str(x), "-Y", str(y), "-W", str(w), "-H", str(h), "-OutW", str(outw)], capture_output=True)


if __name__ == "__main__":
    start()
    for c in sys.argv[1:]:
        cmd(c, 4)
    shot("rh_now")


def rhino_pid():
    out = ctypes.wintypes.DWORD()
    u.GetWindowThreadProcessId(rhino_hwnd(), ctypes.byref(out))
    return out.value


def dialogs():
    """visible top-level windows of the Rhino process that are neither the Rhino main window nor the Enscape main window"""
    pids = {rhino_pid()}
    for eh, _t in _titles(lambda t: t.startswith("Enscape\xa0- ")):
        ep = ctypes.wintypes.DWORD()
        u.GetWindowThreadProcessId(eh, ctypes.byref(ep))
        pids.add(ep.value)
    out = []

    def cb(h, _):
        if u.IsWindowVisible(h):
            p = ctypes.wintypes.DWORD()
            u.GetWindowThreadProcessId(h, ctypes.byref(p))
            if p.value in pids:
                buf = ctypes.create_unicode_buffer(300)
                u.GetWindowTextW(h, buf, 300)
                t = buf.value
                if t and not t.startswith("Enscape\xa0- ") and "Rhino 8" not in t and t not in ("Default IME", "MSCTFIME UI"):
                    out.append((h, t))
        return True
    u.EnumWindows(ctypes.WINFUNCTYPE(ctypes.c_bool, ctypes.wintypes.HWND, ctypes.wintypes.LPARAM)(cb), 0)
    return out


def close_dialogs(maxn=5):
    n = 0
    for _ in range(maxn):
        d = dialogs()
        if not d:
            break
        front(d[0][0])
        pyautogui.press("escape")
        time.sleep(0.8)
        n += 1
    return n


def cancel_dialogs(maxn=6):
    """find any top-level window (other than Rhino/Enscape mains) that has a Cancel button and click it with a native UIA lookup"""
    from pywinauto.uia_defines import IUIA
    from pywinauto import Desktop
    ui = IUIA()
    n = 0
    for _ in range(maxn):
        hit = False
        for h, t in _titles(lambda t: len(t) > 0 and "Rhino 8" not in t and not t.startswith("Enscape\xa0- ")):
            try:
                root = Desktop(backend="uia").window(handle=h).wrapper_object().element_info.element
                arr = root.FindAll(4, ui.iuia.CreatePropertyCondition(30005, "Cancel"))
                for i in range(arr.Length):
                    r = arr.GetElement(i).CurrentBoundingRectangle
                    if r.right > r.left and r.left > 1300 and "File Explorer" not in t and "Chrome" not in t and "Archicad" not in t and "Claude" not in t:
                        pyautogui.moveTo((r.left + r.right) // 2, (r.top + r.bottom) // 2, duration=0.15)
                        time.sleep(0.2); pyautogui.mouseDown(); time.sleep(0.1); pyautogui.mouseUp(); time.sleep(0.9)
                        n += 1; hit = True
                        break
            except Exception:
                pass
            if hit:
                break
        if not hit:
            break
    return n


def run_py(path):
    """run a Python 3 script inside the open Rhino session through its own RunPythonScript command and file dialog"""
    cmd("RunPythonScript", 2.5)
    pyautogui.write(path, interval=0.03)
    time.sleep(0.5)
    pyautogui.press("enter")
