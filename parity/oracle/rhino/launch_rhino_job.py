#!/usr/bin/env python3
"""Start Rhino 8, run a job file through d8_job.py (typed into Rhino's own command line and file dialog, no stdin/args tricks), keep the window beside the chat,
wait for 'JOB DONE' in the log. Usage: python launch_rhino_job.py JOB.json LOG.txt"""
import ctypes, ctypes.wintypes, os, subprocess, sys, time
ctypes.windll.shcore.SetProcessDpiAwareness(2)
import pyautogui
pyautogui.FAILSAFE = False

job, log = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
here = os.path.dirname(os.path.abspath(__file__))
script = os.path.join(here, "d8_job.py")
if os.path.exists(log):
    os.remove(log)
env = dict(os.environ, D8_JOB=job, D8_JOB_LOG=log)
p = subprocess.Popen([r"C:\Program Files\Rhino 8\System\Rhino.exe", "/nosplash"], env=env)
print("rhino started", p.pid, flush=True)
u = ctypes.windll.user32


def windows(match):
    out = []

    def cb(h, _):
        if u.IsWindowVisible(h):
            pid = ctypes.wintypes.DWORD()
            u.GetWindowThreadProcessId(h, ctypes.byref(pid))
            buf = ctypes.create_unicode_buffer(300)
            u.GetWindowTextW(h, buf, 300)
            if pid.value == p.pid and match(buf.value):
                out.append(h)
        return True
    u.EnumWindows(ctypes.WINFUNCTYPE(ctypes.c_bool, ctypes.wintypes.HWND, ctypes.wintypes.LPARAM)(cb), 0)
    return out


def front(h):
    cur = ctypes.windll.kernel32.GetCurrentThreadId()
    fgt = u.GetWindowThreadProcessId(u.GetForegroundWindow(), None)
    tgt = u.GetWindowThreadProcessId(h, None)
    u.AttachThreadInput(cur, fgt, True)
    u.AttachThreadInput(cur, tgt, True)
    pyautogui.press("alt")
    u.SetForegroundWindow(h)
    u.AttachThreadInput(cur, fgt, False)
    u.AttachThreadInput(cur, tgt, False)
    time.sleep(0.5)


main = []
for _ in range(120):
    time.sleep(2)
    main = windows(lambda t: "Rhino 8" in t and "Untitled" in t)
    if main:
        break
if not main:
    sys.exit("Rhino main window not found")
h = main[0]
time.sleep(8)  # plug-ins finish loading
u.ShowWindow(h, 9)
u.MoveWindow(h, 1400, 0, 3840 - 1400, 2400, True)
time.sleep(1)
front(h)
r = ctypes.wintypes.RECT()
u.GetWindowRect(h, ctypes.byref(r))
pyautogui.moveTo(r.left + 400, r.top + 187, duration=0.2)
time.sleep(0.4)
pyautogui.mouseDown(); time.sleep(0.12); pyautogui.mouseUp(); time.sleep(0.8)
pyautogui.write("RunPythonScript", interval=0.08)
time.sleep(0.6)
pyautogui.press("enter")
time.sleep(2.5)
pyautogui.write(script, interval=0.03)
time.sleep(0.5)
pyautogui.press("enter")
print("job command sent", flush=True)
t0 = time.time()
while p.poll() is None and time.time() - t0 < 4 * 3600:
    time.sleep(5)
    if os.path.exists(log) and "JOB DONE" in open(log, encoding="utf-8", errors="ignore").read():
        break
print("finished; log follows", flush=True)
print(open(log, encoding="utf-8", errors="ignore").read() if os.path.exists(log) else "(no log)", flush=True)
