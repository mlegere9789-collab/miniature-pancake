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
  { lane: 'lane1', name: 'lispimpl', remainder: '3801+ (D8-AUTOCAD-SPLITB-)', brief: `LANE lispimpl (IMPLEMENT AND TEST). AutoLISP rows D8-AUTOCAD-LISP-* that are open and uncredited (S/triage/triage.json lane L1/L2 with id prefix D8-AUTOCAD-LISP-; credits S/crb26/credit/credits.json; skip -FULLSCOPE holds and rows already narrowed by branch origin/w0-p1-lisp, whose 15 rows and remainder rows D8-AUTOCAD-SPLITB-3201..3215 are already integrated). A previous author found ~70 L1 rows name functions the interpreter (dino8-app/src/script/Lisp.cpp, tested headless through the kernel test binary with DINO8_TEST_HAS_APP_DRAFTING, see tools/xo/family_harness/gen_lisp_family.py and dino8-kernel/tests/extra/sq28_lisp_*) does not have. Your job: pick the spec-clear ones (pure string/list/math/conversion/symbol functions whose behaviour is fixed by the public AutoLISP language definition and can be computed independently in Python: NOT entity, dictionary, layerstate, VLX/ARX, host-callback, UI functions), IMPLEMENT them in Lisp.cpp in your own code and words, and test them with the table-driven LISP harness (extend gen_lisp_family.py or a sibling generator). Real interpreter divergences you find (e.g. reals printed with six decimals instead of six significant digits) may be fixed if small and covered by a test; say so. Up to 30 rows.` },
  { lane: 'lane2', name: 'meshimpl', remainder: '3901+ (D8-BLENDER-SPLITB- for Blender parents)', brief: `LANE meshimpl (IMPLEMENT AND TEST). Blender-style mesh edit operators that the kernel lacks, rows D8-BLENDER-MESH-* / D8-BLENDER-OBJECT-* (open, uncredited per S/crb26/credit/credits.json; the 14 rows of origin/w0-p1-meshops are already integrated). The previous author listed operators with no kernel implementation: Shade Flat (MESH-0054, OBJECT-0177), Extrude Vertices (MESH-0049, 0050), Weld/Merge Edges (0052), Wireframe (0171), Un-Subdivide (0160), Split Concave and Non-Planar (0166, 0167), Bevel (0004), Loop Cut (0072), the normals operators (0148, 0154, 0078, 0002), Subdivide Edge-Ring (0156), Relax Edge Loops (0109). Pick those with a textbook definition you can state and compute independently in Python (counts via Euler characteristic, areas/volumes/positions of cube, tetrahedron, quad strips, icosahedron), IMPLEMENT them in your own code in new files (mesh_sq29.h/.cpp style, add to CMakeLists), test with the table-driven mesh harness (tools/xo/family_harness/gen_meshops.py is the model; dino8-kernel/tests/extra/fam_meshops_*). Narrow each statement to the model you implemented and keep the vendor-operator definition in the remainder row. Up to 30 rows.` },
  { lane: 'lane3', name: 'cadnext', remainder: '4001+ (D8-AUTOCAD-SPLITB-)', brief: `LANE cadnext (TEST EXISTING KERNEL CODE, then implement small gaps). Residual drafting rows D8-AUTOCAD-SPLIT-* in triage family 'SPLIT / cad-2d' that origin/w0-p1-splitcad (8 rows: 0003, 0023, 0026, 0027, 0039, 0045, 0047, 0048, remainders D8-AUTOCAD-SPLITB-3601..3608) did NOT take, where the previous author saw kernel code: 0011 (ParsePolarEntry), 0016 (tangent circles), 0036 (3-D rotation), and any other of 0001 0005 0006 0007 0008 0009 0013 0014 0015 0017 0019 0020 0021 0032 0034 0037 0038 0040 0041 0044 0046 with kernel code and a closed-form oracle (code under dino8-kernel/include/dino8/kernel/cad2d*, sq11_geom.h, sq14_vars.h, sq19_edit.h, sq23_mass.h etc.; style: dino8-kernel/tests/extra/sq28_splitcad_* and tools/xo/family_harness/gen_splitcad.py). Then the bim-arch residual rows left by origin/w0-p1-splitbim (D8-REVIT-SPLIT/D8-ARCHICAD-SPLIT; 24 rows, mostly UI; take only those with kernel code in bim4_calc.h and an independent oracle). Remainder rows start at 4001. Up to 12 rows per hand-written batch, 30 with a harness.` },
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
