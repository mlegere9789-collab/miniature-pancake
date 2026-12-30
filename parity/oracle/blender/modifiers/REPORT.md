# Blender observer report: modifiers family

Build: blender-5.3.1+6dba84d904e6 (Python module, run with `python3 -I`). Date tag 2026-12-30.

## Counts
- Cases: 2937 (ids BLENDER-MODI-0001..2937). Ops: `eval` (modifier stack on a primitive, stats from evaluated mesh) and `census` (per-modifier-type property listing: type, default, hard range, enum items).
- Golden: 2894 records. Quarantined: 43 (golden/blender-5.3.1-2026-12-30-modifiers.jsonl.quarantine.jsonl).
- Golden errors recorded as data: 5 (AttributeError x3, TypeError x2).

## Coverage
Subsurf (both algorithms, levels 0-3, options), Mirror, Array (count/fit length/fit curve/object offset/caps/merge), Bevel, Solidify,
Boolean (3 ops x 3 solvers x overlap/tangent/coincident/disjoint/contained/edge+corner touch, zero/negative/huge operands, rotated),
Decimate (3 modes), Remesh (4 modes), Weld, Displace, Screw, Triangulate, Wireframe, Edge Split, Smooth, Laplacian Smooth, Corrective Smooth,
Simple Deform, Build, Mask, Cast, Lattice, Curve, Shrinkwrap, Skin, Weighted Normal, Explode, Wave, Ocean, Multires, weight edit/mix/proximity,
Normal Edit, stacks of 2-3 modifiers in both orders, show-flag toggles, object scale/rotation, scale sweeps 1e-3/1e3/1e6.
Primitives: cube, UV sphere (8x4, 16x8), cylinder, grid, cone, torus plus aux objects (cube/sphere/plane/empty/curve/lattice/collection).
Recorded per eval: v, e, f, tris, area, vol, bbox min/max, manifold, euler, loose_v, nmods.

## Quarantine (43)
All were ok=true in both passes but numbers differed between passes (run-to-run variation, probably multithreaded evaluation or
uninitialised/ordering effects). Types: Subsurf variants (19), Skin (8), Shrinkwrap (6, mostly TARGET_PROJECT and offsets), Build with random order/reverse/long duration (4),
Decimate (3), Remesh SHARP (2), Boolean FLOAT solver (1), Displace, Laplacian smooth, Solidify (3), Weld+Subsurf, Subsurf+Decimate stacks, census of one type.
Treat these behaviours as unpinned.

## Errors in golden (data)
- Intentional invalid inputs: unknown modifier type (TypeError), unknown property (AttributeError), string for int (TypeError), recorded as such.
- census of MESH_TO_VOLUME and VOLUME_DISPLACE: AttributeError (not usable on this object type).

## Unknowns / dropped
- Render-mode depsgraph evaluation is NOT exercised: `eval_mode` render cases evaluate the viewport graph (so render_levels cases equal viewport results). Flagged as a gap.
- Dropped: Subsurf levels 99 (segfault), Remesh octree depth 10/11 (memory kill), full-process single run was OOM-killed once, so the run is done in 100-case chunks (ids by 2-digit prefix) via D8_ONLY; each chunk keeps the two-pass rule. Chunk 27 was rerun after removing the crashing case.
- Cases with MESH_CACHE/ARMATURE/HOOK/etc. without required data are recorded as whatever Blender yields (usually unchanged mesh).
- Octree/voxel and Boolean touching cases at scale 1e6 assume single-precision tolerances from the harness.
