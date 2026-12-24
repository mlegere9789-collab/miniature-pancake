# Grasshopper register: verification pass

Pass date: 2026-12-21. Branch `w0-gh2`, based on `w0-gh`. Scope: every row under `parity/register/grasshopper/` (ids below 5000; plugin rows are owned by another worker and were not touched).

## Counts

| Measure | Rows |
|---|---:|
| Rows checked | 773 |
| Rows confirmed (name and tab or topic match the source; only `source.doc` and `notes` were updated) | 466 |
| Rows corrected (renamed, moved to another tab or sub-tab, or split into one row per component) | 117 |
| Rows removed | 190 |
| Rows added from the component index | 338 |
| Rows added by splitting combined rows (one row per real component) | 31 |
| Final row count | 952 |

Check: 773 checked, minus 190 removed, plus 338 added, plus 31 split-off = 952.

Each checked row falls in exactly one of confirmed (466), corrected (117) or removed (190): 773 of 773. A combined row that was split counts once as corrected; its extra members are in the split-off count.

## What the register was verified against

1. **Public Grasshopper component index** at grasshopperdocs.com, the 11 "Grasshopper core" addon pages (Params, Maths, Sets, Vector, Curve, Surface, Mesh, Intersect, Transform, Display, Rhino). Together they list 817 components, equal to the total the site reports for the core category. Only the component name, tab, sub-tab and page URL were taken; descriptions were not copied. Access to this host was added to the session network allowlist with the user's approval, because no McNeel-hosted page lists the built-in components (see below).
2. **Grasshopper SDK reference** (developer.rhino3d.com/api/grasshopper) for the classic parameter objects: the `GH_*` data-type classes (for example `GH_Point`, `GH_Curve`) and `Param_*` classes confirm that a parameter for each type exists.
3. **McNeel developer guides, Rhino 8 help and McNeel forum threads** for scripting components, Hops, Galapagos, data-tree behaviour, file serialization and Grasshopper 2, at topic level only.
4. Every distinct `source.doc` URL in the register (862) was requested on the pass date and returned HTTP 200.

### What the McNeel-hosted sources do not contain

docs.mcneel.com (Rhino 8 help) documents Rhino commands, not Grasshopper components. The Grasshopper SDK reference documents classes for plug-in authors and omits the built-in component classes. developer.rhino3d.com has guides but no component reference. The earlier landing URL on 665 rows (`R_Project_Grasshopper.htm`) returns 404, and the Grasshopper 2 forum-category URL on 15 rows also returns 404; both were replaced.

## Limits of this verification (read before relying on the register)

- The index is a community-maintained site, not a McNeel publication. It matches the 817 components it lists, but it is missing things that exist in Grasshopper: the classic parameters (Point, Curve and so on), canvas objects such as Scribble, and the script components. Those were handled with the SDK and guide evidence above, and rows relying on that evidence say so in `notes`.
- The final count (952) is below the roughly 1,000 components often quoted for Grasshopper. The gap is components the index does not list. They cannot be added from a verified source yet.
- A row removed for "not in the index" is **unconfirmable**, not proven non-existent. The list below gives every removed id and name so a later pass can restore any that a second source confirms. Combined rows (for example the arithmetic operators) were not removed; they were split into one row per real component.
- Feature rows (solver and canvas, file formats, Galapagos, data trees and matching, scripting and SDK, Grasshopper 2) are not components. They were checked only for topic-level existence and got a live specific URL; their behaviour is defined by acceptance tests.
- Rows for classic parameters keep the Params tab and sub-tab of the earlier register; the index does not list them, so that placement is not independently confirmed.
- The 369 added rows have a templated statement (reproduce inputs, outputs, defaults, data matching, error handling) and a templated acceptance outline. The names, tabs and URLs are verified; the behaviour text needs refining from Rhino 8 testing.
- Nothing was run in Grasshopper. No acceptance test exists yet; `tier_now` stays `None` on every row.
- Validation: all rows pass the register row schema (draft 7) from branch `w0-regreview` with zero errors. The stricter `w0-ledger` copy of the schema rejects the extra `sketch` key in `acceptance` items, as it did for the earlier register; that convention was kept. `parity/schema/row.schema.json` is not on this branch.

## Rows removed

| Id | Name in the earlier register | Reason |
|---|---|---|
| D8-GH-CORER8-0003 | Mesh Weld Unweld | duplicate of D8-GH-MESH-0034 (same component 'Weld Mesh', Mesh > Util) |
| D8-GH-CORER8-0004 | Mesh Fill Holes | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-CORER8-0005 | Mesh Repair Tools | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-CORER8-0006 | Thicken Mesh | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-CORER8-0007 | SubD Face Extrude | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-CURVE-0005 | Curve Closest Point | duplicate of D8-GH-CURVE-0001 (same component 'Curve Closest Point', Curve > Analysis) |
| D8-GH-CURVE-0017 | Is Linear | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-CURVE-0019 | Is Periodic | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-CURVE-0026 | Torsion Frame | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-CURVE-0027 | Curve Area | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-CURVE-0028 | Area Moments | duplicate of D8-GH-SURFACE-0002 (same component 'Area Moments', Surface > Analysis) |
| D8-GH-CURVE-0030 | Torsion Frames | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-CURVE-0049 | Ellipse Fit | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-CURVE-0053 | Rounded Rectangle | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-CURVE-0056 | Spiral | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-CURVE-0057 | Helix | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-CURVE-0071 | Chamfer | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-CURVE-0077 | Offset Polyline | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-CURVE-0079 | Variable Offset | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-CURVE-0080 | Fillet | duplicate of D8-GH-CURVE-0070 (same component 'Fillet', Curve > Util) |
| D8-GH-CURVE-0081 | Chamfer | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-CURVE-0085 | Reverse Curve | duplicate of D8-GH-CURVE-0084 (same component 'Flip Curve', Curve > Util) |
| D8-GH-CURVE-0087 | Fit Curve | duplicate of D8-GH-CURVE-0072 (same component 'Fit Curve', Curve > Util) |
| D8-GH-CURVE-0088 | Rebuild Curve | duplicate of D8-GH-CURVE-0073 (same component 'Rebuild Curve', Curve > Util) |
| D8-GH-CURVE-0089 | Simplify Curve | duplicate of D8-GH-CURVE-0074 (same component 'Simplify Curve', Curve > Util) |
| D8-GH-CURVE-0094 | Planar Surface | duplicate of D8-GH-SURFACE-0033 (same component 'Boundary Surfaces', Surface > Freeform) |
| D8-GH-CURVE-0096 | Polyline Collapse | duplicate of D8-GH-CURVE-0025 (same component 'Polyline Collapse', Curve > Util) |
| D8-GH-CURVE-0097 | Trim | duplicate of D8-GH-CURVE-0069 (same component 'Sub Curve', Curve > Spline) |
| D8-GH-DISPLAY-0002 | Colour ARGB | duplicate of D8-GH-DISPLAY-0001 (same component 'Colour RGB', Display > Colour) |
| D8-GH-DISPLAY-0009 | Split CMYK | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-DISPLAY-0022 | Plane Display | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-DISPLAY-0024 | Line Graph | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0005 | Deconstruct Domain² | duplicate of D8-GH-MATHS-0004 (same component 'Deconstruct Domain', Maths > Domain) |
| D8-GH-MATHS-0007 | Divide Domain² | duplicate of D8-GH-MATHS-0006 (same component 'Divide Domain', Maths > Domain) |
| D8-GH-MATHS-0009 | Construct Domain² | duplicate of D8-GH-MATHS-0008 (same component 'Construct Domain', Maths > Domain) |
| D8-GH-MATHS-0012 | Domain-Format | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0025 | Series Sum Ranges | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0027 | Similarity | duplicate of D8-GH-MATHS-0026 (same component 'Similarity', Maths > Operators) |
| D8-GH-MATHS-0029 | Gate Majority | duplicate of D8-GH-MATHS-0028 (same component 'Gate Majority', Maths > Operators) |
| D8-GH-MATHS-0032 | Atan2 | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0034 | Sinh, Cosh, Tanh | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0037 | Sinc | duplicate of D8-GH-MATHS-0030 (same component 'Sinc', Maths > Trig) |
| D8-GH-MATHS-0042 | Random | duplicate of D8-GH-SETS-0033 (same component 'Random', Sets > Sequence) |
| D8-GH-MATHS-0043 | Evaluate Polynomial | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0044 | Polynomial Roots | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0045 | Cubic | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0046 | Quadratic | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0047 | Sigmoid | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0048 | Bezier Span | duplicate of D8-GH-CURVE-0063 (same component 'Bezier Span', Curve > Spline) |
| D8-GH-MATHS-0050 | Spline Mapper | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0051 | Smooth Step | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0052 | Square Wave, Saw Tooth Wave, Triangle Wave, Sine Wave | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0058 | Format Date | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0059 | Parse Date | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0060 | Current Date | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0061 | Offset Date | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0066 | Multiply Matrix | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0067 | Matrix Dimensions | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0069 | Matrix Row Sums | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0070 | Transform From Matrix | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0071 | Matrix Format | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0072 | Solve Linear | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0078 | VB Script | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0084 | Variance | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0085 | Standard Deviation | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0086 | Mean Median Mode | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0087 | Percentile | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0088 | Z-Score | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0089 | Linear Fit | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0090 | Polynomial Fit | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0091 | Round To Multiple | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0092 | Closest Number | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0093 | Number Clamp | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0094 | Sum Of Squares | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0095 | Cumulative Product | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0096 | Prime Test | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0097 | Prime Factors | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0098 | Greatest Common Divisor, Least Common Multiple | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0099 | Fibonacci | duplicate of D8-GH-SETS-0075 (same component 'Fibonacci', Sets > Sequence) |
| D8-GH-MATHS-0100 | Binary Conversion | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0101 | Bit Operations | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0102 | Cull Number | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0104 | Complex Operations | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0107 | Complex Power | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0108 | Number Format | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MATHS-0109 | Rounding Mode | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MESH-0008 | Mesh Volume | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MESH-0009 | Mesh Area | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MESH-0010 | Mesh Curvature | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MESH-0011 | Mesh Closest Points | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MESH-0012 | Mesh Is Closed | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MESH-0013 | Mesh Faces Neighbours | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MESH-0014 | Mesh Vertex Neighbours | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MESH-0015 | Mesh Normals | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MESH-0016 | Mesh Valence | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MESH-0018 | Mesh Texture Coordinates | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MESH-0019 | Mesh Face Aspect | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MESH-0031 | Convex Hull 3D | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MESH-0032 | Medial Axis | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MESH-0039 | Mesh Reduce | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MESH-0040 | Mesh Reduce Quad | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MESH-0041 | Mesh Offset | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MESH-0042 | Mesh Thicken | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MESH-0044 | Mesh Trim | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MESH-0048 | Mesh Boolean Split | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MESH-0049 | Mesh Fill Holes | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MESH-0050 | Mesh Subdivide | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-MESH-0058 | Mesh To Brep | duplicate of D8-GH-MESH-0053 (same component 'Mesh Brep', Mesh > Util) |
| D8-GH-MESH-0059 | Mesh Vertex Colour | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-PARAMS-0012 | Mesh Edge | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-PARAMS-0016 | Twisted Box | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-PARAMS-0024 | Interval | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-PARAMS-0030 | Date | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-PARAMS-0033 | File Path | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-PARAMS-0057 | Scribble | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-PARAMS-0058 | Sketch | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-PARAMS-0059 | Item Picker | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-PARAMS-0060 | Bang | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-PARAMS-0065 | Expire Param | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-PARAMS-0066 | Group Object | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-PARAMS-0068 | Remote Control Panel | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-PARAMS-0069 | Timer | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-PARAMS-0070 | Trigger | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-SCRIPT-0009 | VB.NET script component | VB.NET script component not confirmable on McNeel public pages or the component index |
| D8-GH-SETS-0028 | Lace | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-SETS-0039 | Delete Duplicate Points | duplicate of D8-GH-VECTOR-0026 (same component 'Cull Duplicates', Vector > Point) |
| D8-GH-SETS-0047 | Text Tag | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-SETS-0048 | Text Tag 3D | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-SETS-0065 | Path Lexer, Path Format | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-SETS-0070 | Longest List | duplicate of D8-GH-SETS-0026 (same component 'Longest List', Sets > List) |
| D8-GH-SETS-0071 | Shortest List | duplicate of D8-GH-SETS-0027 (same component 'Shortest List', Sets > List) |
| D8-GH-SETS-0073 | Random Reduce | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-SETS-0074 | List Item Wrap | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-SETS-0076 | Random Pick (Jitter) | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-SETS-0077 | Characters | duplicate of D8-GH-SETS-0046 (same component 'Characters', Sets > Text) |
| D8-GH-SETS-0078 | Concatenate | duplicate of D8-GH-SETS-0040 (same component 'Concatenate', Sets > Text) |
| D8-GH-SETS-0081 | Text Case | duplicate of D8-GH-SETS-0042 (same component 'Text Case', Sets > Text) |
| D8-GH-SETS-0082 | Text Length | duplicate of D8-GH-SETS-0041 (same component 'Text Length', Sets > Text) |
| D8-GH-SETS-0083 | Text Join | duplicate of D8-GH-SETS-0044 (same component 'Text Join', Sets > Text) |
| D8-GH-SETS-0084 | Text Split | duplicate of D8-GH-SETS-0043 (same component 'Text Split', Sets > Text) |
| D8-GH-SETS-0085 | Text Distance | duplicate of D8-GH-SETS-0049 (same component 'Text Distance', Sets > Text) |
| D8-GH-SETS-0086 | Text Fragment | duplicate of D8-GH-SETS-0050 (same component 'Text Fragment', Sets > Text) |
| D8-GH-SETS-0087 | Explode Tree | duplicate of D8-GH-SETS-0021 (same component 'Explode Tree', Sets > Tree) |
| D8-GH-SETS-0089 | Tree Statistics | duplicate of D8-GH-SETS-0058 (same component 'Tree Statistics', Sets > Tree) |
| D8-GH-SETS-0090 | Merge 3 | duplicate of D8-GH-SETS-0056 (same component 'Merge', Sets > Tree) |
| D8-GH-SETS-0091 | Merge 8 | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-SETS-0092 | Path Compare | duplicate of D8-GH-SETS-0064 (same component 'Path Compare', Sets > Tree) |
| D8-GH-SURFACE-0009 | Domain | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-SURFACE-0013 | Is Closed | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-SURFACE-0014 | Is Periodic | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-SURFACE-0018 | Surface Proximity | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-SURFACE-0019 | Solid Test | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-SURFACE-0036 | Developable Loft | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-SURFACE-0041 | Plane Surface | duplicate of D8-GH-SURFACE-0038 (same component 'Plane Surface', Surface > Primitive) |
| D8-GH-SURFACE-0052 | Torus | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-SURFACE-0053 | Capped Extrusion | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-SURFACE-0056 | Merge Brep | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-SURFACE-0058 | Brep Split | duplicate of D8-GH-XSECT-0029 (same component 'Split Brep', Intersect > Shape) |
| D8-GH-SURFACE-0060 | SubD from Brep | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-SURFACE-0062 | Brep from SubD | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-SURFACE-0063 | Deconstruct SubD | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-SURFACE-0064 | SubD Fuse | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-SURFACE-0069 | Rebuild Surface | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-SURFACE-0070 | Dupe Border | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-SURFACE-0071 | Isocurve | duplicate of D8-GH-CURVE-0068 (same component 'Iso Curve', Curve > Spline) |
| D8-GH-SURFACE-0074 | Surface Split | duplicate of D8-GH-XSECT-0010 (same component 'Surface Split', Intersect > Physical) |
| D8-GH-SURFACE-0075 | Dupe Edges | duplicate of D8-GH-SURFACE-0004 (same component 'Brep Edges', Surface > Analysis) |
| D8-GH-SURFACE-0077 | Surface Extend | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-VECTOR-0012 | Vector Mass Addition | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-VECTOR-0015 | Vector Project | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-VECTOR-0016 | Vector Compare | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-VECTOR-0021 | Point Spherical | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-VECTOR-0029 | Numbered Points | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-VECTOR-0037 | Point Cloud | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-VECTOR-0038 | Cloud Closest | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-VECTOR-0039 | Cloud Closest Points | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-VECTOR-0040 | Collinear | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-VECTOR-0042 | Points To Plane | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-VECTOR-0043 | Cull Points | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-VECTOR-0052 | Plane Surface | duplicate of D8-GH-SURFACE-0038 (same component 'Plane Surface', Surface > Primitive) |
| D8-GH-VECTOR-0073 | Perpendicular Fields | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-VECTOR-0074 | Bounded Field | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-VECTOR-0075 | Break Fields | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-VECTOR-0079 | Vector Display | duplicate of D8-GH-DISPLAY-0021 (same component 'Vector Display', Display > Vector) |
| D8-GH-XFORM-0013 | Plane To Plane | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-XSECT-0016 | Brep x Ray | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-XSECT-0017 | Mesh Ray | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-XSECT-0018 | Shoot | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |
| D8-GH-XSECT-0019 | Project | duplicate of D8-GH-XFORM-0004 (same component 'Project', Transform > Affine) |
| D8-GH-XSECT-0027 | Solid XOR | not present in the public component index and not confirmable from other McNeel public sources (no equivalent component of that name) |

## Rows corrected

| Id | Name in the earlier register | Correction |
|---|---|---|
| D8-GH-CORER8-0008 | SubD Crease Edges | Row name was 'SubD Crease Edges'. |
| D8-GH-CURVE-0001 | Closest Point | Row name was 'Closest Point'. |
| D8-GH-CURVE-0009 | Deconstruct Rectangle | The index spells it 'Deconstuct Rectangle'; the corrected spelling is used. |
| D8-GH-CURVE-0015 | Horizontal Frames | Tab corrected from Curve > Analysis to Curve > Division. |
| D8-GH-CURVE-0016 | Is Closed | Row name was 'Is Closed'. |
| D8-GH-CURVE-0018 | Is Planar | Row name was 'Is Planar'. |
| D8-GH-CURVE-0023 | Perp Frames | Tab corrected from Curve > Analysis to Curve > Division. |
| D8-GH-CURVE-0025 | Polyline Collapse | Tab corrected from Curve > Analysis to Curve > Util. |
| D8-GH-CURVE-0035 | Contour | Row name was 'Contour'. |
| D8-GH-CURVE-0055 | Polyline | Tab corrected from Curve > Primitive to Curve > Spline. |
| D8-GH-CURVE-0070 | Fillet | Tab corrected from Curve > Spline to Curve > Util. |
| D8-GH-CURVE-0072 | Fit Curve | Tab corrected from Curve > Spline to Curve > Util. |
| D8-GH-CURVE-0073 | Rebuild Curve | Tab corrected from Curve > Spline to Curve > Util. |
| D8-GH-CURVE-0074 | Simplify Curve | Tab corrected from Curve > Spline to Curve > Util. |
| D8-GH-CURVE-0078 | Offset On Surface | Row name was 'Offset On Surface'. |
| D8-GH-CURVE-0091 | Project Curve | Row name was 'Project Curve'. |
| D8-GH-DISPLAY-0014 | Text Tag 3D | Tab corrected from Display > Preview to Display > Dimensions. |
| D8-GH-DISPLAY-0018 | Radial Dimension | Tab corrected from Display > Dimensions to Rhino > Annotations. |
| D8-GH-DISPLAY-0019 | Leader | Tab corrected from Display > Dimensions to Rhino > Annotations. |
| D8-GH-MATHS-0013 | Addition, Subtraction, Multiplication, Division, Negative, Power | Row name was 'Addition, Subtraction, Multiplication, Division, Negative, Power' (combined row split into one row per component). |
| D8-GH-MATHS-0015 | Integer Division, Modulus | Row name was 'Integer Division, Modulus' (combined row split into one row per component). |
| D8-GH-MATHS-0019 | Square Root, Cube Root | Row name was 'Square Root, Cube Root' (combined row split into one row per component). Tab corrected from Maths > Operators to Maths > Polynomials. |
| D8-GH-MATHS-0020 | Square | Tab corrected from Maths > Operators to Maths > Polynomials. |
| D8-GH-MATHS-0021 | Round, Floor, Ceiling, Truncate | Row name was 'Round, Floor, Ceiling, Truncate' (combined row split into one row per component). Tab corrected from Maths > Operators to Maths > Util. |
| D8-GH-MATHS-0022 | Log, Natural Log, Exponent | Row name was 'Log, Natural Log, Exponent' (combined row split into one row per component). Tab corrected from Maths > Operators to Maths > Polynomials. |
| D8-GH-MATHS-0023 | Log N | Tab corrected from Maths > Operators to Maths > Polynomials. |
| D8-GH-MATHS-0026 | Equals, Larger Than, Smaller Than, Larger Equals, Smaller Equals | Row name was 'Equals, Larger Than, Smaller Than, Larger Equals, Smaller Equals' (combined row split into one row per component). |
| D8-GH-MATHS-0028 | Gate And, Gate Or, Gate Not, Gate Xor, Gate Nand, Gate Nor, Gate Xnor | Row name was 'Gate And, Gate Or, Gate Not, Gate Xor, Gate Nand, Gate Nor, Gate Xnor' (combined row split into one row per component). |
| D8-GH-MATHS-0030 | Sine, Cosine, Tangent | Row name was 'Sine, Cosine, Tangent' (combined row split into one row per component). |
| D8-GH-MATHS-0031 | Arcsin, Arccos, Arctan | Row name was 'Arcsin, Arccos, Arctan' (combined row split into one row per component). |
| D8-GH-MATHS-0033 | Cosecant, Secant, Cotangent | Row name was 'Cosecant, Secant, Cotangent' (combined row split into one row per component). |
| D8-GH-MATHS-0035 | Degrees, Radians | Row name was 'Degrees, Radians' (combined row split into one row per component). |
| D8-GH-MATHS-0036 | Pi | Tab corrected from Maths > Trig to Maths > Util. |
| D8-GH-MATHS-0038 | Pythagorean | Row name was 'Pythagorean'. |
| D8-GH-MATHS-0039 | Golden Ratio | Tab corrected from Maths > Trig to Maths > Util. |
| D8-GH-MATHS-0040 | Epsilon | Tab corrected from Maths > Trig to Maths > Util. |
| D8-GH-MATHS-0041 | Interpolate | Row name was 'Interpolate'. Tab corrected from Maths > Trig to Maths > Util. |
| D8-GH-MATHS-0049 | Power Of Two | Row name was 'Power Of Two'. |
| D8-GH-MESH-0002 | Construct Mesh | Tab corrected from Mesh > Analysis to Mesh > Primitive. |
| D8-GH-MESH-0017 | Mesh Colours | Tab corrected from Mesh > Analysis to Mesh > Primitive. |
| D8-GH-MESH-0034 | Mesh Weld | Row name was 'Mesh Weld'. |
| D8-GH-MESH-0035 | Mesh Unweld | Row name was 'Mesh Unweld'. |
| D8-GH-MESH-0036 | Mesh Explode | Row name was 'Mesh Explode'. |
| D8-GH-MESH-0037 | Mesh Flip | Row name was 'Mesh Flip'. |
| D8-GH-MESH-0038 | Mesh Smooth | Row name was 'Mesh Smooth'. |
| D8-GH-MESH-0043 | Mesh Split | Tab corrected from Mesh > Util to Intersect > Shape. |
| D8-GH-MESH-0045 | Mesh Boolean Union | Row name was 'Mesh Boolean Union'. Tab corrected from Mesh > Util to Intersect > Shape. |
| D8-GH-MESH-0046 | Mesh Boolean Difference | Row name was 'Mesh Boolean Difference'. Tab corrected from Mesh > Util to Intersect > Shape. |
| D8-GH-MESH-0047 | Mesh Boolean Intersection | Row name was 'Mesh Boolean Intersection'. Tab corrected from Mesh > Util to Intersect > Shape. |
| D8-GH-MESH-0051 | Mesh Quadify | Row name was 'Mesh Quadify'. |
| D8-GH-MESH-0052 | Triangulate Mesh | Row name was 'Triangulate Mesh'. |
| D8-GH-MESH-0055 | Mesh Settings (Speed) | Row name was 'Mesh Settings (Speed)'. |
| D8-GH-MESH-0056 | Mesh Settings (Quality) | Row name was 'Mesh Settings (Quality)'. |
| D8-GH-MESH-0057 | Mesh Settings (Custom) | Row name was 'Mesh Settings (Custom)'. |
| D8-GH-MESH-0060 | Mesh Normals Unify | Row name was 'Mesh Normals Unify'. |
| D8-GH-PARAMS-0055 | Quick Graph | Tab corrected from Params > Input to Display > Graphs. |
| D8-GH-PARAMS-0061 | Cluster Input | Row name was 'Cluster Input'. |
| D8-GH-PARAMS-0062 | Cluster Output | Row name was 'Cluster Output'. |
| D8-GH-SETS-0007 | Sort Along Curve | Tab corrected from Sets > List to Vector > Point. |
| D8-GH-SETS-0008 | Cull Index | Tab corrected from Sets > List to Sets > Sequence. |
| D8-GH-SETS-0009 | Cull Pattern | Tab corrected from Sets > List to Sets > Sequence. |
| D8-GH-SETS-0010 | Cull Nth | Tab corrected from Sets > List to Sets > Sequence. |
| D8-GH-SETS-0017 | Stack Data | Tab corrected from Sets > List to Sets > Sequence. |
| D8-GH-SETS-0021 | Explode Tree | Tab corrected from Sets > List to Sets > Tree. |
| D8-GH-SETS-0022 | Pick and Choose | Row name was 'Pick and Choose'. |
| D8-GH-SETS-0023 | Random Reduce | Tab corrected from Sets > List to Sets > Sequence. |
| D8-GH-SETS-0024 | Jitter | Tab corrected from Sets > List to Sets > Sequence. |
| D8-GH-SETS-0025 | Carthesian Product | Tab corrected from Sets > List to Sets > Sets. |
| D8-GH-SETS-0045 | Text Replace | Row name was 'Text Replace'. |
| D8-GH-SETS-0069 | Flip Matrix | Tab corrected from Sets > List to Sets > Tree. |
| D8-GH-SETS-0072 | Duplicate Data | Tab corrected from Sets > List to Sets > Sequence. |
| D8-GH-SETS-0088 | Param Viewer | Tab corrected from Sets > Tree to Params > Util. |
| D8-GH-SURFACE-0006 | Curvature | Row name was 'Curvature'. |
| D8-GH-SURFACE-0011 | Face Boundaries | Tab corrected from Surface > Analysis to Mesh > Analysis. |
| D8-GH-SURFACE-0037 | Four Point Surface | Row name was 'Four Point Surface'. |
| D8-GH-SURFACE-0038 | Planar Surface | Row name was 'Planar Surface'. Tab corrected from Surface > Freeform to Surface > Primitive. |
| D8-GH-SURFACE-0054 | Cap Holes | Tab corrected from Surface > Primitive to Surface > Util. |
| D8-GH-SURFACE-0055 | Merge Faces | Tab corrected from Surface > Primitive to Surface > Util. |
| D8-GH-SURFACE-0057 | Brep Join | Tab corrected from Surface > Primitive to Surface > Util. |
| D8-GH-SURFACE-0066 | Flip Surface | Row name was 'Flip Surface'. |
| D8-GH-SURFACE-0076 | Brep Wireframe | Tab corrected from Surface > Util to Surface > Analysis. |
| D8-GH-VECTOR-0004 | Unit X, Unit Y, Unit Z | Row name was 'Unit X, Unit Y, Unit Z' (combined row split into one row per component). |
| D8-GH-VECTOR-0011 | Vector Addition, Vector Subtraction, Vector Multiplication | Row name was 'Vector Addition, Vector Subtraction, Vector Multiplication' (combined row split into one row per component). |
| D8-GH-VECTOR-0013 | Vector Reverse | Row name was 'Vector Reverse'. |
| D8-GH-VECTOR-0014 | Vector Rotate | Row name was 'Vector Rotate'. |
| D8-GH-VECTOR-0033 | Point In Curve | Tab corrected from Vector > Point to Curve > Analysis. |
| D8-GH-VECTOR-0034 | Point In Curves | Tab corrected from Vector > Point to Curve > Analysis. |
| D8-GH-VECTOR-0035 | Point In Brep | Tab corrected from Vector > Point to Surface > Analysis. |
| D8-GH-VECTOR-0036 | Point In Trim | Tab corrected from Vector > Point to Surface > Analysis. |
| D8-GH-VECTOR-0041 | Point List | Tab corrected from Vector > Point to Display > Vector. |
| D8-GH-XFORM-0001 | Transform | Tab corrected from Transform > Affine to Transform > Util. |
| D8-GH-XFORM-0005 | Mirror | Tab corrected from Transform > Affine to Transform > Euclidean. |
| D8-GH-XFORM-0008 | Rotate | Tab corrected from Transform > Affine to Transform > Euclidean. |
| D8-GH-XFORM-0009 | Rotate Axis | Tab corrected from Transform > Affine to Transform > Euclidean. |
| D8-GH-XFORM-0010 | Move | Tab corrected from Transform > Affine to Transform > Euclidean. |
| D8-GH-XFORM-0011 | Move Away From | Tab corrected from Transform > Affine to Transform > Euclidean. |
| D8-GH-XFORM-0012 | Orient | Tab corrected from Transform > Affine to Transform > Euclidean. |
| D8-GH-XFORM-0014 | Inverse Transform | Tab corrected from Transform > Affine to Transform > Util. |
| D8-GH-XSECT-0001 | Curve x Curve | Row name was 'Curve x Curve'. Tab corrected from Intersect > Mathematical to Intersect > Physical. |
| D8-GH-XSECT-0002 | Curve x Line | Row name was 'Curve x Line'. |
| D8-GH-XSECT-0003 | Curve x Plane | Row name was 'Curve x Plane'. |
| D8-GH-XSECT-0004 | Line x Line | Row name was 'Line x Line'. |
| D8-GH-XSECT-0005 | Plane x Plane | Row name was 'Plane x Plane'. |
| D8-GH-XSECT-0006 | Plane x Plane x Plane | Row name was 'Plane x Plane x Plane'. |
| D8-GH-XSECT-0007 | Brep x Brep | Row name was 'Brep x Brep'. Tab corrected from Intersect > Mathematical to Intersect > Physical. |
| D8-GH-XSECT-0008 | Brep x Curve | Row name was 'Brep x Curve'. Tab corrected from Intersect > Mathematical to Intersect > Physical. |
| D8-GH-XSECT-0009 | Brep x Plane | Row name was 'Brep x Plane'. |
| D8-GH-XSECT-0010 | Surface Split | Tab corrected from Intersect > Mathematical to Intersect > Physical. |
| D8-GH-XSECT-0011 | Collision | Row name was 'Collision'. Tab corrected from Intersect > Mathematical to Intersect > Physical. |
| D8-GH-XSECT-0012 | Curve Self Intersection | Row name was 'Curve Self Intersection'. Tab corrected from Intersect > Mathematical to Intersect > Physical. |
| D8-GH-XSECT-0013 | Mesh x Plane | Row name was 'Mesh x Plane'. |
| D8-GH-XSECT-0014 | Mesh x Ray | Row name was 'Mesh x Ray'. |
| D8-GH-XSECT-0015 | Mesh x Mesh | Row name was 'Mesh x Mesh'. Tab corrected from Intersect > Mathematical to Intersect > Physical. |
| D8-GH-XSECT-0020 | Isovist | Tab corrected from Intersect > Physical to Intersect > Mathematical. |
| D8-GH-XSECT-0021 | Region Union | Tab corrected from Intersect > Region to Intersect > Shape. |
| D8-GH-XSECT-0022 | Region Intersection | Tab corrected from Intersect > Region to Intersect > Shape. |
| D8-GH-XSECT-0023 | Region Difference | Tab corrected from Intersect > Region to Intersect > Shape. |

## Rows added by splitting combined rows

| New id | Component | Split from |
|---|---|---|
| D8-GH-MATHS-0110 | Subtraction | D8-GH-MATHS-0013 |
| D8-GH-MATHS-0111 | Multiplication | D8-GH-MATHS-0013 |
| D8-GH-MATHS-0112 | Division | D8-GH-MATHS-0013 |
| D8-GH-MATHS-0113 | Negative | D8-GH-MATHS-0013 |
| D8-GH-MATHS-0114 | Power | D8-GH-MATHS-0013 |
| D8-GH-MATHS-0115 | Modulus | D8-GH-MATHS-0015 |
| D8-GH-MATHS-0116 | Cube Root | D8-GH-MATHS-0019 |
| D8-GH-MATHS-0117 | Truncate | D8-GH-MATHS-0021 |
| D8-GH-MATHS-0118 | Natural logarithm | D8-GH-MATHS-0022 |
| D8-GH-MATHS-0119 | Power of E | D8-GH-MATHS-0022 |
| D8-GH-MATHS-0120 | Similarity | D8-GH-MATHS-0026 |
| D8-GH-MATHS-0121 | Smaller Than | D8-GH-MATHS-0026 |
| D8-GH-MATHS-0122 | Larger Than | D8-GH-MATHS-0026 |
| D8-GH-MATHS-0123 | Gate Or | D8-GH-MATHS-0028 |
| D8-GH-MATHS-0124 | Gate Not | D8-GH-MATHS-0028 |
| D8-GH-MATHS-0125 | Gate Xor | D8-GH-MATHS-0028 |
| D8-GH-MATHS-0126 | Gate Nand | D8-GH-MATHS-0028 |
| D8-GH-MATHS-0127 | Gate Nor | D8-GH-MATHS-0028 |
| D8-GH-MATHS-0128 | Gate Xnor | D8-GH-MATHS-0028 |
| D8-GH-MATHS-0129 | Gate Majority | D8-GH-MATHS-0028 |
| D8-GH-MATHS-0130 | Cosine | D8-GH-MATHS-0030 |
| D8-GH-MATHS-0131 | Tangent | D8-GH-MATHS-0030 |
| D8-GH-MATHS-0132 | Sinc | D8-GH-MATHS-0030 |
| D8-GH-MATHS-0133 | ArcCosine | D8-GH-MATHS-0031 |
| D8-GH-MATHS-0134 | ArcTangent | D8-GH-MATHS-0031 |
| D8-GH-MATHS-0135 | Secant | D8-GH-MATHS-0033 |
| D8-GH-MATHS-0136 | CoTangent | D8-GH-MATHS-0033 |
| D8-GH-MATHS-0137 | Radians | D8-GH-MATHS-0035 |
| D8-GH-VECTOR-0083 | Unit Y | D8-GH-VECTOR-0004 |
| D8-GH-VECTOR-0084 | Unit Z | D8-GH-VECTOR-0004 |
| D8-GH-VECTOR-0085 | Multiply | D8-GH-VECTOR-0011 |

## Rows added from the component index

- **Curve > Analysis** (10): Length Parameter (CURVE-0098); Segment Lengths (CURVE-0099); Polygon Center (CURVE-0100); Control Polygon (CURVE-0101); Torsion (CURVE-0102); Derivatives (CURVE-0103); Curve Nearest Object (CURVE-0104); Curve Middle (CURVE-0105); Curve Frame (CURVE-0106); Horizontal Frame (CURVE-0107)
- **Curve > Division** (1): Curve Frames (CURVE-0108)
- **Curve > Primitive** (14): InCircle (CURVE-0109); Circle TanTan (CURVE-0110); Circle TanTanTan (CURVE-0111); InEllipse (CURVE-0112); Modified Arc (CURVE-0113); BiArc (CURVE-0114); Tangent Arcs (CURVE-0115); Tangent Lines (CURVE-0116); Tangent Lines (Ex) (CURVE-0117); Tangent Lines (In) (CURVE-0118); Line 2Plane (CURVE-0119); Fit Line (CURVE-0120); TwoByFourJam (CURVE-0121); Polygon Edge (CURVE-0122)
- **Curve > Spline** (7): Interpolate (t) (CURVE-0123); Tangent Curve (CURVE-0124); Knot Vector (CURVE-0125); Nurbs Curve PWK (CURVE-0126); Catenary Ex (CURVE-0127); Blend Curve Pt (CURVE-0128); PolyArc (CURVE-0129)
- **Curve > Util** (3): Offset Loose 3D (CURVE-0130); Reduce (CURVE-0131); Fillet Distance (CURVE-0132)
- **Display > Colour** (4): Colour RGB (f) (DISPLAY-0026); Colour HSV (DISPLAY-0027); Colour LCH (DISPLAY-0028); Split AHSV (DISPLAY-0029)
- **Display > Dimensions** (13): Pattern Hatch (DISPLAY-0030); Gradient Hatch (DISPLAY-0031); Marker Dimension (DISPLAY-0032); Line Dimension (DISPLAY-0033); Aligned Dimension (DISPLAY-0034); Serial Dimension (DISPLAY-0035); Circular Dimension (DISPLAY-0036); Arc Dimension (DISPLAY-0037); Angular Dimensions (Mesh) (DISPLAY-0038); Make2D Parallel View (DISPLAY-0039); Make2D Perspective View (DISPLAY-0040); Make2D Rhino View (DISPLAY-0041); Make2D (DISPLAY-0042)
- **Display > Graphs** (2): Legend (DISPLAY-0043); Value Tracker (DISPLAY-0044)
- **Display > Preview** (5): Symbol (Simple) (DISPLAY-0045); Symbol (Advanced) (DISPLAY-0046); Custom Curve Preview (DISPLAY-0047); Deconstruct Material (DISPLAY-0048); Cloud Display (DISPLAY-0049)
- **Display > Vector** (2): Point Order (DISPLAY-0050); Vector Display Ex (DISPLAY-0051)
- **Intersect > Mathematical** (9): Line | Plane (XSECT-0030); Point Cloud Section (XSECT-0031); Point Cloud Contour (XSECT-0032); Brep | Line (XSECT-0033); Contour (XSECT-0034); Contour (ex) (XSECT-0035); Surface | Line (XSECT-0036); IsoVist Ray (XSECT-0037); Plane Region (XSECT-0038)
- **Intersect > Physical** (5): Multiple Curves (XSECT-0039); Surface | Curve (XSECT-0040); Collision Many|Many (XSECT-0041); Mesh | Curve (XSECT-0042); Clash (XSECT-0043)
- **Intersect > Region** (6): Split with Brep (XSECT-0044); Split with Breps (XSECT-0045); Trim with Brep (XSECT-0046); Trim with Breps (XSECT-0047); Trim with Region (XSECT-0048); Trim with Regions (XSECT-0049)
- **Intersect > Shape** (4): Split Brep Multiple (XSECT-0050); Boundary Volume (XSECT-0051); Box Slits (XSECT-0052); Region Slits (XSECT-0053)
- **Maths > Domain** (4): Construct Domain² (MATHS-0138); Deconstruct Domain² (MATHS-0139); Divide Domain² (MATHS-0140); Find Domain (MATHS-0141)
- **Maths > Matrix** (2): Swap Rows (MATHS-0142); Display Matrix (MATHS-0143)
- **Maths > Polynomials** (3): Cube (MATHS-0144); Power of 10 (MATHS-0145); One Over X (MATHS-0146)
- **Maths > Time** (3): Construct Exotic Date (MATHS-0147); Construct Smooth Time (MATHS-0148); Combine Date & Time (MATHS-0149)
- **Maths > Trig** (5): Triangle Trigonometry (MATHS-0150); Circumcentre (MATHS-0151); Incentre (MATHS-0152); Orthocentre (MATHS-0153); Centroid (MATHS-0154)
- **Maths > Util** (7): Smooth Numbers (MATHS-0155); Clamp (MATHS-0156); Extremes (MATHS-0157); Blur Numbers (MATHS-0158); Weighted Average (MATHS-0159); Create Complex (MATHS-0160); Complex Argument (MATHS-0161)
- **Mesh > Analysis** (2): Deconstruct Face (MESH-0061); Face Circles (MESH-0062)
- **Mesh > Primitive** (1): Mesh Spray (MESH-0063)
- **Mesh > Triangulation** (12): MetaBall (MESH-0064); MetaBall(t) (MESH-0065); MetaBall(t) Custom (MESH-0066); Quad Remesh Settings (MESH-0067); QuadTree (MESH-0068); OcTree (MESH-0069); Proximity 2D (MESH-0070); Proximity 3D (MESH-0071); Substrate (MESH-0072); Voronoi Groups (MESH-0073); Facet Dome (MESH-0074); Voronoi Cell (MESH-0075)
- **Mesh > Util** (11): Occlusion (MESH-0076); Exposure (MESH-0077); Mesh Shadow (MESH-0078); Mesh Split Plane (MESH-0079); Align Vertices (MESH-0080); Blur Mesh (MESH-0081); Simple Mesh (MESH-0082); Delete Faces (MESH-0083); Cull Faces (MESH-0084); Delete Vertices (MESH-0085); Cull Vertices (MESH-0086)
- **Params > Geometry** (1): Mesh Point (PARAMS-0071)
- **Params > Input** (9): Read File (PARAMS-0072); Import Coordinates (PARAMS-0073); Import SHP (PARAMS-0074); Import PDB (PARAMS-0075); Atom Data (PARAMS-0076); Object Details (PARAMS-0077); Import 3DM (PARAMS-0078); Import Image (PARAMS-0079); Clock (PARAMS-0080)
- **Params > Primitive** (3): Predicate (PARAMS-0081); Receiver (PARAMS-0082); Constant (PARAMS-0083)
- **Params > Util** (9): Cluster (PARAMS-0084); Cherry Picker (PARAMS-0085); Suirify (PARAMS-0086); Context Bake (PARAMS-0087); Context Print (PARAMS-0088); Fitness Landscape (PARAMS-0089); Gene Pool (PARAMS-0090); Variant (PARAMS-0091); Expression (PARAMS-0092)
- **Rhino > Annotations** (21): Query Annotation Styles (CORER8-0010); Query Installed Fonts (CORER8-0011); Angle Dimension (Lines) (CORER8-0012); Angle Dimension (Points) (CORER8-0013); Angle Dimension (Arc) (CORER8-0014); Annotation Style Overrides (CORER8-0015); Annotation Text Overrides (CORER8-0016); Annotation Arrow Settings (CORER8-0017); Annotation Dimension Settings (CORER8-0018); Annotation Leader Settings (CORER8-0019); Annotation Text Settings (CORER8-0020); Annotation Tolerance Settings (CORER8-0021); Annotation Units Settings (CORER8-0022); Centermark (CORER8-0023); Linear Dimension (CORER8-0024); Aligned Dimension (CORER8-0025); Annotation Style (CORER8-0026); Model Font (CORER8-0027); Ordinate Dimension (CORER8-0028); Text Dot (CORER8-0029); Text Entity (CORER8-0030)
- **Rhino > Content** (23): Query Directory (CORER8-0031); Filter Content (CORER8-0032); Logical And Filter (CORER8-0033); Contains Text Filter (CORER8-0034); Equality Filter (CORER8-0035); Intersection Filter (CORER8-0036); Greater Than Filter (CORER8-0037); Logical Not Filter (CORER8-0038); Logical Or Filter (CORER8-0039); Less Than Filter (CORER8-0040); Match Text Filter (CORER8-0041); Union Filter (CORER8-0042); Group Content (CORER8-0043); Order Content (CORER8-0044); Content Cache (CORER8-0045); Text Field Expression (CORER8-0046); Evaluate Text Fields (CORER8-0047); User Text (CORER8-0048); Import Content (CORER8-0049); Content Details (CORER8-0050); Content Information (CORER8-0051); Unit System (CORER8-0052); Convert Units (CORER8-0053)
- **Rhino > Drafting** (10): Query Model Linetypes (CORER8-0054); Query Model Hatch Patterns (CORER8-0055); Model Space Scale (CORER8-0056); Model Hatch (CORER8-0057); Import Hatch Pattern (CORER8-0058); Hatch Line (CORER8-0059); Model Hatch Pattern (CORER8-0060); Model Linetype (CORER8-0061); Colour Gradient (CORER8-0062); Gradient Colour Stop (CORER8-0063)
- **Rhino > Model** (8): Query Model Block Definitions (CORER8-0064); Query Model Layers (CORER8-0065); Model Block Instance (CORER8-0066); Model Layer (CORER8-0067); Hide Model Layer (CORER8-0068); Model Block Definition (CORER8-0069); Import Model Block Definition (CORER8-0070); Export Model Block Definition (CORER8-0071)
- **Rhino > Objects** (12): Query Model Objects (CORER8-0072); Display Attributes (CORER8-0073); Display Colour (CORER8-0074); Drafting Attributes (CORER8-0075); Print Colour (CORER8-0076); Print Width (CORER8-0077); Object Linetype (CORER8-0078); Render Attributes (CORER8-0079); Render Material (CORER8-0080); Visibility Attributes (CORER8-0081); Explode Object (CORER8-0082); Model Object (CORER8-0083)
- **Rhino > Render** (2): Query Model Materials (CORER8-0084); Model Material (CORER8-0085)
- **Rhino > Viewports** (5): Model Viewport (CORER8-0086); Model View (CORER8-0087); Zoom Extents (CORER8-0088); Query Viewports (CORER8-0089); Query Pages (CORER8-0090)
- **Sets > List** (2): Cross Reference (SETS-0094); Combine Data (SETS-0095)
- **Sets > Sequence** (2): Sequence (SETS-0096); Char Sequence (SETS-0097)
- **Sets > Sets** (8): Set Difference (S) (SETS-0098); SubSet (SETS-0099); Disjoint (SETS-0100); Set Majority (SETS-0101); Replace Members (SETS-0102); Delete Consecutive (SETS-0103); Find similar member (SETS-0104); Key/Value Search (SETS-0105)
- **Sets > Text** (3): Text On Surface (SETS-0106); Text Trim (SETS-0107); Sort Text (SETS-0108)
- **Sets > Tree** (6): Split Tree (SETS-0109); Stream Filter (SETS-0110); Stream Gate (SETS-0111); Clean Tree (SETS-0112); Match Tree (SETS-0113); Relative Items (SETS-0114)
- **Surface > Analysis** (7): Box Corners (SURFACE-0078); Evaluate Box (SURFACE-0079); Box Properties (SURFACE-0080); Dimensions (SURFACE-0081); Point In Breps (SURFACE-0082); Shape In Brep (SURFACE-0083); Osculating Circles (SURFACE-0084)
- **Surface > Freeform** (6): Control Point Loft (SURFACE-0085); Fit Loft (SURFACE-0086); Loft Options (SURFACE-0087); Extrude Linear (SURFACE-0088); Fragment Patch (SURFACE-0089); Rail Revolution (SURFACE-0090)
- **Surface > Primitive** (2): Plane Through Shape (SURFACE-0091); Quad Sphere (SURFACE-0092)
- **Surface > SubD** (4): SubD Control Polygon (SURFACE-0093); SubD Edges (SURFACE-0094); SubD Vertices (SURFACE-0095); SubD Vertex Tags (SURFACE-0096)
- **Surface > Util** (13): Fillet Edge (SURFACE-0097); Edges from Points (SURFACE-0098); Edges from Faces (SURFACE-0099); Edges from Directions (SURFACE-0100); Edges from Length (SURFACE-0101); Edges from Linearity (SURFACE-0102); Convex Edges (SURFACE-0103); Closed Edges (SURFACE-0104); Copy Trim (SURFACE-0105); Cap Holes Ex (SURFACE-0106); Offset Surface Loose (SURFACE-0107); Transpose Surface (SURFACE-0108); Surface Frames (SURFACE-0109)
- **Transform > Affine** (6): Camera Obscura (XFORM-0024); Project Along (XFORM-0025); Triangle Mapping (XFORM-0026); Rectangle Mapping (XFORM-0027); Box Mapping (XFORM-0028); Orient Direction (XFORM-0029)
- **Transform > Array** (2): Kaleidoscope (XFORM-0030); Box Array (XFORM-0031)
- **Transform > Euclidean** (3): Move To Plane (XFORM-0032); Rotate Direction (XFORM-0033); Rotate 3D (XFORM-0034)
- **Transform > Morph** (14): Splop (XFORM-0035); Sporph (XFORM-0036); Stretch (XFORM-0037); Taper (XFORM-0038); Twist (XFORM-0039); Maelstrom (XFORM-0040); Surface Box (XFORM-0041); Blend Box (XFORM-0042); Mirror Surface (XFORM-0043); Mirror Curve (XFORM-0044); Spatial Deform (XFORM-0045); Spatial Deform (custom) (XFORM-0046); Point Deform (XFORM-0047); Bend Deform (XFORM-0048)
- **Transform > Util** (8): Named Group (XFORM-0049); Group (XFORM-0050); Ungroup (XFORM-0051); Merge Group (XFORM-0052); Split Group (XFORM-0053); Compound (XFORM-0054); Split (XFORM-0055); Transform Matrix (XFORM-0056)
- **Vector > Colour** (1): Blend Colours (VECTOR-0086)
- **Vector > Field** (2): Break Field (VECTOR-0087); Perpendicular Display (VECTOR-0088)
- **Vector > Plane** (3): Line + Pt (VECTOR-0089); Line + Line (VECTOR-0090); Align Planes (VECTOR-0091)
- **Vector > Point** (6): Point Cloud Attributes (VECTOR-0092); Point Cloud Closest Point (VECTOR-0093); Reduce Point Cloud (VECTOR-0094); To Polar (VECTOR-0095); Points to Numbers (VECTOR-0096); Numbers to Points (VECTOR-0097)
- **Vector > Vector** (2): Solar Incidence (VECTOR-0098); Divide (VECTOR-0099)
