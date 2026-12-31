# Coverage: Rhino 8 (generated 2026-12-30)

**Rhino reports 1181 commands** (list of names in `rhino-commands.json`, build 8.36.26296.17001). The corpora observe Rhino through public RhinoCommon calls, not command by command:
* corpus A: 200 cases over 12 operations; redo identical to the earlier golden (200 of 200).
* corpus B: 1044 cases over 49 operations; two passes identical, golden check 0 rejected.

A command-by-command audit (running each of the 1,181 commands and recording what it creates) has NOT been done. It needs a skip list of commands that open dialogs, files or exit, and a watchdog for commands that wait for input.

## Operations observed (corpus A)

| operation | cases |
|---|---|
| arc | 4 |
| blend_edges | 12 |
| boolean | 70 |
| extrude_polygon | 16 |
| interp_curve | 6 |
| intersect_circles | 6 |
| loft_circles | 4 |
| make | 38 |
| offset_solid | 18 |
| revolve_rect | 12 |
| section_plane_box | 6 |
| section_plane_sphere | 8 |

## Operations observed (corpus B)

| operation | cases |
|---|---|
| arc | 6 |
| boolean | 36 |
| closest_box | 5 |
| closest_circle | 15 |
| closest_line | 5 |
| closest_nurbs | 12 |
| closest_sphere | 28 |
| closest_surface | 6 |
| crv_eval | 61 |
| crv_fit | 15 |
| crv_props | 30 |
| crv_rebuild | 20 |
| degenerate | 21 |
| degree_elevate | 45 |
| extrude_polygon | 6 |
| intersect_curve_plane | 7 |
| intersect_cyl_cyl | 20 |
| intersect_line_box | 8 |
| intersect_line_brep_sphere | 5 |
| intersect_line_circle | 20 |
| intersect_line_sphere | 19 |
| intersect_plane_cyl | 12 |
| intersect_plane_plane | 16 |
| knot_insert | 63 |
| knot_remove | 23 |
| loft_options | 40 |
| make | 27 |
| mesh_boolean | 39 |
| mesh_box | 12 |
| mesh_brep | 25 |
| mesh_cylinder | 4 |
| mesh_ray | 7 |
| mesh_sphere | 4 |
| pipe | 36 |
| planar_holes | 30 |
| split_plane | 27 |
| srf_cyl_patch | 4 |
| srf_degree_elevate | 12 |
| srf_eval | 16 |
| srf_knot_insert | 12 |
| srf_offset | 40 |
| srf_props | 16 |
| srf_rebuild | 10 |
| subd_box | 12 |
| subd_quadsphere | 3 |
| subd_subdivide | 3 |
| sweep1 | 12 |
| unit_box_volume | 5 |
| unit_scale | 144 |

## All-commands sweep (session 3, partial)
`rhino/rhino_cmd_sweep.py` runs each command once in a scratch document (`-_Name _Enter _Enter`) with a watchdog that closes stray dialogs. Result so far: **191 of 1,181 commands logged** (6 skipped by the deny list, 60 returned true, 125 returned false because they wait for geometry or input, 0 created objects). It stalled at command 191 (a hardware-digitizer command waiting for a device) and at least one Help-type command opened a browser page. The method gives only a ran / did not run flag for commands that need input; a useful per-command audit needs per-command input scripts, which are not written. Not finished.
