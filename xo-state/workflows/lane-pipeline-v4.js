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
  { lane: 'lane1', name: 'geonodes', remainder: '4401+ (D8-BLENDER-SPLITB-)', brief: `LANE geonodes (IMPLEMENT AND TEST). Rows D8-BLENDER-GEONODE-* (triage family 'Add the "Q" node to a geometry node graph, connect its sockets and get the same output...', 91 L1 rows; S/triage/triage.json; skip rows credited per S/crb29/credit/credits.json if present else S/crb28/credit/credits.json, and -FULLSCOPE holds; about 121 earlier GEONODE rows are already credited or held). Dino 8 has a flow/node engine (dino8-app/src/flow, nodes compiled into the kernel test binary with DINO8_TEST_HAS_FLOW_ENGINE; see dino8-kernel/tests/extra/sq6_nodes_*, sq6_splits_flow_* and the node-test harness in earlier lanes, tools/xo/family_harness/gen_*.py). Pick geometry nodes whose output has a closed-form/countable definition: mesh and curve primitives (counts, areas, volumes, bounding boxes), Transform Geometry, Set Position, Merge by Distance, Subdivide Mesh counts, Dual Mesh, Extrude Mesh counts/areas, Flip Faces, Mesh Boolean via analytic volumes, Instance on Points counts, Realize Instances, Join Geometry, Bounding Box, Convex Hull volume of primitives, Curve to Mesh/Mesh to Curve, Resample Curve, Fillet Curve lengths, Sample/Domain size counts. Implement missing ones in your own code (new files nodes_sq29*.cpp, CMakeLists for both kernel and app lists as earlier node lanes did), narrow statements to the model you pinned (reference application equality goes to the remainder row). Up to 30 rows.` },
  { lane: 'lane2', name: 'objops', remainder: '4501+ (D8-BLENDER-SPLITB-)', brief: `LANE objops (IMPLEMENT AND TEST). Blender-style object-mode and edit-mode data operations not yet credited: D8-BLENDER-OBJECT-* (about 24 L1: e.g. Join, Separate, Duplicate, Apply Transform, Set Origin, Parent/Unparent, Convert, Shade, Move to Collection counts), the remaining D8-BLENDER-MESH-* L1 rows (15), and D8-BLENDER-UV-* / D8-BLENDER-CURVE-* / D8-BLENDER-ARMATURE-* 'change what is selected' rows (19+14+11: select all/none/invert/linked/more/less/random with a fixed pattern/similar, on a model you define: only take these if a selection model exists in the kernel or you can implement one honestly with an independent oracle by set arithmetic on small meshes/UV islands/curve control points/bones). Credits and holds as in the other briefs (S/crb29 or S/crb28). The previous mesh lane (origin/w0-p2-meshimpl, integrated) already did 16 mesh operators: do not repeat them. Implement in your own code (new files objops_sq29*.cpp, CMakeLists) with a table-driven harness and a Python oracle (counts by Euler characteristic, set arithmetic, matrix maths); narrow statements to the model; reference equality goes to remainder rows. Up to 30 rows.` },
  { lane: 'lane3', name: 'bimnext', remainder: '4601+ (D8-REVIT-SPLITB-)', brief: `LANE bimnext (TEST EXISTING KERNEL CODE, then implement small gaps). Residual rows D8-REVIT-SPLIT-* / D8-ARCHICAD-SPLIT-* in triage families 'SPLIT / bim-arch' (21 L2 left) and 'SPLIT / bim-struct-mep' (13 L2) and 'SPLIT / analysis-site' (9 L2), 'SPLIT / drafting-docs' (5 L2); credits/holds as in the other briefs. Previously integrated: REVIT-SPLIT 0007,0010,0011,0012,0020,0021,0022,0029 (bim4_calc.h roofs/openings/rooms/offsets) and cadnext's REVIT-SPLIT 0007/0011/0034/0036/0016 batch (check by grep which ids are already credited or on branches origin/w0-p2-cadnext; REVIT-SPLIT-0016 and 0023 are held and are being fixed elsewhere: do not touch them). Rejected-then-fixed rows must not be duplicated. Code: dino8-kernel/include/dino8/kernel/bim4_calc.h, bim8_model.h, bimdoc_calc.h, struct_calc.h, mep*.h, forma_*.h; style: tools/xo/family_harness/gen_bim_geom.py and tests/extra/sq28_bimgeom_*. Take rows with kernel code and a closed-form oracle (structural load combinations, beam/column formulas from published formulas, duct/pipe sizing, solar geometry, daylight formulas, area/volume take-off); implement small gaps in your own code. Up to 12 rows per hand-written batch, 30 with a harness.` },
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
