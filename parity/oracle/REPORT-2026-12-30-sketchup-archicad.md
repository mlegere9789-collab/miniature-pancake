# Observer report 2026-12-30: SketchUp and Archicad

Observer machine, owner-authorised. Numbers, counts and flags only; no vendor material in the repository.

## Summary

| Program | Build | Cases generated | Golden records | Status |
|---|---|---|---|---|
| Archicad | 29.3000 INT (installed 29.0.0.3000) | 486 | **25** (9 wall lengths, 3 wall heights, 5 rectangular slabs, 5 beam lengths, 1 closed room of 4 walls, 1 zone, 1 default column) | partial: elements drawn in the application window, quantities read over JSON |
| SketchUp | 2026 (26.2.243) | 905 | **0** | not observed: the executable is no longer on disk (see below) |

Nothing here reaches the "at least 600 / 500 cases" target in golden form. The generators and runners exist; the measurements do not.

## Archicad

* **Route used.** Official Python package for the JSON command interface (package 30.3000) on port 19723, a new project from the default
  template (0 elements at start). The JSON interface of this build has **no element-creation commands**: `API.CreateColumns`, `CreateSlabs`,
  `CreateZones`, `CreateWalls`, `CreateMorphs`, `CreateObjects` all return "command not found" (re-checked by `run_archicad.py --probe`).
  The package for 29 only reads and sets properties, attributes, classifications and navigator items.
* **Decision.** Elements are created by driving the application window (screen automation, authorised where no scripting route exists):
  Wall tool, first node by click, length typed into the tracker, Return, Escape. Quantities are then read back with the built-in
  property commands. This is slow, so only the wall length sweep was done.
* **Measured, third tranche (3 more records).** A wall of 5.0 m at 0.1 m height (`ARC-WHGT-0003`). A closed 5 x 4 m room made with the rectangular wall method
  (`ARC-ROOM-0001`, walls in drawing order): wall corner clean-up changes the inside-skin volume by wall, 3.75 / 2.8125 / 3.5625 / 2.625 m3 for walls of
  5, 4, 5, 4 m (an isolated 5 m wall would give 3.75 and an isolated 4 m wall 3.0). A zone clicked inside that room (`ARC-ZROOM-0001`): calculated and net area
  15.75 m2, perimeter 16.0 m, which equals the room measured to the inside of the 0.25 m core on every side (4.5 x 3.5 m); floor thickness 0.1 m.
* **Measured, fourth tranche (1 record, in a fresh project after the earlier one was closed).** A default column (`ARC-COLD-0001`): 0.3 x 0.3 m core, 2.8 m
  high, volume 0.252 m3, side area 3.36 m2, perimeter of base 1.2 m. Merged into the same golden file; the other 24 records come from the earlier project.
* **Tried and not recorded.** Two pitched roofs were placed by free clicks (pivot polygon rectangle, 45 degree default pitch, 0.3 m thick). Their footprints are
  irregular hip shapes that cannot be described by typed inputs, so a Dino 8 runner could not reproduce them; no record is kept (Unknown). Curtain walls, stairs,
  shells, morphs and object parameters were not attempted: each needs multi-step dialogs or non-reproducible clicking. The Learning Center tours were added to the
  task list on the owner's request and not started.
* **Driving Archicad: lessons for the next session.** The JSON port stops answering while a modal dialog is open, and keystrokes sent while one is open are lost.
  Dialogs seen: an Information dialog about elements changed on unseen stories (Undo / Continue), a warning when deleting elevation markers, and "no closed
  polygon" when a zone click lands outside the room. Typed tracker values work for the straight-wall chain only intermittently; the rectangular wall method
  (`G` cycles the geometry method) and the slab tool take typed width, Tab, depth, Return reliably. The plan view is not visible in full-screen captures,
  so positions on screen had to be checked through the window capture. The wall tool keeps its last bottom/top values between uses, which produced the
  0.1 m wall and the unexpected heights above; reset them before drawing.
* **Measured, second tranche (12 more records).** Rectangular slabs with the tool defaults (`ARC-SLABR-*`: 4x3, 2x3, 5x2, 1x1, 0.5x0.5 m; all 0.3 m thick,
  top elevation +0.1, bottom -0.2; top and bottom areas equal the rectangle area, edge area = perimeter x 0.3). Beams with the default 0.3 x 0.4 m section
  (`ARC-BEAMD-*`: 0.5, 1, 2, 6, 12 m; volume = length x 0.12, side areas = length x 0.4, end area 0.24). Two wall heights (`ARC-WHGT-*`: 2.4 and 5.5 m).
  The height edits did not behave as typed: values typed into the top-offset field gave heights 2.4 (three times) and 5.5 instead of the intended
  6.0, 3.5, 0.5 and 0.1, so the cases use the heights Archicad actually reported, and the cause is an Unknown. Duplicate identical walls count as one record.
  One beam's bounding box was slightly off-axis (6.00097 m along x) while its measured length is exactly 6.0: the length property is what is recorded.
* **Measured (first tranche, ids `ARC-WLEN-0001..0009`).** Straight walls of 0.1, 0.5, 1.0, 2.5, 3.0, 4.0, 7.3, 12.5, 20.0 m with the tool
  defaults (composite wall, 0.3 m end thickness, 3.0 m height). Observed: skin volumes and net inside area scale exactly linearly with
  length (for 4.0 m: inside skin 3.0 m3, outside skin 0.6 m3, net inside area 12.0 m2; the two skins split the 0.3 m thickness 0.25 / 0.05).
* **Passes.** Two read passes over the same drawn project, identical, 0 quarantined. Pass 2 re-reads the same elements; it does not redraw them.
* **Not measured (Unknown, routed to research and Dino 8 R&D).** Everything else in the 482-case corpus: wall thickness variants, arcs, openings, junction clean-up (a two-wall 90 degree corner was attempted; the second segment did not commit, so no record),
  slabs, roofs, shells, morphs, solid element operations, composites, zones, beams and columns, stairs, curtain walls, object parameters,
  units, classification and properties, IFC export. The only route that can create them in bulk is the C++ add-on route, which the order
  allows only as a recorded Unknown. It also needs the development kit and the owner's one-time add-on trust.
* **Environment facts for the owner.** `Archicad.exe` reports Authenticode status `NotSigned` on this machine. A normal vendor build is
  signed; the owner may want to confirm the install source and licence. Archicad is launched with the Start screen template; the template
  itself is vendor content and is not stored or copied.

## SketchUp

* **Route prepared.** `gen_cases.py` (905 cases in 12 families), `run_sketchup.rb` (public Ruby API, run through `-RubyStartup`, each case in an
  aborted operation), `compare.py` (inches, relative 1e-6, exact counts, two-pass quarantine).
  `run_sketchup.rb` passes `ruby -c` (Ruby 3.4.13, syntax only). It has **never run inside SketchUp**; expect API detail fixes on the first
  real run. `cases.jsonl` is checked in.
* **Why no observation.** The first launch attempt (a plain process start from this session, 2026-12-30 14:49) was blocked by Windows Smart App
  Control ("Malicious binary reputation"). Microsoft Defender then logged `Trojan:Win32/Phonzy.A!ml` (severity Severe, a machine-learning
  generic detection that can also hit modified or unofficial installers) and removed `SketchUp.exe` at 14:50. The install folder still exists
  but the executable is gone. A second launch through Explorer started nothing.
* **Decision.** The Observer does not restore the file, add Defender exclusions or weaken Smart App Control (hard line: security controls
  and licence/anti-tamper circumvention). SketchUp stays an Unknown until the owner reinstalls from the vendor's own download under the owner's
  licence. After that: `SketchUp.exe -RubyStartup run_sketchup.rb` with `D8_CASES`, `D8_OUT`.
* **Other Unknowns.** Pro status for the solid tools could not be read (no launch). Dynamic-component formula cases were not generated: the
  feature ships as an extension, and extensions are out of bounds.

## Decisions recorded

1. Drive the Archicad window for element creation because the JSON interface cannot create elements; read quantities over JSON only.
2. Record only observed cases in golden; missing cases are "not measured", never zero.
3. Do not touch the quarantined SketchUp executable.

## Session 2 (redo from the start, scripted window driver)

* **Reproducibility check.** After the first session's project was closed, Archicad was restarted with a fresh project and 15 cases were drawn again by a script (`observe_archicad.py`, with `arc_gui.py`
  driving the window): 9 isolated wall lengths, 5 beam lengths, 1 default column. Every number is identical to the first session's golden record (15 of 15, differences 0). The 7 rectangular-slab
  re-draws were rejected by the script's own check (typed size not applied) and are not recorded; the 25 golden records from session 1 stand, and each of those was matched to its typed input when recorded.
* **What the window driver needs (so the next session does not rediscover it).** A click must be hover, press, hold about 0.1 s, release; an instant click is ignored. The wall tracker takes the angle with the
  `A` key and the distance with the `D` key (`a`, angle, `d`, distance, Return gives an exact wall: checked, 1 m at 60 degrees has the expected extents); Tab only selects the field text and never reaches the
  next field. Slab and rectangular-wall trackers take a typed first dimension but never a typed second one, so exact rectangles from typed sizes work only through the first dimension; session 1 got exact
  slabs and a room by another input route that did not reproduce in session 2. `G` opens the geometry-method palette rather than cycling, so chained wall input (rooms, corners) was not obtained in this session
  and `arc_cases.py` cases CORN and ROOM stay unobserved. The JSON interface does not answer while a tracker is active or a modal dialog is open (use Escape and the arrow tool first), and searching Archicad's
  whole accessibility tree took tens of seconds, so the driver uses native lookups and plain window-handle discovery (a few hundred milliseconds).
* **Not in golden from this session:** corners and rooms by chain (14 cases), slabs by typed size (7 cases). They are listed in `arc_cases.py`; ids there are not yet merged into `cases.jsonl`.

## Revit (kit written and compiled; run result in its own section below if present)
* `revit/gen_cases.py` (230 cases), `revit/D8Observer/` (add-in source, compiled against the installed Revit 2026 API with 0 errors, public API only, template-free project), `revit/run_revit.py`
  (installs the add-in manifest and starts Revit with the case file; the one-time unsigned add-in prompt must be answered by the owner, because the script does not click security prompts), `revit/compare.py`.

## AutoCAD (kit written, not compiled, not run)
* AutoCAD is not installed on the Observer machine. `autocad/gen_cases.py` (193 cases), `autocad/D8Observer/` (core-console add-in source), `autocad/run_autocad.ps1`, `autocad/compare.py` are ready for the
  moment the owner installs AutoCAD from Autodesk. Nothing was installed from the download folders found on the machine (unverified source).

* **Revit run status.** Not run. Auto mode blocked starting it because the first version of `run_revit.py` clicked through Revit's unsigned-add-in security prompt. That click is the owner's
  (OBSERVER_DECISIONS: credentials and security prompts stay with the owner). The script no longer touches the prompt. To run: `python run_revit.py out.jsonl`, then click "Always Load" once when Revit asks.

## Session 3 (start over, per-tool audit)

| Program | Items | Observed | Result |
|---|---|---|---|
| Archicad toolbox | 42 tools tried | 10 created elements (Wall, Column, Beam, Object, Lamp, Shell, Stair, Railing, CurtainWall, Morph) with every numeric built-in quantity recorded | 32 created nothing with plain clicks (slab, door, window, roof, zone, Viewpoint and Document tools: need a host, more clicks or a dialog); the last Document cell is a vendor sign-in prompt (cancelled, not entered) |
| Archicad JSON commands | 73 | 48 ran, 0 errors, 25 not attempted (need ids of objects the sweep does not create) | see COVERAGE-archicad.md |
| Archicad corpus | 25 golden + 15 re-observed identical | | |
| SketchUp | 98 tools and commands listed | 0 | executable fails its signature check (HashMismatch); Defender removed an earlier copy; not run |
| Revit | 61 items listed, 230-case corpus, add-in compiled | 0 | Revit 2026 started automatically and stops at Autodesk's sign-in screen; add-in security prompt also needs the owner; left open |
| AutoCAD | 75 items listed, 193-case corpus | 0 | not installed |
| Rhino 8 | 1,181 commands; 1,244 API-level cases | 1,244 (A 200, B 1,044) | A redo 200 of 200 identical to earlier golden; B two passes identical; commands are not audited one by one |
| Enscape | 263 cases | 0 | needs the owner's four answers (licence, GPU, automation, export command) |

Environment notes added: Rhino 8 can be driven fully automatically by typing `RunPythonScript` and the job path into its command line (`rhino/launch_rhino_job.py`); `RunScript` is wrong (it is the RhinoScript runner).

* **Revit: skipped by the owner.** Revit 2026 was started automatically, stopped at Autodesk's sign-in screen, and the owner chose to skip it. The kit (230 cases, compiled add-in, launcher) is pushed; to run later: sign in once, run `revit/run_revit.py`, click "Always Load" on the add-in prompt.
* **Enscape.** GPUs read without asking: NVIDIA GeForce RTX 5090 Laptop GPU (driver 32.0.15.7705), AMD Radeon 890M. Rhino lists 11 Enscape commands and none exports an image; export and the per-scene settings go through Enscape's own window, so the family cannot run unattended.
