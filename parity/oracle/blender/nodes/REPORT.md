# Blender nodes family (observer report)

Build: blender-5.3.1+6dba84d904e6 (bpy module). Golden: ../golden/blender-5.3.1-2026-12-30-nodes.jsonl

Counts: 4292 cases, 4290 golden, 2 quarantined (../golden/...-nodes.jsonl.quarantine.jsonl), 0 error records in golden.
Ops: gn_value 3020 (single-node input->output tables), gn 639 (mesh/field graphs), census 633 (socket tables).
Census trees: geometry 364 (GeometryNode/FunctionNode/ShaderNode idnames creatable in a geometry tree), shader 105, compositor 164.

Quarantined (differ between the two passes): census of GeometryNodeStringToCurves and CompositorNodeStringToImage (font-backed nodes; the default-font socket default is not stable across passes).

Error-type tally in golden: none. Early draft runs had avoidable harness errors (5.3 uses dynamic per-type sockets and menu sockets, rotation sockets take euler triples, some enum values are only valid for some data types); the generator was fixed rather than leaving them in.

Method: value nodes are wired to Store Named Attribute on a one-point mesh; the evaluated mesh attribute is read. Shader-tree math nodes that are also legal in geometry trees (Math, Vector Math, Map Range, Clamp, Mix, Float/Vector/RGB Curve, Color Ramp, Blackbody, Gamma, textures) are evaluated by that route. Mesh ops report counts/area/volume/bbox via common mesh_stats.

Unknowns / dropped:
- Compositor pixel evaluation does not work here: bpy.ops.render.render returns FINISHED but produces no Render Result (no GPU/EGL, only the EEVEE engine listed; Vulkan init fails; a setup with a compositor tree aborts the process in some paths). Compositor nodes get socket/default/enum/property census only. Shader-only nodes not legal in geometry trees (HueSaturation, Invert, BrightContrast, SeparateColor, Wavelength shader variants) get census only, no value evaluation.
- Node idnames that cannot be instantiated (base classes, CustomGroup, ApplySimulatedData, CompositorNodeGamma) are omitted.
- Dropped Compare data types BOOLEAN/ROTATION/MATRIX/MENU/etc. and invalid op/data_type combos (not valid enum values in 5.3).
- Texture cases (noise/voronoi/etc.) depend on float hashing; tolerance is the harness default.
- Generator needs bpy only to list idnames and enum items; output is deterministic for this build.

Run: shards by id prefix (D8_ONLY=BLENDER-NODE-<d>) in parallel, outputs concatenated and sorted; each shard runs two passes.
