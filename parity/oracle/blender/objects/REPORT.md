# Objects family (BLENDER-OBJS) report

Build: blender-5.3.1+6dba84d904e6. Date: 2026-12-30.

Counts: 2941 cases, 2941 golden, 0 quarantined (two-pass determinism held for every case), 3 error records.

Error tally: TypeError x3 (kf_insert on hide_select: property not animatable; kept as data).

Ops (cases): constraint 937, fc_eval 407, fc_mod 192, fc_handles 150, matrix_compose 117, armature 97, kf_insert 128, nla 85, quat_ops 80, driver 64, origin_set 60, shape_key 56, vgroup 54, axis_angle 49, euler_conv 72, euler_to_order 48, apply_transform 48, parent 45, shape_key_interp 38, join 36, fc_extrap 30, driver_transform 30, duplicate 16, rotmode 15, quat_conv 12, vgroup_ops 12, nla_two 10, driver_count_vars 9, constraint_stack 8, armature_ik 8, vgroup_mask 6, parent_clear 6, others small.

Coverage: all 13 interpolations x 4 easings x value ranges x extrapolation, back/elastic params, handle type pairs, F-curve modifiers (cycles, generator, envelope, noise, limits, stepped), keyframe_insert over transform and misc properties, 19 constraint types, euler/quaternion/axis-angle/matrix math, parenting and inverse, apply/join/duplicate/origin, variable-type drivers (no scripted expressions), NLA blending, armature chains plus IK, shape keys, vertex groups.

Notes: the full run was sharded into 250-case shards (cases file is whole; shards run concurrently, outputs concatenated). One shard exited silently once under heavy parallel load (no output, cause not identified); re-running its cases in 50-case sub-shards succeeded with zero quarantine. Fixed harness bugs during development: removed unsupported keyframe_insert kwarg, invalid enum values, slerp factor out of range, duplicate operator args, per-block shape key interpolation, singular-matrix guards.

Unknowns: cause of the one silent shard exit (suspected resource pressure); NOISE modifier determinism confirmed only by two-pass agreement; Blender 5 slotted-action API used for F-curve access.

Dropped: scripted-expression drivers, ShrinkWrap on non-cube targets, sound/video-dependent animation, huge-scale mesh ops.
