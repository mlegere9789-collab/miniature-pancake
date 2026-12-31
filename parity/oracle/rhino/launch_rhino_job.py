#!/usr/bin/env python3
"""Start Rhino 8, run a job file through d8_job.py, keep the window beside the chat, wait for 'JOB DONE' in the log. Usage: python launch_rhino_job.py JOB.json LOG.txt"""
import ctypes, ctypes.wintypes, os, subprocess, sys, time

job, log = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
here = os.path.dirname(os.path.abspath(__file__))
exe = r"C:\Program Files\Rhino 8\System\Rhino.exe"
if os.path.exists(log):
    os.remove(log)
env = dict(os.environ, D8_JOB=job, D8_JOB_LOG=log)
script = os.path.join(here, "d8_job.py")
p = subprocess.Popen([exe, "/nosplash", f'/runscript=-_RunScript "{script}"'], env=env)
print("rhino started", p.pid, flush=True)
u = ctypes.windll.user32


def snap_right():
    found = []

    def cb(h, _):
        if u.IsWindowVisible(h):
            pid = ctypes.wintypes.DWORD()
            u.GetWindowThreadProcessId(h, ctypes.byref(pid))
            if pid.value == p.pid:
                buf = ctypes.create_unicode_buffer(300)
                u.GetWindowTextW(h, buf, 300)
                if "Rhino" in buf.value:
                    found.append(h)
        return True
    proc = ctypes.WINFUNCTYPE(ctypes.c_bool, ctypes.wintypes.HWND, ctypes.wintypes.LPARAM)
    u.EnumWindows(proc(cb), 0)
    for h in found:
        u.ShowWindow(h, 9)
        u.MoveWindow(h, 1400, 0, 3840 - 1400, 2400, True)


t0 = time.time()
while p.poll() is None and time.time() - t0 < 4 * 3600:
    time.sleep(5)
    snap_right()
    if os.path.exists(log) and "JOB DONE" in open(log, encoding="utf-8", errors="ignore").read():
        break
print("finished; log follows", flush=True)
print(open(log, encoding="utf-8", errors="ignore").read() if os.path.exists(log) else "(no log)", flush=True)
