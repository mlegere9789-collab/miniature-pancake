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
  { lane: 'lane4', name: 'census1', remainder: '4701+ (D8-BLENDER-SPLITB-)', brief: `LANE census1 (CENSUS ROWS, MEASURABLE-IZE + IMPLEMENT/TEST). Pilot of the census lane. Rows D8-BLENDER-CENSUS-* in factories mesh-subd-sculpt and direct-modeling (about 280 + 71 open rows in S/triage/triage.json, lane L4 or L2; credits S/crb30/credit/credits.json; skip -FULLSCOPE holds). A census row says 'Dino 8 provides the operator/tool/setting/feature "Q"' with nothing measurable. Your job: for a row whose feature Dino 8 already has (kernel function) or can have as a small closed-form model, REWRITE the statement into a measurable clause set in your own words (what the feature must do on a stated input: counts, positions, areas, volumes, refusals), then test it with an independent Python oracle exactly like the other lanes (table-driven harness, exhaustive gate, presubmit), implementing the missing function if small. Credit must come from a real test of the rewritten clause: never point a row at an existing unrelated test. Keep what you did not pin in an open remainder row. STEP 1 is a MEASUREMENT: read 60 rows spread over both factories, label each viable (measurable and testable headless with an independent oracle) or not (why: UI, GPU, vendor definition, vague), report the viable fraction in your result report (the XO uses it to estimate the whole census lane), then build up to 30 viable rows. Use the namespace rule (a unique full-word namespace per lane).` },
  { lane: 'lane5', name: 'census2', remainder: '4801+ (D8-AUTOCAD-SPLITB-)', brief: `LANE census2 (CENSUS ROWS, MEASURABLE-IZE + IMPLEMENT/TEST). Rows D8-AUTOCAD-CENSUS-* in factory cad-2d (about 291 open rows in S/triage/triage.json, lane L4/L2; credits S/crb30/credit/credits.json; skip -FULLSCOPE holds). A census row says 'Dino 8 provides the command/option/alias "Q"' with nothing measurable. Your job: for a row whose command Dino 8 already has in kernel code (dino8-kernel/include/dino8/kernel/cad2d*, sq11_geom.h, sq14_vars.h, sq19_edit.h, sq23_mass.h ...) or can have as a small closed-form geometry model (trim, extend, offset, fillet, chamfer, break, join, explode, mirror, rotate, scale, stretch, lengthen, divide, measure, array, align, ...), REWRITE the statement into a measurable clause set in your own words (input geometry, expected output geometry/counts/lengths), then test it with an independent Python oracle (exact rational/closed-form geometry) exactly like the earlier drafting lanes (tools/xo/family_harness/gen_splitcad.py is the model), implementing the missing function if small. Credit must come from a real test of the rewritten clause: never point a row at an existing unrelated test. Keep what you did not pin (command prompts, UI) in an open remainder row. STEP 1 is a MEASUREMENT: read 60 rows, label each viable or not (why), report the viable fraction in your result (the XO uses it to estimate the whole census lane), then build up to 30 viable rows. Unique full-word namespace per lane.` },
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
