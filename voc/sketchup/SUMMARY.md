# SketchUp (Trimble): voice-of-customer summary, first pass plus deepen pass

Research date 2026-12-04. Whole picture: 63 pain points, 40 long-requested features, 40 UI and ease-of-use findings, 143 Parity Register rows (89 added in the deepen pass), strict validation 0 errors. Evidence: 9 searches in the first pass and 57 in the deepen pass (66 in all), across 27 distinct domains (forums.sketchup.com dominates, then SketchUcation, Trimble's own community board, G2, Capterra, TrustRadius, Software Advice, Trustpilot, trade and training blogs, books). Every item is a summary in our own words from search results and snippets only (thread bodies not opened, vendor help pages not used as evidence); every register row is marked for Observer confirmation. New rows: D8-SKETCHUP-PAIN-0033..0063, REQ-0013..0040, UX-0111..0140 (UX numbering continues after 0101..0110 because 0001..0018 are taken).

## Top themes
- Pricing and licensing: subscription-only sales ended the perpetual licence (9 sources, about 6 years of anger), yearly price rises, a bundle sold as Windows-only, per-person seats with no floating pool and little admin control, and slow or missing replies on refunds, cancellation and billing.
- Performance and stability: lag as groups, instances and entourage grow, faster hardware that does not cure it (modelling is largely single-core, sheet rendering underuses cores and GPU), crashes, autosave and recovery that fail after crashes (severity 5, data loss), push-pull and undo faults, a newer graphics engine that slows over a session, and releases that regress (a 2027 sheet-app tag toggle took two minutes where the prior release was instant).
- The documentation app (LayOut): unstable, slow with large models, shallow for architectural drafting, unreliable dimensions, section cuts limited to one flat colour with no hatch or poche, vector PDF export artefacts and slow, huge files, awful text editing, and a long tail of years-old open requests.
- Extension dependence: everyday tools (bevel, weld, parametric parts, subdivision) exist only as add-ons, add-ons break on upgrades, the browser and tablet editions cannot run any, and the developer review queue now takes weeks.
- Interop and site data: DWG import drops splines and small geometry, IFC export is called immature and has produced corrupt files, point-cloud imports fail or lose points, site imagery is low resolution or missing, and contour terrain skips data.
- Platform parity: slow Mac and Apple Silicon sessions, persistent Mac interface glitches, an ageing OpenGL base, high-DPI icons that draw tiny, a tablet app judged unfit for serious client work.
- Geometry quality: solids that refuse curved or unexplained non-solid shapes, facet-built curves, near-coplanar faces that split into triangles, textures that stretch because there is no real UV editor.

## Top ten pains (by weight of evidence and severity)
1. Subscription-only sales and no perpetual licence (very-common, severity 5).
2. Lag with many groups and instances, unhelped by hardware (very-common, 5).
3. Autosave and recovery failing after crashes, losing hours of work (common, 5).
4. Extensions failing, vanishing or crashing across upgrades (very-common, 4).
5. Slow Mac and Apple Silicon sessions (very-common, 4).
6. The documentation app: unstable, slow, shallow, with years-old open bugs (common, 4).
7. Solid operations failing on curved or unexplained non-solid geometry (common, 4).
8. Felt stagnation: years of fixes, few new features, no public roadmap (very-common, 4).
9. Weak data exchange: IFC export, DWG import, point clouds (common, 3 to 4).
10. Yearly price rises on top of paid add-ons for everyday tools (common, 4).

## Long requests the vendor has not shipped (40)
Native bevel, fillet and weld; walls, doors, windows and stairs as core tools; true arcs and curves; built-in subdivision modelling; a built-in physically based real-time renderer; live multi-user editing; curated extension bundles; solids that keep components and tags; select-all-instances and selection through nesting; reload and replace that update every copy; proxy substitution of heavy objects; numeric re-editing of drawn shapes; dashed and custom linetypes; per-object and per-tag line weight and style; hatch tied to materials and tags; section cuts assignable per sheet viewport; native tables, schedules, auto-text, named text styles and 2D fillet on sheets; more dimension types; per-viewport tag visibility on sheets; a scripting interface for the sheet app; PDF import, greyscale viewports, ruler toggle, spell check and global font replacement; extension or native-tool parity in the browser and tablet editions; STEP and IGES import; coloured meshing from point clouds; a dark theme; component search inside the open model; a snapping off-switch; higher-resolution, view-consistent generative images; multi-core and GPU use in sheets; richer animation. Several are 8 to 12 years old; most signals are forum threads, with one community survey (571 responses) ranking sheet-app optimisation, a bevel tool and architectural tools as the top three.

## User-friendliness verdict
Easy to begin, harder to live with. Loved: the simple core and quick concept modelling (push-pull, typed sizes, guided snapping, components that update everywhere, the shared asset library, a large community and extension ecosystem). Mixed: the tablet app, learning curve for advanced work, sticky geometry that merges unless grouped, the measurements box that newcomers do not know to type into, regional-format traps, outliner and tags that do not behave like layers, and interface churn between releases. Hated: bulky trays and scrolling, removed toolbar customisation in the 2026 sheet app, icon and materials-browser changes, thin shortcut customisation, a navigation scheme that differs from other CAD, tiny high-DPI icons, Mac glitches, styles that do not stick, sheet text editing and selection, and unreliable sheet dimensions. Learnability is the strength; speed, stability, polish, data safety and upgrade continuity are the weaknesses.

## Design lessons for Dino 8
- Keep the first ten minutes as simple as this program and reveal depth in one click, with a classic-mode switch whenever the interface changes.
- Hard speed budget: 60 fps on 5 million triangles, instancing and proxy substitution, all cores and the GPU used, flat frame time over an 8-hour session.
- Never lose work: continuous journal, recovery prompt every time, rolling versions, atomic and fully undoable operations.
- One program for model and sheets: live linked, with correct dimensions in any view, hatch and poche from materials, exact vector export, named styles, tables and fields.
- Exact geometry: true curves, watertight scale-independent solids that explain refusals, real UV editor, honest tolerances.
- Stable, sandboxed extension model that runs in desktop, browser and tablet; native versions of the most-wanted add-on tools; a fast, transparent store review.
- Perpetual and modular licensing, published prices, floating and named seats, self-service cancel and refund, a public voted roadmap with a status for every request.
- Full Mac and Windows parity on a modern graphics API, vector icons that scale per monitor, remappable navigation presets, deep shortcut editing, dark and high-contrast themes.

## Evidence limits
Snippets only; thread bodies were never opened and the vendor's help pages were deliberately not used as evidence. Review-site pros and cons are auto-grouped summaries with small counts. Some sources are trainers, training sellers or competitors and are marked as weaker. Years-open values are estimates from the oldest source thread. Some forum threads date from 2014 to 2019 and may describe issues since fixed; native STEP and IGES status is unconfirmed. Thin or untouched: Reddit (no results), accessibility, API wish lists, Style Builder, Live Components, the generative image feature, VR and mixed reality, animation.