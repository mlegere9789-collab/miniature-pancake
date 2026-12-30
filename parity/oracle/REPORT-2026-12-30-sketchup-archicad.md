# Observer report 2026-12-30: SketchUp and Archicad

Observer machine, owner-authorised. Numbers, counts and flags only; no vendor material in the repository.

## Summary

| Program | Build | Cases generated | Golden records | Status |
|---|---|---|---|---|
| Archicad | 29.3000 INT (installed 29.0.0.3000) | 482 | **21** (9 wall lengths, 2 wall heights, 5 rectangular slabs, 5 beam lengths) | partial: elements drawn in the application window, quantities read over JSON |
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
