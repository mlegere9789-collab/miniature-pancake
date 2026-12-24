# Census wave 1: results and sample verification (4 Dec 2026)

Every program was enumerated from memory by one agent and compared with the Register as it stood (n1 = Register items, n2 = recalled items, m = overlap). The Lincoln-Petersen figure N = n1*n2/m is a LOWER BOUND: the two lists draw on the same public knowledge, so they are positively correlated, and nothing outside public knowledge (hidden commands, undocumented settings) can appear in either. Every census row needs Observer enumeration before it is trusted.

| Program | n1 | n2 | m | gaps (new rows) | N (Lincoln-Petersen) | unseen estimate | unseen range given by the agent |
|---|---|---|---|---|---|---|---|
| grasshopper | 726 | 885 | 630 | 255 | 2550 | 1570 | 54% to 70% of N (central about 62%). The pooled Lincoln-Petersen figure alone is N=1020, unseen=39 (3.8%), but it is not valid: the Register |
| rhino | 1388 | 1224 | 634 | 586 | 2680 | 702 | 10-45% of N (point estimate 26%) |
| blender | 2981 | 4976 | 2401 | 2570 | 6178 | 622 | 10% (pooled Lincoln-Petersen point estimate) to about 40% of N, once the classes the Register has no rows for are allowed for |
| sketchup | 1112 | 1180 | 500 | 659 | 2624 | 832 | 25-50% of N (point estimate 32%; unseen range 650-1700 items) |
| archicad | 773 | 1265 | 528 | 709 | 1852 | 342 | 18% to 45% of N (point estimate 18.5%) |
| revit | 892 | 3069 | 353 | 2468 | 7755 | 4147 | 38-64% of N (point estimate 53.5%); N range 5553 to 10082, unseen range about 2085 to 6474 |
| autodesk | 416 | 405 | 347 | 54 | 486 | 12 | 3 to 50 percent of N. The plain Lincoln-Petersen figure is 2.4 percent (12 items) and is a lower bound. The strict name-only bound is 50.4 p |
| enscape | 401 | 237 | 220 | 17 | 432 | 14 | 3-6% by the naive Lincoln-Petersen calculation (14 to 25 items); probably 10-35% in reality, because the two lists are strongly dependent an |
| autocad | 4240 | 3704 | 2271 | 1433 | 6915 | 1242 | 15% to 28% of N (point estimate 18%) |

## Sample verification

A stratified sample of 498 of the 8,751 census rows was checked by a second agent from memory (a skeptic told to refute, and a separate duplicate check against the existing Register). Verdicts per row are in census/verify_sample_verdicts.json and appended to each sampled row notes.

- Name check: real_exact 379, real_renamed 49, unsure 70, not_real 0 (of 498). Unsure rates: forma and archicad highest.
- Existing coverage: already_covered 127, partly_covered 277, not_covered 94. Roughly a quarter of census rows duplicate an outcome a coarse existing row already names; a scripted text match could not find them reliably (precision 46 percent, recall 17 percent), so no row was aliased automatically.

## Rule for squads

Before implementing a CENSUS row, search the same program non-census rows. If an existing row statement explicitly names the item, set alias_of on the census row to it (validate_register checks it) and make sure the covering row test covers the item; do not build it twice. If the name is wrong (real_renamed), fix the statement and ref first.

