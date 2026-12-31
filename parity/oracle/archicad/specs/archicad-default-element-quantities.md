# Archicad 29 default element quantities seen by the toolbox sweep (own words; written 2026-12-30)

Each toolbox tool was selected and used with plain clicks in an empty area. The table lists what each created and how many numeric built-in quantities Archicad reported for the first new element of each type. The full numbers are in `golden/archicad-29.3000.INT-2026-12-30-tools.jsonl`.

| tool cell | created | numeric quantities per element type |
|---|---|---|
| esign-01-1 | 3 Wall | {'Wall': 99} |
| esign-01-2 | 0 - | - |
| esign-02-1 | 5 Column | {'Column': 102} |
| esign-02-2 | 2 Beam | {'Beam': 85} |
| esign-03-1 | 0 - | - |
| esign-03-2 | 0 - | - |
| esign-04-1 | 5 Object | {'Object': 50} |
| esign-04-2 | 5 Lamp | {'Lamp': 51} |
| esign-05-1 | 0 - | - |
| esign-05-2 | 1 Shell | {'Shell': 84} |
| esign-06-1 | 2 Stair | {'Stair': 61} |
| esign-06-2 | 1 Railing | {'Railing': 42} |
| esign-07-1 | 2 CurtainWall | {'CurtainWall': 61} |
| esign-07-2 | 0 - | - |
| esign-08-1 | 0 - | - |
| esign-08-2 | 0 - | - |
| esign-09-1 | 0 - | - |
| esign-09-2 | 0 - | - |
| esign-10-1 | 1 Morph | {'Morph': 41} |
| esign-10-2 | 0 - | - |
| iewpoint-01-1 | 0 - | - |
| iewpoint-01-2 | 0 - | - |
| iewpoint-02-1 | 0 - | - |
| iewpoint-02-2 | 0 - | - |
| iewpoint-03-1 | 0 - | - |
| iewpoint-03-2 | 0 - | - |
| ocument-01-1 | 0 - | - |
| ocument-01-2 | 0 - | - |
| ocument-02-1 | 0 - | - |
| ocument-02-2 | 0 - | - |
| ocument-03-1 | 0 - | - |
| ocument-03-2 | 0 - | - |
| ocument-04-1 | 0 - | - |
| ocument-04-2 | 0 - | - |
| ocument-05-1 | 0 - | - |
| ocument-05-2 | 0 - | - |
| ocument-06-1 | 0 - | - |
| ocument-06-2 | 0 - | - |
| ocument-07-1 | 0 - | - |
| ocument-07-2 | 0 - | - |
| ocument-08-1 | 0 - | - |
| ocument-08-2 | 0 - | - |

Tools that created nothing with plain clicks need a host element, more than four clicks, a closed boundary, or a dialog (slab, door, window, roof, zone, most Document tools, the Viewpoint tools). The last Document cell opens a vendor sign-in prompt (BIMcloud) that was cancelled: not observed, credentials are the owner's.
JSON interface: 48 of 73 commands ran; the 25 not run need ids of objects the sweep does not create (attribute folders, layouts, classification items, navigator edits, property writes); they are listed with reasons in `COVERAGE-archicad.md`.
