## Validation against a human reading (honest result)

Method: stratified random samples drawn with fixed seed 31 (`--sample N --seed 31`, blind file hides the script lane). I read each
statement, decided its lane **without looking at the script's answer**, then compared. Rows the script puts in L5/HELD are decided
mechanically (credits file / acceptance ids), so they are excluded from the agreement rate. All 4 samples are disjoint.
The per-row labels are in `tools/xo/triage_validation_data.json` (fields `human`, `script_final`).

| sample | judged rows | agree (exact lane) | rate | state of the rules when it was labelled |
|---|---|---|---|---|
| 1 (n=150, 120 judged) | 120 | 93 | 77.5% | first version; blind |
| 1 again, after refinement round 1 and 2 | 120 | 108 | 90.0% | tuned on this sample (in-sample, not evidence of 90%) |
| 2 (n=90, 72 judged) | 72 | 55 | 76.4% | after round 2; blind hold-out |
| 2 again, after round 3 | 72 | 65 | 90.3% | tuned on this sample (in-sample) |
| 3 (n=100, 80 judged) | 80 | 50 | 62.5% | after round 3-part-1; blind hold-out |
| 3 again, after round 3 (final fixes) | 80 | 64 | 80.0% | tuned on this sample (in-sample) |
| **4 (n=100, 80 judged)** | **80** | **56** | **70.0%** | **final rules, never tuned on; the honest out-of-sample rate** |

Re-scoring all four samples with the FINAL rules (the committed script): sample 1 = 101/120 (84.2%), sample 2 = 62/72 (86.1%), sample 3 = 64/80 (80.0%), sample 4 = 56/80 (70.0%). Samples 1-3 were used for tuning, so only sample 4 is unbiased.

**Result: the 90% target was NOT reached out of sample.** The three refinement rounds allowed were used. The rules reach 90% on the
two samples they were tuned on, but a fresh sample gives **70% exact lane agreement (75% if L1 and L2 are counted as one
"claimable" class)**. Treat the lane boundaries as roughly +/- 30% fuzzy; do not treat any single row's lane as authoritative.

Where the script is reliable and where it is not (final rules, fresh sample 4, n=20 per script lane):

| script lane | human says claimable (L1+L2) | exact agreement | reading |
|---|---|---|---|
| L1 | 95% | 95% | trustworthy: batch these first |
| L2 | 60% | 40% | weak: half of these are really L3 (UI/residual clauses) or L4; check each row before spending effort |
| L3 | 35% | 50% | one third of "needs something we lack" rows look claimable to a reader (residual clauses, GH geometry components, UI-flavoured BIM logic) |
| L4 | 0% | 95% | trustworthy: census rows with nothing to measure |

Sample-corrected ceiling: weighting each script lane by the human-claimable share above gives about **5,600 claimable rows, ceiling
about 33%** (sample 3 gives 32.8%), against 4,797 and 30.0% from the raw script. With n=20 per lane the sampling error is several
points, so quote the ceiling as **about 30-35%**. The script's own 30.0% is the conservative end; the L3 false negatives are the
likeliest upside.

Systematic disagreements still present (not fixed, rounds exhausted):
- residual rows (`*-SPLIT-*`, "Everything in ... that its test does not cover"): whether the remaining clause is a closed-form logic clause or a UI/vendor clause cannot be read reliably from keywords;
- BIM single-row sentences that mention a palette/dialog but state a data rule (renovation status, element reservation): the script calls them UI;
- Grasshopper "reproduce the component's inputs, outputs, defaults" rows: oracle depends on the component (maths yes, text/geometry/annotation no);
- census rows about an obviously closed-form function (e.g. an API node that "creates an arc from centre, radius and angles") are called L4 by the rules, and a reader may call them L2.
