# Family 5: settings (render/scene settings round-trip and defaults)

Build: blender-5.3.1+6dba84d904e6 (bpy module, factory-startup empty scene per case, two passes).

## Counts
- Cases: 7356 (target 800+). Golden: 7348. Quarantined: 8.
- Ops: set-readback 4921, get-default 916, image-format 240, unit-scale 216, enum-items 142, resolution 119, unit-format 108,
  camera-fov 57, frame-range 55, colormgmt-expgamma 54, unit-systems 52, fps 48, unit-parse 45, plus ~30 small ops
  (camera, light, colour management, world/material, tool settings, cursor, misc).
- Roots introspected: scene, render, image_settings, ffmpeg, bake, cycles, cycles_curves, eevee, view_settings, display_settings,
  sequencer colorspace, unit_settings, tool_settings, world, camera, light (POINT/SUN/SPOT/AREA), material, view_layer, display,
  grease_pencil_settings, safe_areas, cycles view-layer.

## Quarantined (8)
All are `session_uid` reads (scene, world, camera, 4 light types, material): runtime-assigned, differ between passes. Inherently non-deterministic.

## Error-type tally (golden records with ok=false)
TypeError 775 (635 wrong-type string into numeric/bool props, 128 invalid enum identifier, 12 enum items not valid for the current
file format/look/codec/view state). Nested per-assignment errors inside multi-set ops: TypeError 54, ValueError 1.
Out-of-range numeric values never raise; they clamp silently to the hard limits (record has before/after).

## Notes
- Generator enumerates properties through RNA introspection of the running build, so the case list is tied to this build (deterministic for it).
- Runs were sharded by id prefix (D8_ONLY) across processes to fit the time box; per-case two-pass rule preserved. run_settings.py also
  honours an optional D8_TRACE env (writes current case id to a file) used to locate crashes; an earlier unsharded attempt hit one memory
  kill and one segfault, which did not recur in the final sharded run with a 4 GB virtual-memory cap (cause not isolated).
- Deprecation warnings for use_nodes properties go to stderr only.

## Unknowns
- Which case caused the earlier OOM/segfault is not identified (not reproducible under the cap).
- Display/view-transform list contents depend on the bundled colour config of this build.
- Enum item lists are stored as joined identifier strings truncated to ~180 chars for long lists.

## Dropped
- Pointer/collection properties (no per-property cases), array props longer than 4 components in sweeps, boolean arrays in sweeps,
  enum-flag sweeps beyond the empty set, and any geometry/image dumps.
