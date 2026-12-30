export const meta = {
  name: 'lane-pipeline-v2',
  description: 'Three parallel lanes; each runs author, independent reviewer, fixer and re-reviewer automatically (max two review rounds)',
  phases: [{ title: 'Author' }, { title: 'Review' }, { title: 'Fix' }, { title: 'Re-review' }],
}

const S = '/tmp/claude-0/s/182825443961/scratchpad'
const AUTHOR = {
  type: 'object',
  properties: {
    branch: { type: 'string' }, tip: { type: 'string' },
    rows_delivered: { type: 'array', items: { type: 'string' } },
    rows_skipped: { type: 'array', items: { type: 'string' } },
    report: { type: 'string' },
  },
  required: ['branch', 'tip', 'rows_delivered', 'report'],
}
const VERDICT = {
  type: 'object',
  properties: {
    rows_pass: { type: 'array', items: { type: 'string' } },
    rows_reject: { type: 'array', items: { type: 'string' } },
    required_fixes: { type: 'array', items: { type: 'string' } },
    overall: { type: 'string' },
  },
  required: ['rows_pass', 'rows_reject', 'required_fixes', 'overall'],
}
const BASE = `Read ${S}/briefs/COMMON_P0.md, then ${S}/briefs/COMMON_P1.md, then ${S}/briefs/COMMON_P2.md (P2 overrides) and follow them exactly. S=${S}.`

const LANES = [
  { lane: 'lane1', name: 'formulas', remainder: '5201+ (D8-REVIT-SPLITB-)', brief: "LANE formulas. The formula-function cluster of Revit family formulas: rows D8-REVIT-CENSUS-1255..1273 (if/and/or/not/round/roundup/rounddown/abs/pi/log/ln/exp/sqrt/trig/asin/acos/atan/x^y and unit-aware arithmetic; about 16 viable rows; previous author census3 flagged it as its own lane because the shared lexer/parser/dimension engine in dino8-kernel/src/sq15_bim_formula.cpp makes a 90 percent gate need 1000+ mutants: mutgate2 can do that), plus the units rows D8-REVIT-CENSUS-1015..1022 (bim8_units.h conversions) if you can state a public definition. The statements already exist for earlier rows of this family (wave 26 rows D8-REVIT-CENSUS-1261, 1264 are credited; read their tests in dino8-kernel/tests/extra/sq26_bim_* and the formula parser) so reuse that harness style. Method: same as the earlier census lanes (read origin/w0-p2-census1, census3, census4, census5: their generators under tools/xo/family_harness, manifests, gate records) and the briefs; credits S/crb35/credit/credits.json if present else S/crb34/credit/credits.json; from S/triage/triage.json, skip -FULLSCOPE holds. REWRITE census statements into measurable clause sets in your own words, test with an independent Python oracle (table-driven harness, exhaustive mutgate2 gate, presubmit), implement small missing functions, keep the unpinned part in an open remainder row, never point a row at an unrelated existing test. Write parity/qc/w0_p2_<name>_mutants.jsonl (row -> gate_files map) next to the manifest (see the GATE MAP item in COMMON_P2). Up to 30 rows. Unique full-word namespace per lane." },
  { lane: 'lane2', name: 'census6', remainder: '5301+ (D8-BLENDER-SPLITB-)', brief: "LANE census6. Blender census rows still open that earlier lanes marked viable but did not take: D8-BLENDER-CENSUS-* node and modifier rows in factory render-anim (census4 estimated about 50 percent of 69 node/modifier rows viable and built 30; read its skipped list in its report: git log/branch w0-p2-census4, tools/xo/family_harness/gen_census4.py header and parity/qc/w0_p2_census4_*), the remaining viable mesh-subd-sculpt and direct-modeling census rows (census1 estimated about 115 viable, built 30: read origin/w0-p2-census1 skip notes and its claim map), and D8-BLENDER-CENSUS-0532 (Mesh::InsetFace, deferred for gate size: mutgate2 makes that feasible now). Method: same as the earlier census lanes (read origin/w0-p2-census1, census3, census4, census5: their generators under tools/xo/family_harness, manifests, gate records) and the briefs; credits S/crb35/credit/credits.json if present else S/crb34/credit/credits.json; from S/triage/triage.json, skip -FULLSCOPE holds. REWRITE census statements into measurable clause sets in your own words, test with an independent Python oracle (table-driven harness, exhaustive mutgate2 gate, presubmit), implement small missing functions, keep the unpinned part in an open remainder row, never point a row at an unrelated existing test. Write parity/qc/w0_p2_<name>_mutants.jsonl (row -> gate_files map) next to the manifest (see the GATE MAP item in COMMON_P2). Up to 30 rows. Unique full-word namespace per lane." },
  { lane: 'lane3', name: 'census7', remainder: '5401+ (D8-REVIT-SPLITB- / D8-RHINO-SPLITB- / D8-SKETCHUP-SPLITB-, by parent program)', brief: "LANE census7. CENSUS rows of the Rhino, SketchUp, Archicad and Revit programs in factories kernel-geometry, mesh-subd-sculpt, direct-modeling and drafting-docs that are not yet covered (earlier lanes took Blender mesh/direct-modeling, AutoCAD cad-2d and drafting-docs, Revit bim-arch/struct-mep/drafting-docs, Blender render-anim): e.g. D8-RHINO-CENSUS-*, D8-SKETCHUP-CENSUS-*, D8-REVIT-CENSUS-* kernel-geometry (about 147 rows), D8-ARCHICAD-CENSUS-*. STEP 1 MEASUREMENT: read 60 rows spread over these programs and factories and report the viable fraction per program. Method: same as the earlier census lanes (read origin/w0-p2-census1, census3, census4, census5: their generators under tools/xo/family_harness, manifests, gate records) and the briefs; credits S/crb35/credit/credits.json if present else S/crb34/credit/credits.json; from S/triage/triage.json, skip -FULLSCOPE holds. REWRITE census statements into measurable clause sets in your own words, test with an independent Python oracle (table-driven harness, exhaustive mutgate2 gate, presubmit), implement small missing functions, keep the unpinned part in an open remainder row, never point a row at an unrelated existing test. Write parity/qc/w0_p2_<name>_mutants.jsonl (row -> gate_files map) next to the manifest (see the GATE MAP item in COMMON_P2). Up to 30 rows. Unique full-word namespace per lane." },
]

const authorPrompt = (L) => `${BASE} You are agent NAME=${L.lane}-author (heartbeat name ${L.lane}-author, final phase done). Your lane worktree is S/w/${L.lane} with build dirs S/b/${L.lane} and S/b/${L.lane}-mg; your branch is w0-p2-${L.name}. RESUME RULE: if \`git ls-remote --heads origin w0-p2-${L.name}\` shows that branch, an earlier author already did part of this batch and the XO saved it at a pause: do NOT start over. Check out that branch in your lane worktree (\`git -C S/w/${L.lane} checkout -q -B w0-p2-${L.name} origin/w0-p2-${L.name}\`), merge origin/claude/pdf-audit-i2bvwm into it (merge, never rebase), read \`git log --stat\` and the branch's tests/manifest to see what exists, then continue: finish unfinished rows, run the exhaustive gate at the tip, presubmit, push. Remainder-row series: ${L.remainder}. ${L.brief} STEP 1 viability applies: if fewer than 6 rows qualify, stop and say why. Return the structured result (branch, tip, rows_delivered ids, rows_skipped as 'id: reason', report <= 25 lines).`

const reviewPrompt = (L, a, round, prior) => `You are agent NAME=${L.lane}-rev${round}, an INDEPENDENT REVIEWER with a fresh context; your job is to try to REFUTE the delivered batch, not approve it. Read ${S}/briefs/COMMON_P0.md (heartbeat name ${L.lane}-rev${round}, final phase done; you write NO repo code, push nothing) and the rejection catalogue in ${S}/briefs/COMMON_P2.md. Read-only worktree: \`git -C /home/user/miniature-pancake worktree add ${S}/w/${L.lane}-rev${round} origin/${a.branch}\` (remove it when finished with \`git worktree remove --force\`); scratch builds only under ${S}/b/${L.lane}-rev (nice, <=2 jobs; reuse the pattern of earlier reviewers in ${S}/w/rev3mini and rev4mini). Batch: branch origin/${a.branch} tip ${a.tip}, rows ${a.rows_delivered.join(', ')}. Author report: ${a.report}. ${prior ? 'This is a RE-REVIEW: the previously required fixes were: ' + prior + ' Verify each is fixed and nothing else regressed; do not widen scope beyond the rows still at issue and the diff since the last review.' : ''} Scope (V3): per row (1) statement vs test and vs the parent row: anything claimed but not pinned by a case that kills a mutant is a REJECT; (2) oracle independence: the generator never calls the C++; recompute at least 3 expected values per row (at least 6 rows or all if fewer) with your own separately written python/hand maths; look for circularity; (3) break claimed behaviour for 5 rows with mutants of your own choosing and show the right test fails; (4) gate scope: map every function the rows claim (and helpers they rely on) to the gated ranges in the gate records; claimed code outside the ranges = REJECT; judge 'equivalent' labels, run UB survivors under -fsanitize=address; (5) remainder rows present, open, uncredited, honest; register diff credits only the delivered rows; no hand-edited QC text, no vendor text, no model ids, no 'hook', no row claimed by another origin/w0-* branch; both sides of each tolerance boundary tested. Return the structured verdict: rows_pass, rows_reject, required_fixes (one actionable line each), overall.`

const fixPrompt = (L, a, v) => `${BASE} You are agent NAME=${L.lane}-fix (heartbeat name ${L.lane}-fix, final phase done), continuing the batch of ${L.lane}-author. Worktree S/w/${L.lane} (branch w0-p2-${L.name}, tip ${a.tip}); build dirs S/b/${L.lane}, S/b/${L.lane}-mg; first run \`git -C S/w/${L.lane} fetch -q origin && git -C S/w/${L.lane} status --short\` and make sure you are on branch w0-p2-${L.name} at the pushed tip (checkout it if not). The independent reviewer's verdict: rows rejected: ${v.rows_reject.join(', ') || 'none'}; required fixes: ${v.required_fixes.map((x, i) => (i + 1) + ') ' + x).join(' ')} Fix every item with tests (never by lowering the gate rule or excluding claimed code; if a behaviour cannot be pinned, remove it from the claim and name it in that row's remainder row), re-run the exhaustive gate at the new tip with a new seed, run presubmit until PASS, push the branch, and return the structured result (branch, tip, rows_delivered = rows still claimed, rows_skipped incl. any row you withdrew, report <= 25 lines).`

const results = await pipeline(
  LANES,
  (L) => agent(authorPrompt(L), { label: `${L.lane}:author`, phase: 'Author', schema: AUTHOR }),
  async (a, L) => {
    if (!a || !a.rows_delivered || a.rows_delivered.length === 0) return { lane: L.lane, author: a, stopped: 'no rows delivered' }
    const v1 = await agent(reviewPrompt(L, a, 1, null), { label: `${L.lane}:review1`, phase: 'Review', schema: VERDICT })
    if (!v1) return { lane: L.lane, author: a, stopped: 'review1 failed' }
    if (v1.rows_reject.length === 0 && v1.required_fixes.length === 0) return { lane: L.lane, author: a, verdict: v1, final: a }
    const f = await agent(fixPrompt(L, a, v1), { label: `${L.lane}:fix`, phase: 'Fix', schema: AUTHOR })
    if (!f) return { lane: L.lane, author: a, verdict: v1, stopped: 'fix failed' }
    const v2 = await agent(reviewPrompt(L, f, 2, v1.required_fixes.join(' | ')), { label: `${L.lane}:review2`, phase: 'Re-review', schema: VERDICT })
    return { lane: L.lane, author: a, verdict1: v1, fixed: f, verdict2: v2 }
  },
)
return results.filter(Boolean)
