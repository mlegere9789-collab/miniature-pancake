# Archicad 29 observed behaviour (own words; written 2026-12-30)

Source: the golden file `golden/archicad-29.3000.INT-2026-12-30.jsonl` (25 records, two identical read passes). Nothing here is vendor text. Lengths in
metres. "Default" means the tool defaults of the default template at the time; those defaults are inputs we did not choose, so each rule says what it
was measured under. Case ids refer to `cases.jsonl`. This file states what the numbers show so that an implementer does not have to re-derive it; it is not code.

## How each observed case is built (so Dino 8 can reproduce the input)
| op | Input |
|---|---|
| `wall_default` | One isolated straight wall of the given length, default composite wall, storey height 3.0 m, nothing touching it |
| `wall_height_default` | Same, with the wall height changed to the given value (top of the wall moved relative to its storey) |
| `wall_room_rect` | Four walls made by the rectangular wall method, 5 x 4 m, drawn clockwise from the first corner; wall 1 is the first edge (5 m), then 4, 5, 4 |
| `zone_in_room_rect` | One zone created by clicking inside that closed room |
| `slab_rect_default` | One rectangular slab with default composite slab, drawn by two corners |
| `beam_default` | One straight beam of the given length, default cross-section |
| `column_default` | One column with default size |

## Rules the numbers support
1. **Isolated straight wall.** Every quantity is linear in length at fixed height and thickness (checked over 0.1 to 20 m, nine lengths). Total wall thickness 0.3 m
   is two skins, 0.25 m (the inner, core-side skin) and 0.05 m (the outer skin). Skin volume = length x height x skin thickness; net inside area = length x height.
2. **Wall height.** Volumes and areas scale linearly with height (2.4, 3.0, 5.5 m at 4 m long; 0.1 m at 5 m long all agree with length x height x thickness).
3. **Corner clean-up in a closed rectangle (the useful one).** Effective core lengths from inside-skin volume / (height x 0.25) for walls 1 to 4 (drawn lengths 5, 4, 5, 4):
   5.0, 3.75, 4.75, 3.5. So: wall 1 keeps its full length; walls 2 and 3 each lose 0.25 (one core thickness) at their start corner; wall 4 loses 0.25 at its
   start corner and 0.25 at its end corner (where it meets wall 1). In words: at each corner the wall drawn earlier wins and the later wall is shortened by the core
   thickness. Outer-skin lengths from outside-skin volume / (height x 0.05) are 5.1, 4.05, 5.05, 4.0, so the outer skins extend past the drawn length at some corners
   by amounts that follow the same drawing order; the exact outer-skin rule needs more cases (a single room is not enough to separate priority from geometry).
4. **Zone in that room.** Area 15.75 = (5 - 2 x 0.25) x (4 - 2 x 0.25), i.e. the zone is bounded by the inner faces of the cores; perimeter 16.0 = 2 x (4.5 + 3.5);
   floor thickness 0.1; net volume 42.525 = area x (2.8 - 0.1), so the zone height is 2.8 m under the defaults. Net and calculated area are equal when nothing is
   cut out of the zone.
5. **Rectangular slab.** Thickness 0.3, top at +0.1 and bottom at -0.2 relative to the storey; top area = bottom area = w x h; edge area = perimeter x 0.3; volume = w x h x 0.3.
6. **Beam.** Default section 0.3 wide x 0.4 high: volume = length x 0.12; each side area = length x 0.4; end area 0.24.
7. **Column.** Default 0.3 x 0.3, height 2.8; volume 0.252; side area 3.36 (= 4 x 0.3 x 2.8); top area 0.09; base perimeter 1.2.

## What this does not settle
Priority rules between different wall types, T and cross junctions, wall-to-column and wall-to-slab clean-up, zone behaviour with openings, roofs and everything in
`cases.jsonl` without a golden record. Roofs were tried; their footprints were irregular so nothing was kept.
