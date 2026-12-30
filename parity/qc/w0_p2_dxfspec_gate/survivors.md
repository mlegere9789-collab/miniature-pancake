# Gate of the dxfspec family (seed 83 for dxf_objects.cpp at commit f6e1c509, seed 73 for the dxf_doc.cpp helpers, seed 59 for the others)

Every candidate mutant of every executed line of each file was run (per-line cap 9, no sampling: the tried count equals the candidate count minus the mutants the
compiler rejects). Claimed code: `dino8-kernel/src/dxf_objects.cpp` (all of it), `dino8-kernel/src/dxf_xref.cpp` (all of it). Relied-on helpers, gated with the family
tests plus the existing handle and structure tests of the document layer: `dxf_doc.cpp` lines 387-433 (KindOfGroupCode, IsKnownVersion, SectionExistsIn) and 646-652
(SplitRecords), and `dxf_handles.cpp` lines 26-40 (ParseHandle).

Results: dxf_xref.cpp 415 killed, 0 survived, 17 do not compile; dxf_handles.cpp 47 killed, 0 survived; dxf_doc.cpp 269 killed, 13 survived (all equivalent, below);
dxf_objects.cpp see the gate JSON (its survivors are listed here).

## Survivors, all equivalent

dxf_objects.cpp, CivilFromDays (year and month search, lines 575 to 586):
* `lo = 1` to `lo = -1` or `lo = 0`: the search finds the largest year whose first day is not after the day count; years below 1 are never that year for a day
  count in the years 1 to 9999 (the only ones the function is called with), so a lower start gives the same year.
* `hi = 9999` to `hi = 10000`: same argument from above, the answer is never above 9999.
* `mid = (lo + hi + 1) / 2` to `(lo + hi + 2) / 2`: any mid in (lo, hi] keeps the search invariant (answer in [lo, hi]) and terminates, so the result is the same.
* `m = 12` to `m = 13`: the first day of month 13 is the first day of the next year, which is after the day count, so the loop steps down to 12 at once.

dxf_doc.cpp, KindOfGroupCode (12 lower bounds and the final return): each `c >= N - 1` mutant adds only the top code of the preceding range, which an earlier `if` of the
chain has already returned for, so the result is unchanged (the ranges are ascending and do not overlap); `return {}` is `ValueKind{}`, which is `Undefined`, the value
returned by the original.

Nothing is called equivalent without one of these arguments. Earlier tuning runs (seeds 51, 53, 55, 57, 59, 61) found survivors that were closed by changing the code or
the table: error strings of the object code removed (a `return {}` form of every refusal was equivalent), uninitialised-looking temporaries moved into helpers, the
`count_mode` and `kind` integers turned into enums, a stale-output check for out-parameters, direct normalisation cases, month-length and Julian-date cases (every month
end, leap rules, 260 pseudo-random dates in both directions), the whole group-code value type table, GUID digit boundaries, and numbers that start with 9.
