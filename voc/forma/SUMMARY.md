## Autodesk Forma (formerly Spacemaker): voice-of-customer summary

Branch `w0-voc-forma`, tip `b710c97f`, worktree `/tmp/claude-0/s/182825443961/scratchpad/w/voc-forma`. The task text named `voc-KEY`; this is the forma worktree. 58 of the 58 allowed searches were used. Only search snippets were available, so no thread body was opened, and every register note says so.

**Delivered**
- `voc/forma/pain.jsonl`: 28 items.
- `voc/forma/requests.jsonl`: 20 items.
- `voc/forma/ui.jsonl`: 11 items.
- Register rows: 59 added in `parity/register/forma/PAIN.jsonl`, `REQ.jsonl` and `UX.jsonl` (ids D8-FORMA-PAIN/REQ/UX-NNNN).
- `python3 parity/tools/validate_register.py --strict` reports 11120 rows, 0 errors, 0 warnings.
- The old BLOCKED `voc/forma/SUMMARY.md` was removed with `git rm`. No new SUMMARY.md was created.
- 125 distinct source URLs across 12 domains: forums.autodesk.com, blogs.autodesk.com, www.autodesk.com, aps.autodesk.com, community.esri.com, community.graphisoft.com, resources.imaginit.com, www.cad-notes.com, www.cadforum.cz, www.engineering.com, www.g2.com, www.capterra.com.

**Biggest clusters**
1. **Revit and Rhino interop.** The largest cluster, with 7 geolocation threads alone.
   - Revit transfer: geometry and unit loss, a survey point that is overwritten or lands in the wrong place, streets and property lines not transferring, add-in re-download prompts after updates, and over an hour to import a complex mesh.
   - Revit to Forma: masses arrive as generic meshes that cannot become typed buildings, and "Update Proposal" can fail.
   - Rhino plugin: crashes when pushing layers, no support for Rhino 8 that was still reported unfixed in 2025, and only the top two layer levels are honoured.
2. **Analysis trust and gaps.**
   - Detailed wind runs fail with no useful cause.
   - NEN 8100 is only partly supported, and the fast-analysis legend had a threshold typo.
   - Detailed runs take up to about 20 minutes.
   - Noise covers roads only, with no rail or industrial sources and no maximum or night levels. Imported streets often lack traffic counts, and analysis was limited to a drawn circle.
   - Daylight has no statistics and floor plans are ignored.
   - Classic Spacemaker analyses (view, obstruction angle, train noise) were dropped.
3. **Context and terrain data.**
   - Coverage and quality vary by country.
   - Open-map building heights default to 3 m per level.
   - Only a terrain pad is available, not full terrain editing.
   - The working boundary is limited, and a whole district or lakefront is out of scope.
4. **Spacemaker legacy.** Explore and Generate were missing for about two years, and the classic tool was retired before the new one had parity.
5. **Results, export and presentation.**
   - Unit-size colours cannot be changed.
   - The legend cannot be restyled.
   - A wind export showed a stale image against reset settings.
   - There is no Excel export of statistics.
   - The API gives raw results only for sun and noise.
6. **Naming and migration.** "Forma" now spans the design tool, a data platform and renamed construction products, and migration breakage was reported on the construction side.

**Thin or flagged areas**
- **UI evidence is thin.** No independent review of the design-tool interface surfaced. The only UI evidence is forum friction threads, and the two review-site items (one loved, one mixed) describe the construction platform now branded Forma, not the design tool. They are marked as such.
- **No pricing complaints.** None were found for Forma Site Design. The one licensing item is a seat and role error thread.
- **No Reddit or LinkedIn results.**
- **No independent accuracy validation.** No benchmark of the wind, noise, sun or daylight analyses surfaced, only forum reports of failures and gaps.
- **Weak, title-level items.** The extension fullscreen request, per-floor API values and import preview items rest on thread titles or snippets alone. The zoning request rests on one user thread plus two partner extensions, which is an indirect signal.
- **Possibly shipped since.** Area-metric CSV export, the terrain pad, DWG export of building floor plans, a Civil 3D exchange and Site Automation may have shipped since the threads. Each such item says so in its notes and needs Observer confirmation.
- **years_open is null** for all items except two (Rhino 8, about 2 years; Explore and Generate, about 2 years).