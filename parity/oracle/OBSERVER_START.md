# Observer start, today (one page, for the owner)

Goal: the Observer produces golden numbers for Rhino corpus B (1,044 new cases) and Enscape Phase B images, from your licensed copies. The Observer writes **no implementation code**; decompiler output, notes and images never leave your computer (CLEANROOM.md v2, G0_BLANKET.md). Everything below is in branch `w0-observer-pack`.

## 1. Questions only you can answer (the Observer will not guess)
1. **Enscape licence for the Rhino host**: is your Enscape licence valid for the Rhino 8 plug-in on this computer? (Yes/No. Read the Chaos terms once: there is no public API, we use only the normal image export.)
2. **GPU model** (exact name and driver, from Device Manager). Timing and memory numbers are recorded against it.
3. **Screen automation**: may the Observer click through the Enscape export dialog (yes/no)? Default **no**: you export each image by hand when `run_enscape_here.py` asks (`AUTOMATION = False`). If yes, you type the name of the export command yourself into `ENSCAPE_EXPORT_COMMAND`; nothing vendor-specific is stored in the repo.
4. **Credentials** (GitHub, Autodesk, Chaos, Graphisoft, Trimble): typed only by you. The Observer never types, reads or stores them.
5. Rhino's licence is an Educational licence (OBSERVER_DECISIONS.md): decide whether that is acceptable for this use.

## 2. Paste into the local session (Claude Code on your computer)
> You are the OBSERVER (dirty side). Run: `git fetch origin w0-observer-pack` and check it out in a fresh worktree. Read `parity/oracle/SCOPE.md`, `G0_BLANKET.md`, `rhino/CLEANROOM.md`, `OBSERVER_START.md`. Obey the firewall: you write no Dino 8 implementation code; no decompiler output, notes, screenshots or images go into the repository; only numbers/flags in `golden/*.jsonl` (Rhino) and statistics records (Enscape) may be committed, on a branch named `observer-<date>`, nothing else pushed. Do the steps of OBSERVER_START.md section 3 in order. If a runner call fails, fix only the public RhinoCommon call (decision D6) and say what you changed in the commit message. Ask me only the questions in section 1 of OBSERVER_START.md.

## 3. Run order
**Rhino (about 1 hour, no one needs to watch):**
1. In Rhino 8, Script Editor, Python 3: open `parity/oracle/rhino/run_here_b.py`, set `REPO`, leave `LIMIT = 5`, run. Expect `wrote 5 golden records` and `runner defects: 0`. A line `RUNNER DEFECT <id>` means a wrong public-API call in `run_rhino_b.py`: fix that call only and re-run. (Corpus A needs no re-run: its 200 golden records exist.)
2. Second smoke: set `LIMIT = 0` and `PER_OP = True`, then run: the first case of each of the ~50 operations. Every `RUNNER DEFECT` line is a wrong public-API call to fix (decision D6); repeat until `runner defects: 0`. Then set `PER_OP = False`. Delete the `-smoke` files before committing.
3. Set `LIMIT = 0` and run: full pass 1, then pass 2 into the temp folder; the script prints how many records differ between the passes (those are quarantined, G5, not averaged) and how many are runner defects. Run the **full corpus twice** (two separate launches, so the two golden files come from two Rhino sessions if possible) and keep both under `parity/oracle/rhino/golden/` as `rhino8b-<build>-<date>.jsonl` (and `-second.jsonl`).
4. Check: `python3 -I parity/oracle/rhino/compare_b.py --cases parity/oracle/rhino/cases_b.jsonl --golden "parity/oracle/rhino/golden/rhino8b-*.jsonl" --check-golden` must say `0 rejected`.

**Enscape (needs you at the screen the first time):**
1. `python3 parity/oracle/enscape/gen_scenes.py --write-ies D:\d8_enscape_ies` writes the photometric files (our own numbers, public text format). Images go to `D:\d8_enscape_images`, **outside the repository** (`.gitignore` also blocks image files).
2. Open a NEW empty Rhino document. In `run_enscape_here.py` set `REPO`, `IMAGE_DIR`, `ENSCAPE_BUILD` (the version string you read in the program), keep `LIMIT = 3` and `AUTOMATION = False`. Run. For each scene the console lists **MANUAL SETTINGS** (sun date/time/latitude, exposure, light intensity, photometric file, GI settings...): you enter them in Enscape's own UI, then export the requested images with the file names shown. OWNER-SUPERVISED: the first 3 scenes are done with you watching.
3. If the smoke works, set `LIMIT = 0` (or `ONLY = "ENS-EXP,ENS-FOV"` family by family). Each scene has 5 frames per camera for the run-to-run spread.
4. `python3 -I parity/oracle/enscape/analyse_enscape.py --images D:\d8_enscape_images --out parity/oracle/enscape/golden/enscape-<build>-<date>.jsonl --build "<version>"` writes statistics only. It refuses an image folder inside a git tree.
5. Report which settings the program does not expose, and the GPU model, in the commit message.

## 4. Where things go
| What | Where |
|---|---|
| Rhino golden, pass 1 and 2 | `parity/oracle/rhino/golden/rhino8b-<build>-<date>[-second].jsonl` |
| Enscape statistics | `parity/oracle/enscape/golden/enscape-<build>-<date>.jsonl` |
| Behaviour statements (our words, each citing case ids) | `parity/oracle/<program>/specs/*.md` |
| Images, IES files, Rhino documents | your computer only, never committed |
| Branch | `observer-<date>`; no other branch |

## 5. Self-checks that need no vendor program (run any time)
`python3 -I parity/oracle/rhino/test_compare_b.py` and `python3 -I parity/oracle/enscape/test_analyse_enscape.py` (both end with every line `ok`).

## 6. Status of the Dino 8 side (for the coordinator)
`extra::OracleRhinoB` (kernel test, `DINO8_TEST_FILTER=OracleRhinoB`) runs `cases_b.jsonl`; `fetch_dino_results.py --set b` turns the CI log into `dino_results_b.jsonl`. Operations without a kernel route answer `UnsupportedOperation` (listed in `dino8-kernel/tests/extra/oracle_rhino_b_ops.h`). **No Register row is claimed**: a row is credited only after golden exists and a named CI test passes.
