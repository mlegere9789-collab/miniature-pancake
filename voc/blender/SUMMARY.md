# Blender: voice-of-customer summary

Research date 2026-12-04. Evidence: 54 web searches over 47 source domains; 84 pain points, 52 long-requested features, 43 UI and ease-of-use findings; 179 Register rows.
All items are summaries in our own words from search results and snippets (thread bodies were mostly not opened); every row is marked for Observer confirmation.

## Top themes
- No technical drawing sheets/dimensions/title blocks (sev 5, 6 sources, paid add-ons fill gap)
- Trimmed NURBS/CAD surface support missing so CAD models cannot be represented (sev 5, 5 years)
- Boolean fragility on non-manifold/CAD-exported meshes (sev 5, 11 years)
- No CAD-grade precision modeling: snapping (midpoint/perpendicular/intersection open since 2019), measure, constraint sketching, STEP/IGES
- Steep learning curve, hidden features, shortcut dependence (6 review/forum sources)
- Performance at scale: undo cost scales with scene, edit-mode memory, 20M+ polygon scenes
- UI freezes with unreliable cancel/no progress on long operations
- Add-ons break every major release (2.80, 4.0, 5.0)
- AMD HIP and Intel Arc GPU render crashes tied to driver versions
- Data safety and collaboration: single autosave, linked-library path breakage, unmergeable binary files
- Request: select-through decoupled from X-ray (600+ post devtalk thread)
- UI verdict mixed leaning hostile for newcomers: loved = rearrangeable workspaces, pie menus, add-on extensibility; hated = outliner, properties layout, icon consistency, search hiding operators, silent key conflicts, no accessibility modes

## Researcher notes, verdict and evidence limits
SUMMARY.md was NOT written: the Write tool refused it for this subagent (rule against report .md files), and I did not route around that; the XO should create voc/blender/SUMMARY.md from this text. Search coverage: 54 successful searches of the 70 cap; the shared 200-per-turn WebSearch budget was exhausted before the cap and the last 7 queries (laptop/numpad/tablet usability, HiDPI scaling, apply-modifier/apply-scale gotchas, render queue/farm, selection sets, numeric input/units, Node Wrangler/LoopTools-in-core) were refused, so those themes are unresearched. reddit.com is not accessible to the search tool, so Reddit threads are absent (blenderartists, devtalk, tracker, OSArch, G2/Capterra substituted). Thin or unresearched: fluid simulation, GPU compositor, USD/glTF import-export, macOS performance, Grease Pencil, weighted-normal/hard-surface shading, Python API documentation quality, extensions-platform migration (manual pages only, no complaints found). Single-source items (frequency rare): accessibility asks, Wayland gaps, several geometry-node requests (Mesh to Points outputs, node unification, mixed-curve display), text kerning, hair groom deflection and child hair, clipping-plane saving. Caveats: years_open is estimated from tracker ids/thread dates; within a multi-hit cluster the exact page behind a claim is approximate (all cited URLs were returned by search); a few supporting citations are Blender manual pages but every such item also has user-voice sources. SUMMARY content for the XO: Top pains = no drawing sheets/dimensions; no trimmed surfaces; boolean fragility; no CAD precision; learning curve and hidden features; undo/memory/large-scene performance; freezes and cancel; add-on breakage; AMD/Intel GPU crashes; weak autosave, link paths, unmergeable files. Top requests = select-through vs X-ray; midpoint/perpendicular/intersection snapping; STEP/IGES; measure/dimensions; section box with filled cut; constraint sketching; trim curves; layered texture painting; flow-aware retopology; geometry-node lists/closures. Design lessons = keep customisable workspaces and gestures but make pies/search visible; every command has menu path, search entry and shown shortcut; never block the UI, always show progress and working cancel; ship conflict-checked competitor keymaps and navigation presets; drawing, dimensions, sections, STEP and exact booleans in the base product; help generated from the live UI; accessibility modes from day one; delta undo, double-precision coordinates, journaled rolling autosave, mergeable files.
