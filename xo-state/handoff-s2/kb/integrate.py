#!/usr/bin/env python3
"""integrate.py: automated wave integration (XO_PLAN section 7). Standard library only (python 3.9).

Steps (one output line each; the last line is PASS or FAIL with the reason; exit code 0 = PASS):
  1 policy      read squad results, apply the mutation-gate policy -> clean / hold sets
  2 candidate   create the candidate branch from the PR head in the given worktree
  3 merge       merge each squad branch in order; SPLIT.jsonl conflicts auto-resolved (merge3_jsonl), others stop
  4 holds       QC hold on rows of the hold set that are not already credited
  5 checks      register checks (normalize, validate --strict, vendor text, evidence summary)
  6 verify      push to kernel verification (kb/kv.sh push) and wait (polling every 120 s, gh api only, 2 h limit)
  7 credit      kb/credit_pass.sh <run> <sha8> <outdir> <worktree>
  8 invariants  lost == 0, gained == clean set, held credited == 0, all jobs success, PR head unchanged
  9 push        ONLY with --push and all invariants true: push the candidate to the PR branch, fast-forward main checkout
 10 log         one entry in COORD_STATE.md and one line in USAGE_LEDGER.md

Default is --dry-run: nothing is ever pushed. --stage runs steps 1-5 only.
"""
import argparse
import datetime
import json
import os
import re
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.realpath(__file__))
sys.path.insert(0, HERE)
from xo_common import (branch_qc, gate_decision, git, git_out, load_gates, load_jsonl, register_checks, row_gate_files,  # noqa: E402
                       run)

S_DEFAULT = os.environ.get("S", "/tmp/claude-0/s/776610869302/scratchpad")
REPO_SLUG = "mlegere9789-collab/miniature-pancake"
TRAILER = ""  # commit trailer text, read from --trailer-file (default $S/kb/commit_trailer.txt) in main()
GITID = ["-c", "user.name=Claude", "-c", "user.email=noreply@anthropic.com"]


class Fail(Exception):
    pass


def say(n, name, msg):
    print("[%s] %s: %s" % (n, name, msg), flush=True)


# ------------------------------------------------------------------------------------------------ 1 policy
def step_policy(a):
    raw = json.load(open(a.results))
    squads = a.squads.split(",") if a.squads else [x["squad"] for x in raw]
    by = {x["squad"]: x for x in raw}
    for s in squads:
        if s not in by:
            raise Fail("squad %s not in %s" % (s, a.results))
    clean, hold, why, res = [], [], {}, {}
    for s in squads:
        x = by[s]
        ref = a.branch_prefix + s
        if git(["rev-parse", "--verify", "-q", ref + "^{commit}"], a.repo)[0] != 0:
            raise Fail("branch %s not found (fetch first, or fix --branch-prefix)" % ref)
        mut, files = branch_qc(a.repo, a.base_commit, ref)
        for r in x["rows_ready"]:
            rid = r["id"]
            gfs, m = row_gate_files(rid, mut, files)
            ok, note = gate_decision(load_gates(a.repo, ref, gfs), m.get("own_mutants", 0), m.get("own_killed", 0))
            if r.get("review_reject"):
                ok, note = False, "independent reviewer REJECT: " + str(r.get("review_reject"))[:80]
            res[rid] = dict(squad=s, split=r.get("split_row", ""), note=note)
            (clean if ok else hold).append(rid)
            why[rid] = note
    pol = dict(clean=clean, hold=hold, why=why, res=res)
    os.makedirs(a.out_dir, exist_ok=True)
    json.dump(pol, open(os.path.join(a.out_dir, "policy.json"), "w"), indent=1)
    msg = "%d rows: clean %d, hold %d" % (len(res), len(clean), len(hold))
    if a.policy_expect:
        exp = json.load(open(a.policy_expect))
        if set(exp["clean"]) != set(clean) or set(exp["hold"]) != set(hold):
            raise Fail("policy differs from %s: clean-only-here %s, clean-only-there %s, hold-only-here %s, hold-only-there %s" % (
                a.policy_expect, sorted(set(clean) - set(exp["clean"]))[:5], sorted(set(exp["clean"]) - set(clean))[:5],
                sorted(set(hold) - set(exp["hold"]))[:5], sorted(set(exp["hold"]) - set(hold))[:5]))
        msg += " (identical to %s)" % os.path.basename(a.policy_expect)
    say(1, "policy", msg)
    return pol, squads


# ------------------------------------------------------------------------------------------------ 2 candidate
def step_candidate(a, squads):
    if not a.no_fetch:
        rc, out, err = git(["fetch", "origin", "--prune", "--quiet"], a.repo, timeout=900)
        if rc != 0:
            raise Fail("git fetch origin failed: %s" % (err or out).strip()[:200])
    pr = git_out(["rev-parse", "%s^{commit}" % a.pr_head], a.repo).strip()
    if not pr:
        raise Fail("PR head %s not found" % a.pr_head)
    wt = os.path.abspath(a.worktree)
    if os.path.isdir(os.path.join(wt, ".git")) or os.path.isfile(os.path.join(wt, ".git")):
        if git_out(["status", "--porcelain", "--untracked-files=no"], wt).strip():
            raise Fail("worktree %s has uncommitted changes" % wt)
        rc, out, err = git(["checkout", "-q", "-B", a.cand_branch, pr], wt)
    else:
        rc, out, err = git(["worktree", "add", "-q", "-b", a.cand_branch, wt, pr], a.repo)
        if rc != 0 and "already exists" in err:  # branch exists from an earlier run: reset it
            rc, out, err = git(["worktree", "add", "-q", "-B", a.cand_branch, wt, pr], a.repo)
    if rc != 0:
        raise Fail("cannot create candidate branch %s in %s: %s" % (a.cand_branch, wt, (err or out).strip()[:200]))
    say(2, "candidate", "%s = %s (PR head %s) in %s" % (a.cand_branch, pr[:8], a.pr_head, wt))
    return wt, pr


# ------------------------------------------------------------------------------------------------ 3 merge
def step_merge(a, wt, squads):
    for s in squads:
        ref = a.branch_prefix + s
        rc, out, err = git(GITID + ["merge", "--no-ff", "-m", "Merge remote-tracking branch '%s' into %s" % (ref, a.cand_branch)]
                           + (["-m", TRAILER] if TRAILER else []) + [ref], wt, timeout=900)
        if rc == 0:
            say(3, "merge", "%s merged cleanly" % ref)
            continue
        conf = git_out(["diff", "--name-only", "--diff-filter=U"], wt).split()
        cm = [c for c in conf if c.endswith("CMakeLists.txt") or (re.search(r"^parity/register/.*\.jsonl$", c) and not re.search(r"SPLIT\.jsonl$", c))]
        for c in cm:  # both sides only added source files to a list: keep both (the kernel build checks the result)
            import tempfile
            tmp = tempfile.mkdtemp()
            paths = []
            for n, nm in ((2, "ours"), (1, "base"), (3, "theirs")):
                rcs, so, se = git(["show", ":%d:%s" % (n, c)], wt)
                fp = os.path.join(tmp, nm)
                open(fp, "w", encoding="utf-8").write(so if rcs == 0 else "")
                paths.append(fp)
            rcm, mo, me = git(["merge-file", "-p", ("--union" if c.endswith("CMakeLists.txt") else "--theirs")] + paths, wt)
            if rcm < 0 or "<<<<<<<" in mo or not mo.strip():
                break
            open(os.path.join(wt, c), "w", encoding="utf-8").write(mo)
            git(["add", c], wt)
        conf = git_out(["diff", "--name-only", "--diff-filter=U"], wt).split() if cm else conf
        bad = [c for c in conf if not re.search(r"^parity/register/.*SPLIT\.jsonl$", c)]
        if (not conf and not cm) or bad:
            git(["merge", "--abort"], wt)
            raise Fail("merge of %s stopped: %s" % (ref, ("conflict in " + ", ".join(bad)) if bad else (err or out).strip()[:200]))
        for c in conf:
            rc2, o2, e2 = run([sys.executable, os.path.join(HERE, "merge3_jsonl.py"), c], cwd=wt, timeout=300)
            if rc2 != 0:
                git(["merge", "--abort"], wt)
                raise Fail("merge of %s stopped: %s is not auto-resolvable: %s" % (ref, c, (o2 or e2).strip()[:200]))
            git(["add", c], wt)
        rc3, o3, e3 = git(GITID + ["commit", "--no-edit"], wt)
        if rc3 != 0:
            git(["merge", "--abort"], wt)
            raise Fail("commit after resolving %s failed: %s" % (ref, (e3 or o3).strip()[:200]))
        say(3, "merge", "%s merged, auto-resolved %d SPLIT.jsonl conflict(s): %s" % (ref, len(conf), ", ".join(conf)))


# ------------------------------------------------------------------------------------------------ 4b lift
def step_lift(a, wt, pol, prev_ids):
    """Clean rows that carry an earlier QC hold marker (-FULLSCOPE acceptance entry) get the marker removed."""
    clean = set(pol["clean"]) - set(prev_ids)
    lifted = []
    for f in git_out(["ls-files", "parity/register"], wt).split():
        if not f.endswith(".jsonl"):
            continue
        path = os.path.join(wt, f)
        lines = open(path, encoding="utf-8").read().split("\n")
        ch = False
        for i, line in enumerate(lines):
            if not line.startswith("{") or "-FULLSCOPE" not in line:
                continue
            try:
                row = json.loads(line)
            except Exception:
                continue
            if row.get("id") in clean:
                acc = [x for x in row.get("acceptance", []) if not str(x.get("test_id", "")).endswith("-FULLSCOPE")]
                if len(acc) != len(row.get("acceptance", [])):
                    row["acceptance"] = acc
                    lines[i] = json.dumps(row)
                    lifted.append(row["id"]); ch = True
        if ch:
            open(path, "w", encoding="utf-8").write("\n".join(lines))
    if lifted:
        git(["add", "parity/register"], wt)
        rc, out, err = git(GITID + ["commit", "-q", "-m", "%s: lift the QC hold from %d rows that passed independent re-review" % (a.wave_label.capitalize(), len(lifted))]
                           + (["-m", TRAILER] if TRAILER else []), wt)
        if rc != 0:
            raise Fail("lift commit failed: %s" % (err or out).strip()[:200])
    say(4, "lift", "removed the hold marker from %d clean row(s)" % len(lifted))
    return lifted


# ------------------------------------------------------------------------------------------------ 4 holds
def step_holds(a, wt, pol, prev_ids):
    applied, skipped = [], []
    where = {}
    for f in git_out(["ls-files", "parity/register"], wt).split():
        if not f.endswith(".jsonl"):
            continue
        for i, line in enumerate(open(os.path.join(wt, f), encoding="utf-8").read().split("\n")):
            m = re.match(r'\{"id": "([^"]+)"', line)
            if m:
                where[m.group(1)] = (f, i)
            elif line.startswith("{"):
                try:
                    where[json.loads(line)["id"]] = (f, i)
                except Exception:
                    pass
    todo = {}
    for rid in pol["hold"]:
        if rid in prev_ids:
            skipped.append(rid)
        elif rid not in where:
            raise Fail("hold row %s is not in the Register" % rid)
        else:
            applied.append(rid)
            todo.setdefault(where[rid][0], []).append((where[rid][1], rid))
    for f, items in todo.items():
        path = os.path.join(wt, f)
        lines = open(path, encoding="utf-8").read().split("\n")
        for i, rid in items:
            row = json.loads(lines[i])
            tid = "T-" + (rid[3:] if rid.startswith("D8-") else rid) + "-FULLSCOPE"
            if any(x.get("test_id") == tid for x in row.get("acceptance", [])):
                continue
            row.setdefault("acceptance", []).append({
                "test_id": tid, "corpus": "QC hold: %s gate below the 90 percent raw kill rate" % a.wave_label,
                "tolerance": {"class": "BEHAVIOURAL", "threshold": "hold lifted by the XO after QC"}})
            lines[i] = json.dumps(row)
        open(path, "w", encoding="utf-8").write("\n".join(lines))
    if applied and git_out(["status", "--porcelain", "parity/register"], wt).strip():
        git(["add", "parity/register"], wt)
        rc, out, err = git(GITID + ["commit", "-q", "-m", "%s: hold %d rows below the 90 percent raw gate" % (a.wave_label.capitalize(), len(applied))]
                           + (["-m", TRAILER] if TRAILER else []), wt)
        if rc != 0:
            raise Fail("hold commit failed: %s" % (err or out).strip()[:200])
    say(4, "holds", "applied %d, left alone %d already-credited held row(s)%s" % (
        len(applied), len(skipped), (" (" + ", ".join(skipped[:5]) + ")") if skipped else ""))
    return applied


# ------------------------------------------------------------------------------------------------ 5 checks
def step_checks(wt):
    bad = [(n, t) for n, ok, t in register_checks(wt) if not ok]
    if bad:
        raise Fail("register check failed: %s: %s" % bad[0])
    say(5, "checks", "normalize, validate --strict, vendor text, evidence summary: all pass")


# ------------------------------------------------------------------------------------------------ 6 verify, 7 credit
def step_verify(a, wt):
    if a.verify_run:
        run_id, sha8 = a.verify_run, a.verify_sha
        say(6, "verify", "resuming run %s (%s)" % (run_id, sha8))
    else:
        label = re.sub(r"[^A-Za-z0-9_-]", "", a.label or a.cand_branch)
        rc, out, err = run(["bash", a.kv, "push", a.cand_branch, label], cwd=wt, timeout=900)
        m = re.search(r"run (\d+) \S+ ([0-9a-f]{8})", out)
        if rc != 0 or not m:
            raise Fail("kv.sh push did not print a run id: %s" % (out + err).strip()[-300:])
        run_id, sha8 = m.group(1), m.group(2)
        say(6, "verify", "pushed, run %s sha %s" % (run_id, sha8))
    deadline = time.time() + a.verify_timeout
    while True:
        rc, out, err = run(["gh", "api", "repos/%s/actions/runs/%s" % (REPO_SLUG, run_id), "--jq", "[.status,.conclusion]|@tsv"], timeout=120)
        st = out.strip().split("\t")
        if rc == 0 and st and st[0] == "completed":
            if len(st) < 2 or st[1] != "success":
                raise Fail("kernel verification run %s completed with conclusion %s" % (run_id, st[1] if len(st) > 1 else "?"))
            break
        if time.time() > deadline:
            raise Fail("kernel verification run %s not completed after %d s (last status %s)" % (run_id, a.verify_timeout, out.strip() or err.strip()[:100]))
        time.sleep(a.poll)
    say(6, "verify", "run %s completed: success" % run_id)
    return run_id, sha8


def step_credit(a, wt, run_id, sha8):
    outdir = os.path.join(a.out_dir, "credit")
    rc, out, err = run(["bash", a.credit_pass, run_id, sha8, outdir, wt], timeout=3600)
    if rc != 0 or not os.path.isfile(os.path.join(outdir, "credits.json")):
        raise Fail("credit_pass.sh failed: %s" % (out + err).strip()[-300:])
    say(7, "credit", "credits written to %s" % outdir)
    return outdir


# ------------------------------------------------------------------------------------------------ 8 invariants
def check_invariants(prev_ids, new_ids, clean, held_applied, jobs, expect_jobs, pr_before, pr_now):
    """Pure function. Returns (list of failure strings, list of info strings)."""
    fails, info = [], []
    lost = sorted(prev_ids - new_ids)
    clean = set(clean)
    expected_gain = clean - prev_ids
    gained = new_ids - prev_ids
    if lost:
        fails.append("lost %d credited row(s): %s" % (len(lost), ", ".join(lost[:5])))
    if gained != expected_gain:
        extra, missing = sorted(gained - expected_gain), sorted(expected_gain - gained)
        fails.append("gained %d != clean set %d (credited but not clean: %s; clean but not credited: %s)" % (
            len(gained), len(expected_gain), ", ".join(extra[:5]) or "none", ", ".join(missing[:5]) or "none"))
    held_cred = sorted(set(held_applied) & new_ids)
    if held_cred:
        fails.append("%d held row(s) credited: %s" % (len(held_cred), ", ".join(held_cred[:5])))
    if jobs is None:
        fails.append("no jobs.tsv: cannot confirm that all kernel verification jobs succeeded")
    else:
        notok = [j for j in jobs if j[2] != "success"]
        if len(jobs) != expect_jobs:
            fails.append("%d jobs, expected %d" % (len(jobs), expect_jobs))
        if notok:
            fails.append("%d job(s) not success: %s" % (len(notok), ", ".join("%s=%s" % (j[1], j[2]) for j in notok[:4])))
    if pr_before is not None and pr_before != pr_now:
        fails.append("PR branch head moved since the candidate was created (%s -> %s)" % (pr_before[:8], (pr_now or "?")[:8]))
    info.append("prev %d, new %d, lost %d, gained %d, clean %d (%d already credited), held applied %d, held credited %d" % (
        len(prev_ids), len(new_ids), len(lost), len(gained), len(clean), len(clean & prev_ids), len(held_applied), len(held_cred)))
    return fails, info


def read_jobs(d):
    p = os.path.join(d, "jobs.tsv")
    if not os.path.isfile(p):
        return None
    return [l.rstrip("\n").split("\t") for l in open(p) if l.strip()]


def step_invariants(a, pol, held_applied, prev_ids, credit_dir, pr_before):
    new_ids = {r["id"] for r in load_jsonl(os.path.join(credit_dir, "credits.json"))}
    pr_now = None
    if pr_before is not None:
        if not a.no_fetch and a.pr_ref_remote:
            git(["fetch", "origin", a.pr_ref_remote, "--quiet"], a.repo, timeout=300)
        pr_now = git_out(["rev-parse", "%s^{commit}" % a.pr_head], a.repo).strip()
    fails, info = check_invariants(prev_ids, new_ids, pol["clean"], held_applied, read_jobs(credit_dir), a.expect_jobs, pr_before, pr_now)
    say(8, "invariants", info[0])
    if fails:
        for f in fails:
            say(8, "invariants", "VIOLATED: " + f)
        raise Fail("invariant violated: " + "; ".join(fails))
    say(8, "invariants", "lost 0, gained == clean set, held credited 0, %d jobs success%s" % (
        a.expect_jobs, ", PR head unchanged" if pr_before is not None else " (no candidate: PR head check n/a)"))
    return new_ids


# ------------------------------------------------------------------------------------------------ 9 push, 10 log
def step_push(a, wt):
    if not a.push:
        say(9, "push", "DRY-RUN: would run git push origin %s:claude/pdf-audit-i2bvwm and fast-forward %s (use --push)" % (a.cand_branch, a.main_checkout))
        return
    rc, out, err = git(["push", "origin", "%s:claude/pdf-audit-i2bvwm" % a.cand_branch], wt, timeout=900)
    if rc != 0:
        raise Fail("push to the PR branch failed (not a fast-forward, or network): %s" % (err or out).strip()[-300:])
    say(9, "push", "pushed %s to claude/pdf-audit-i2bvwm" % a.cand_branch)
    br = git_out(["rev-parse", "--abbrev-ref", "HEAD"], a.main_checkout).strip()
    if br != "claude/pdf-audit-i2bvwm":
        raise Fail("pushed, but the main checkout is on %s, not claude/pdf-audit-i2bvwm: not synced" % br)
    git(["fetch", "origin", "claude/pdf-audit-i2bvwm", "--quiet"], a.main_checkout, timeout=300)
    rc, out, err = git(["merge", "--ff-only", "origin/claude/pdf-audit-i2bvwm"], a.main_checkout)
    if rc != 0:
        raise Fail("pushed, but fast-forward of the main checkout failed: %s" % (err or out).strip()[-200:])
    say(9, "push", "main checkout %s fast-forwarded" % a.main_checkout)


LEDGER_HEADER = ("# Usage ledger\n\nOne line per batch. Tokens, tool calls and hours are supplied by the XO (unknown if not given).\n\n"
                 "| batch id | tokens | tool calls | hours | rows submitted | rows credited | tokens per credited row |\n"
                 "|---|---|---|---|---|---|---|\n")


def step_log(a, pol, submitted, credited, lines_for_state, status):
    toks = a.tokens
    per = "unknown"
    try:
        if toks not in (None, "unknown") and credited > 0:
            per = "%d" % (float(str(toks).replace(",", "").replace("k", "000")) / credited)
    except ValueError:
        per = "unknown"
    ledger_line = "| %s | %s | %s | %s | %d | %s | %s |" % (
        a.batch_id, toks or "unknown", a.tool_calls or "unknown", a.hours or "unknown", submitted,
        credited if credited is not None else "unknown", per)
    now = datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%d %H:%MZ")
    entry = "\n## %s integrate.py %s: %s\n%s\n" % (now, a.batch_id, status, "\n".join("- " + l for l in lines_for_state))
    if a.dry_run_logs_only:
        say(10, "log", "DRY-RUN (not written): ledger line %s" % ledger_line)
        return
    if not os.path.isfile(a.ledger_file):
        open(a.ledger_file, "w").write(LEDGER_HEADER)
    open(a.ledger_file, "a").write(ledger_line + "\n")
    open(a.state_file, "a").write(entry)
    say(10, "log", "appended to %s and %s" % (os.path.basename(a.state_file), os.path.basename(a.ledger_file)))


# ------------------------------------------------------------------------------------------------ main
def main():
    ap = argparse.ArgumentParser(description="Automated wave integration (dry-run by default).")
    ap.add_argument("--results", required=True, help="squad results JSON (list of dicts like w26_raw_full.json)")
    ap.add_argument("--base-commit", required=True, help="commit the squads branched from (for parity/qc diffs)")
    ap.add_argument("--branch-prefix", required=True, help="e.g. origin/w0-sq27-")
    ap.add_argument("--squads", default="", help="comma list, in merge order (default: order in the results file)")
    ap.add_argument("--worktree", help="worktree for the candidate branch (created if missing)")
    ap.add_argument("--cand-branch", default="cand-next")
    ap.add_argument("--pr-head", default="origin/claude/pdf-audit-i2bvwm")
    ap.add_argument("--repo", default="/home/user/miniature-pancake", help="repository holding the refs")
    ap.add_argument("--main-checkout", default="/home/user/miniature-pancake")
    ap.add_argument("--prev-credits", required=True, help="previous credits.json (JSONL)")
    ap.add_argument("--out-dir", required=True)
    ap.add_argument("--batch-id", default=None)
    ap.add_argument("--label", default=None, help="kv.sh label")
    ap.add_argument("--wave-label", default="this wave", help="text used in hold corpus and commit messages, e.g. 'wave 27'")
    ap.add_argument("--policy-expect", default=None, help="JSON with clean/hold lists the computed policy must equal")
    ap.add_argument("--stage", action="store_true", help="steps 1-5 only")
    ap.add_argument("--dry-run", action="store_true", default=True)
    ap.add_argument("--push", action="store_true", help="step 9: push to the PR branch if every invariant holds")
    ap.add_argument("--no-fetch", action="store_true")
    ap.add_argument("--check-invariants-only", action="store_true", help="steps 1 and 8 only, offline (needs --skip-verify)")
    ap.add_argument("--skip-verify", default=None, metavar="DIR", help="test switch: use DIR/credits.json (+jobs.tsv) instead of steps 6-7")
    ap.add_argument("--verify-run", default=None)
    ap.add_argument("--verify-sha", default=None)
    ap.add_argument("--expect-jobs", type=int, default=26)
    ap.add_argument("--poll", type=int, default=120)
    ap.add_argument("--verify-timeout", type=int, default=7200)
    ap.add_argument("--kv", default=os.path.join(S_DEFAULT, "kb", "kv.sh"))
    ap.add_argument("--credit-pass", default=os.path.join(S_DEFAULT, "kb", "credit_pass.sh"))
    ap.add_argument("--state-file", default=os.path.join(S_DEFAULT, "COORD_STATE.md"))
    ap.add_argument("--ledger-file", default=os.path.join(S_DEFAULT, "USAGE_LEDGER.md"))
    ap.add_argument("--write-logs", action="store_true", help="write step 10 even without --push (default: only with --push)")
    ap.add_argument("--trailer-file", default=os.path.join(S_DEFAULT, "kb", "commit_trailer.txt"),
                    help="text appended to the merge and hold commit messages (attribution lines); skipped if missing")
    ap.add_argument("--tokens", default=None)
    ap.add_argument("--tool-calls", default=None)
    ap.add_argument("--hours", default=None)
    a = ap.parse_args()
    for _n in ('out_dir', 'worktree', 'prev_credits', 'results', 'skip_verify', 'main_checkout'):
        if getattr(a, _n, None):
            setattr(a, _n, os.path.abspath(getattr(a, _n)))
    global TRAILER
    if os.path.isfile(a.trailer_file):
        TRAILER = open(a.trailer_file).read().strip()
    a.pr_ref_remote = a.pr_head[len("origin/"):] if a.pr_head.startswith("origin/") else None
    a.batch_id = a.batch_id or re.sub(r"[^A-Za-z0-9_-]", "", a.branch_prefix.split("/")[-1].rstrip("-")) or "batch"
    a.dry_run_logs_only = not (a.push or a.write_logs)
    mode = "check-invariants-only" if a.check_invariants_only else "stage (steps 1-5)" if a.stage else \
        "PUSH" if a.push else "dry-run"
    print("integrate: batch %s, mode %s, squads from %s" % (a.batch_id, mode, a.results), flush=True)
    state = []
    if a.push and a.skip_verify:
        print("FAIL: --push with --skip-verify is refused: nothing unverified is ever pushed")
        return 1
    if a.push and (a.stage or a.check_invariants_only):
        print("FAIL: --push cannot be combined with --stage or --check-invariants-only")
        return 1
    if not a.check_invariants_only and not a.worktree:
        print("FAIL: --worktree is required")
        return 1
    try:
        prev_ids = {r["id"] for r in load_jsonl(a.prev_credits)}
        pol, squads = step_policy(a)
        submitted = len(pol["clean"]) + len(pol["hold"])
        state.append("policy: %d submitted, clean %d, hold %d" % (submitted, len(pol["clean"]), len(pol["hold"])))
        if a.check_invariants_only:
            if not a.skip_verify:
                raise Fail("--check-invariants-only needs --skip-verify DIR")
            held = [h for h in pol["hold"] if h not in prev_ids]
            step_invariants(a, pol, held, prev_ids, a.skip_verify, None)
            print("PASS: invariants hold (offline check)")
            return 0
        wt, pr = step_candidate(a, squads)
        step_merge(a, wt, squads)
        held = step_holds(a, wt, pol, prev_ids)
        step_lift(a, wt, pol, prev_ids)
        step_checks(wt)
        cand_sha = git_out(["rev-parse", "--short=8", "HEAD"], wt).strip()
        state.append("candidate %s = %s on PR head %s; checks pass" % (a.cand_branch, cand_sha, pr[:8]))
        if a.stage:
            print("PASS: stage complete, candidate %s at %s (steps 6-10 not run)" % (a.cand_branch, cand_sha))
            return 0
        if a.skip_verify:
            credit_dir = a.skip_verify
            say(6, "verify", "SKIPPED (--skip-verify %s): test switch, nothing pushed to kernel verification" % credit_dir)
            say(7, "credit", "SKIPPED: using %s/credits.json" % credit_dir)
        else:
            run_id, sha8 = step_verify(a, wt)
            credit_dir = step_credit(a, wt, run_id, sha8)
            state.append("kverify run %s (%s)" % (run_id, sha8))
        new_ids = step_invariants(a, pol, held, prev_ids, credit_dir, pr)
        credited = len(new_ids - prev_ids)
        state.append("credited %d of %d submitted; invariants hold" % (credited, submitted))
        step_push(a, wt)
        step_log(a, pol, submitted, credited, state, "PASS" if a.push else "PASS (dry-run)")
        print("PASS: %s" % ("pushed and synced" if a.push else "dry-run complete, nothing pushed"))
        return 0
    except Fail as e:
        print("FAIL: %s" % e)
        try:
            state.append("FAIL: %s" % e)
            if a.push:
                step_log(a, None, 0, None, state, "FAIL")
        except Exception:
            pass
        return 1
    except Exception as e:  # fail closed on anything unexpected
        print("FAIL: unexpected error %s: %s" % (type(e).__name__, e))
        return 1


if __name__ == "__main__":
    sys.exit(main())
