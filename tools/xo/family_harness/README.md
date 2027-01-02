# Family test harness (P0-6)

One shared implementation, one generated data table with an **independent oracle**, one small C++ harness, and one
**registered test per Register row**. A family of N rows costs one generator and one harness, plus a few lines per row,
instead of N hand-written test files.

Rules that do not bend:

* Each row has its own registered test id (`extra::<Name>`), and that test passes only if that row's own clauses hold.
* Expected values come from outside the C++ under test: closed-form maths, a file-format reference, a published
  standard, computed by the Python generator. A test never computes its expected value with the function under test.
* Each row's statement is narrowed to exactly what its table cases pin, in your own words (no vendor text).
* Each clause has a tag `// clause: <row id> <clause id>` directly above the check that proves it (presubmit check 3).
* Tolerances are explicit per case (column in the table). Never widen one to make a test pass.

## What is in this directory

| file | role |
|---|---|
| `gen_dxf_entities.py` | the pilot family's oracle generator (python 3.9, stdlib only). `python3 tools/xo/family_harness/gen_dxf_entities.py` regenerates the three outputs byte-identically; `--check` fails if a committed output differs |
| `apply_register_pilot.py` | applies `pilot_rows.json` (statement, acceptance with corpus and tolerance object, one `P0-6 pilot` notes line) to the Register rows, touching nothing else |
| `make_manifest.py` | builds the presubmit manifest `pilot_batch.json` and the `parity/qc/` gate record from a mutation-gate JSON |
| `pilot_rows.json`, `pilot_batch.json` | generated Register edits and presubmit manifest of the pilot |

C++ side, in `dino8-kernel/tests/extra/`:

| file | role |
|---|---|
| `fam_harness.h` | generic: scratch files, byte comparison that names row, case and first differing byte, number comparison with a tolerance |
| `fam_dxf_types.h`, `fam_dxf_support.h` | the pilot family's data types and shared checks (one function per clause) |
| `data/fam_dxf_entities_data.h` | GENERATED table: per row and case the groups, the expected ASCII file, the expected binary file, the out-of-type probes, the tolerance |
| `fam_dxf_entities_tests.cpp` | GENERATED: one `D8_EXTRA_TEST(FamDxfEntityRow<nnnn>)` per row, with the clause tags above each check call |

The registry takes a plain function pointer per test, so there is no loop that registers tests at run time. The generator
writes one literal `D8_EXTRA_TEST(...)` per row (this is also what presubmit check 2 counts).

## Adding a family in under an hour

1. **Pick rows.** Same implementation, same kind of assertion, an oracle you can write outside C++ (a closed form, a file
   format, a published standard). Read each row's statement; drop rows that do not fit and note why. No GPU, vendor reference
   output, or UI.
2. **Copy `gen_dxf_entities.py`** to `gen_<family>.py` and replace: the template part (what a case is), the encoders
   (the oracle: pure Python, no calls into the repository), and the C++ literals it emits. Keep: deterministic output (no
   timestamps, sorted keys), the `--check` mode, the sanity pass that re-parses its own bytes, the per-row `pilot_rows.json`
   entry (id, test name, narrowed statement, corpus, tolerance object, notes line, clause list).
3. **Write the shared checks** `fam_<family>_support.h` using `fam_harness.h`. One function per clause, each taking a row
   and looping over its cases. A failing check must name the row id, the case label and what differed (the helpers do).
4. **Emit the tests**: each generated test body is the row's own cases only, with `// clause: <id> <cid>` above the call
   that proves clause `<cid>`. Test names must be unique across `tests/extra/`.
5. **Run it locally** (filtered): build the test binary, `DINO8_TEST_FILTER=<Prefix> <binary>`; every row must print `ok:`
   lines and no `FAILED:`. A fast loop that compiles only your test file, `test_registry.cpp`, a four-line main that calls
   `d8test::RunExtras()` and the one source file under test is described in the pilot report.
6. **Register**: `python3 tools/xo/family_harness/apply_register_pilot.py`, then `parity/tools/normalize_register.py`,
   `parity/tools/validate_register.py --strict`, `tools/check_vendor_text.py`.
7. **Gate at family level**: `mutgate2.py` (or `mutgate.py`) with `--filter @<file of all row test names>` and `--files` the
   shared implementation, `--max` at least 30 so at least 20 mutants compile; rate must be at least 90% raw. Then
   `make_manifest.py --gate <json>` and `tools/xo/presubmit.sh --manifest tools/xo/family_harness/pilot_batch.json`.
8. **Independence proof**: for three rows, show a one-line Python expression that reproduces an expected value from the
   closed form or the format reference (the reviewer recomputes three random values).

## What a family must not do

* Compute an expected value by calling the code under test (check 8 warns, the reviewer rejects).
* Reuse one row's pass as another row's pass: each row's test runs only its own cases, so a mutant that breaks only one
  row's records fails only that row.
* Claim more than the table pins: if the table covers the group stream of a record, say that, not "the entity round-trips".

## The pilot

Family: DXF entity records through `dino8::kernel::dxf::Write` and `Read` (`dino8-kernel/src/dxf_doc.cpp`), 25 rows
`D8-AUTOCAD-DWGFID-0123 ...0177` (3DFACE, ARC, CIRCLE, ELLIPSE, POINT, RAY, XLINE, SOLID, TRACE, TEXT, SHAPE, INSERT,
ATTRIB, TOLERANCE, VERTEX, LWPOLYLINE, SPLINE, MLINE, five DIMENSION kinds, polyface POLYLINE). Oracle: the DXF reference's
layout for the ASCII file (three-column codes, CR LF, `\U+XXXX` text for releases up to AC1018) and the binary file
(2-byte codes, little-endian numbers, NUL-terminated text), built with `struct.pack`. Five clauses per row: ASCII bytes,
binary bytes, ASCII read back, binary read back, out-of-type values refused with no file made.

Scope of the pilot credits: the 25 rows are checked through one entity-agnostic group codec (dxf_doc Write and Read) and differ only in the listed group codes; they do not claim entity geometry.
