# Rhino 8 fresh observation (2026-12-31), Observer side

Build 8.36.26296.17001 (Educational licence), Windows 11, NVIDIA GeForce RTX 5090 Laptop GPU (Rhino's own OpenGL page reports it). Started from scratch: none of the earlier sessions' results were used.
All files are under `parity/oracle/rhino/fresh/`. Numbers, flags and identifiers only (command names, option NAMES, public API names). Menu labels, dialog titles and Options-page labels were read on this machine and are NOT in the repo.

## What was done and what it produced

| Area | Method | Result |
|---|---|---|
| Every command (1,181 names from Rhino's own command list) | Each run against fixed fixtures (curves, solid, 2 solids, surface, mesh, point, SubD) with 12 input recipes; watchdog presses Escape or closes dialogs; records objects added/removed/modified by type with length/area/volume sums, document-table changes, whether it waited for input, dialogs opened | `commands_effect_sweep.jsonl`: 1,181 records. 1,116 run, 65 skipped by safety rule (file, network, exit, settings, Enscape), 4 crashed Rhino (recorded as such: DownloadLibraryTextures, IncrementalSave, ToggleFloatingViewport, CopyLinkedBlockDefinition). 145 commands changed geometry under the standard inputs |
| Every command's prompts | Step through each command's prompts in 5 selection contexts, feeding standard inputs; per prompt records the option NAMES offered, whether a numeric default is shown and its value, final object-count change | `commands_prompt_walk.jsonl`: 1,181 records (76 skipped by safety rule). 539 commands expose command-line options; 886 distinct option names (`option_name_frequency.json`) |
| File formats | Export the same model to 60 extensions, re-import into a clean document, record bytes and re-imported counts, areas, volumes, bounding box | `file_io_roundtrip.jsonl`: 56 formats written, 4 not written; per-format what survives |
| Menu bar | Every leaf item of the menu bar invoked once through its menu command id in the open Rhino window; records the command identifier it ran, dialog kind, object-count change | `menu_item_commands.jsonl`: 946 distinct menu ids (of 964 leaf items; some share ids), 753 ran a command, 79 opened a dialog, 78 skipped by safety rule. Structure: 1,258 entries, 117 submenus, depth 3 |
| Settings surface | Rhino Options and Document Properties dialogs: all 167 pages read through the accessibility interface (value, checkbox and radio states) | `options_defaults_digest.jsonl`: 167 pages, 276 settings with default values, no labels |
| Public API | Reflection over the 24 Rhino assemblies loaded in the session (RhinoCommon, Rhino.UI, Eto, Rhino Python host, Grasshopper SDK) | `api_surface.jsonl.gz`: 5,413 public types (1,409 in RhinoCommon), 56,794 members with signatures |

Also physically exercised in the owner's Rhino window with mouse and keyboard: Curve menu and submenus opened, Circle drawn through the menu, Options dialog opened and read, command line driven.

## Addendum (second pass, skipped and crashing commands)
* **Second full pass of the command sweep** (`commands_effect_sweep_pass2.jsonl`, separate Rhino settings scheme): 1,181 of 1,181 commands compared; 1,044 identical, 137 differ in some recipe field (mostly whether a waiting command returned before the escape), and **23 differ in geometry results** and are quarantined as non-deterministic: MeshOutline, Point, Silhouette, Paste, Rotate, Show, SimplifyCrv, SubDCone, SubDPlane, SubDivide, Torus, Make2D, UVEditor, Arc, Bounce, ExtrudeCrv, OffsetMultiple, Picture, Points, QuadRemesh, Radiate, RebuildCrvNonUniform, TruncatedPyramid. The same 4 commands crashed Rhino in both passes (DownloadLibraryTextures, IncrementalSave, ToggleFloatingViewport, CopyLinkedBlockDefinition), so those crashes are reproducible. Details in `sweep_notes.json`.
* **Previously skipped commands**, run in an isolated settings scheme (`commands_forced_run.jsonl`): 57 commands (file, script, Grasshopper-window, settings and Enscape-plug-in commands). 50 ran, 22 changed something under the standard inputs, 8 opened dialogs (AttachGHSData, ExportRuiFile, GrasshopperDeveloperSettings, GrasshopperIgnorePlugin, New, Open, Options, Toolbar). **Five more reproducible crashes** (recipe in brackets): About (r01), GrasshopperLoadOneByOne (r01), IncrementalSave (r04), RunPythonScript (r02), ToggleFloatingViewport (r02); CopyLinkedBlockDefinition hangs on r03 every time.
* **Still not run, by design (12):** Exit, Help, Login, Logout, OpenURL, PackageManager, Tutorials, WebBrowser, and four Enscape cloud commands (feedback, asset-library page, uploads, user area): they quit the program, open vendor web pages or need a vendor sign-in. Recorded as Unknowns.

## Addendum 2 (richer recipes and second passes)
* **Extended recipes** (`commands_effect_sweep_recipes13-20.jsonl`): eight more input recipes (two crossing curves, circle plus surface, box plus sphere, mesh plus curve, joined polysurface, everything selected, typed polygon points, typed numbers). 452 commands had an effect under them, and **315 commands showed a geometry effect they did not show in the first twelve recipes** (together with the first sweep's 145, most geometry-producing commands are now covered).
* **Second pass of the prompt walk** (`commands_prompt_walk_pass2.jsonl`): the set of option names a command offers is identical in both passes for 1,143 of 1,181 commands (96.8%); the order and number of prompt stages recorded differs for 347 (it depends on keystroke timing), and object-count changes differ for 122. The 38 commands whose option-name sets differ are in `second_pass_summary.json`.
* **Second pass of the file formats** (`file_io_roundtrip_pass2.jsonl`): 57 of 60 formats give identical written flags and re-import summaries; pdf, svg (vector exports depend on the current view) and xyz differ.
* **Second pass of the menu walk** (`menu_item_commands_pass2.jsonl`, isolated settings scheme, crash markers): 946 menu ids in common with the first pass; of the 752 that ran a command in both, 713 ran the same first command (94.8%); 0 menu items crashed or exited Rhino.

## Limits, stated plainly
* Menu items and commands were run by script, not each by a person clicking: 1,181 commands and 946 menu ids cannot be clicked one by one in a session. The command runner and menu command ids are the same paths a click takes.
* The standard inputs are generic. `ran: 0` or no change means "did nothing with these inputs", not "does nothing". Commands that need specific geometry (sweeps with rails, networks, Booleans of curved solids, many SubD and mesh editors) need purpose-built cases.
* The command sweep now has two passes (see addendum); the prompt walk, menu walk and file formats ran once.
* 65 commands (54 run later, see addendum) and 76 prompt-walk commands were skipped for safety (they save, open, export, print, exit, open vendor web pages or change the owner's saved settings). The file-format sweep covers export and import with scripted paths.
* Toolbar buttons were not mapped one by one; each runs a command that is in the sweep.
* Phase D (disassembly of Rhino) was NOT performed (decision D2 stands). "How it is coded" is covered at the public API and observed-behaviour level only.
* Rhino's saved settings were backed up before the sweeps (`C:\Dino8Observer\work\settings_backup`); several instances of Rhino ran on this machine, and some commands may have changed the owner's Rhino settings or the open document.

## Reproduce
Scripts are Observer tooling on this machine (`C:\Dino8Observer\fresh`), not part of the repo.
