#!/usr/bin/env python3
"""Turn census/sketchup/gaps.jsonl into Parity Register rows (parity/register/sketchup/CENSUS.jsonl).

Items whose note says "uncertain" are never turned into rows (the compare script already
leaves them out of gaps.jsonl; this script checks again).

Run from the repository root:  python3 census/sketchup/make_rows.py
"""
import json
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
GAPS = os.path.join(ROOT, "census", "sketchup", "gaps.jsonl")
OUT = os.path.join(ROOT, "parity", "register", "sketchup", "CENSUS.jsonl")

KIND_WORD = {
    "command": "command",
    "tool": "tool",
    "feature": "feature",
    "setting": "setting",
    "modifier": "modifier key",
    "component": "Ruby API class",
    "editor": "panel or dialog",
    "operator": "formula function",
    "constraint": "constraint",
    "node": "node",
}

# (category prefix, factory, group key, superiority sentence). First match wins.
GROUPS = [
    ("SketchUp > File menu", "interop-migration", "file",
     "Opens and saves with continuous journaling, resumable cloud saves and a visible recovery list so no file command can lose work."),
    ("SketchUp > Edit menu", "direct-modeling", "edit-menu",
     "Every edit is atomic and fully undoable, and hide, lock and group state stay separate explicit controls that say why an object is shown or hidden."),
    ("SketchUp > View menu", "render-anim", "view-menu",
     "Display toggles show their state in one place, apply per scene without surprise and never alter geometry."),
    ("SketchUp > Camera menu", "direct-modeling", "camera",
     "Navigation has top priority on the render thread, offers remappable mouse presets and shows interactive hints on first use."),
    ("SketchUp > Camera tools", "direct-modeling", "camera",
     "Navigation has top priority on the render thread, offers remappable mouse presets and shows interactive hints on first use."),
    ("SketchUp > Draw", "direct-modeling", "draw",
     "Drawing previews the result live, labels the active snap and accepts a typed value with a visible cue and fixed label."),
    ("SketchUp > Select tool", "direct-modeling", "select",
     "Selection selects exactly the object under the cursor, can pick through any nesting level and all instances of a definition in one command."),
    ("SketchUp > Paint Bucket", "render-anim", "paint",
     "Painting previews the affected faces before the click and keeps a material browser with true-aspect previews."),
    ("SketchUp > Eraser", "direct-modeling", "eraser",
     "Erase, hide and soften are separate explicit actions with a preview and one undo step each."),
    ("SketchUp > Edit tools", "direct-modeling", "edit-tools",
     "Modifier-key behaviour is shown on screen, previewed live, and each operation is atomic and fully undoable so a cancelled action restores the exact prior state."),
    ("SketchUp > Construction tools", "drafting-docs", "construction",
     "Dimensions and annotations stay associative to geometry, report their units clearly and guides are cleaned in one step."),
    ("SketchUp > Inference engine", "direct-modeling", "inference",
     "Snapping never drops a snap type during a session, names the active snap with a label and glyph and says why a lock is refused."),
    ("SketchUp > Entity Info", "ux-access-i18n", "inspector",
     "The inspector edits every property of a multi-selection at once and states why any object is shown, hidden or locked."),
    ("SketchUp > Model Info", "ux-access-i18n", "modelinfo",
     "Per-model settings live in one searchable panel, units are never silently changed and every change is one undo step."),
    ("SketchUp > Preferences", "ux-access-i18n", "prefs",
     "Preferences are searchable, migrate automatically across versions and can be reset one section at a time."),
    ("SketchUp > Welcome window", "ux-access-i18n", "welcome",
     "First-run guidance and templates are quick to reach and a simple workspace and a full-power workspace share one file."),
    ("SketchUp > Toolbars", "ux-access-i18n", "toolbars",
     "Toolbars are dockable, searchable and customisable by drag and drop, with a classic layout toggle kept across releases."),
    ("SketchUp > Status bar", "ux-access-i18n", "statusbar",
     "Prompts and numeric entry are always visible, with a labelled type-a-value cue and unit preview during every drawing action."),
    ("SketchUp > Tray panels", "ux-access-i18n", "tray",
     "Panels are collapsible, dockable, resizable and pinnable so the settings of the active tool are visible without scrolling."),
    ("SketchUp > Materials panel", "render-anim", "materials",
     "The material browser offers list and grid views, true-aspect previews, tidy collections and fast thumbnails for large textures."),
    ("SketchUp > Components panel", "direct-modeling", "components",
     "The component browser searches the open model by name, tag, material and attribute with instant results and one click to select all instances."),
    ("SketchUp > Styles panel", "render-anim", "styles",
     "Style edits apply live with an explicit modified indicator and one-click save or revert, and hand-drawn line styles are vector-based."),
    ("SketchUp > Scenes panel", "render-anim", "scenes",
     "A scene stores explicit per-property state with a visible difference from the live view, and playback runs on the GPU."),
    ("SketchUp > Shadows panel", "render-anim", "sun",
     "Sun and shadow settings are live, saved per scene and driven by one date, time and location model."),
    ("SketchUp > Fog panel", "render-anim", "sun",
     "Atmosphere settings are live, saved per scene and previewed in the viewport as they change."),
    ("SketchUp > Soften Edges panel", "direct-modeling", "soften",
     "Smoothing shows a live preview, never destroys the underlying edges and can be reverted in one step."),
    ("SketchUp > Tags panel", "direct-modeling", "tags",
     "Tags, folders and visibility stay separate explicit controls, with the per-scene state shown beside each tag."),
    ("SketchUp > Outliner", "direct-modeling", "outliner",
     "The outliner offers search, filters by tag, material and type, drag-and-drop with preview and a one-click show-only for any branch."),
    ("SketchUp > Instructor", "ux-access-i18n", "welcome",
     "Tool hints appear in context and progressively, without a manual."),
    ("SketchUp > Dynamic Components", "flow", "dc",
     "Parametric components run on a deterministic node graph with unit-independent parameters, tested functions and plain error messages."),
    ("SketchUp > Solid Tools", "kernel-geometry", "solids",
     "Solid operations work on any watertight shell, preserve tags, materials and attributes and say exactly why a result is not valid."),
    ("SketchUp > Sandbox", "analysis-site", "sandbox",
     "Terrain is built faithfully from contours and points with local, shape-aware sculpting that stays fast on large surfaces."),
    ("SketchUp > Import and Export", "interop-migration", "io",
     "Every import ends with a report listing converted and skipped entities, and every export validates the file before it leaves the program."),
    ("SketchUp > Print options", "drafting-docs", "print",
     "Printed output reproduces the on-screen drawing exactly, with a live preview of scale and page tiling."),
    ("SketchUp > Animation export", "render-anim", "animexport",
     "Animation frames export in parallel on the GPU and the export reports progress with a time estimate."),
    ("SketchUp > Legacy", "analysis-site", "legacy",
     "The superseded workflow is replaced by site import from selectable providers, and files made with the legacy path still open."),
    ("SketchUp > Cloud and platform", "collab-cloud", "cloud",
     "Accounts, cloud saves and extension stores share one sign-in, resume after failure and show a plain-language status."),
    ("SketchUp > Platform", "collab-cloud", "platform",
     "Every edition reads and writes the same file format, and a plan-limited tool is shown greyed out with the plan it needs."),
    ("SketchUp > Mac application menu", "ux-access-i18n", "mac",
     "The Mac build uses the same interface and shortcuts as Windows and follows platform conventions for application menus."),
    ("SketchUp > Help menu", "ux-access-i18n", "help",
     "Help, update and licence commands are reachable from command search and self-service account pages."),
    ("SketchUp > Window menu", "ux-access-i18n", "window",
     "Panels open from one searchable menu and their layout is stored per workspace."),
    ("SketchUp > Context menu", "direct-modeling", "context",
     "Context menus list only commands valid for the selection, are searchable and keep every action one undo step."),
    ("SketchUp > Tools menu", "direct-modeling", "toolsmenu",
     "Tools are reachable by command search in at most two actions."),
    ("Ruby API", "scripting-api-ai", "ruby",
     "The scripting interface is versioned and stable, runs each extension in an isolated host and migrates installed extensions on upgrade."),
    ("LayOut > Arrange menu", "drafting-docs", "layout-edit",
     "Sheet entities arrange, align and distribute with live preview and typed values, in one undo step."),
    ("LayOut > Auto-Text", "drafting-docs", "layout-fields",
     "Live fields for scale, page number, total sheets and date update as the sheet set changes."),
    ("LayOut > Document Setup", "drafting-docs", "layout-doc",
     "Sheet settings live in one dialog, apply live to every page and stay per document."),
    ("LayOut > Preferences", "drafting-docs", "layout-prefs",
     "Drafting preferences migrate across versions and can be searched and reset by section."),
    ("LayOut > Dimension Style panel", "drafting-docs", "layout-style",
     "Named dimension styles update every use at once, and dimensions work in any view and label whether they measure model or page units."),
    ("LayOut > Shape Style panel", "drafting-docs", "layout-style",
     "Named shape styles update every use at once, with line weight, colour and linetype per object, tag or material."),
    ("LayOut > Text Style panel", "drafting-docs", "layout-style",
     "Named text and paragraph styles with columns, indents and bullets update every use at once."),
    ("LayOut > Layers panel", "drafting-docs", "layout-layers",
     "Layers and per-page visibility are explicit controls with a clear shared-layer indicator."),
    ("LayOut > Entities", "drafting-docs", "layout-viewport",
     "Viewports refresh in the background from cached geometry, carry per-viewport tag visibility and reproduce vector, raster and hybrid output exactly."),
    ("LayOut > Export", "drafting-docs", "layout-export",
     "Sheets export in parallel with streamed output and reproduce the on-screen drawing exactly in vector, raster and hybrid modes."),
    ("LayOut > Import", "drafting-docs", "layout-import",
     "Imported drawings arrive as editable vectors, text and images with a report of anything converted or skipped."),
    ("LayOut", "drafting-docs", "layout",
     "The sheet editor stays live-linked to the model in one window and one file, and never stalls on modal dialogs."),
    ("Style Builder", "render-anim", "stylebuilder",
     "The stroke engine is integrated in the main application, vector-based and carried unchanged into sheet output."),
]

DOC = "recalled from memory; census agent, needs Observer confirmation"


def group_for(category):
    for prefix, factory, key, sup in GROUPS:
        if category.startswith(prefix):
            return factory, key, sup
    raise SystemExit("no group for category %r" % category)


def main():
    gaps = [json.loads(l) for l in open(GAPS) if l.strip()]
    rows = []
    for i, g in enumerate(gaps, 1):
        if "uncertain" in g["note"].lower():
            continue
        factory, key, sup = group_for(g["category"])
        rid = "D8-SKETCHUP-CENSUS-%04d" % (len(rows) + 1)
        note = g["note"].rstrip(".")
        row = {
            "id": rid,
            "program": ["sketchup"],
            "statement": "Dino 8 provides %s (%s, %s) that does this: %s." % (
                g["name"], KIND_WORD[g["kind"]], g["category"], note),
            "source": {"kind": g["kind"], "ref": g["name"], "doc": DOC},
            "tier_now": "None",
            "target": "Strong",
            "superiority": sup,
            "acceptance": [{
                "test_id": "T-" + rid,
                "corpus": "golden/sketchup/census/" + key,
                "tolerance": {
                    "class": "BEHAVIOURAL",
                    "behaviour": "observable result matches SketchUp once the Observer has enumerated the item",
                },
            }],
            "budget_ref": None,
            "factory": factory,
            "domain": "CENSUS",
            "alias_of": None,
            "status": "open",
            "evidence": None,
            "notes": "CENSUS: recalled from memory, not from vendor text; needs Observer enumeration. Category: %s." % g["category"],
        }
        rows.append(row)
    with open(OUT, "w") as fh:
        for r in rows:
            fh.write(json.dumps(r, ensure_ascii=False) + "\n")
    print("rows written:", len(rows))


if __name__ == "__main__":
    sys.exit(main())
