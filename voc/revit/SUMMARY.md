# Revit voice-of-customer summary

Branch w0-voc-revit, tip df2ea872. Replaces the BLOCKED status note from the first attempt (removed with git rm). SUMMARY.md deliberately not created; the XO writes it.

## Counts
- Pain points: 63 (voc/revit/pain.jsonl). Long-requested features: 47 (requests.jsonl). UI and ease-of-use findings: 31 (ui.jsonl): 14 hated, 12 mixed, 5 loved (loved items are reviewer-level praise only).
- Register rows added: 141 (parity/register/revit/PAIN.jsonl 63, REQ.jsonl 47, UX.jsonl 31), ids D8-REVIT-PAIN-0001..0063, D8-REVIT-REQ-0001..0047, D8-REVIT-UX-0001..0031. `validate_register.py --strict`: 0 errors, 0 warnings over 11,202 rows.
- Searches: 54 of the 58 allowed, none refused. Distinct source domains: 36 (forums.autodesk.com, autodesk.com and help.autodesk.com, g2.com, capterra.com, trustradius.com, archinect.com, aecmag.com, enr.com, archpaper.com, architosh.com, architectmagazine.com, community.graphisoft.com, forums.sketchup.com, discourse.mcneel.com, github.com, forums.augi.com, dynamobim primer, pugetsystems.com, nobledesktop.com, Arkance, ImagineIT, others).
- Method: snippets only, thread bodies not opened (every register note says so and "needs Observer confirmation"). Every source URL appeared in a search result. Summaries are own words, 40 words or fewer, no quotes, no user names.

## Themes, most evidence first
1. Performance on large and linked models (very-common, severity 5): navigation, view switching and regeneration lag; open time is the sum of links; most work runs on one core; no built-in profiler (Autodesk's own advice starts with reading journal files). Threads span 2017 to 2025.
2. Collaboration and file health: sync with central slows or restarts under concurrency and over WAN; elements stay checked out after close; design-option editing locks the whole option; cloud publish fails or times out; corrupt files need manual recovery.
3. Release quality and compatibility: 2025 and 2026 regressions (parameters not updating, global parameters, renderer link), upgrade hangs, no save to an older version (very-common), add-ins and Dynamo packages break across releases.
4. Documentation tooling: schedules (conditional formats, calculated values), tags (no auto-overlap avoidance, no angle snap), view templates and filters (one change touches every template; no filters on links), legends, dimensions, PDF and DWG export settings.
5. Modelling gaps: stairs (10 years of ideas), railings, sloped walls (Autodesk declined for the roadmap), curved curtain walls, join geometry, rebar detailing, MEP auto-routing with vague failures, toposolid editing and import limits, freeform and Rhino geometry arriving as meshes or failing.
6. Interop: IFC export drops elements and property sets, IFC import loses data, DWG export mapping, Dynamo memory and package breakage.
7. UI and ease of use: crowded ribbon that cannot be customised or have drop-down commands hidden, 2024 light theme called less readable, dark theme incomplete (ribbon gray, weak contrast), selection called hard, modal family types editor, generic warnings, fuzzy icons on 4K, project browser crowded (tabs shipped in 2025.2 after about 9 years), steep learning curve (trainers cite up to a year from AutoCAD).
8. Platform and price: no native macOS build (idea ranked first with 3,452 votes in a Feb 2021 Autodesk snapshot, thread from 2016), 32 GB RAM class hardware, subscription cost up to 70 percent in four years per the 2020 open letter, Autodesk's 2020 admission of underinvestment, LT edition restrictions.

## Long-requested items with a vote signal (Autodesk blog snapshots)
Revit for Mac 3,452 votes (Feb 2021, #1); fill-pattern rethink 1,627 (#2); tabbed project browser 881 (#6, shipped 2025.2); auto spell check 797 (tied #9/#10). 2D PDF printing (1,291) and Measure in 3D (1,120) shipped in the 2022 and 2023 releases and are recorded as UI findings, not requests. Shipping status of the other requests is unconfirmed beyond the snippets and each request row says so.

## What users like (UI findings, loved)
Single connected model (a change updates plans, elevations and schedules together), shared single-file teamwork, built-in automation through visual scripting and the API. Evidence is review-site level only.

## Thin evidence and caveats
- reddit and thread bodies were unavailable; vote counts are only visible in the two Autodesk blog snapshots.
- Thin: Dynamo and API, built-in rendering quality, phasing, materials, MEP and structure beyond rebar and routing, TrustRadius and Capterra cons (placeholder text), positive UI findings.
- Three or four items rest on idea-board titles only (dated look, multi-curve sweep paths, sync-queue ordering); they are marked in their register notes or summaries.
- years_open is set only where a dated anchor exists and is null otherwise.
- No padding to the 100, 60 and 60 caps: items were merged where they described one problem.
