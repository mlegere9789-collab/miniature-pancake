#!/usr/bin/env python3
"""Checks, from the source text of MakeIcoSphereMesh, that the orientation fix-up it ends with (swap of two corners when a face winds inward) never fires:
the 20 base faces listed in the source wind outward, and every subdivision step keeps the winding of its parent (the four children (a, ab, ca), (b, bc, ab),
(c, ca, bc), (ab, bc, ca) of a face (a, b, c) have the same winding). It parses the point and face lists out of dino8-kernel/src/mesh_edit.cpp, subdivides
for levels 1 to 8 and asserts that for every face the dot product n . c (n the cross product of two edges, c the sum of the corners) is strictly positive,
so the swap is never taken for any input of the function (the radius only scales the mesh). Used by the survivor labels of the lines 1401 to 1403.
Standard library only; run from the repository root."""
import math, os, re, sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
src = open(os.path.join(ROOT, "dino8-kernel", "src", "mesh_edit.cpp"), encoding="utf-8").read()
body = src[src.index("Mesh MakeIcoSphereMesh"):]
body = body[:body.index("Mesh MakeTorusMesh")]
t = (1.0 + math.sqrt(5.0)) / 2.0
pts_text = re.search(r"s\.p = \{(.*?)\};", body, re.S).group(1)
P = []
for a, b, c in re.findall(r"Point3d\(([^,]+),\s*([^,]+),\s*([^)]+)\)", pts_text):
    P.append(tuple(eval(v, {"t": t}) for v in (a, b, c)))
F = [[int(x) for x in m.split(",")] for m in re.findall(r"\{(\d+, \d+, \d+)\}", re.search(r"s\.f = \{(.*?)\};", body, re.S).group(1))]
assert len(P) == 12 and len(F) == 20, (len(P), len(F))
unit = lambda p: tuple(x / math.sqrt(sum(y * y for y in p)) for x in p) if False else tuple(x / math.sqrt(sum(y * y for y in p)) for x in p)
P = [unit(p) for p in P]
sub = lambda a, b: (a[0] - b[0], a[1] - b[1], a[2] - b[2])
cross = lambda a, b: (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
dot = lambda a, b: a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def worst(P, F):
    w = 1e9
    for f in F:
        n = cross(sub(P[f[1]], P[f[0]]), sub(P[f[2]], P[f[0]]))
        c = tuple(P[f[0]][k] + P[f[1]][k] + P[f[2]][k] for k in range(3))
        w = min(w, dot(n, c))
    return w


level_worst = []
for level in range(1, 9):
    if level > 1:
        mid, nf = {}, []

        def m(a, b):
            k = (min(a, b), max(a, b))
            if k not in mid:
                mid[k] = len(P)
                P.append(unit(tuple(P[a][i] + P[b][i] for i in range(3))))
            return mid[k]
        for a, b, c in F:
            ab, bc, ca = m(a, b), m(b, c), m(c, a)
            nf += [[a, ab, ca], [b, bc, ab], [c, ca, bc], [ab, bc, ca]]
        F = nf
        mid = {}
    w = worst(P, F)
    level_worst.append(w)
    assert w > 0.0, "a face winds inward at level %d" % level
print("every face of every level 1..8 winds outward; smallest n . c per level:", ["%.3g" % w for w in level_worst])
