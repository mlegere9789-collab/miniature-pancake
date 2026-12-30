---
title: "Dino 8 XO Operating Plan: speed, usage discipline, supervision and QC"
subtitle: "Binding on the XO (Dino 8 command-and-control chat). Version 1, 22 December 2026."
---

# 0. Status and how to read this

All production work has been **paused** since 21:57 UTC on 22 Dec 2026. Wave 27 (task wv91t86eo) was stopped, and the gate and build processes it left behind were stopped by PID. The work the four squads had done is saved on branches `w0-sq27-bim`, `w0-sq27-mesh`, `w0-sq27-outscape` and `w0-sq27-flow`. It is unverified, it is not merged, and it is not counted anywhere. Nothing new starts until you have this plan. The one exception is PR CI on the current head (`bfb1ebd6`), which runs at GitHub and costs no Claude usage; if it goes red I will fix it, because I own that PR.

This plan is **binding**. Section 10 lists every rule with its number and the mechanism that enforces it. A rule is not allowed to rest on my good intentions alone. Wherever I can, a script enforces it. Section 11 says what happens if I break one.

Nothing in this plan has been built yet, so I'm not claiming a speed-up. I am committing to a method, measurable targets, kill criteria and a reporting format that lets you check the result against the claims.

# 1. Diagnosis: where the usage went and why progress is slow

These are measured facts from the last wave, not estimates:

| Wave 26 (new rows) | Value |
|---|---|
| Squads | 4, each working one row at a time |
| Subagent tokens | 2,513,303 |
| Tool calls | 1,099 |
| Wall-clock | 3.3 hours |
| Rows submitted / credited | 63 / 59 |
| Tokens per credited row | about 42,600 |
| Rows credited per hour | about 18 |

Waves 24, 25 and 26 took the count from 2,131 to 2,316 passing rows. The denominator is 23,800 rows. At about 40,000 tokens per row, the roughly 21,500 remaining rows would cost on the order of a billion tokens. The method cannot reach 100%, so the plan has to change the method and not just the effort.

Causes, in order of cost:

1. **One row per test, one row per agent pass.** Each row gets its own test file, its own clause list and its own mutants, even where dozens of rows are the same implementation family (unit conversions, file formats, node families, formula functions). The shared work is repeated every time.
2. **Mutation checking rebuilds the code for every mutant.** A row needs 26 to 60 mutants, and each rebuild takes 50 to 225 seconds. Agents wait, poll and re-read. This is the largest single token and wall-clock cost.
3. **Rework.** Wave 25 spent a whole round lifting holds on rows that already passed their tests. Portability faults (macOS `to_chars`, Windows macro names, missing headers) were only found in PR CI, about 100 minutes after the push. Squads rediscover the test harness every wave.
4. **My own overhead.** Each wave costs me about 40 manual tool calls to integrate (policy, merges, conflict resolution, checks, push, credit pass, sync). Several of my check-in turns carried no new information.
5. **Ceiling.** Many rows cannot be finished headless: they need a GPU, vendor reference output, hardware, or they are vague census rows with nothing measurable. Chasing those wastes tokens. I have never published how many such rows there are. Phase 0 fixes that.

# 2. Targets and kill criteria

Baseline is wave 26. Every target is measured from the usage ledger (rule R12), not from my say-so.

| Id | Target | Baseline |
|---|---|---|
| T1 | Tokens per credited row: **15,000 or less**, measured over the first 3 production batches after Phase 0 | 42,600 |
| T2 | Credited rows per wall-clock hour: **at least 2x** | 18 per hour |
| T3 | Portability faults that reach PR CI: **0** | 1 failed PR CI cycle in wave 23 to 24 |
| T4 | My tool calls to integrate one batch: **12 or fewer** | about 40 |
| T5 | Rows that fail the independent reviewer after the author's self-check: **under 10%** | not measured |

**Kill criteria (rule R13).** At 48 hours after Phase 0 ends, if T1 is not at least 2x better than baseline (21,300 tokens per row or less), I stop production, tell you in one message with the numbers, and change the method before spending more. I will not carry on with a method that missed its target.

# 3. Phase 0: tooling and triage (no row production)

Phase 0 is capped at about 2,000,000 subagent tokens in total, roughly one old wave. It pays for itself if T1 is met. Items run in this order. The first three are mostly scripts that I write or supervise closely.

**P0-1. Triage of the whole register (script plus one sampling agent).**
A rules-based classifier reads every row and puts it in one lane:

- **L1 Family-batchable.** Many rows share one implementation and one table-driven test.
- **L2 Single-row headless.** Can be done alone with an independent oracle.
- **L3 Needs something we do not have.** GPU, vendor reference output, hardware, live service, desktop UI. Parked with the reason recorded.
- **L4 Unmeasurable census row.** Rewritten into a measurable clause only when an existing passing test really pins it. Otherwise parked.
- **L5 Already credited, or an alias.**

One agent hand-checks 150 randomly chosen rows to confirm the classifier agrees with a human reading at least 90% of the time. The output, `TRIAGE.md`, gives counts per lane and per family, and **the honest ceiling**: how many rows are reachable by this method. You will get that number.

**P0-2. Faster mutation checking ("mutation schemata").**
Instead of rebuilding for every mutant, the tool builds the code once with all mutants compiled in behind a runtime switch, then runs the tests once per mutant. Acceptance: on five rows already gated with the current tool, it must reproduce **identical killed and survived verdicts** and be at least 10 times faster. If it cannot be done within its 6-hour cap, the fallback is fixed: group-level gates on the shared implementation, a cap of 12 clause-driven mutants for code under 40 lines, and parallel mutant builds. I will not lower the 90% kill-rate rule to save time.

**P0-3. `presubmit.sh`, the author's mandatory self-check** (section 6). It fails closed: no pass, no submission.

**P0-4. `integrate.py`, automatic integration.** It performs the whole sequence in section 7 and pushes to the PR branch **only if every invariant holds**. This gets T4.

**P0-5. `monitor.py`, the supervisor** (section 5) and the usage ledger (section 8).

**P0-6. Family test harness.** A data-driven way to register one test per row from one table whose expected values come from an independent oracle column (closed-form maths, a file-format spec, or a published standard). Pilot: one family with at least 20 rows. Acceptance: all 20 pass presubmit, the reviewer and the mutation gate at the family level.

**Phase 0 exit** is checked by me against this list and logged. Every item above must have its acceptance result written in `COORD_STATE.md` before any production batch starts. Target: 24 hours.

# 4. Production method after Phase 0

1. **Pick by yield.** Work is chosen from lanes L1 and L2, ordered by rows per unit of work: biggest families first, then single rows with the clearest oracle. No pool is "random 130 rows" any more.
2. **Batch, not wave.** The unit of work is a **batch**: one family or a few related rows, at most **8 rows, 90 minutes, 150 tool calls**. An agent that reaches any limit stops and delivers what is finished. Batches are small so that a stall costs at most 90 minutes and a bad design is caught early.
3. **Squads are named background agents**, one per batch, so each can be messaged, listed, stopped and replaced on its own. (The old arrangement of four agents inside one 3-hour workflow could not be messaged or replaced one at a time.) Review and verification stages use pipelines where that is cheaper.
4. **Rolling integration.** When two batches are reviewed, or 4 hours have passed with at least one, I integrate once (30 minutes of kernel verification, then one push). The Windows PR CI runs at most once per integration.
5. **No repair rounds.** A row that misses the gate stays on hold unless the author is already working in that code. No batch is dedicated to lifting holds.
6. **Shared prompt.** The common brief (standards, harness, banned patterns) lives in one file in the repo. Agents read it from disk instead of a 6,000-word prompt being resent for every squad.
7. **Family-level work for the big groups.** Command catalogues (Blender operators, AutoCAD commands, Grasshopper components, Revit census) are attacked by family with the harness from P0-6, not one agent per row.

# 5. Supervision: how I keep agents working and keep tabs on them

**5.1 Agents check in on their own (heartbeat).** Every agent writes `hb/<name>.json` at start, at least every **20 minutes of wall-clock time**, at every phase change (reading, implementing, testing, gating, presubmit, review, pushed), on any blocker, and at finish. Fields: agent name, batch id, UTC time, phase, rows done, rows in progress, last commit sha, tool calls used, blockers, and the time of the next check-in. The prompt says a missing heartbeat counts as a stall.

**5.2 A script watches everything and costs no model tokens.** `monitor.py` runs in the background and checks every 5 minutes: heartbeat age, new commits, files changed in the worktree, CPU and load, free disk, PR CI status, kernel-verification run status. It writes `HEALTH.md` and sorts each agent into:

- **GREEN:** heartbeat within 25 minutes.
- **AMBER:** no heartbeat for 25 minutes, or over 80% of the tool-call limit with under half the rows done.
- **RED:** no heartbeat for 45 minutes **and** no commit or file change; or any limit exceeded; or tokens per row on pace for more than 2x the target.

The monitor **ends itself, which wakes me**, on: any RED, AMBER for two cycles, disk under 6 GB, red PR CI, a delivered batch, or a **90-minute digest** even if all is well. Between wakes I do nothing and spend nothing.

**5.3 I check in with every agent.** At every 90-minute digest I read `HEALTH.md` and every heartbeat (one command). Every **3 hours** I also send each active agent a one-line status request through `SendMessage`, and they must answer in at most 3 lines. AMBER means one nudge message at once. This is the check-in you asked for, and it is bounded: about 16 short wakes a day.

**5.4 Replacement.** RED means I stop that agent by name, keep its worktree and commits, write `HANDOFF.md` (what is finished, what is not, what it tried), and start a replacement on the same branch. One replacement per batch. If the replacement also goes RED, the rows go back to the pool with a note. Nobody waits on a stalled agent.

**5.5 Interrupted work is never lost.** Agents commit at every finished row and push their `w0-*` branch at least every 5 rows or 45 minutes. When I pause or stop anything, I commit and push the worktrees first, as I did today.

**5.6 No orphans.** Agent-started gates and builds record their PID in the heartbeat. When I stop an agent I stop its processes by PID the same turn, so nothing keeps burning CPU, as happened today.

# 6. Catching mistakes before submission

Four layers. A row reaches me only after layers 1 and 2.

**Layer 1: `presubmit.sh` (the author runs it; it fails closed).**

1. Register: normalise `--check`, validate `--strict`, vendor-text check, evidence-summary test.
2. Row-to-test linkage: every acceptance test id exists, is registered, ran, and passed locally.
3. Clause coverage: every clause in the row's clause list is tagged in a test assertion.
4. No weakened tests: the diff may not delete asserts or tests, loosen a tolerance, or skip anything in existing files.
5. Portability lint: no floating `to_chars` or `from_chars`, no `__int128`, no declarations named `near`, `far`, `small`, `min`, `max`, `interface`; every standard header used is included directly; plus a compile with `-Wall -Wextra -Werror` and, if clang is installed, a libc++ compile as a stand-in for macOS.
6. Mutation gate results exist and meet the rule: at least 20 valid mutants at 90% or better, or fewer than 20 with 90% plus 8 own mutants at 90%.
7. Merge dry-run onto the current integration head, and a check that SPLIT row ids do not collide with any other branch.
8. Oracle-independence heuristic: a test may not compute its expected value by calling the function under test.

**Layer 2: independent reviewer (fresh context, told to refute).** One reviewer per batch. It checks the statement against the clauses, that the oracle is independent of the code, and recomputes three random expected values in Python. It also checks the known-mistake list below. The verdict is PASS or REJECT with reasons. A rejected row goes back to its author once; a second rejection returns it to the pool.

**Layer 3: XO verification (scripted, in `integrate.py`).** 26 kernel-verification jobs must pass; credited rows lost must be **0**; rows gained must equal the clean set exactly; held rows credited must be **0**; the PR branch head must be unchanged since I branched. Any failure stops the push.

**Layer 4: independent audit sample.** After every 5 batches an auditor re-runs the mutation gate with a different seed on 10 random credited rows and reads their tests. This is the only thing that grows the audited count, and I report it.

**Known-mistake catalogue.** Each past mistake maps to a check:

| Past mistake | Check |
|---|---|
| macOS floating `to_chars` (needs macOS 13.3) | lint, Layer 1 step 5 |
| Windows macro names used as identifiers | lint, step 5 |
| Missing standard headers | lint, step 5 |
| Test computes its expected value from the code | step 8, reviewer |
| A claim in a row statement that the maths disproves | reviewer recomputation |
| A tool run on a stale binary | presubmit fresh-build check |
| Holding an already-credited row (credit drops) | `integrate.py` invariant |
| SPLIT file merge conflicts and id collisions | step 7 |
| Mutated file left in a worktree | gates run only on snapshot worktrees |

# 7. Integration, automated

`integrate.py` runs the sequence I have been doing by hand: collect results, apply the gate policy, branch from the PR head, merge each batch, resolve SPLIT file conflicts, apply holds only to rows not already credited, run the checks, push to kernel verification, wait, run the credit pass, compare against the invariants, push to the PR branch if and only if they hold, sync, and write the log entry. It runs in the background and wakes me only on completion or failure. I do not poll.

# 8. Usage discipline

- **R-ledger.** `USAGE_LEDGER.md` gets one line per batch: batch id, tokens, tool calls, hours, rows submitted, rows credited, tokens per credited row. Every report quotes it.
- **Stop-loss.** A batch finishing at more than 2x the token target triggers a written cause and a design change before that lane runs again. A lane with under 50% of submitted rows credited is paused.
- **Banned from now on:** repair-only rounds; speculative waves with no yield forecast; polling loops; recap turns; status messages with nothing new; re-reading files I already hold; spawning an agent for a lookup I can do in one call; running a full local suite when a filtered run answers the question.
- **My own turns.** I wake only through the monitor or an owner message. Each wake has a call budget: digest 3 calls, integration 12, failure triage 20. Anything over that is logged with the reason.
- **Per-phase caps.** Phase 0 is about 2M tokens. A batch is about 600k tokens and 90 minutes. A change to these caps is logged.

# 9. Reporting

You get a message only when a batch is integrated, something fails, a kill criterion triggers, or you ask. Every number comes in three parts: (a) rows passing their tests, (b) rows independently audited, (c) estimates from sampling. I will not headline (a) alone. Every message is six lines or fewer unless you ask for detail. Once, after Phase 0, you get the honest ceiling from triage and, with it, the first realistic completion estimate. I will not give a completion date before that.

# 10. Binding rules and what enforces each

| Id | Rule | Enforced by |
|---|---|---|
| R1 | Nothing starts until Phase 0 exit is logged | `COORD_STATE.md` gate entry |
| R2 | No row production on the old row-per-agent wave pattern | batch limits in the brief; monitor |
| R3 | Batch limits: 8 rows, 90 min, 150 tool calls | monitor RED |
| R4 | Heartbeat at least every 20 min | monitor |
| R5 | I read all heartbeats at least every 90 min | monitor digest wake |
| R6 | I message every active agent at least every 3 h | digest log |
| R7 | Stalled agent (RED) is replaced the same turn | monitor, `HANDOFF.md` |
| R8 | Agents push at least every 5 rows or 45 min; I push before any stop | monitor, my stop checklist |
| R9 | Stop an agent, stop its PIDs the same turn | PID in heartbeat |
| R10 | No author submits without a clean `presubmit.sh` | `integrate.py` rejects |
| R11 | Every batch gets an independent reviewer | `integrate.py` requires verdict file |
| R12 | `USAGE_LEDGER.md` updated on every batch | `integrate.py` |
| R13 | Kill criteria at 48 h after Phase 0 | calendar entry in the log |
| R14 | No repair-only rounds | brief; monitor |
| R15 | No polling loops; wake only through the monitor | my conduct; ledger of my calls |
| R16 | Auto-push only if every Layer 3 invariant holds | `integrate.py` |
| R17 | Never push unverified work to the PR branch | `integrate.py` |
| R18 | Never weaken, skip or delete a test; never widen a tolerance | presubmit step 4 |
| R19 | Mutation rule stays at 90% raw; never lowered for speed | policy script |
| R20 | Hard lines: no licence or DRM circumvention, no vendor code, strings or assets, no vendor servers, no secrets, clean room | check_vendor_text; brief |
| R21 | Nothing depends on the MSI laptop, the Observer session, installs or owner approvals | triage lane L3 records this |
| R22 | Honest reporting: (a), (b), (c) every time | report template |
| R23 | Credit only from named tests, CI evidence and an independent oracle | credit pass |
| R24 | Report at most 6 lines unless asked | my conduct |
| R25 | Audit sample after every 5 batches | scheduled in the log |
| R26 | A rule is not removed or relaxed without your written order | section 11 |
| R27 | Disk check before each batch; clean build roots with literal paths | monitor (disk under 6 GB wakes me) |
| R28 | PR CI red on my PR: root-cause and fix, or one PR comment | PR-owner duty |
| R29 | Watchtower trigger stays disabled; no idle polling | trigger list |
| R30 | The plan is re-read after every context loss, before any action | first line of `COORD_STATE.md` |

# 11. Breaking the plan, changing the plan, where it lives

**If I break a rule,** the next report to you says which rule, what it cost, and what I changed so it cannot happen again. I do not hide a breach.

**Changing the plan.** I may tune parameters (for example a time cap) only when the log records the measurement that justified it. I may **not** remove or relax a rule, and I may not skip a Phase 0 item, without your written order in chat. If the method is wrong I tell you and propose the change; I do not quietly drift.

**Storage.** This plan is saved in four places: the PDF in this chat; `/tmp/claude-0/s/182825443961/scratchpad/XO_PLAN.md` and `XO_PLAN.pdf`; a section at the top of `COORD_STATE.md`, the log I read first after any context loss; and `docs/XO_PLAN.md` on the repo branch `w0-xo-plan` (a branch that triggers no CI, and that I will include in the next integration to the PR branch so that it ships with the repository). The session has no separate persistent memory store, so `COORD_STATE.md` plus the repo copy are the permanent record.

**What happens next.** Phase 0 starts when you read this. I start it unless you tell me to change something. You asked not to be asked for permission, so I will not wait for one. Items P0-1 to P0-5 start first.

\newpage

# Addendum v2 (23 Dec 2026): speed and usage efficiency, ordered by the owner

Measured on the first 37 production rows (integration p1-wave-a): about 65,000 tokens per credited row, about 55% of it reviewer rounds and rework, and about 12 coordinator turns per batch. Lane yield varied from 25 rows (DXF family) to 0 of 140 (node and scene rows). Rules R1 to R30 stay in force. R11 (every batch independently reviewed) is **not** relaxed: v2 makes the review cheaper and automatic, not optional.

## Levers, each with the number it must move

| Id | Change | Expected effect |
|---|---|---|
| V1 | **Lane pipelines as workflows.** One workflow per lane runs author, independent reviewer, fixer and re-reviewer automatically (two rounds maximum). I am woken only when a lane finishes or fails. | coordinator turns per batch from about 12 to 3 |
| V2 | **Exhaustive mutation in claimed code.** mutgate2 is 11 to 200 times faster, so authors gate every mutant of every claimed function (no sampling), and the gate scope is built from a claim map (function names to line ranges) that the author lists in the manifest. | removes the failure the reviewers found most (survivors in claimed code, gate-scope gaps); reviewer mutant work drops |
| V3 | **Reviewer scope narrowed.** The reviewer no longer hunts for extra mutants. It checks statement against test, re-derives expected values independently, checks oracle circularity, and confirms the claim map. | reviewer cost from about 200k to about 100k tokens per batch |
| V4 | **Author brief carries the rejection catalogue** (every reason a reviewer rejected a batch so far) as a checklist the author must tick in the report. | first-pass rejections down |
| V5 | **Persistent lane worktrees and build directories** (S/w/lane1..3, S/b/lane1..3). Authors switch branches in a warm tree instead of cold-building for 25 minutes. | removes about 25 minutes of wall-clock per batch |
| V6 | **Yield-first queue.** Lanes are chosen from measured yield, not statement text: implementation exists or is small, an independent oracle exists, no vendor-output demand. Lanes that fail STEP 1 are closed and their cause written down (node/scene 0/140, kernel-geometry 1/43 are already closed). | fewer wasted lanes |
| V7 | **Implementation lanes.** Rows whose feature does not exist yet but has a clear public specification are built (small functions first: about 70 AutoLISP functions, about 12 mesh operators), each with an independent oracle. This is real parity work, not only testing. | rows that cannot be credited by testing become creditable |
| V8 | **Compact reports.** Lane agents return a structured result (at most 25 lines); long evidence stays in files. | coordinator context growth per batch cut by about 70% |
| V9 | **Fewer wakes.** The supervisor exits only on failure, a delivered lane, or a 3-hour digest. I stop relaying each agent message. | my turns per day cut by about half |
| V10 | **Stall policy.** RED: stop that lane's workflow and resume it from its journal within 5 minutes (resumeFromRunId). AMBER twice: one nudge. Nothing waits on a stalled agent. | no idle lane |

## Targets (measured from USAGE_LEDGER.md, reported at the 48-hour check, 25 Dec 00:30 UTC)

- Tokens per credited row: 35,000 or less (from 65,000). The earlier 15,000 target is withdrawn for rows that need the full review, and kept for family-harness rows.
- Coordinator turns per batch: 3 or fewer.
- At least 3 lanes running continuously, no lane idle for more than 10 minutes.

I cannot promise a multiple of the current speed beyond what these levers measure. The ceiling (30 to 35% upper bound for testable rows, lower in practice) is not changed by speed. Only implementation lanes and owner decisions on the census and vendor-output rows move it.
