# datapi family report

Build: blender-5.3.1+6dba84d904e6. Cases: 16909. Golden: 16909. Quarantined: 0.
Golden file: golden/blender-5.3.1-2026-12-30-datapi.jsonl

Case mix (op: count): struct 4102 (one per bpy.types RNA struct), prop 7112 (per-property records for core structs, all ID and Modifier/Constraint subclasses), func 1342 (function parameter records), bpyop 2552 (one per operator), opmod 78, data 49 (bpy.data collections lengths/types after factory reset), data_list 1, mathutils sweeps: vec1 90, vec2 840, quat1 99, quat2 324, euler 81, rot 135, mat 42, matlerp 6, color 56.

Errors (recorded as data, all genuine API behaviour): ValueError from Vector ops on zero/degenerate vectors (cross/angle/project on 2D etc., 32), Matrix.Rotation 2x2 with axis (18), Matrix inverse of singular scale (2). Count printed by the tally step: all remaining are ValueError.

Notes / Unknowns:
- Module-mode bpy has Python UI classes registered, so bpy.types includes them (4102 structs); this makes struct counts depend on bundled UI scripts.
- Reflection cases skip the per-case factory reset (patched d8common.reset in the runner only; common/ untouched); data cases reset explicitly.
- Generator needs bpy to enumerate names (sorted, deterministic for this build).
- Property records cap enum item lists at 60 and operator props at 40 entries.
- Dropped: per-property cases for non-core structs (summary only), Node subclasses properties, UI/operator class property detail beyond summary, poll-dependent behaviours.
