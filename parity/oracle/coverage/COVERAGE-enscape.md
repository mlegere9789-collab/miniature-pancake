# Coverage: Enscape 4.18.0.1529 inside Rhino 8 (updated 2026-12-30, session 3)

**Audit status: started, not finished.** Enscape runs in its own window beside Rhino. It was started with Rhino's own Enscape command and driven by screen automation (no public scripting exists).

## Rhino commands (11 of 11 listed; 1 run)
Rhino lists 11 Enscape commands. `EnscapeStartCommand` was run and works (opens the Enscape window and a welcome dialog). The other 10 (About, Feedback, Material Editor, Material Library, Asset Library Browser, General Settings, Uploads Manager, User Area, camera sync toggle, live updates toggle) were NOT run individually.

## Enscape window toolbar (26 icons)
| icons | what was seen | status |
|---|---|---|
| 1 to 8 | each opens its own side panel: Home/Help, Collaborative Annotation, BIM Information (empty: Rhino has no BIM data), View Management (empty list), Light Management (0 lights), Asset Library, Site Context (empty), Video Editor (needs two keyframes) | opened and read |
| 9 to 26 | by the first pass: some open a sign-in-required notice (they need a Chaos account: owner's credentials, not entered), one saves an image to a file dialog (screenshot export works without sign-in), one starts a panorama export, one opens a save dialog for a standalone executable, one is an Envision upsell, two are drop-down menus | partly seen; not all identified one by one |
| Visual settings (atmosphere, exposure, render style) | not reached: a save dialog left open by the standalone-export button kept blocking the later clicks in two sweeps | NOT observed |

## The 263-case kit
0 of 263 run. It needs the visual-settings panel (sun, exposure, light) which was not reached, plus image export (the screenshot export works) and the statistics analyser.

## Blockers recorded
* Features gated by a Chaos sign-in: owner only.
* The standalone-export button opens a modal file dialog that must be cancelled through its own Cancel button (Escape does not close it); the driver `rhino/rh.py` has `cancel_dialogs()` for it, but the toolbar-position map for icons 9 to 26 still needs correcting.

## Added later in session 3
* Visual Settings window (opened with the eye icon) has 5 tabs; control counts per tab (sliders, combos, checks, edit boxes) are in `enscape_visual_settings_controls.json` (numbers only). Its sliders have text boxes and can be set through UI Automation, so exposure, field of view and sky settings can be entered exactly.
* Image export: clicking the capture icon from the automated driver did not open a save dialog in the last attempt (a SketchUp window had taken focus); not working yet. 0 of 263 cases run.
