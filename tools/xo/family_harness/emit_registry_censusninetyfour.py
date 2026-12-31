#!/usr/bin/env python3
"""Rewrites the BuildRegistry list of dino8-kernel/include/dino8/kernel/publish_print_settings_census94.h from the SPEC table of gen_censusninetyfour.py
(one Mk call per distinct key). `--check` only reports a difference."""
import importlib
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
g = importlib.import_module("gen_censusninetyfour")
H = os.path.join(g.ROOT, "dino8-kernel", "include", "dino8", "kernel", "publish_print_settings_census94.h")
lines, seen = [], set()
for s in g.SPEC:
    if s[1] in seen:
        continue
    seen.add(s[1])
    key, kind, d, par = s[1], s[2], s[3], s[4]
    if kind == "b":
        l = 'ms::MkSwitch("%s", %s)' % (key, "true" if d else "false")
    elif kind == "c":
        l = 'ms::MkChoice("%s", {%s}, "%s")' % (key, ", ".join('"%s"' % w for w in par), d)
    elif kind == "i":
        l = 'ms::MkWhole("%s", %d, %d, %d)' % (key, d, par[0], par[1])
    elif kind == "r":
        l = 'ms::MkReal("%s", %s, %s, %s, %s)' % (key, g.g12(d), g.g12(par[0]), g.g12(par[1]), "true" if par[2] else "false")
    else:
        l = 'ms::MkText("%s", "%s", %d, %s)' % (key, d, par[0], "true" if par[1] else "false")
    lines.append("      " + l + ",")
t = open(H, encoding="utf-8").read()
a = t.index("  return {\n") + len("  return {\n")
b = t.index("  };\n}", a)
new = t[:a] + "\n".join(lines) + "\n" + t[b:]
if "--check" in sys.argv:
    sys.exit(0 if new == t else 1)
open(H, "w", encoding="utf-8", newline="\n").write(new)
print("registry lines", len(lines))
