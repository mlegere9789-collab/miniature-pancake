# algos family report

- Build: blender-5.3.1+6dba84d904e6
- Cases: 2148 (cases_algos.jsonl, ids BLENDER-ALGO-0001..2148)
- Golden: 2075 records; quarantined: 73 (golden/blender-5.3.1-2026-12-30-algos.jsonl[.quarantine.jsonl])
- Full run takes about 7.5 minutes (two passes).

## Ops
noise (all bases, fractal types, turbulence, voronoi metrics, cell, variable_lacunarity, seed_set/random), geo (mathutils.geometry),
kd (KDTree), bvh (BVHTree on bmesh primitives), color, color_hsv, color_yiq, matrix, euler, quat, vec, decimate, curve, curve2d.

## Quarantine reasons (nondeterministic between the two passes)
- noise_vector 30, turbulence_vector 30: output differs between passes for the same input (apparent uninitialised or stateful vector noise); treat as unstable, no golden.
- bvh 10: ray_cast/find_nearest/overlap output differed between passes (likely overlap pair ordering or float jitter).
- noise seeded_random 2: random() after seed_set is not reproducible across passes for those cases.
- decimate 1: one collapse case differed between passes.

## Error tally in golden (21, all expected API behaviour, recorded as data)
- RuntimeError 12: kdtree find_range with negative radius.
- ValueError 9: interpolate_bezier with resolution < 2.

## Fixed harness bugs (during run)
Color.hex and Matrix.to_quat do not exist (removed/renamed); curve fill_mode enum differs between 2D and 3D (BOTH maps to HALF for 3D); box_pack_2d needs [x,y,w,h]; quaternion slerp outside [0,1] now recorded as a value instead of failing the case.

## Unknowns
- Root cause of quarantined nondeterminism not investigated.
- mathutils has no delaunay_2d_r or 3D intersect_sphere_sphere in this build; delaunay_2d_cdt and intersect_sphere_sphere_2d used instead.
- Color.from_scene_linear_to_srgb_gamma absent; recorded as null for those fields.

## Dropped
Curve length via bmesh edge sums not done (mesh_stats area/bbox/counts used instead); no huge subdivision cases.
