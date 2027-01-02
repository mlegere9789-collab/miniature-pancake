# Grasshopper parity register: coverage checklist

Scope: Grasshopper 1 core components (all tabs), data trees and data matching, solver and canvas, file formats, Galapagos, clusters and scripting, and Grasshopper 2 differences. Plugin rows (ids 5001 and up, files `plugins-*.jsonl`) belong to another worker. Ids in this job stay below 5000.

Method and limits:

- Verified on 2026-12-21 against the public Grasshopper component index (grasshopperdocs.com core addon pages, 817 components), the Grasshopper SDK reference, McNeel developer guides and forum threads. Details, corrections and removals are in `VERIFY.md`.
- `source.doc` is now a live, specific page: the component page for index components, the SDK type page for classic parameters, and a guide or reference page for feature rows. All distinct URLs returned HTTP 200 on the pass date.
- Every row starts at `tier_now` None, status open. Acceptance entries are test outlines, not implemented tests; test ids `gh.<domain>.<nnnn>` are reserved.
- The index lacks some real Grasshopper objects (classic parameters, canvas objects, script components), so the register is below the roughly 1,000 components often quoted. Rows for those rely on SDK or guide evidence and say so in `notes`.

Domain is the id domain. A few rows keep the id of their earlier domain after the index showed they belong to another tab (for example a Curve-domain row now described as Surface > Analysis); the statement always names the verified tab.

## Counts by group

| Domain | Group | Rows | Factory | Target |
|---|---|---:|---|---|
| PARAMS | Display > Graphs | 1 | flow | Best |
| PARAMS | Params > Geometry | 22 | flow | Strong |
| PARAMS | Params > Input | 24 | flow | Best |
| PARAMS | Params > Primitive | 17 | flow | Strong |
| PARAMS | Params > Util | 14 | flow | Strong |
| MATHS | Maths > Domain | 12 | flow | Strong |
| MATHS | Maths > Matrix | 7 | flow | Strong |
| MATHS | Maths > Operators | 25 | flow | Strong |
| MATHS | Maths > Polynomials | 11 | flow | Strong |
| MATHS | Maths > Script | 7 | scripting-api-ai | Best |
| MATHS | Maths > Time | 8 | flow | Strong |
| MATHS | Maths > Trig | 18 | flow | Strong |
| MATHS | Maths > Util | 19 | flow | Strong |
| SETS | Params > Util | 1 | flow | Best |
| SETS | Sets > List | 21 | flow | Best |
| SETS | Sets > Sequence | 14 | flow | Best |
| SETS | Sets > Sets | 14 | flow | Best |
| SETS | Sets > Text | 14 | flow | Strong |
| SETS | Sets > Tree | 26 | flow | Best |
| SETS | Vector > Point | 1 | flow | Best |
| VECTOR | Curve > Analysis | 2 | flow | Strong |
| VECTOR | Display > Vector | 1 | flow | Strong |
| VECTOR | Surface > Analysis | 2 | flow | Strong |
| VECTOR | Vector > Colour | 1 | flow | Strong |
| VECTOR | Vector > Field | 12 | flow | Strong |
| VECTOR | Vector > Grid | 8 | flow | Strong |
| VECTOR | Vector > Plane | 19 | flow | Strong |
| VECTOR | Vector > Point | 20 | flow | Strong |
| VECTOR | Vector > Vector | 18 | flow | Strong |
| CURVE | Curve > Analysis | 30 | flow | Strong |
| CURVE | Curve > Division | 10 | flow | Strong |
| CURVE | Curve > Primitive | 29 | flow | Strong |
| CURVE | Curve > Spline | 20 | flow | Strong |
| CURVE | Curve > Util | 20 | flow | Strong |
| SURFACE | Mesh > Analysis | 1 | flow | Strong |
| SURFACE | Surface > Analysis | 23 | flow | Strong |
| SURFACE | Surface > Freeform | 23 | flow | Strong |
| SURFACE | Surface > Primitive | 13 | flow | Strong |
| SURFACE | Surface > SubD | 6 | flow | Strong |
| SURFACE | Surface > Util | 22 | flow | Strong |
| MESH | Intersect > Shape | 4 | flow | Strong |
| MESH | Mesh > Analysis | 8 | flow | Strong |
| MESH | Mesh > Primitive | 9 | flow | Strong |
| MESH | Mesh > Triangulation | 17 | flow | Strong |
| MESH | Mesh > Util | 25 | flow | Strong |
| XSECT | Intersect > Mathematical | 18 | flow | Strong |
| XSECT | Intersect > Physical | 12 | flow | Strong |
| XSECT | Intersect > Region | 6 | flow | Strong |
| XSECT | Intersect > Shape | 12 | flow | Strong |
| XFORM | Transform > Affine | 11 | flow | Strong |
| XFORM | Transform > Array | 6 | flow | Strong |
| XFORM | Transform > Euclidean | 9 | flow | Strong |
| XFORM | Transform > Morph | 19 | flow | Strong |
| XFORM | Transform > Util | 10 | flow | Strong |
| DISPLAY | Display > Colour | 11 | flow | Strong |
| DISPLAY | Display > Dimensions | 17 | flow | Strong |
| DISPLAY | Display > Graphs | 4 | flow | Strong |
| DISPLAY | Display > Preview | 9 | flow | Strong |
| DISPLAY | Display > Vector | 3 | flow | Strong |
| DISPLAY | Params | 1 | flow | Best |
| DISPLAY | Rhino > Annotations | 2 | flow | Strong |
| TREES | Data trees and data matching | 24 | flow | Best |
| CORE | File formats and persistence | 7 | interop-migration | Best |
| CORE | Galapagos and optimisation | 6 | simulation | Best |
| CORE | Solver and canvas engine | 25 | flow | Best |
| SCRIPT | Clusters, scripting and developer API | 21 | scripting-api-ai | Best |
| GH2 | Grasshopper 2 differences | 15 | flow | Best |
| CORER8 | Mesh > Triangulation | 2 | flow | Strong |
| CORER8 | Rhino 8 Grasshopper additions | 1 | flow | Strong |
| CORER8 | Rhino > Annotations | 21 | flow | Strong |
| CORER8 | Rhino > Content | 23 | flow | Strong |
| CORER8 | Rhino > Drafting | 10 | flow | Strong |
| CORER8 | Rhino > Model | 8 | flow | Strong |
| CORER8 | Rhino > Objects | 12 | flow | Strong |
| CORER8 | Rhino > Render | 2 | flow | Strong |
| CORER8 | Rhino > Viewports | 5 | flow | Strong |
| CORER8 | Surface > SubD | 1 | flow | Strong |

Total rows: 952

## Checklist against the tab structure

- [x] Params: Geometry, Input, Primitive, Util
- [x] Maths: Domain, Matrix, Operators, Polynomials, Script, Time, Trig, Util
- [x] Sets: List, Sequence, Sets, Text, Tree
- [x] Vector: Colour, Field, Grid, Plane, Point, Vector
- [x] Curve: Analysis, Division, Primitive, Spline, Util
- [x] Surface: Analysis, Freeform, Primitive, SubD, Util
- [x] Mesh: Analysis, Primitive, Triangulation, Util
- [x] Intersect: Mathematical, Physical, Region, Shape
- [x] Transform: Affine, Array, Euclidean, Morph, Util
- [x] Display: Colour, Dimensions, Graphs, Preview, Vector
- [x] Rhino: Annotations, Content, Drafting, Model, Objects, Render, Viewports
- [x] Built-ins: solver and canvas, file formats, Galapagos, clusters, scripting, SDK, data trees and matching
- [x] Grasshopper 2 differences; Rhino 8 additions (Rhino tab components and mesh, SubD and scripting additions)

## Known gaps

- Components that exist in Grasshopper but are absent from the public index could not be confirmed and are not in the register. `VERIFY.md` lists every row removed for that reason so a second source can restore them.
- The index appears to follow the core addon assemblies (version 1.0.x). Components added to those tabs after that snapshot may be missing; compare against a Rhino 8 install when one is available.
- Classic parameter rows keep the earlier tab placement, which the index cannot confirm.
- Added rows carry templated behaviour text; refine from Rhino 8 testing before writing acceptance tests.
- Plugins: out of scope (other worker).

## Validation

All rows validate against the register row schema (draft 7, copy from branch `w0-regreview`), ids are unique and below 5000, and no row contains the forbidden word. Acceptance items carry an extra `sketch` field with the test outline, which the schema permits.
