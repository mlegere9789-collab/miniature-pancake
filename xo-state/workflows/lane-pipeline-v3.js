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
  { lane: 'lane1', name: 'constraints', remainder: '4101+ (D8-BLENDER-SPLITB-)', brief: `LANE constraints (IMPLEMENT AND TEST). Rows D8-BLENDER-CONSTRNT-* (triage family 'Add the "Q" constraint to an object or bone and get the same resulting transform as Blender...', 29 L1 rows; S/triage/triage.json; skip credited rows per S/crb28/credit/credits.json if present else S/crb27/credit/credits.json, and -FULLSCOPE holds). The kernel has no constraint evaluator (a previous author noted this). Object constraints are closed-form transform maths (Copy Location/Rotation/Scale, Limit Location/Rotation/Scale/Distance, Track To, Damped Track, Locked Track, Child Of, Floor, Stretch To, Transformation, Maintain Volume, Clamp To, Shrinkwrap excluded). IMPLEMENT the ones whose behaviour you can define from the public mathematical meaning in your own code (new files constraints_sq29.h/.cpp style, add to CMakeLists), and test with a table-driven harness (model: tools/xo/family_harness/gen_meshops.py and fam_meshops_*; Python oracle with numpy-free matrix/quaternion maths). Narrow each statement to the defined model (name it) and put 'equality with the reference application's resulting transform' in the remainder row. Up to 30 rows.` },
  { lane: 'lane2', name: 'modifiers', remainder: '4201+ (D8-BLENDER-SPLITB-)', brief: `LANE modifiers (IMPLEMENT AND TEST). Rows D8-BLENDER-MODIFIER-* (triage families 'Add the "Q" modifier to an object stack, set its parameters and get the same resulting geometry...', 26+23 L1 rows; credits file as above; skip holds). Pick modifiers with closed-form or exactly countable results: Mirror, Array (fixed count, relative/constant offset), Solidify (thickness, offset), Displace (constant/ramp), Simple Deform (twist, bend, taper, stretch), Cast, Triangulate, Weld, Edge Split, Decimate (collapse ratio face counts), Subdivision (counts/limit surface of primitives via existing Catmull-Clark), Screw, Wireframe, Boolean (analytic volumes of primitives via existing boolean.h). Use existing kernel code where it exists; IMPLEMENT the rest in your own code in new files (modifiers_sq29.h/.cpp style, CMakeLists), table-driven harness with a Python oracle (counts via Euler characteristic, areas/volumes/positions of cube, tetra, icosahedron, plane grids), narrowing each statement to the model implemented; reference-application equality goes to the remainder row. Up to 30 rows.` },
  { lane: 'lane3', name: 'colornodes', remainder: '4301+ (D8-BLENDER-SPLITB-)', brief: `LANE colornodes (IMPLEMENT AND TEST). Rows D8-BLENDER-CMPNODE-* (compositor nodes, 50 L1) and D8-BLENDER-SHDNODE-* (shader nodes, 26 L1) from S/triage/triage.json (credits and holds as above). Pixel-wise and value-wise nodes have public mathematical definitions: Mix (all blend modes), Gamma, Brightness/Contrast, Hue/Saturation/Value, Invert, Color Ramp, RGB-to-BW, Map Range, Math, Vector Math, Clamp, Normalize, Separate/Combine colour channels, Alpha Over, Set Alpha, Premultiply, Color Balance (lift/gamma/gain), Exposure, Tone-map curves with a published formula (e.g. Reinhard), Fresnel (Schlick or dielectric formula), Gradient/Voronoi excluded. Existing code: dino8-kernel/include/dino8/kernel/render_math.h and outscape_*.h; the Outscape lanes of earlier waves already credited some (check). IMPLEMENT missing ones in your own code (new files colornodes_sq29.h/.cpp, CMakeLists) and test with a table-driven harness with a Python oracle (float math in Python, colour spaces by published matrices); narrow each statement to the defined formula and put 'equality with the reference application's image' in the remainder row. Up to 30 rows.` },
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
