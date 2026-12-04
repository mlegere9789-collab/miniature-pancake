# AutoCAD: voice-of-customer summary

Research date 2026-12-04. Evidence: 58 web searches, 335 distinct source URLs over 48 domains; 53 pain points, 19 long-requested features, 26 UI and ease-of-use findings; 98 Register rows (parity/register/autocad/PAIN.jsonl, REQ.jsonl, UX.jsonl), validate_register --strict 0 errors, 0 warnings. Branch w0-voc-autocad, commit 8833666461ac9db279ad0e3412e757cdc6c6eba5, not pushed.

All items are own-words summaries of search results and their snippets only (thread bodies were not opened; pages could not be fetched). No quotes, no user names. Every row's notes start "VOC: recalled-from-public-sources (snippets only), needs Observer confirmation" with frequency and severity. About 70 percent of sources are Autodesk Community forum threads; the rest are G2, Capterra, TrustRadius, CAD Nauseam, AUGI, CADTutor, trade reviews, app-store listings and reseller blogs. Vendor help pages and support articles were not used as sources.

## Top themes
1. Large or complex files are slow and the program is mostly single-core: laggy pan and zoom, slow xref load and save, slow publish and batch plot that gets worse with sheet count (pain 1-9). Multithreading asks run from 2015 to a 2023 r/AutoCAD post.
2. Stability: many AutoCAD 2026 crash and lock-up threads (7 URLs), 2025 launch and text-edit crashes, repeated Mac crash and freeze threads including Apple silicon and macOS Tahoe (pain 10-14).
3. Plot output does not match the layout: 14 threads on ignored plot styles, flattened PDF lineweights and different results from identical settings, plus annotation-scale and viewport confusion (pain 29, 33).
4. Cost and licensing: subscription called expensive on G2, Capterra and forums, 20 percent rise thread in 2025, perpetual-licence loss, sign-in and entitlement errors blocking launch, background Autodesk services using CPU (pain 20-24, 7).
5. 2D object fragility: multileaders (7 threads), dimension association, draw order and wipeouts (9 threads), hatch boundary freezes (8), dynamic block limits, and a long tail of unfixed bugs (a 2008 properties-pane issue) (pain 8, 34-38).
6. Interop: DWG version friction, missing fonts replaced silently and never embedded, PDF import, exploded dimensions from Revit and Creo, .NET 8 plug-in breakage in 2025 (pain 25-30).
7. Weak 3D and rendering: Boolean failures with bare error codes, section planes missing blocks and meshes, reviewers saying serious 3D disappoints, render noise (pain 31, 40-42, 43).
8. Platform and edition gaps: Mac feature gap, thin web and tablet apps (no hatch, linetype change or scaled print), LT limits, no confirmed native Windows on ARM.
9. Team file safety: two users can open and save the same drawing on a shared drive with no warning (12 threads); lingering locks.

## Top requests (never verified as shipped)
Classic workspace as a supported option (8+ threads 2014-2016); multithreaded file load and save; an AutoCAD ideas board with votes and replies (none exists in results; asked 2015 and 2024); native Windows on ARM; perpetual licence; flexible plans for occasional users; embedded fonts; in-use file warnings; 3D block constraints; drag-and-drop customisation; web and tablet drafting parity; AUGI wish-list items (polygon centre snap, lock draw order, multiple visibility sets, associative dimension side).

## UI and ease-of-use verdict
Mixed and polarised: 12 hated, 8 mixed, 6 loved. Loved: the command line and editable aliases (speed for experts), layers, properties and xref organisation, scriptability, industry-standard familiarity and DWG compatibility, activity log, a well-received 2026 release. Hated: ribbon and loss of the classic workspace, steep learning curve and unclear command prompts, blurry bitmap icons on 4K and wrong scaling on a second monitor, commands moving between releases, clunky customisation manager, a plot dialog whose interacting switches make output unpredictable, bare error messages, repeated sign-in prompts. Overall: powerful and familiar for experts, hostile to beginners, and visibly aged in polish.

## Design lessons for Dino 8
Keep the command line plus aliases and add a browsable palette so beginners can see options; offer classic, ribbon and command-first layouts; vector icons and per-monitor DPI; one print path for preview, printer and PDF with a live line-width preview; every error names the object, cause and next step; spatial-index drawing and background loading so size never decides speed; parallelise open, save, regen and publish; crash journal and atomic saves; offline licence that never blocks opening a file, with a perpetual option and capped renewals; embed fonts and report substitutions before replacing text; stable plug-in interface across releases; same command set on every OS; in-use file warnings and live co-editing; public idea and bug board with replies; complete offline help.

## Evidence limits and thin areas
- Snippets only: no thread body, review text or help page was opened, so reasons behind several items (for example the 'worst program for architecture' and 'why does AutoCAD still exist' threads) were not read and are flagged in the item text.
- Reddit was effectively unavailable: one mirror thread only; YouTube and G2 or Capterra full review text were not seen, only counts and summaries.
- Thin: collaboration, documentation (evidence from 2011-2013, nothing recent), loved-side UI (tip sites and headlines), newest release 2026.1 and later opinion, request vote counts (no AutoCAD ideas board).
- Old evidence: many threads are 2014-2019; years_open is an estimate from thread-id age and the item may have since changed. AUGI wish-list items (2011-2013) were not checked for later delivery.
- Review-site statistics seen only in snippets: G2 slow performance 33 reviews, 3D problems 35, learning curve 48, expensive 65; Capterra about 4.6 of 5 and an expensive-licensing complaint share; none re-verified.
- Several sources have a commercial interest (Parallels, ZWSOFT, Noble Desktop, Microvellum, reseller blogs, a data-recovery vendor); they back supporting points only.
- The git hooks bypass flag was not used; the first commit attempt was blocked by the permission system and redone as a plain commit. SUMMARY.md was not created (the XO writes it).