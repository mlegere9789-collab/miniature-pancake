# Blender observer, Phase B summary (2026-12-30)

Build: blender-5.3.1+6dba84d904e6 (public `bpy` wheel, Python 3.13, headless, no GPU).
Method: deterministic generators, public bpy/bmesh/mathutils API only, each case run in a fresh empty scene, two passes; differing records quarantined.

| family | cases | golden | quarantined |
|---|---|---|---|
| nodes | 4292 | 4290 | 2 |
| modifiers | 2937 | 2894 | 43 |
| meshops | 2445 | 2445 | 0 |
| objects | 2941 | 2941 | 0 |
| settings | 7356 | 7348 | 8 |
| datapi | 16909 | 16909 | 0 |
| algos | 2148 | 2075 | 73 |
| total | 39028 | 38902 | 126 |

Unknowns routed to research / own R&D: compositor and render pixel output (no render result headless, no GPU, so Eevee/Cycles not run); loop cut, knife and edge slide need UI context (analogues recorded); noise_vector/turbulence_vector and some BVH queries were unstable between passes; modifier render-mode evaluation not distinguished from viewport. Per-family REPORT.md files give detail.
