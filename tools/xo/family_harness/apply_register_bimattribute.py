#!/usr/bin/env python3
"""Applies the bimattribute rows to the Register: narrowed statement, acceptance (registered test id, corpus, tolerance), one 'P2 bimattribute' notes
line, and appends one open remainder row per narrowed row (D8-ARCHICAD-SPLITB-7201.., D8-REVIT-SPLITB-7201..) to the SPLIT.jsonl of the program.
Idempotent.  Also writes tools/xo/family_harness/bimattribute_rows.json (consumed by make_manifest_bimattribute.py).  Run from anywhere; then
parity/tools/normalize_register.py and validate_register.py --strict."""
import glob
import json
import os
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen_bimattribute as gen  # noqa: E402

gen.build()
N = {k: len(v) for k, v in gen.ROWS.items()}
T = "tests/extra/fam_bimattribute_tests.cpp"
NOTE = "P2 bimattribute 2026-12-30: table-driven test (" + T + ", tables from tools/xo/family_harness/gen_bimattribute.py); statement narrowed to the model the table pins; "
EXACT = {"class": "EXACT", "threshold": "result lines equal as text"}
NUM = {"class": "NUMERIC", "threshold": "relative 1e-12 with an absolute floor of 1e-12 on every value; flags and counts exact"}

ROWS = []


def row(id_, test, statement, corpus, tol, notes, clauses, rem):
    ROWS.append({"id": "D8-" + id_, "test": "extra::" + test, "statement": statement, "corpus": corpus, "tolerance": tol, "notes": notes,
                 "clauses": clauses, "rem": rem})


row("ARCHICAD-ATTRIB-0001", "BimAttrLayersFallback",
    "A layer table always holds the undeletable fallback layer first; a layer is added only under a name that is not empty and not in use, each element is on exactly one layer (assigning it again moves it, an empty layer name means the fallback layer, an unknown layer or an empty element name is refused), deleting a layer moves its elements to the fallback layer, the fallback layer and unknown layers cannot be deleted, and every layer carries a shown flag and a locked flag (new layers are shown and unlocked) that can be set per layer and are refused for an unknown layer.",
    "%d command scripts on a layer table (adding duplicates and empty names, moving and misassigning elements, deleting layers with elements on them, setting the flags, creation order after deletions); expected result lines from a dict-based model in the generator." % N["layers_basic"], EXACT,
    "the three-dimensional display mode, the intersection group number and the optional name extension of a layer stay outside the claim.",
    [("c1", "a layer is added only under a name that is not empty and not in use, after the fallback layer, in creation order"),
     ("c2", "an element is on exactly one layer: assigning again moves it, an empty layer name means the fallback layer, an unknown layer or an empty element is refused"),
     ("c3", "deleting a layer moves its elements to the fallback layer; the fallback layer and unknown layers cannot be deleted"),
     ("c4", "shown and locked flags are set per layer, start shown and unlocked, and an unknown layer is refused")],
    "the shaded-or-wireframe three-dimensional display mode of a layer, the intersection group number, the optional name extension and the layer dialog itself")
row("ARCHICAD-ATTRIB-0002", "BimAttrLayerCombinations",
    "A named layer combination stores the shown and locked state of every layer at the moment it is stored and applying it restores those states; a layer created after the combination was stored keeps its state when the combination is applied, a layer deleted after storing is dropped from the combination (a layer of the same name created later keeps its own state), storing under a name already used overwrites the stored combination, and applying an unknown name or storing an empty name is refused.",
    "%d command scripts (store and apply, later layers, deleted layers, overwriting, unknown and empty names, two combinations, the fallback layer in a combination); expected lines from the dict-based model in the generator." % N["layers_combo"], EXACT,
    "the three-dimensional display mode in a combination, applying a combination to a view and storing the chosen combination with every view stay outside the claim.",
    [("c1", "storing records the shown and locked state of every layer and applying restores them"),
     ("c2", "layers created after storing keep their state when the combination is applied"),
     ("c3", "a layer deleted after storing is dropped from the combination"),
     ("c4", "storing under a used name overwrites, applying an unknown name and storing an empty name are refused")],
    "the three-dimensional display mode per layer in a combination, applying a combination to the current view and storing the chosen combination with every view")
row("ARCHICAD-ATTRIB-0043", "BimAttrQuickLayerActions",
    "Quick layer actions act on the layers of the selected elements or on every other layer: hide, lock or unlock them, and one action toggles the shown flag of every layer; each action records an undo step, at most ten steps are kept (the eleventh drops the oldest), undo and redo restore the statuses before and after the action and are refused when there is nothing to undo or redo, and a new action clears the redo steps; elements that are unknown count as no selection.",
    "%d command scripts on a layer table with four layers (each of the seven actions on a selection of two elements, an unknown selection, an empty selection, undo and redo sequences, redo cleared by a new action, eleven actions with eleven undos, exactly ten steps, undo after a layer was added); expected lines from the generator model with a deque of at most ten steps." % N["layers_quick"], EXACT,
    "the toolbar itself, its buttons and the keyboard shortcuts stay outside the claim.",
    [("c1", "each of the seven actions changes exactly the layers of the selected elements, or all others, or toggles all"),
     ("c2", "undo and redo restore the statuses and are refused when no step is available"),
     ("c3", "only the last ten actions can be undone"),
     ("c4", "a new action clears the redo steps")],
    "the quick layers toolbar user interface, its buttons, and applying the actions to the selection of a view")
row("ARCHICAD-ATTRIB-0026", "BimAttrPurgeUnreferenced",
    "Purge lists, from a selection of attribute names, the attributes that nothing refers to (each once, in index order, unknown names ignored); the entries that are not unticked are removed and returned in index order; an attribute with a reference is never removed, purging creates no attribute, dropping the last reference makes an attribute purgeable, and the index of a purged attribute becomes free for the next one added.",
    "%d command scripts on an attribute store of four attributes and three referencing elements (candidates for several selections, purge with and without unticked entries, used attributes, unknown names, a reference moved away, index reuse); expected lines from the generator model." % N["attr_purge"], EXACT,
    "selection by folder and the purge dialog stay outside the claim.",
    [("c1", "the candidates are the unreferenced attributes of the selection, once each, in index order, unknown names ignored"),
     ("c2", "unticked candidates stay and the others are removed and returned in index order"),
     ("c3", "a referenced attribute is never removed and purging creates nothing"),
     ("c4", "dropping the last reference makes an attribute purgeable and its index free again")],
    "selecting a folder of attributes, the purge dialog with its list and tick boxes, and references held by other attributes rather than elements")
row("ARCHICAD-ATTRIB-0027", "BimAttrDeleteAndReplace",
    "Deleting an attribute with a replacement moves every element reference from it to the replacement and reports how many elements changed; deleting it without a replacement drops those references and reports how many elements are left without the attribute (the missing count); an unused attribute is deleted with zero changes; an unknown attribute, an unknown replacement or the attribute itself as replacement is refused and nothing changes.",
    "%d command scripts on an attribute store (replacement with counts, deletion without replacement, an unused attribute, three refusals, a replacement of another kind); expected lines from the generator model." % N["attr_replace"], EXACT,
    "references held by other attributes (for example a building material that names a surface) and the warning dialog stay outside the claim.",
    [("c1", "a replacement receives every reference and the number of changed elements is reported"),
     ("c2", "without a replacement the references are dropped and counted as missing"),
     ("c3", "an unknown attribute, an unknown replacement or the attribute as its own replacement is refused and nothing changes"),
     ("c4", "an unused attribute is deleted without changes")],
    "substituting the attribute inside other attributes, the delete-and-replace dialog and its warning text")
row("ARCHICAD-ATTRIB-0051", "BimAttrMapByName",
    "Incoming attributes are mapped by name in order: an unknown name is added keeping its incoming index when that index is free and the lowest free index otherwise; a same-name attribute of the same kind and definition is reused; a same-name attribute that differs is added as a copy called name~k with the smallest k of 2 or more not in use, with the same index rule; the result gives the local index of every incoming attribute in order, so repeated names in one paste resolve to the same copy.",
    "%d command scripts (kept indexes, indexes in use, reuse, differing definition or kind, a suffix already taken, repeated names in one paste); expected lines from the generator model." % N["attr_map"], EXACT,
    "the suffix naming of a vendor application, merging by profile or layer semantics and hotlink updates stay outside the claim.",
    [("c1", "an unknown name is added with its incoming index when free, else the lowest free index"),
     ("c2", "the same name with the same kind and definition is reused"),
     ("c3", "the same name with another kind or definition becomes name~k with the smallest unused k from 2"),
     ("c4", "the result lists the local index of every incoming attribute in order, repeated names resolving to the same attribute")],
    "the suffix convention of the reference application, conflict rules specific to profiles and layers, and doing this at paste and hotlink time inside a project")
row("ARCHICAD-ATTRIB-0010", "BimAttrFaceSurfaces",
    "The surface of a face is its override when it has one and otherwise the surface of the building material; an override can be set per face (a face out of range or an empty surface name is refused), one command links all faces to one override, removing the override of a face or of all faces restores the material surface and removing a missing override is refused.",
    "%d command scripts on an element of up to four faces (material surface and override, removal, linking all faces, a material without surface, an empty override name, zero faces, colours); expected lines from the generator model." % N["faces"], EXACT,
    "overrides per edge, the surface chooser and the three-dimensional appearance stay outside the claim.",
    [("c1", "a face without override shows the building material surface"),
     ("c2", "an override applies to its face only; a face out of range or an empty surface is refused"),
     ("c3", "linking sets every face to one override and a single face can then differ"),
     ("c4", "removing one override or all restores the material surface, removing a missing one is refused")],
    "overrides per edge, the choice of surface from the attribute list and the display of surfaces in the views")
row("ARCHICAD-ATTRIB-0046", "BimAttrGeneralSurface",
    "A face whose building material has no surface shows the general surface, and the general surface displays the colour of the element's pen while every other surface displays its own colour (a surface without a known colour also takes the pen colour); the colour follows the pen of the element.",
    "the same %d command scripts as the face surface row, read at their colour and general-surface lines (pen changes, own colours, a surface named like the general surface, an unknown surface, a face out of range); expected lines from the generator model." % N["faces"], EXACT,
    "making the general surface the default of new building materials in a project and the attribute dialog stay outside the claim.",
    [("c1", "a material without a surface falls back to the general surface"),
     ("c2", "the general surface shows the pen colour of the element and other surfaces their own colour, unknown surfaces the pen colour"),
     ("c3", "the shown colour follows the pen of the element")],
    "making the general surface the default for new building materials and surface parameters, and the guarantee that no stored attribute points at a missing one across a whole project")
row("ARCHICAD-ATTRIB-0018", "BimAttrPenSets",
    "A pen set holds 255 numbered pens (1 to 255) with a colour of three components 0 to 255 and a weight of at least 0 millimetres; a pen outside 1 to 255, a component outside 0 to 255, a negative weight or an unknown set is refused; a custom set is created as an independent copy of a set under a name that is not empty and not in use; the standard set cannot be renamed or deleted, a rename needs an unused non-empty name and keeps assignments, and a set that is assigned to a target cannot be deleted; sets are assigned to the model, the layout and to single drawings, and a drawing without an assignment uses the set of the model.",
    "%d command scripts (reading pens at the ends of the range, setting pens with every component and weight on both sides of its limits, duplicating, renaming, deleting, assigning to the model, layout and drawings); expected lines from the generator model." % N["pens"], EXACT,
    "the colour values of the standard set, the pen dialogs, printing and plotting stay outside the claim.",
    [("c1", "the standard set holds pens 1 to 255 and pens outside the range are refused"),
     ("c2", "every colour component must be 0 to 255 and the weight at least 0; both sides of each limit are tested"),
     ("c3", "a duplicate is an independent copy under a new non-empty name"),
     ("c4", "rename keeps assignments and refuses the standard set and used names, delete refuses the standard set and assigned sets"),
     ("c5", "model, layout and drawing assignments, a drawing defaulting to the model's set")],
    "the colours and weights of the standard pen set, storing sets in project files, the pen set dialogs and plotting with a set")
row("ARCHICAD-ATTRIB-0019", "BimAttrPenWeights",
    "A pen weight in points is 25.4/72 millimetres per point and a weight in millimetres is 72/25.4 points per millimetre; the weight drawn on screen is the true weight in millimetres when true-to-weight display is on and the weight is positive, and a hairline (the thinnest line, 0) when the display is off, when the weight is 0 or when it is negative.",
    "%d cases (nine point values and eight millimetre values converted with exact rational arithmetic, eight displayed weights on both sides of zero and of the switch)." % N["penweight"], NUM,
    "choosing hairline output at print time and the display settings dialog stay outside the claim.",
    [("c1", "points to millimetres is the factor 25.4/72"),
     ("c2", "millimetres to points is the factor 72/25.4"),
     ("c3", "the displayed weight is the true weight only when the display is on and the weight positive, else a hairline of 0")],
    "choosing hairline output at print time, the screen display option dialog and the weight unit setting of a project")
row("ARCHICAD-ATTRIB-0047", "BimAttrTextureChannels",
    "A texture image name is reduced to its stem (without directory and extension); the text after the last underscore or hyphen of the stem, compared without regard to case, names the channel the image feeds by a fixed table (col, color, colour: colour; dif, diff, diffuse, diffusion: diffusion; bump; nrm, normal; alpha, opacity: alpha; spec, specular; glow, emission: glow; disp, displacement), a name with no postfix or an unknown one feeds the colour channel, and two image names are the same texture when their stems agree without regard to case.",
    "%d image names (every postfix of the table in several cases, no postfix, unknown postfix, directories with both separators, dots in names, empty parts) and %d name pairs (case, extension, directory, postfix and prefix differences, empty names); expected channels and stems from a dictionary and string splitting in the generator." % (N["texture"], N["texture_same"]), EXACT,
    "the postfix list of the reference application, further channel names, loading the images and the surface editor stay outside the claim; the table here is this project's own.",
    [("c1", "the channel comes from the text after the last underscore or hyphen of the stem, without regard to case, by the fixed table; none or unknown gives colour"),
     ("c2", "the stem has directory (either separator) and the last extension removed"),
     ("c3", "two names are the same texture when their stems agree without regard to case")],
    "the postfix list used by the reference application and other channels, searching texture folders and libraries, and loading and previewing the images")
row("ARCHICAD-ATTRIB-0030", "BimAttrDimensionText",
    "A length in metres is written in millimetres, centimetres, metres, inches or feet with 0 to 6 decimals, followed by one blank and the unit text; the last digit is rounded half away from zero (an exact tie such as 12.5 gives 13 and -12.5 gives -13), a result that rounds to zero is written without a sign, and an unknown unit or a number of decimals outside 0 to 6 gives an empty text.",
    "%d cases (every unit, ties of dyadic values in both signs, a negative zero, a value rounding to zero from below, six and seven decimals, a negative decimals value, an unknown unit); expected text from exact rational arithmetic in the generator." % N["format"], EXACT,
    "the extra-accuracy setting, dimension types, named dimension standards and their storage stay outside the claim.",
    [("c1", "the value is converted to the unit and written with the number of decimals and the unit text"),
     ("c2", "the last digit rounds half away from zero and a zero result carries no sign"),
     ("c3", "an unknown unit or decimals outside 0 to 6 give an empty text")],
    "named dimension standards that bundle unit, decimals and extra accuracy per dimension type, their storage and their selection from options and views")
row("ARCHICAD-ATTRIB-0013", "BimAttrSkinComponents",
    "A composite wall face of a gross area with openings of a given total area is listed as one component row per skin in order, each with its material, thickness, gross volume (gross area times thickness) and net volume (gross minus opening area, times thickness); the total thickness is the sum, the quantities per building material add the thickness and both volumes of the skins that use it in order of first appearance; no skin, a skin thickness that is not positive, a negative gross or opening area, or openings larger than the gross area give no report.",
    "%d cases (a four-skin wall with a repeated material, openings deducted, one skin, openings equal to the gross area, zero area, a material used three times, tiny thicknesses, six refusals); expected sums from plain arithmetic in the generator." % N["skins"], NUM,
    "profile fills, volumes of curved or sloped skins and reporting in schedules stay outside the claim.",
    [("c1", "one row per skin in order with material, thickness and gross volume area times thickness"),
     ("c2", "the net volume uses the gross area minus the opening area"),
     ("c3", "totals per building material add thickness and volumes, in order of first appearance, and the total thickness is the sum"),
     ("c4", "no skin, a thickness that is not positive, negative areas and openings larger than the wall give no report")],
    "components of profile fills, skins of curved or sloped walls, net volumes from real opening geometry and the schedule view of the rows")
row("ARCHICAD-ATTRIB-0011", "BimAttrMaterialThermal",
    "From the thickness, conductivity, density and heat capacity of the skins of a structure, the layer resistance is the sum of thickness over conductivity, the surface resistances are 0.04 outside and 0.13, 0.10 or 0.17 square metres kelvin per watt inside for horizontal, upward and downward heat flow, the total resistance is their sum and the transmittance its inverse, the headline value is the resistance when requested and the transmittance otherwise, a manual transmittance above zero replaces the calculated total (mass and heat capacity per area are still from the skins), and no skin without a manual value, a thickness or conductivity that is not positive, or a negative density, heat capacity or manual value gives no result.",
    "%d structures (two, one, two and five skins, three flow directions, report of resistance, a manual value with and without skins, zero density and capacity, seven refusals); expected values from sums of thickness over conductivity in the generator." % N["thermal"], NUM,
    "embodied carbon and embodied energy of a material, cut fill and pen settings and material libraries stay outside the claim.",
    [("c1", "the layer resistance is the sum of thickness over conductivity and the surface resistances depend on the flow direction"),
     ("c2", "the transmittance is the inverse of the total resistance and the headline follows the report choice"),
     ("c3", "a manual transmittance replaces the total while mass and heat capacity per area stay from the skins"),
     ("c4", "empty structures without a manual value and non-positive or negative skin data are refused")],
    "embodied carbon and energy, fill and pen settings of a building material, identification data and the material dialog")
row("REVIT-ARCH-0114", "BimAttrFloorStack",
    "A floor type is a stack of layers listed from the upper face down: the total thickness is the sum, each layer gets the elevations of its upper and lower face starting at the given upper-face elevation, at most one layer is the deck layer and its index is reported (-1 when none), and an empty stack, a thickness that is not positive or two deck layers give no result.",
    "%d stacks (four layers with a deck, one layer, no deck, a negative reference elevation, a deck first, five tiny layers, four refusals); expected elevations from running sums in the generator." % N["floor"], NUM,
    "fill pattern and colour of the type, deck profile and usage choice and structural flags stay outside the claim.",
    [("c1", "the total thickness is the sum of the layer thicknesses"),
     ("c2", "each layer has upper and lower face elevations running down from the given upper face"),
     ("c3", "at most one deck layer, its index reported or -1"),
     ("c4", "empty stacks, non-positive thickness and two deck layers are refused")],
    "the coarse fill pattern and colour, the deck profile and usage selection of a composite deck and the floor type dialog")
row("REVIT-ARCH-0038", "BimAttrCeilingStackAndGrid",
    "A ceiling type is a stack of layers listed from the lower (visible) face up: the total thickness and the elevations of each layer's lower and upper face follow from the lower-face elevation, with the same refusals as the floor stack (empty, thickness not positive, two deck layers); the grid lines of a ceiling over an extent lie at origin plus k times the spacing for k = 0, 1, ... while the offset is at most the extent (an offset within 1e-9 beyond the extent still counts), and a spacing that is not positive or an extent that is negative gives no lines.",
    "%d ceiling stacks (three layers, one layer, negative reference, three refusals) and %d grid line cases (extents that are exact multiples or not, a zero extent, a negative origin, zero and negative spacing, a negative extent, offsets 1e-9 short of and beyond the slack); expected values from running sums and exact rational comparison in the generator." % (N["ceiling"], N["gridlines"]), NUM,
    "moving, aligning and respacing grid lines as editing commands and the grid pattern drawing stay outside the claim.",
    [("c1", "total thickness and the lower and upper face elevation of each layer from the lower face up"),
     ("c2", "empty stacks, non-positive thickness and two deck layers are refused"),
     ("c3", "grid lines at origin plus k times spacing up to the extent, a position within 1e-9 beyond the extent counts"),
     ("c4", "a spacing that is not positive or a negative extent gives no lines")],
    "moving, aligning and respacing grid lines as commands, coarse fill pattern and the ceiling type dialog")
row("ARCHICAD-TOOLBOX-0001", "BimAttrWallFootprint",
    "A straight wall of a positive thickness drawn from a start to an end point (not equal) has its outside face on the left of the drawing direction and its inside face on the right; with the reference line on the outside face the body lies to the right of the line, on the centre half to each side and on the inside face wholly to the left; the footprint gives the four corners in order (start and end of the left face, end and start of the right face), the length and the area length times thickness; a zero length or a thickness that is not positive gives no footprint.",
    "%d walls (horizontal, vertical, diagonal and reversed lines at all three reference positions, zero length, zero and negative thickness); expected corners from complex-number arithmetic with the left normal 1j times the direction." % N["wallfp"], NUM,
    "core-relative reference positions of composite walls, height, base offset from the story and the two-click input stay outside the claim; which side is called outside is a convention of this model.",
    [("c1", "the corners for the outside, centre and inside reference line"),
     ("c2", "length and area of the footprint"),
     ("c3", "zero length and thickness not positive are refused")],
    "core-relative reference positions of composite walls, wall height and base offset from the story and the two-click drawing input")
row("ARCHICAD-TOOLBOX-0020", "BimAttrBeamReferenceAxis",
    "The nine reference points of a rectangular beam section are numbered row by row from the top left; the axis runs through the chosen point at the story elevation plus a vertical offset, and the section centre lies at the horizontal and vertical offset from the axis that follows from the point (for example the top right point puts the centre half a width to the left and half a height below), giving the elevations of the section top and bottom; a width or height that is not positive or a point outside 0 to 8 gives no placement.",
    "%d cases (all nine points, a vertical offset, a story elevation below zero, points -1 and 9, a zero width, a negative height); expected values from a table of the nine points as multipliers of half the width and height." % N["beam"], NUM,
    "circular and profile sections, curved beams and the beam settings dialog stay outside the claim.",
    [("c1", "the section centre offset and elevations for each of the nine reference points"),
     ("c2", "the axis elevation is the story elevation plus the vertical offset"),
     ("c3", "a section that is not positive or a point outside 0 to 8 is refused")],
    "circular and profile cross sections, curved beams, chained input and the settings dialog")
row("ARCHICAD-TOOLBOX-0024", "BimAttrSlabEdgeAngle",
    "A slab edge that leans from the vertical by an angle (0 vertical, positive leaning outward going down, negative inward, magnitude below 90 degrees) shifts the lower edge horizontally by the thickness times the tangent of the angle, the edge face has the width thickness over cosine of the angle and, for an edge length, the area length times that width; a thickness that is not positive, a negative length or an angle of 90 degrees or more in magnitude gives no result.",
    "%d cases (vertical, positive and negative angles, 45 degrees, 60 degrees with zero length, 88 and 89 degrees, 90 and -90 degrees, three refusals); the expected face width is Pythagoras on the edge face (drop t, run t tan a) in the generator." % N["slabedge"], NUM,
    "custom angles and surfaces on individual edges or hole edges, the dialog and curved edges stay outside the claim.",
    [("c1", "the lower edge shifts by thickness times tan of the angle, with the sign of the angle"),
     ("c2", "the edge face width is thickness over cosine and its area for the edge length"),
     ("c3", "non-positive thickness, negative length and angles of 90 degrees or more are refused")],
    "custom edge angle and surface of single edges and hole edges, curved edges and the custom-edge dialog")
row("ARCHICAD-TOOLBOX-0026", "BimAttrSlabHoles",
    "A slab with an outline polygon and hole polygons (either winding) of a positive thickness has the net area outline area minus the sum of the hole areas, the net volume net area times thickness and the hole edge area the sum of the hole perimeters times thickness; every hole vertex must lie inside the outline or on its boundary (a vertex outside is refused, also by a hair), an outline or hole with fewer than 3 vertices or no area, a thickness that is not positive and a net area that is not positive are refused.",
    "%d slabs (one hole, two holes with clockwise winding, no hole, a hole touching a boundary vertex and a boundary edge, holes outside by a metre and by 1e-6, a hole equal to and larger than the outline, a concave L outline with a hole in the arm and a vertex in the notch, degenerate holes, two refusals of thickness, a triangle with a hole vertex on and just beyond the hypotenuse); expected values from exact shoelace areas and an exact winding-number test in the generator." % N["slabholes"], NUM,
    "holes crossing the outline between their vertices, overlapping holes, curved edges and the edge angle of hole edges stay outside the claim.",
    [("c1", "net area, net volume from the outline and hole areas, either winding"),
     ("c2", "hole edge area is the hole perimeters times the thickness"),
     ("c3", "hole vertices on the boundary are accepted and a vertex outside is refused"),
     ("c4", "polygons without area, fewer than 3 vertices, non-positive thickness and non-positive net area are refused")],
    "holes whose edges cross the outline between vertices, overlapping holes, curved edges and the edge angle and surface of hole edges")
row("ARCHICAD-TOOLBOX-0035", "BimAttrStairLimits",
    "Riser and going limits of a stair are checked against rules (maximum and minimum riser, minimum tread, minimum run width, and the comfort sum 2 x riser + tread between a lower and an upper bound), each with a tolerance of 1e-9 so a value within it passes and beyond it fails, reporting which rule failed and how many violations; the proposals for a total rise are all riser counts whose riser fits the limits, each with the tread that centres the comfort sum (never below the minimum tread, or the preferred tread when it fits), dropped when the tread does not fit, ordered by fewest risers or by distance from a reference riser count with ties to the smaller count; a total rise or minimum riser that is not positive gives none.",
    "%d cases (sixteen checks with riser, tread and width at the limits, 0.5e-9 inside and 2e-9 outside each limit, comfort sum below, at and above the bounds, a custom rule set; seventeen proposals with rises 0 to 3 m, preferred treads that fit and do not, reference counts, custom rules, a zero minimum riser); expected values from the enumeration written out in the generator." % N["stairrule"], NUM,
    "the structure type, flights, landings and winders of a stair, headroom and walking-line rules and national code values stay outside the claim; the limits are inputs.",
    [("c1", "the riser limits with the 1e-9 tolerance, both sides"),
     ("c2", "the minimum tread and minimum run width with the tolerance, both sides"),
     ("c3", "the comfort sum bounds with the tolerance, both sides, and the violation count"),
     ("c4", "the proposals: riser counts that fit, centred or preferred tread, dropped when the tread does not fit, refusals"),
     ("c5", "the ordering of the proposals: fewest risers, or distance from the reference count with ties to the smaller count")],
    "stair structure types, flights and landings, winders, headroom and walking-line limits, and rule sets taken from a building code")
row("ARCHICAD-TOOLBOX-0113", "BimAttrWinderDivision",
    "A winder turning of an angle above 0 and below 90 degrees about a pivot is divided into n >= 1 steps by lines from the pivot, measured on the straight edge at a positive distance from the pivot and perpendicular to the first dividing line: with equal angles the lines are the turning angle over n apart, with equal goings the lengths cut from the edge are equal so line i stands at atan(i tan(turn) / n); the result lists the n + 1 angles from 0 to the turning angle and the n goings; a turning at or beyond the limits, fewer than one step or a distance that is not positive gives no division.",
    "%d divisions (turns 10 to 89.5 degrees, one to six steps, distances 0.75 to 2, both modes, turns of 0, 90 and -10 degrees, zero steps, zero and negative distance); expected goings from ray and edge intersection y = D tan(angle) and angles from atan2 of equal cuts in the generator." % N["winder"], NUM,
    "the single-point, two-point, principal-line and walking-line input types and the tread shapes stay outside the claim.",
    [("c1", "equal-angle division: lines turn/n apart and the goings cut from the straight edge"),
     ("c2", "equal-going division: equal cuts and the angles that give them"),
     ("c3", "a turn at or beyond 0 and 90 degrees, no steps and a distance that is not positive are refused")],
    "the single-point, two-point, principal-line and auxiliary-walking-line input types and the shape of the treads on a curved edge")
row("ARCHICAD-TOOLBOX-0126", "BimAttrBoxStretchSkew",
    "Dragging a face of a bounding box by a signed distance moves that face outward (negative inward) and the opposite face stays, or with the centre option moves the opposite face by the same distance the other way; a result without positive size is refused and the box unchanged; dragging an edge along itself shears the content so that points on the dragged edge move by the distance, points on the opposite edge stay and points between move in proportion (the top and bottom edges shear in x, the left and right edges in y); an empty box is refused.",
    "%d cases (stretch of each of the four faces by 1 and -1, with and without the centre option; limit cases at and just below zero size; a stretch of an empty box; skew of each edge for seven points, including the corners and the centre; a skew of an empty box); expected boxes and points by linear interpolation in the generator." % N["box"], NUM,
    "grabbing nodes (corner stretch), the choice of handle from the pointer and morph geometry stay outside the claim.",
    [("c1", "stretching a face keeps the opposite face, positive outward"),
     ("c2", "the centre option and the refusal when the size would not stay positive"),
     ("c3", "skew of the content in proportion to the distance from the fixed edge")],
    "corner and node handles, deciding the transformation from the grabbed handle and applying it to a morph")
row("REVIT-ARCH-0010", "BimAttrWallOpeningNet",
    "The face of a wall of a positive length and height with rectangular openings (x and y ranges with positive width and height) has the gross area length times height, the opening area the sum of the rectangle areas and the net area their difference; an opening must lie inside the wall face (touching its edges is fine) and must not overlap another opening in an area (touching is fine), otherwise the whole call is refused, as is a wall without positive size.",
    "%d walls (two openings, none, an opening equal to the wall face, openings touching, overlapping by 0.001, beyond each of the four edges by 0.001, zero width and height, reversed corners, one inside another, overlap in y or x only, corner overlap); expected values from interval tests in the generator." % N["wallnet"], NUM,
    "curved walls, openings drawn in an elevation or section view, non-rectangular holes by profile editing and hosted families stay outside the claim.",
    [("c1", "gross, opening and net areas of the face"),
     ("c2", "an opening must lie inside the wall face, touching the edges is fine"),
     ("c3", "overlapping openings are refused and touching ones are fine; degenerate rectangles and walls are refused")],
    "curved walls, drawing the opening in a view, non-rectangular holes through the wall profile and doors and windows as openings")
row("REVIT-ARCH-0059", "BimAttrGridLabels",
    "The next grid label after a label: a label that ends in digits counts that number up by one and keeps its width and prefix (A-09 gives A-10, 99 gives 100, 007 gives 008); a label of capital letters only counts like a spreadsheet column (Z gives AA, AZ gives BA, ZZ gives AAA), a label of lower case letters only likewise in lower case; an empty label gives 1; any other label (mixed case, blanks, symbols, digits in the middle) gives no label.",
    "%d labels (digits with and without prefix and padding, letters from A to ZZZ in both cases, mixed case, blanks, symbols, digits not at the end); expected labels from integer arithmetic and the spreadsheet column bijection in the generator." % N["gridlabel"], EXACT,
    "overriding a number or letter by hand, bubbles, and sketching straight, arc and multi-segment lines stay outside the claim.",
    [("c1", "a trailing number counts up by one keeping its width and prefix"),
     ("c2", "capital letters count like spreadsheet columns"),
     ("c3", "lower case letters count likewise in lower case"),
     ("c4", "an empty label gives 1 and any other label gives none")],
    "overriding a label with a typed number or letter, showing and hiding bubbles and sketching grid lines of the various shapes")
row("REVIT-ARCH-0146", "BimAttrHostedWall",
    "A wall hosted on a straight host wall is placed by two distances along the host from its start (different, within the host length) and a non-negative offset towards the left of the host direction; its end points are start + u x direction + offset x left normal, so a rigid move or rotation of the host moves the hosted wall with it; a host of zero length, a distance outside the host, equal distances or a negative offset give no placement.",
    "%d cases (ten hosts and walls including vertical, diagonal and zero offset, and the same walls after the host is rotated by 37 degrees and moved by (5, -2); a reversed pair, equal distances, a distance below zero and beyond the length, a negative offset, a zero-length host); expected points from complex-number arithmetic in the generator." % N["hosted"], NUM,
    "the cross-section of the host, auto join with door and window cutting and curved hosts stay outside the claim.",
    [("c1", "end points from the distances along the host and the offset to its left"),
     ("c2", "after a rigid move or rotation of the host the hosted wall's end points follow"),
     ("c3", "zero-length host, distances outside the host or equal, and a negative offset are refused")],
    "following the cross-section of the host, auto join and cutting doors and windows through both walls, and curved hosts")
row("ARCHICAD-IFC-0012", "BimAttrIfcGlobalIdCodec",
    "A 128-bit identifier read as one big-endian number is written as the 22-character IFC GlobalId alphabet text of 0-9, A-Z, a-z, underscore and dollar, the first character carrying the top two bits and each following character six bits; a hyphenated hexadecimal text of the form 8-4-4-4-12 (either case) is accepted as the 16 bytes and anything else is refused; decoding is the inverse and refuses a text that is not 22 characters of the alphabet or whose first character is above 3; a text is well formed exactly when it decodes.",
    "%d cases (fourteen identifiers including all zero, all ones, single top and bottom bits and four groupings of random-looking bytes, each as lower and upper case text and decoded back; nine malformed GlobalIds; six malformed hyphenated texts; two well-formedness checks); expected texts from shifts of the 128-bit integer in the generator." % N["guid"], EXACT,
    "storing the identifier in the model, the external identifier kept for imported elements, and agreement with the reference application's file stay outside the claim.",
    [("c1", "the 128 bits become 22 characters, two bits then six bits per character"),
     ("c2", "a hyphenated 8-4-4-4-12 hexadecimal text of either case parses, anything else is refused"),
     ("c3", "decoding is the inverse and refuses wrong length, characters outside the alphabet and a first character above 3"),
     ("c4", "well formed means decodes")],
    "assigning identifiers to elements, keeping the original identifier of imported elements as an external identifier and writing them into an IFC file")
row("ARCHICAD-IFC-0054", "BimAttrIfcSpatialZoneBySchema",
    "A zone or a morph classified as a spatial zone is written as IfcSpatialZone under IFC4 and IFC4x3 and, because IFC2x3 has no such entity, as IfcSpace for a zone and IfcBuildingElementProxy for a morph under IFC2x3; unclassified zones are IfcSpace and unclassified morphs IfcBuildingElementProxy in all schemas; the entities IfcSpace, IfcWall, IfcSlab and IfcBuildingElementProxy exist in the three schemas, IfcSpatialZone from IFC4, IfcBuildingElement up to IFC4 and IfcBuiltElement from IFC4x3, and any other name (including a name in another case) is not in a schema.",
    "%d cases (twelve classifications over zone or morph, classified or not, and the three schemas; thirty entity-in-schema probes over ten names and three schemas); expected values from a table of schema membership in the generator." % N["ifcclass"], EXACT,
    "the project manager container, assigning elements to it, the translator setting and the complete entity lists of the schemas stay outside the claim.",
    [("c1", "classified zones and morphs become IfcSpatialZone under IFC4 and IFC4x3"),
     ("c2", "under IFC2x3 and when unclassified a zone stays IfcSpace and a morph IfcBuildingElementProxy"),
     ("c3", "entity membership of the listed names in the three schemas, other names and other case not in")],
    "the spatial zone as a container in the project manager, assigning elements to it, the translator choice and a complete entity list per schema")
row("ARCHICAD-IFC-0045", "BimAttrObjImportUnitsAxes",
    "A point read from an OBJ file is converted to model metres by the file unit (mm, cm, m, in, ft: 0.001, 0.01, 1, 0.0254, 0.3048 metres) and, for a y-up file, (x, y, z) maps to (x, -z, y), while a z-up file keeps its axes; an unknown or empty unit gives no result.",
    "%d import cases (five points over the five units and both axis conventions, three points for an unknown and an empty unit); expected values from decimal unit factors and the axis permutation in the generator." % (N["obj"] // 2), NUM,
    "the OBJ parser, 3DS and other formats, creating objects and the import dialog stay outside the claim.",
    [("c1", "the unit factor converts the file point to metres"),
     ("c2", "a y-up file maps (x, y, z) to (x, -z, y), a z-up file keeps its axes"),
     ("c3", "an unknown or empty unit gives no result")],
    "parsing OBJ text, other 3D formats, creating library objects from the geometry and the import options dialog")
row("ARCHICAD-IFC-0046", "BimAttrObjExportUnitsAxes",
    "A model point in metres is written to an OBJ file in the chosen unit (mm, cm, m, in, ft) as the metres divided by the unit factor and, for a y-up file, (X, Y, Z) maps to (X, Z, -Y), while a z-up file keeps its axes; an unknown or empty unit gives no result.",
    "%d export cases (five points over the five units and both axis conventions, three points for an unknown and an empty unit); expected values from decimal unit factors and the axis permutation in the generator." % (N["obj"] // 2), NUM,
    "writing the OBJ text, grouping by layer or element, 3DS, Rhino and Revit geometry formats stay outside the claim.",
    [("c1", "the metres are divided by the unit factor"),
     ("c2", "a y-up file receives (X, Z, -Y), a z-up file keeps the axes"),
     ("c3", "an unknown or empty unit gives no result")],
    "writing OBJ text, grouping faces by layer or element, 3DS, Rhino and Revit geometry formats and the save dialog")


def main():
    files = {}
    for f in glob.glob(os.path.join(ROOT, "parity", "register", "**", "*.jsonl"), recursive=True):
        files[f] = open(f, encoding="utf-8", newline="").read()
    where = {}
    for f, text in files.items():
        for ln in text.split("\n"):
            if ln.strip():
                where[json.loads(ln)["id"]] = f
    counters = {"ARCHICAD": 7201, "REVIT": 7201}
    out_rows = []
    splits = {}
    for r in ROWS:
        prog = r["id"].split("-")[1]
        r["remainder"] = "D8-%s-SPLITB-%d" % (prog, counters[prog])
        counters[prog] += 1
    for r in ROWS:
        f = where[r["id"]]
        text = files[f]
        new_lines = []
        for ln in text.split("\n"):
            if ln.strip():
                d = json.loads(ln)
                if d["id"] == r["id"]:
                    d["statement"] = r["statement"]
                    d["acceptance"] = [{"test_id": r["test"], "corpus": r["corpus"], "tolerance": r["tolerance"]}]
                    old = (d.get("notes") or "").strip()
                    if "P2 bimattribute" in old:
                        old = old[:old.index("P2 bimattribute")].strip()
                    d["notes"] = (old + " " if old else "") + NOTE + r["notes"]
                    parent = d
                    ln = json.dumps(d, ensure_ascii=False)
                    r["_parent"] = d
            new_lines.append(ln)
        files[f] = "\n".join(new_lines)
    for prog, fn in (("ARCHICAD", "archicad"), ("REVIT", "revit")):
        path = os.path.join(ROOT, "parity", "register", fn, "SPLIT.jsonl")
        text = files[path]
        lines = text.split("\n")
        have = set(json.loads(x)["id"] for x in lines if x.strip())
        add = []
        for r in ROWS:
            if not r["id"].startswith("D8-" + prog) or r["remainder"] in have:
                continue
            p = r["_parent"]
            add.append({"id": r["remainder"], "program": p["program"],
                        "statement": "Everything in the statement of %s that its test does not pin: %s." % (r["id"], r["rem"]),
                        "source": p["source"], "tier_now": "None", "target": p["target"], "superiority": p.get("superiority", "Same."),
                        "acceptance": [{"test_id": "T-" + r["remainder"], "corpus": "to be set by the squad from the parent row statement and notes",
                                        "tolerance": {"class": "BEHAVIOURAL", "threshold": "every clause named in the statement gets a test that fails when that behaviour is removed"}}],
                        "budget_ref": None, "factory": p["factory"], "domain": "SPLIT", "alias_of": None, "status": "open", "evidence": None,
                        "notes": "SPLIT 2026-12-30 by P2 bimattribute: parent %s is narrowed to the behaviour its test pins; the remainder named here is open." % r["id"]})
        if add:
            while lines and not lines[-1].strip():
                lines.pop()
            lines += [json.dumps(x, ensure_ascii=False) for x in add]
            lines.append("")
        files[path] = "\n".join(lines)
    for f, text in files.items():
        open(f, "w", encoding="utf-8", newline="").write(text)
    for r in ROWS:
        out_rows.append({"id": r["id"], "test": r["test"], "remainder": r["remainder"], "clauses": [{"id": c, "text": t} for c, t in r["clauses"]]})
    json.dump(out_rows, open(os.path.join(ROOT, "tools", "xo", "family_harness", "bimattribute_rows.json"), "w", encoding="utf-8"), indent=1)
    print("rows %d" % len(ROWS))


main()
