import json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from census_tools import *

# name -> (statement, superiority, factory, corpus line)
SPEC = {
 "Visual Settings Window": (
  "Dino 8 provides a visual settings window that gathers the look and render controls of a scene, such as sky, image, quality and output, in grouped tabs that act on the live view.",
  "Match the grouped-tab panel but make it searchable by setting name, show each control's default and changed state, and apply every change live without a restart.",
  "ux-access-i18n", "open the panel, change one control in each group and confirm the live view updates and each group can be found by search"),
 "Visual Settings Presets": (
  "Dino 8 provides named presets of visual settings that can be saved from the current state, then loaded, renamed and deleted.",
  "Match saving and loading named presets and also let a preset cover only one group, such as sky or image, so applying it does not overwrite the others.",
  "render-anim", "save a preset, change five settings, load the preset and confirm all five return to the saved values"),
 "Reset Visual Settings": (
  "Dino 8 provides a reset command that returns all visual settings, or one chosen group of them, to their defaults.",
  "Match the one-click reset and add per-group and per-control reset with undo, so one bad experiment never costs the other tuned settings.",
  "render-anim", "change settings in two groups, reset one group, confirm only that group returns to defaults and undo restores it"),
 "Home View": (
  "Dino 8 provides a home view command that returns the camera to the starting view of the host model.",
  "Match the one-click return to the starting view, restoring camera position, direction and field of view exactly, and give it a key binding.",
  "render-anim", "move the camera away, run home view, confirm position, direction and field of view equal the starting values"),
 "Mouse Sensitivity": (
  "Dino 8 provides a mouse sensitivity setting that scales how far the view turns for a given mouse movement.",
  "Match the single sensitivity slider and offer separate values for look, pan and zoom that are remembered per user between sessions.",
  "ux-access-i18n", "set sensitivity to half and double and confirm the turn angle for a fixed mouse movement scales by the same factor"),
 "Invert Mouse Y": (
  "Dino 8 provides an invert vertical look option that reverses the up and down direction of mouse looking.",
  "Match the option and apply it per input device, mouse and gamepad separately, remembering the choice per user.",
  "ux-access-i18n", "enable invert, move the mouse up and confirm the view pitches down; disable and confirm it pitches up"),
 "Help Overlay": (
  "Dino 8 provides an on-screen overlay that lists the current keyboard and mouse controls for navigating the scene.",
  "Match the quick reference overlay but build it from the live key bindings so rebound keys show correctly, and let the user search it.",
  "ux-access-i18n", "rebind one navigation key, open the overlay and confirm it shows the new binding"),
 "Hide UI": (
  "Dino 8 provides a command that hides all on-screen controls in the render window so that only the image remains.",
  "Match the one-key toggle that clears the screen for presenting and guarantee the hidden state never changes what exports contain.",
  "ux-access-i18n", "toggle the interface off, confirm no controls draw, export an image and confirm it equals one made with the interface on"),
 "Interface Language": (
  "Dino 8 provides an interface language setting that switches every menu, dialog and tool tip of the render window to the chosen language.",
  "Match the language choice and apply it immediately without a restart, with the full interface and tool tips translated.",
  "ux-access-i18n", "switch among three languages and confirm all visible strings change with no restart and none stay in the old language"),
 "Chaos Account Sign-in": (
  "Dino 8 provides a sign-in step that ties the user's licence to an account so a seat can be activated on a computer.",
  "Match account-based activation and keep working offline for a grace period, so an unreachable licence service never locks the user out mid-project.",
  "collab-cloud", "activate a seat, disconnect the network, reopen a project and confirm work continues within the grace period"),
 "Material Editor": (
  "Dino 8 provides a material editor window that lists the project materials and shows each material's editable properties beside a live preview.",
  "Match the dedicated editor and keep its list synchronised with the host model, with search, filter and undo for every edit.",
  "render-anim", "open the editor on a ten-material project, edit one property and confirm the view and preview update and undo reverts it"),
 "Material Type": (
  "Dino 8 provides a material type selector that switches a material between shading models such as standard, glass, water, foliage, grass and self-illuminated.",
  "Match the type switch and keep shared values, such as colour and texture, when the type changes so no work is lost.",
  "render-anim", "switch one material through each type and confirm the surface responds as that type and shared values persist"),
 "Transparency Amount": (
  "Dino 8 provides a transparency amount control that makes a standard material partly see-through by a chosen fraction.",
  "Match the amount slider and make partial transparency physically consistent with shadows and reflections instead of a simple fade.",
  "render-anim", "set transparency to 0, 0.5 and 1 on a plane in front of a pattern and confirm the visible pattern contrast scales with the amount"),
 "Texture Offset": (
  "Dino 8 provides a texture offset setting that slides the image over a surface along its two axes.",
  "Match the offset values in real-world units, with a drag handle in the view, and keep the offset when scale or rotation changes.",
  "render-anim", "offset a tiled texture by a known distance and confirm a known feature moves by that distance"),
 "Material Picker": (
  "Dino 8 provides a material picker that selects a material by clicking a surface that uses it in the 3D view.",
  "Match click-to-pick and also show every object that shares the picked material, so the right material is edited at once.",
  "render-anim", "click three surfaces with different materials and confirm the editor selects each matching material"),
 "Material Search": (
  "Dino 8 provides a search box in the material editor that filters the material list by name as the user types.",
  "Match name filtering and extend it to filter by type and by use in the current view.",
  "ux-access-i18n", "type part of a name in a 200-material project and confirm only matching materials remain listed"),
 "General Settings Window": (
  "Dino 8 provides a general settings window for program-wide options such as interface language, navigation controls and graphics adapter, kept separate from per-scene visual settings.",
  "Match the separate program-wide dialog and keep every option searchable, with a reset to defaults and an export of the user's settings.",
  "ux-access-i18n", "change one option in each section, restart and confirm the values are kept and per-scene settings are unaffected"),
}

gaps = [json.loads(l) for l in open(os.path.join(ROOT, 'gaps.jsonl'))]
gaps = [g for g in gaps if not g.get('uncertain')]
names = [g['name'] for g in gaps]
assert set(names) == set(SPEC), (set(names) ^ set(SPEC))
out = []
for i, g in enumerate(gaps, 1):
    st, sup, fac, corp = SPEC[g['name']]
    rid = f"D8-ENSCAPE-CENSUS-{i:04d}"
    row = {
     "id": rid,
     "program": ["enscape"],
     "statement": st,
     "source": {"kind": g['kind'], "ref": g['name'], "doc": "recalled from memory; census agent, needs Observer confirmation"},
     "tier_now": "None",
     "target": "Strong",
     "superiority": sup,
     "acceptance": [{"test_id": f"T-{rid}", "corpus": f"corpus/census/enscape/census-{i:04d}: {corp}", "tolerance": {"class": "BEHAVIOURAL"}}],
     "budget_ref": None,
     "factory": fac,
     "domain": "CENSUS",
     "alias_of": None,
     "status": "open",
     "evidence": None,
     "notes": f"CENSUS: recalled from memory, not from vendor text; needs Observer enumeration. Category: {g['category']}. class=BEHAVIOURAL.",
    }
    out.append(row)
p = os.path.join(REPO, 'parity/register/enscape/CENSUS.jsonl')
with open(p, 'w') as fh:
    for r in out:
        fh.write(json.dumps(r, ensure_ascii=False) + '\n')
print(len(out), 'rows ->', p)
