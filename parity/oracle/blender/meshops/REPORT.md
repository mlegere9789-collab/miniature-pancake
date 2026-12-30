# meshops family report

Build: blender-5.3.1+6dba84d904e6. Cases: 2445 (48 ops). Golden: 2445. Quarantined: 0 (no quarantine file). Errors: 1 (RuntimeError, bpy.ops.mesh.fill with an unsuitable selection; it is real op behaviour and recorded as data).

Coverage: bmesh.ops (bevel, subdivide_edges, bisect_plane, extrude variants, inset, triangulate, dissolve_*, remove_doubles, bridge_loops, grid/holes/edgenet/triangle fill, contextual_create, poke, wireframe, spin, solidify, rotate/scale/translate, mirror, delete contexts, split_edges, connect_verts, dissolve_degenerate, unsubdivide, convex_hull, subdivide_edgering, rotate_edges, smooth_vert, join_triangles, beautify_fill, reverse_faces, recalc normals, duplicate, edge-slide analogue, primitive creation) plus 105 headless bpy.ops.mesh cases (edit mode). Inputs: ~38 primitive recipes (scales 1e-6..1e6, 0, -1, doubles, tangent, degenerate, empty) times selections all/none/face0/facemid/edge0/edgering/vert0/loop0.
Recorded per case: pre/post v/e/f/tris, area, volume, bbox, manifold, euler, loose counts, selection counts, op-returned geom lengths by element type.

Fixes during build: wrong enum names (triangulate quad_method, poke center_mode), missing lookup-table refresh in edit mesh, set-ordering in selection, and uvsphere creation order is not stable run to run (canonicalised element order in the builder; before that 54-68 uvsphere cases quarantined).
Unknowns: bpy.ops loopcut/knife/edge_slide need UI context, so analogues used (subdivide, bisect, vertex lerp). ms field in records is timing and not part of determinism comparison. Dropped: none.
