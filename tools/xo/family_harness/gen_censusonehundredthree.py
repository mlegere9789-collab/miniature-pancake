#!/usr/bin/env python3
"""Generator of the census103 family: Archicad command rows with a document-state effect on plan polygons, prisms (morphs), meshes, windows, profiles, input
origins and the view, with undo and redo.

Writes dino8-kernel/tests/extra/data/fam_censusonehundredthree_data.h, fam_censusonehundredthree_tests.cpp and tools/xo/family_harness/censusonehundredthree_rows.json.
The expected texts come only from censusonehundredthree_oracle.py (an independent model written from the command table below).

Command table (own words, written for this family). A command is one line of words separated by single blanks (an empty word is refused). Whole numbers are an
optional '-' and 1 to 9 digits; every stored coordinate has an absolute value of at most 99999. A refused command answers "<command>: <reason>" and changes
nothing and records nothing. Edge i of a polygon runs from node i to node i+1 (the last edge closes the polygon); "outward" is to the right of the edge
direction. Nodes are listed counter-clockwise (a clockwise list is reversed on creation).
  poly_new x y x y x y ...        3 to 12 nodes, nonzero area; creates polygon n (next number)
  delete_node p i                 removes node i; the merged edge is straight; a polygon keeps 3 nodes and a positive area
  move_node p i dx dy             adds the vector to node i; not the zero vector; the area stays positive
  move_edge p i d                 shifts a horizontal or vertical edge outward by d (not 0; negative = inward); the area stays positive
  chamfer p i d                   cuts a right-angle corner by d along both edges (0 < d < both edge lengths, both edges straight, at most 12 nodes)
  curve_edge p i s                gives a horizontal or vertical edge a bulge (sagitta) s, 2|s| <= chord, answers the radius (chord^2/4 + s^2) / (2|s|)
  morph_new p z0 z1               prism over the outline of polygon p from z0 up to z1 (z0 < z1)
  pull_face m face d              moves a face outward by d >= 1; face = top, bottom or s<N> (side N = outline edge N, horizontal or vertical)
  offset_face m face d            moves a face outward by d (not 0; negative = inward); the prism keeps a positive height and area
  divide_edge m i t               inserts a node on a horizontal or vertical outline edge at distance t from its start, 1 <= t < length
  flip_face m face                reverses the normal of a face (toggles its flag)
  split_morph m c                 cuts the prism at height c (z0 < c < z1) into the lower part (kept number) and an upper part (new number)
  mesh_new x y z ...              3 to 12 points; mesh_delete_points h i ...  removes points (1-based, duplicates once), at least 3 stay
  window_new x1 y1 x2 y2 px py    a window at (px, py) in a horizontal or vertical wall, along-wall coordinate within the wall span
  window_flip k                   mirrors the window position across the wall centre line and toggles its flag
  select p | select none          selects a polygon (not an undo step); profile_create name  stores the selected polygon's outline as a profile
  local_origin x y / point x y    sets the input origin / sets the cursor to origin + (x, y); tracker_reset  sets the tracker origin to the cursor
  save / revert                   remembers the document / returns to the remembered document (refused when nothing differs)
  fit_window / fit_selection / previous_zoom   view of 1000 x 600: zoom = min(1000/w, 600/h) of the bounding box of all / the selected polygon's nodes
Not undo steps: select, save, fit_window, fit_selection, previous_zoom (the view and the selection are not part of the document).
"""
import copy
import json
import os
import sys
from fractions import Fraction

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import censusonehundredthree_oracle as O  # noqa: E402

ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
SQ = "poly_new 0 0 10 0 10 10 0 10"
LS = "poly_new 0 0 20 0 20 10 10 10 10 20 0 20"
TR = "poly_new 0 0 30 0 0 40"
RC = "poly_new 0 0 40 0 40 20 0 20"
TWELVE = "poly_new 0 0 10 0 10 2 9 2 9 4 8 4 8 6 7 6 7 8 6 8 6 10 0 10"
MSQ = [SQ, "morph_new 1 0 5"]
MLS = [LS, "morph_new 1 -3 4"]
MTR = [TR, "morph_new 1 0 2"]
M12 = [TWELVE, "morph_new 1 0 3"]
MESH5 = "mesh_new 0 0 1 10 0 2 10 10 3 0 10 4 5 5 9"
BADNUM = ["x", "1.5", "+1", "-", "1234567890", "-1234567890", "0x10", "1e2", "--1"]
PADS = ["\t%s", "%s\t", "\r%s", "%s\r", "\f%s", "\x00%s", "%s\x00", "\xa0%s", "%s\xa0", "\x1f%s", "%s\x1f", "\x0b%s", "\x7f%s"]
UNDO_CLAUSE = ("after every call the undo and redo depths equal the model's, and for a call that is an undo step the text after one undo is the text from before the call and "
               "after one redo the text from after it; a call that is not an undo step leaves both depths as they were")
C1 = ("every scripted call that the declared grammar accepts succeeds and leaves the document exactly as the independent model's text says (polygons with nodes, edge bulges and "
      "doubled area, prisms with outline, heights, face flags and doubled volume, meshes with points and height sum, windows, profiles, origin, cursor, tracker, relative input, "
      "selection and view) and answers the model's message with its closed-form number")
C2 = "every other scripted call is refused with exactly the model's message (it starts with the command name), and the document text and the two depths stay as they were"
CLAUSES = [{"id": "c1", "text": C1}, {"id": "c2", "text": C2}, {"id": "c3", "text": UNDO_CLAUSE}]


def S(*lines):
    out = []
    for x in lines:
        out += x if isinstance(x, list) else [x]
    return out


def ur(setup, cmd_a, cmd_b, cmd_c, cmd_d):
    """a Set (cmd_d) made while the cursor of the journal is inside it with two undone steps pending, then redo is refused, then the history walks back and forth"""
    return S(setup, cmd_a, cmd_b, cmd_c, "undo", "undo", cmd_d, "redo", "undo", "undo", "redo", "redo", "redo")


def junk(setup, cmd, args, last_padding=True):
    """malformed calls around one good call: arity, bad numbers at every position, padding characters, empty words"""
    out = [S(setup, cmd), S(setup, " ".join([cmd] + args + ["1"])), S(setup, cmd + " " + " ".join(args[:-1]) if len(args) > 1 else cmd)]
    for i in range(len(args)):
        for b in BADNUM[:6]:
            a = list(args)
            a[i] = b
            out.append(S(setup, " ".join([cmd] + a)))
        a = list(args)
        a[i] = "999999999"
        out.append(S(setup, " ".join([cmd] + a)))
    for p in PADS:
        a = list(args)
        a[0] = p % a[0]
        out.append(S(setup, " ".join([cmd] + a)))
    if last_padding:
        a = list(args)
        a[-1] = "\t" + a[-1]
        out.append(S(setup, " ".join([cmd] + a)))
    out += [S(setup, cmd + "  " + " ".join(args)), S(setup, cmd + " " + " ".join(args) + " "), S(setup, " " + cmd + " " + " ".join(args)), S(setup, cmd + "\t" + " ".join(args)),
            S(setup, cmd + "\xa0" + " ".join(args)), S(setup, cmd.upper() + " " + " ".join(args)), S(setup, cmd + "x " + " ".join(args))]
    return out


ROWS = []


def row(rid, test, cmd, name, effect, rest, cases):
    ROWS.append({"id": rid, "test": test, "cmd": cmd, "name": name, "effect": effect, "rest": rest, "cases": cases})


# ------------------------------------------------------------------------------------------------------------------------------ polygon edits
row("D8-ARCHICAD-CENSUS-0600", "ArchicadDeleteNode", "delete_node", "Delete Node (Pet Palette > Polygon)",
    "removes node i of polygon p (the edge that joins its neighbours is straight), refused for a polygon with 3 nodes, a node or polygon that does not exist, or when the area would be zero or negative; it answers the new doubled area, in one undo step",
    "oblique-edge intersections, curved-edge fitting and the reference program's polygon repair",
    [S(SQ, "delete_node 1 %d" % i) for i in (1, 2, 3, 4)] + [S(LS, "delete_node 1 %d" % i) for i in range(1, 7)] +
    [S(TR, "delete_node 1 1"), S("poly_new 0 0 10 0 20 0 10 10", "delete_node 1 4"), S("poly_new 0 0 10 0 20 0 10 10", "delete_node 1 2"), S("poly_new 0 0 1 0 1 1 0 1", "delete_node 1 1"),
     S("poly_new 0 0 4 0 4 4 2 1 0 4", "delete_node 1 4"), S("poly_new 0 0 4 0 4 4 2 1 0 4", "delete_node 1 3"),
     S(SQ, "curve_edge 1 1 3", "curve_edge 1 3 2", "delete_node 1 2"), S(SQ, "curve_edge 1 1 3", "curve_edge 1 4 -2", "delete_node 1 1"), S(SQ, "curve_edge 1 2 4", "delete_node 1 4"),
     S(SQ, "delete_node 2 1"), S(SQ, "delete_node 0 1"), S(SQ, "delete_node -1 1"), S(SQ, "delete_node 999999999 1"), S(SQ, "delete_node 1 0"), S(SQ, "delete_node 1 5"), S(SQ, "delete_node 1 -1"),
     S(SQ, "delete_node 1 999999999"), S("delete_node 1 1"), S(SQ, SQ, "delete_node 2 3", "delete_node 1 3"), S(TWELVE, "delete_node 1 12"), S(TWELVE, "delete_node 1 1", "delete_node 1 1")] +
    junk(SQ, "delete_node", ["1", "2"]) +
    [ur(SQ, "delete_node 1 1", "poly_new 0 0 5 0 5 5 0 5", "delete_node 2 2", "delete_node 1 2"), ur(LS, "delete_node 1 6", "delete_node 1 5", "delete_node 1 4", "delete_node 1 1"),
     S(LS, "delete_node 1 6", "undo", "delete_node 1 2", "undo", "redo"), S(TWELVE, "delete_node 1 6", "undo", "undo", "redo"), S(SQ, "delete_node 1 9", "undo"),
     S("poly_new 0 0 1 0 1 1", "delete_node 1 1", "undo"), S("poly_new 0 0 1 0 1 1", "undo", "redo")])

row("D8-ARCHICAD-CENSUS-0606", "ArchicadMoveNode", "move_node", "Move Node (Pet Palette > Polygon)",
    "adds a whole-number vector to node i of polygon p (the neighbouring edges follow), refused for the zero vector, a node or polygon that does not exist, a coordinate beyond 99999 in absolute value, or a result whose doubled area is zero or negative; it answers the new doubled area, in one undo step",
    "snapping, rubber-band display and the reference program's treatment of crossing edges",
    [S(SQ, "move_node 1 %d %d %d" % (i, dx, dy)) for i, dx, dy in [(1, 2, 3), (2, -3, 0), (3, 5, 5), (4, 0, -4), (1, -5, -5), (3, -10, -10), (3, 0, -10), (2, 0, 5)]] +
    [S(LS, "move_node 1 4 5 5"), S(LS, "move_node 1 4 -5 -5"), S(TR, "move_node 1 3 0 -39"), S(TR, "move_node 1 3 0 -40"), S(TR, "move_node 1 3 0 -41"), S(TR, "move_node 1 3 30 -40"),
     S(TR, "move_node 1 3 60 -40"), S(TR, "move_node 1 3 90 -40"), S("poly_new 0 0 1 0 0 2", "move_node 1 3 0 -1"), S("poly_new 0 0 1 0 0 2", "move_node 1 3 0 -2"),
     S("poly_new 0 0 1 0 0 2", "move_node 1 3 0 -3"), S("poly_new 0 0 99999 0 99999 10 0 10", "move_node 1 2 1 0"), S("poly_new 0 0 99999 0 99999 10 0 10", "move_node 1 2 -1 0"),
     S("poly_new 0 0 99999 0 99999 10 0 10", "move_node 1 2 -199998 0"), S("poly_new 0 0 99999 0 99999 10 0 10", "move_node 1 2 -199999 0"),
     S("poly_new 0 0 99999 0 99999 10 0 10", "move_node 1 3 0 99989"), S("poly_new 0 0 99999 0 99999 10 0 10", "move_node 1 3 0 99990"),
     S("poly_new -99999 -99999 0 -99999 0 5 -99999 5", "move_node 1 1 -1 0"), S("poly_new -99999 -99999 0 -99999 0 5 -99999 5", "move_node 1 1 0 -1"),
     S("poly_new -99999 -99999 0 -99999 0 5 -99999 5", "move_node 1 1 1 1"), S(SQ, "move_node 1 1 0 0"), S(SQ, "move_node 2 1 1 1"), S(SQ, "move_node 0 1 1 1"), S(SQ, "move_node 1 0 1 1"), S(SQ, "move_node 1 5 1 1"),
     S(SQ, "move_node 1 -1 1 1"), S(SQ, "curve_edge 1 1 3", "move_node 1 1 1 1"), S("move_node 1 1 1 1"), S(SQ, "move_node 1 1 999999999 0")] +
    junk(SQ, "move_node", ["1", "2", "3", "4"]) +
    [ur(SQ, "move_node 1 1 1 1", "move_node 1 2 1 0", "move_node 1 3 0 1", "move_node 1 4 -1 0"), ur(LS, "move_node 1 1 1 0", "move_node 1 1 1 0", "move_node 1 1 1 0", "move_node 1 5 0 1"),
     S(SQ, "move_node 1 1 3 3", "undo", "redo"), S(SQ, "move_node 1 3 0 -10", "undo")])

row("D8-ARCHICAD-CENSUS-0607", "ArchicadPetPaletteMoveEdge", "move_edge", "Pet Palette Move Edge (Pet Palette > Polygon)",
    "shifts a horizontal or vertical edge i of polygon p by d perpendicular to itself (a positive d moves it outward, a negative one inward; both end nodes move), refused for d = 0, an oblique edge, a missing edge or polygon, a coordinate beyond 99999, or a result whose doubled area is zero or negative; it answers the new doubled area, in one undo step",
    "oblique edges, the reference program's neighbour-edge adjustment and its drag preview",
    [S(SQ, "move_edge 1 %d %d" % (i, d)) for i in (1, 2, 3, 4) for d in (3, -4)] + [S(SQ, "move_edge 1 1 -9"), S(SQ, "move_edge 1 1 -10"), S(SQ, "move_edge 1 1 -11"), S(SQ, "move_edge 1 3 -9"), S(SQ, "move_edge 1 3 -10"),
     S(SQ, "move_edge 1 2 -9"), S(SQ, "move_edge 1 2 -10"), S(SQ, "move_edge 1 4 -10"), S(SQ, "move_edge 1 4 -9"), S(LS, "move_edge 1 4 5"), S(LS, "move_edge 1 4 -5"), S(LS, "move_edge 1 5 3"), S(LS, "move_edge 1 6 -2"),
     S(LS, "move_edge 1 3 -9"), S(LS, "move_edge 1 3 -10"), S(LS, "move_edge 1 3 -11"),
     S(TR, "move_edge 1 1 5"), S(TR, "move_edge 1 3 5"), S(TR, "move_edge 1 2 1"), S(SQ, "move_edge 1 1 0"), S(SQ, "move_edge 1 5 1"), S(SQ, "move_edge 1 0 1"), S(SQ, "move_edge 2 1 1"), S(SQ, "move_edge 0 1 1"),
     S("poly_new 0 0 99999 0 99999 10 0 10", "move_edge 1 2 1"), S("poly_new 0 0 99999 0 99999 10 0 10", "move_edge 1 2 -1"), S("poly_new 0 0 99999 0 99999 10 0 10", "move_edge 1 3 99989"),
     S("poly_new 0 0 99999 0 99999 10 0 10", "move_edge 1 3 99990"), S("poly_new 0 0 99999 0 99999 10 0 10", "move_edge 1 3 -9"), S("poly_new 0 0 99999 0 99999 10 0 10", "move_edge 1 1 -1"),
     S("poly_new -99999 0 0 0 0 10 -99999 10", "move_edge 1 4 1"), S("poly_new -99999 0 0 0 0 10 -99999 10", "move_edge 1 4 -1"), S("poly_new -99999 0 0 0 0 10 -99999 10", "move_edge 1 1 -1"),
     S("poly_new 0 -99999 10 -99999 10 0 0 0", "move_edge 1 1 1"), S("poly_new 0 -99999 10 -99999 10 0 0 0", "move_edge 1 1 -1"),
     S("poly_new 0 0 0 10 10 10 10 0", "move_edge 1 1 2"), S(SQ, "curve_edge 1 1 3", "move_edge 1 1 2"), S("move_edge 1 1 1")] +
    junk(SQ, "move_edge", ["1", "2", "3"]) +
    [ur(SQ, "move_edge 1 1 1", "move_edge 1 2 2", "move_edge 1 3 3", "move_edge 1 4 4"), ur(LS, "move_edge 1 6 1", "move_edge 1 6 1", "move_edge 1 5 1", "move_edge 1 1 -1"),
     S(SQ, "move_edge 1 1 3", "undo", "redo"), S(SQ, "move_edge 1 1 -10", "undo")])

row("D8-ARCHICAD-CENSUS-0605", "ArchicadPolygonCornerChamfer", "chamfer", "Polygon Corner Chamfer (Pet Palette > Polygon)",
    "cuts a right-angle corner (node i of polygon p, both edges horizontal or vertical and straight) by the distance d along both edges, replacing the node by two, refused unless 0 < d < both edge lengths, for any other node, for a twelfth node being exceeded, or a missing node or polygon; it answers the new doubled area (a convex corner loses d squared), in one undo step",
    "chamfers of oblique corners, rounded corners and the reference program's preview",
    [S(SQ, "chamfer 1 %d %d" % (i, d)) for i in (1, 2, 3, 4) for d in (1, 4)] + [S(SQ, "chamfer 1 1 9"), S(SQ, "chamfer 1 1 10"), S(SQ, "chamfer 1 1 11"), S(SQ, "chamfer 1 1 0"), S(SQ, "chamfer 1 1 -1"),
     S(LS, "chamfer 1 4 3"), S(LS, "chamfer 1 4 9"), S(LS, "chamfer 1 4 10"), S(LS, "chamfer 1 1 19"), S(LS, "chamfer 1 1 20"), S(LS, "chamfer 1 2 9"), S(LS, "chamfer 1 2 10"), S(LS, "chamfer 1 3 5"), S(LS, "chamfer 1 5 5"), S(LS, "chamfer 1 6 5"),
     S(TR, "chamfer 1 1 5"), S(TR, "chamfer 1 1 29"), S(TR, "chamfer 1 1 30"), S(TR, "chamfer 1 1 39"), S(TR, "chamfer 1 1 40"), S(TR, "chamfer 1 2 5"), S(TR, "chamfer 1 3 5"),
     S("poly_new 0 0 0 10 10 10 10 0", "chamfer 1 1 2"), S(RC, "chamfer 1 2 15"), S(RC, "chamfer 1 2 20"), S(RC, "chamfer 1 3 39"), S(RC, "chamfer 1 3 40"),
     S(SQ, "curve_edge 1 1 3", "chamfer 1 1 2"), S(SQ, "curve_edge 1 1 3", "chamfer 1 2 2"), S(SQ, "curve_edge 1 1 3", "chamfer 1 3 2"), S(SQ, "curve_edge 1 1 3", "chamfer 1 4 2"),
     S(SQ, "curve_edge 1 3 -3", "chamfer 1 3 2"), S(SQ, "curve_edge 1 3 -3", "chamfer 1 4 2"), S(SQ, "curve_edge 1 4 3", "chamfer 1 1 2"), S(SQ, "curve_edge 1 2 3", "chamfer 1 3 2"),
     S(SQ, "chamfer 1 1 2", "chamfer 1 1 2"), S(SQ, "chamfer 1 2 2", "chamfer 1 3 2", "chamfer 1 4 2"), S(SQ, "chamfer 1 1 2", "chamfer 1 3 2", "chamfer 1 5 2", "chamfer 1 7 2"),
     S(TWELVE, "chamfer 1 1 1"), S(TWELVE, "chamfer 1 12 1"), S(TWELVE, "delete_node 1 6", "chamfer 1 1 1"), S(TWELVE, "delete_node 1 6", "chamfer 1 1 1", "chamfer 1 1 1"),
     S("poly_new 0 0 10 0 10 5 5 5 5 10 0 10", "chamfer 1 4 2"), S("poly_new 0 0 10 0 10 5 5 5 5 10 0 10", "chamfer 1 4 5"),
     S(SQ, "chamfer 2 1 1"), S(SQ, "chamfer 0 1 1"), S(SQ, "chamfer 1 0 1"), S(SQ, "chamfer 1 5 1"), S("chamfer 1 1 1")] +
    junk(SQ, "chamfer", ["1", "2", "3"]) +
    [ur(SQ, "chamfer 1 1 1", "chamfer 1 4 1", "chamfer 1 7 1", "chamfer 1 3 2"), ur(LS, "chamfer 1 1 2", "chamfer 1 3 2", "chamfer 1 5 2", "chamfer 1 8 2"),
     S(SQ, "chamfer 1 1 3", "undo", "redo"), S(SQ, "chamfer 1 1 10", "undo")])

row("D8-ARCHICAD-CENSUS-0601", "ArchicadCurvedEdgeEditing", "curve_edge", "Curved Edge Editing (Pet Palette > Polygon)",
    "gives a horizontal or vertical edge i of polygon p a bulge s (a whole number whose double is at most the edge length; 0 makes it straight again) and answers the arc radius (half chord squared plus s squared) over twice the absolute s, as an exact fraction, refused for an oblique edge, a bulge that is more than a half circle, the bulge the edge already has, or a missing edge or polygon, in one undo step",
    "the arc's displayed form, curved edges on oblique edges and the reference program's arc-to-polygon conversion",
    [S(SQ, "curve_edge 1 1 %d" % s) for s in (1, 2, 3, 4, 5, -1, -3, -5)] + [S(SQ, "curve_edge 1 1 6"), S(SQ, "curve_edge 1 1 -6"), S(SQ, "curve_edge 1 1 0"), S(SQ, "curve_edge 1 2 3"), S(SQ, "curve_edge 1 3 3"),
     S(SQ, "curve_edge 1 4 3"), S("poly_new 0 0 7 0 7 4 0 4", "curve_edge 1 1 1"), S("poly_new 0 0 7 0 7 4 0 4", "curve_edge 1 1 3"), S("poly_new 0 0 7 0 7 4 0 4", "curve_edge 1 1 4"),
     S("poly_new 0 0 7 0 7 4 0 4", "curve_edge 1 2 2"), S("poly_new 0 0 7 0 7 4 0 4", "curve_edge 1 2 3"), S("poly_new 0 0 7 0 7 4 0 4", "curve_edge 1 2 -2"), S("poly_new 0 0 7 0 7 4 0 4", "curve_edge 1 2 -3"),
     S("poly_new 0 0 1 0 1 1 0 1", "curve_edge 1 1 1"), S("poly_new 0 0 1 0 1 1 0 1", "curve_edge 1 1 -1"), S("poly_new 0 0 1 0 1 1 0 1", "curve_edge 1 1 -1", "curve_edge 1 1 -1"),
     S(SQ, "curve_edge 1 1 3", "curve_edge 1 1 3"), S(SQ, "curve_edge 1 1 3", "curve_edge 1 1 -3"), S(SQ, "curve_edge 1 1 3", "curve_edge 1 1 0"), S(SQ, "curve_edge 1 1 3", "curve_edge 1 1 0", "curve_edge 1 1 0"),
     S(SQ, "curve_edge 1 1 3", "curve_edge 1 2 3", "curve_edge 1 3 3", "curve_edge 1 4 3"), S(TR, "curve_edge 1 1 3"), S(TR, "curve_edge 1 2 3"), S(TR, "curve_edge 1 3 3"), S(TR, "curve_edge 1 3 20"), S(TR, "curve_edge 1 3 21"),
     S(LS, "curve_edge 1 2 5"), S(LS, "curve_edge 1 4 5"), S(LS, "curve_edge 1 4 6"), S(LS, "curve_edge 1 5 -5"), S(LS, "curve_edge 1 6 10"), S(LS, "curve_edge 1 6 11"),
     S(SQ, "curve_edge 1 5 1"), S(SQ, "curve_edge 1 0 1"), S(SQ, "curve_edge 2 1 1"), S(SQ, "curve_edge 0 1 1"), S("curve_edge 1 1 1"), S(SQ, "move_node 1 4 1 0", "curve_edge 1 4 1"),
     S("poly_new 0 0 99999 0 99999 10 0 10", "curve_edge 1 1 49999"), S("poly_new 0 0 99999 0 99999 10 0 10", "curve_edge 1 1 50000"), S("poly_new 0 0 99999 0 99999 10 0 10", "curve_edge 1 1 -50000")] +
    junk(SQ, "curve_edge", ["1", "2", "3"]) +
    [ur(SQ, "curve_edge 1 1 3", "curve_edge 1 2 3", "curve_edge 1 3 3", "curve_edge 1 4 3"), ur(LS, "curve_edge 1 1 3", "curve_edge 1 1 2", "curve_edge 1 1 -2", "curve_edge 1 1 0"),
     S(SQ, "curve_edge 1 1 3", "undo", "redo"), S(SQ, "curve_edge 1 1 6", "undo")])

# ------------------------------------------------------------------------------------------------------------------------------ morph edits
FACES = ["top", "bottom", "s1", "s2", "s3", "s4"]


def face_cases(cmd, ds):
    out = []
    for f in FACES:
        for d in ds:
            out.append(S(MSQ, "%s 1 %s %d" % (cmd, f, d)))
    return out




def face_bad(cmd, with_d=True):
    out = []
    for f in ("Top", "BOTTOM", "side1", "s0", "s5", "s", "s-1", "s+1", "s1.5", "sx", "S1", "t", "tops", "bottom1", "s12", "s999999999", "s1234567890", "1", "s\t1", "s1\xa0", "\x00s1", "s\r1"):
        out.append(S(MSQ, "%s 1 %s%s" % (cmd, f, " 1" if with_d else "")))
    return out


row("D8-ARCHICAD-CENSUS-0102", "ArchicadPullFace", "pull_face", "Pull Face (Morph Tool)",
    "moves a face of prism m (top, bottom, or side s<N> that is a horizontal or vertical outline edge) outward by a whole number d of at least 1, refused for any other face, a distance below 1, a coordinate beyond 99999, or a missing prism, and answers the new doubled volume (outline doubled area times height), in one undo step",
    "pulling by a drawn path, new faces from oblique pulls and the reference program's preview of the pulled solid",
    face_cases("pull_face", (1, 7)) + [S(MSQ, "pull_face 1 top 0"), S(MSQ, "pull_face 1 top -1"), S(MSQ, "pull_face 1 s2 0"), S(MSQ, "pull_face 1 s2 -1"), S(MSQ, "pull_face 1 bottom -3"),
     S(MLS, "pull_face 1 s4 2"), S(MLS, "pull_face 1 s5 2"), S(MLS, "pull_face 1 s6 3"), S(MLS, "pull_face 1 s3 4"), S(MLS, "pull_face 1 bottom 2", "pull_face 1 top 2"), S(MTR, "pull_face 1 s1 3"), S(MTR, "pull_face 1 s2 3"),
     S(MTR, "pull_face 1 s3 3"), S(MTR, "pull_face 1 top 3"), S(MSQ, "pull_face 1 s01 3"), S(MSQ, "pull_face 1 s004 3"),
     S(SQ, "morph_new 1 0 99998", "pull_face 1 top 1"), S(SQ, "morph_new 1 0 99998", "pull_face 1 top 2"), S(SQ, "morph_new 1 -99998 5", "pull_face 1 bottom 1"), S(SQ, "morph_new 1 -99998 5", "pull_face 1 bottom 2"),
     S(SQ, "morph_new 1 0 5", "pull_face 1 top 99994"), S(SQ, "morph_new 1 0 5", "pull_face 1 top 99995"), S(SQ, "morph_new 1 -5 0", "pull_face 1 bottom 99994"), S(SQ, "morph_new 1 -5 0", "pull_face 1 bottom 99995"),
     S("poly_new 0 0 99998 0 99998 10 0 10", "morph_new 1 0 1", "pull_face 1 s2 1"), S("poly_new 0 0 99998 0 99998 10 0 10", "morph_new 1 0 1", "pull_face 1 s2 2"),
     S("poly_new 0 0 99999 0 99999 10 0 10", "morph_new 1 0 1", "pull_face 1 s2 1"), S("poly_new -99999 0 0 0 0 10 -99999 10", "morph_new 1 0 1", "pull_face 1 s4 1"),
     S("poly_new 0 0 10 0 10 10 0 10", "morph_new 1 0 1", "pull_face 1 s1 99989"), S("poly_new 0 0 10 0 10 10 0 10", "morph_new 1 0 1", "pull_face 1 s1 99990"),
     S(MSQ, "pull_face 2 top 1"), S(MSQ, "pull_face 0 top 1"), S(MSQ, "pull_face -1 top 1"), S("pull_face 1 top 1"), S(MSQ, "pull_face 1 top 999999999"), S(MSQ, "pull_face 1 top x"), S(MSQ, "pull_face x top 1"),
     S(MSQ, "pull_face 1 top 1", "pull_face 1 bottom 1", "pull_face 1 s1 1", "pull_face 1 s2 1")] + face_bad("pull_face") +
    [S(MSQ, "pull_face 1 top 1 1"), S(MSQ, "pull_face 1 top"), S(MSQ, "pull_face 1"), S(MSQ, "pull_face"), S(MSQ, "pull_face  1 top 1"), S(MSQ, "pull_face 1 top 1 "), S(MSQ, "pull_face 1.5 top 1"), S(MSQ, "pull_face 1 top 1.5"),
     S(MSQ, "pull_face 1 top +1"), S(MSQ, "pull_face 1 top -"), S(MSQ, "pull_face 1 top 1234567890"), S(MSQ, "pull_face \t1 top 1"), S(MSQ, "pull_face 1\xa0 top 1"), S(MSQ, "pull_face 1 top \r1"), S(MSQ, "pull_face 1 top 1\f"),
     S(MSQ, "pull_face 1 top \x001"), S(MSQ, "pull_face 1 top \x1f1"), S(MSQ, "pull_face 1 top 1\x00"), S(MSQ, "PULL_FACE 1 top 1"), S(MSQ, "pull_face\t1 top 1")] +
    [ur(MSQ, "pull_face 1 top 1", "pull_face 1 bottom 2", "pull_face 1 s1 3", "pull_face 1 s3 4"), ur(MLS, "pull_face 1 s1 1", "pull_face 1 s1 1", "pull_face 1 s2 1", "pull_face 1 top 5"),
     S(MSQ, "pull_face 1 top 3", "undo", "redo"), S(MSQ, "pull_face 1 top 0", "undo")])

row("D8-ARCHICAD-CENSUS-0104", "ArchicadOffsetFace", "offset_face", "Offset Face (Morph Tool)",
    "moves a face of prism m (top, bottom, or side s<N> that is a horizontal or vertical outline edge) along its outward normal by a whole number d that is not 0 (a negative d moves it inward), refused for a distance of 0, a prism that would lose its height or its area, a coordinate beyond 99999, any other face, or a missing prism, and answers the new doubled volume, in one undo step",
    "offsetting faces that are not axis-parallel, offsets with a drawn reference and the reference program's preview",
    face_cases("offset_face", (2, -2)) + [S(MSQ, "offset_face 1 top 0"), S(MSQ, "offset_face 1 s1 0"), S(MSQ, "offset_face 1 top -4"), S(MSQ, "offset_face 1 top -5"), S(MSQ, "offset_face 1 top -6"),
     S(MSQ, "offset_face 1 bottom -4"), S(MSQ, "offset_face 1 bottom -5"), S(MSQ, "offset_face 1 bottom -6"), S(MSQ, "offset_face 1 bottom 4"), S(MSQ, "offset_face 1 s1 -9"), S(MSQ, "offset_face 1 s1 -10"), S(MSQ, "offset_face 1 s1 -11"),
     S(MSQ, "offset_face 1 s2 -9"), S(MSQ, "offset_face 1 s2 -10"), S(MSQ, "offset_face 1 s3 -10"), S(MSQ, "offset_face 1 s4 -10"), S(MSQ, "offset_face 1 s4 -9"),
     S(MLS, "offset_face 1 s4 -5"), S(MLS, "offset_face 1 s5 5"), S(MLS, "offset_face 1 s6 -2"), S(MLS, "offset_face 1 s1 -1"), S(MTR, "offset_face 1 s2 -1"), S(MTR, "offset_face 1 s1 1"), S(MTR, "offset_face 1 s3 -3"),
     S(SQ, "morph_new 1 0 99998", "offset_face 1 top 1"), S(SQ, "morph_new 1 0 99998", "offset_face 1 top 2"), S(SQ, "morph_new 1 -99998 5", "offset_face 1 bottom 1"), S(SQ, "morph_new 1 -99998 5", "offset_face 1 bottom 2"),
     S(SQ, "morph_new 1 0 5", "offset_face 1 top 99994"), S(SQ, "morph_new 1 0 5", "offset_face 1 top 99995"), S(SQ, "morph_new 1 0 5", "offset_face 1 bottom 99994"), S(SQ, "morph_new 1 0 5", "offset_face 1 bottom 99995"),
     S(SQ, "morph_new 1 0 5", "offset_face 1 top -99994"), S(SQ, "morph_new 1 0 5", "offset_face 1 bottom -99994"),
     S("poly_new 0 0 99998 0 99998 10 0 10", "morph_new 1 0 1", "offset_face 1 s2 1"), S("poly_new 0 0 99998 0 99998 10 0 10", "morph_new 1 0 1", "offset_face 1 s2 2"),
     S("poly_new -99998 0 0 0 0 10 -99998 10", "morph_new 1 0 1", "offset_face 1 s4 1"), S("poly_new -99998 0 0 0 0 10 -99998 10", "morph_new 1 0 1", "offset_face 1 s4 2"),
     S(MSQ, "offset_face 2 top 1"), S(MSQ, "offset_face 0 top 1"), S("offset_face 1 top 1"), S(MSQ, "offset_face 1 top 999999999"), S(MSQ, "offset_face 1 top -999999999"), S(MSQ, "offset_face 1 s01 3"),
     S(MSQ, "offset_face 1 top 1", "offset_face 1 top -1", "offset_face 1 bottom 1", "offset_face 1 bottom -1")] + face_bad("offset_face") +
    [S(MSQ, "offset_face 1 top 1 1"), S(MSQ, "offset_face 1 top"), S(MSQ, "offset_face 1"), S(MSQ, "offset_face"), S(MSQ, "offset_face  1 top 1"), S(MSQ, "offset_face 1 top 1 "), S(MSQ, "offset_face 1.5 top 1"),
     S(MSQ, "offset_face 1 top 1.5"), S(MSQ, "offset_face 1 top +1"), S(MSQ, "offset_face 1 top -"), S(MSQ, "offset_face 1 top 1234567890"), S(MSQ, "offset_face 1 top -1234567890"), S(MSQ, "offset_face \t1 top 1"),
     S(MSQ, "offset_face 1\xa0 top 1"), S(MSQ, "offset_face 1 top \r1"), S(MSQ, "offset_face 1 top 1\f"), S(MSQ, "offset_face 1 top \x001"), S(MSQ, "offset_face 1 top \x1f1"), S(MSQ, "OFFSET_FACE 1 top 1")] +
    [ur(MSQ, "offset_face 1 top 1", "offset_face 1 bottom -1", "offset_face 1 s1 2", "offset_face 1 s3 -2"), ur(MLS, "offset_face 1 s1 1", "offset_face 1 s2 -1", "offset_face 1 s3 1", "offset_face 1 top -2"),
     S(MSQ, "offset_face 1 top -3", "undo", "redo"), S(MSQ, "offset_face 1 top -5", "undo")])

row("D8-ARCHICAD-CENSUS-0105", "ArchicadDivideEdge", "divide_edge", "Divide Edge (Morph Tool)",
    "inserts a node into a horizontal or vertical outline edge i of prism m at the whole-number distance t (1 up to one less than the edge length) from its start node, both halves keeping the face flag of the edge, refused for any other edge, a distance outside that range, a thirteenth node, or a missing prism, and answers the new node count (the doubled volume is unchanged), in one undo step",
    "dividing oblique edges and curved edges, dividing at a picked point and the reference program's preview",
    [S(MSQ, "divide_edge 1 %d %d" % (i, t)) for i in (1, 2, 3, 4) for t in (1, 4, 9)] + [S(MSQ, "divide_edge 1 1 0"), S(MSQ, "divide_edge 1 1 10"), S(MSQ, "divide_edge 1 1 11"), S(MSQ, "divide_edge 1 1 -1"), S(MSQ, "divide_edge 1 3 10"), S(MSQ, "divide_edge 1 3 0"),
     S(MLS, "divide_edge 1 3 9"), S(MLS, "divide_edge 1 3 10"), S(MLS, "divide_edge 1 4 3"), S(MLS, "divide_edge 1 6 19"), S(MLS, "divide_edge 1 6 20"), S(MLS, "divide_edge 1 5 9"), S(MTR, "divide_edge 1 1 5"), S(MTR, "divide_edge 1 2 5"), S(MTR, "divide_edge 1 3 39"),
     S(MTR, "divide_edge 1 3 40"), S(MSQ, "flip_face 1 s1", "divide_edge 1 1 4"), S(MSQ, "flip_face 1 s2", "divide_edge 1 1 4"), S(MSQ, "flip_face 1 s4", "divide_edge 1 4 3"), S(MSQ, "flip_face 1 s4", "divide_edge 1 3 3"),
     S(MSQ, "flip_face 1 top", "divide_edge 1 2 5"), S(MSQ, "flip_face 1 bottom", "divide_edge 1 2 5"), S(MSQ, "divide_edge 1 1 4", "divide_edge 1 2 3", "divide_edge 1 1 2", "divide_edge 1 5 3"),
     S(MSQ, "divide_edge 1 5 1"), S(MSQ, "divide_edge 1 0 1"), S(MSQ, "divide_edge 2 1 1"), S(MSQ, "divide_edge 0 1 1"), S("divide_edge 1 1 1"), S(MSQ, "divide_edge 1 -1 1"), S(MSQ, "divide_edge 1 999999999 1"),
     S(M12, "divide_edge 1 1 1"), S(M12, "divide_edge 1 12 1"), S(M12, "divide_edge 1 3 1"), S(M12, "delete_node 1 6", "morph_new 1 0 3", "divide_edge 2 1 1"), S(M12, "delete_node 1 6", "morph_new 1 0 3", "divide_edge 2 1 1", "divide_edge 2 1 1"),
     S("poly_new 0 0 99999 0 99999 10 0 10", "morph_new 1 0 1", "divide_edge 1 1 99998"), S("poly_new 0 0 99999 0 99999 10 0 10", "morph_new 1 0 1", "divide_edge 1 1 99999"),
     S(MSQ, "divide_edge 1 1 5", "undo", "divide_edge 1 1 6"), S(SQ, "morph_new 1 0 5", "curve_edge 1 1 3", "morph_new 1 0 5", "divide_edge 2 1 5")] +
    junk(MSQ, "divide_edge", ["1", "2", "3"]) +
    [ur(MSQ, "divide_edge 1 1 1", "divide_edge 1 1 1", "divide_edge 1 1 1", "divide_edge 1 3 4"), ur(MLS, "divide_edge 1 1 5", "divide_edge 1 1 5", "divide_edge 1 3 5", "divide_edge 1 6 5"),
     S(MSQ, "divide_edge 1 1 3", "undo", "redo"), S(MSQ, "divide_edge 1 1 10", "undo")])

row("D8-ARCHICAD-CENSUS-0106", "ArchicadFlipFace", "flip_face", "Flip Face (Morph Tool)",
    "reverses the normal of a face of prism m (top, bottom or side s<N>) by toggling its flag, so a second flip restores it, leaving the geometry and volume as they were, refused for any other face or a missing prism; it answers the face and its new flag, in one undo step",
    "the shading shown for a flipped face and what the reference program does to neighbouring faces",
    [S(MSQ, "flip_face 1 %s" % f) for f in FACES] + [S(MSQ, "flip_face 1 %s" % f, "flip_face 1 %s" % f) for f in FACES] + [S(MSQ, "flip_face 1 top", "flip_face 1 bottom", "flip_face 1 s1", "flip_face 1 s4", "flip_face 1 s1"),
     S(MLS, "flip_face 1 s6"), S(MLS, "flip_face 1 s7"), S(MLS, "flip_face 1 s1", "flip_face 1 s3", "flip_face 1 s5"), S(MTR, "flip_face 1 s3"), S(MTR, "flip_face 1 s4"), S(MSQ, "flip_face 1 s01"), S(MSQ, "flip_face 2 top"), S(MSQ, "flip_face 0 top"),
     S(MSQ, "flip_face -1 top"), S("flip_face 1 top"), S(MSQ, "flip_face 1 top", "split_morph 1 2", "flip_face 2 top", "flip_face 1 bottom"), S(MSQ, "flip_face 1 s1", "morph_new 1 0 5", "flip_face 2 s1")] + face_bad("flip_face", with_d=False) +
    [S(MSQ, "flip_face 1 top 1"), S(MSQ, "flip_face 1"), S(MSQ, "flip_face"), S(MSQ, "flip_face  1 top"), S(MSQ, "flip_face 1 top "), S(MSQ, "flip_face 1.5 top"), S(MSQ, "flip_face x top"), S(MSQ, "flip_face +1 top"), S(MSQ, "flip_face - top"),
     S(MSQ, "flip_face 1234567890 top"), S(MSQ, "flip_face \t1 top"), S(MSQ, "flip_face 1\xa0 top"), S(MSQ, "flip_face \r1 top"), S(MSQ, "flip_face 1\f top"), S(MSQ, "flip_face \x001 top"), S(MSQ, "flip_face \x1f1 top"),
     S(MSQ, "FLIP_FACE 1 top"), S(MSQ, "flip_face\t1 top"), S(MSQ, "flip_face 1 top\t"), S(MSQ, "flip_face 1 \ttop")] +
    [ur(MSQ, "flip_face 1 top", "flip_face 1 bottom", "flip_face 1 s1", "flip_face 1 s2"), ur(MLS, "flip_face 1 s1", "flip_face 1 s1", "flip_face 1 s2", "flip_face 1 s6"),
     S(MSQ, "flip_face 1 top", "undo", "redo"), S(MSQ, "flip_face 1 s5", "undo")])

row("D8-ARCHICAD-CENSUS-0107", "ArchicadSplitMorph", "split_morph", "Split Morph (Morph Tool)",
    "cuts prism m at the whole-number height c strictly between its bottom and top into the lower part (keeping the number) and an upper part (the next free prism number), both keeping the outline and the face flags, refused for a cut at or outside the bottom or top or a missing prism, and answers both doubled volumes (they add up to the original), in one undo step",
    "splitting by an arbitrary plane or line and the reference program's treatment of attached elements",
    [S(MSQ, "split_morph 1 %d" % c) for c in (1, 2, 3, 4)] + [S(MSQ, "split_morph 1 0"), S(MSQ, "split_morph 1 5"), S(MSQ, "split_morph 1 -1"), S(MSQ, "split_morph 1 6"), S(MSQ, "split_morph 1 99999"), S(MSQ, "split_morph 1 -99999"),
     S(MLS, "split_morph 1 -2"), S(MLS, "split_morph 1 -3"), S(MLS, "split_morph 1 3"), S(MLS, "split_morph 1 4"), S(MLS, "split_morph 1 0", "split_morph 1 -1", "split_morph 2 2"), S(MTR, "split_morph 1 1"),
     S(MSQ, "flip_face 1 top", "flip_face 1 s2", "split_morph 1 2"), S(MSQ, "flip_face 1 bottom", "split_morph 1 3"), S(MSQ, "split_morph 1 2", "split_morph 1 1", "split_morph 2 4", "split_morph 3 3"),
     S(MSQ, "split_morph 1 2", "split_morph 2 2"), S(MSQ, "split_morph 1 2", "split_morph 3 2"), S(MSQ, "split_morph 1 2", "undo", "split_morph 1 3"), S(MSQ, "split_morph 1 2", "undo", "redo", "split_morph 1 1"),
     S(MSQ, "morph_new 1 0 3", "split_morph 2 1", "split_morph 1 1"), S(MSQ, "split_morph 2 1"), S(MSQ, "split_morph 0 1"), S(MSQ, "split_morph -1 1"), S("split_morph 1 1"), S(MSQ, "split_morph 1 999999999"),
     S(MSQ, "split_morph 1 -999999999"), S("poly_new 0 0 300 0 300 200 0 200", "morph_new 1 -99999 99999", "split_morph 1 0", "split_morph 1 99998", "split_morph 2 -99998")] +
    junk(MSQ, "split_morph", ["1", "2"]) +
    [ur(MSQ, "split_morph 1 1", "split_morph 1 1", "split_morph 1 1", "split_morph 1 3"), ur(MLS, "split_morph 1 3", "split_morph 1 2", "split_morph 1 1", "split_morph 2 3"),
     S(MSQ, "split_morph 1 2", "undo", "redo"), S(MSQ, "split_morph 1 0", "undo")])

# ------------------------------------------------------------------------------------------------------------------------------ mesh, window
row("D8-ARCHICAD-CENSUS-0115", "ArchicadDeleteMeshPoints", "mesh_delete_points", "Delete Mesh Points (Mesh Tool)",
    "removes the listed points (numbered from 1, a number named twice counts once) from mesh h, refused when a point number is outside the mesh, a number is malformed, no point is listed, the mesh is missing, or fewer than 3 points would remain; it answers the points left and the sum of their heights, in one undo step",
    "the triangulation of the remaining points, hole filling and the reference program's mesh editing preview",
    [S(MESH5, "mesh_delete_points 1 %s" % a) for a in ("1", "3", "5", "1 2", "1 5", "2 4", "1 1", "5 1 5", "1 2 3", "1 2 2", "3 1 5", "2 3 4 5")] +
    [S(MESH5, "mesh_delete_points 1 1 2 3 4"), S(MESH5, "mesh_delete_points 1 1 2 3 4 5"), S(MESH5, "mesh_delete_points 1 1 2 3 4 4 3 2 1"), S(MESH5, "mesh_delete_points 1 0"), S(MESH5, "mesh_delete_points 1 6"), S(MESH5, "mesh_delete_points 1 1 6"),
     S(MESH5, "mesh_delete_points 1 -1"), S(MESH5, "mesh_delete_points 1 999999999"), S(MESH5, "mesh_delete_points 2 1"), S(MESH5, "mesh_delete_points 0 1"), S(MESH5, "mesh_delete_points -1 1"), S(MESH5, "mesh_delete_points 1"),
     S(MESH5, "mesh_delete_points"), S("mesh_delete_points 1 1"), S(MESH5, "mesh_new 1 1 -4 2 2 -5 3 3 -6", "mesh_delete_points 2 3"), S(MESH5, "mesh_new 1 1 -4 2 2 -5 3 3 -6", "mesh_delete_points 2 1 2 3"),
     S(MESH5, "mesh_new 1 1 -4 2 2 -5 3 3 -6", "mesh_delete_points 2 1", "mesh_delete_points 1 1"), S(MESH5, "mesh_delete_points 1 1", "mesh_delete_points 1 4"), S(MESH5, "mesh_delete_points 1 1", "mesh_delete_points 1 5"),
     S("mesh_new 0 0 99999 1 0 -99999 0 1 5 7 7 7", "mesh_delete_points 1 1", "mesh_delete_points 1 3"), S("mesh_new 0 0 0 1 0 0 0 1 0 5 5 -3", "mesh_delete_points 1 4")] +
    junk(MESH5, "mesh_delete_points", ["1", "2"]) +
    [S("mesh_new 1 2 3"), S("mesh_new 1 2 3 4 5 6 7 8"), S("mesh_new 1 2 3 4 5 6 7 8 9 10"), S("mesh_new 1 2 3 4 5 6 7 8 9"), S("mesh_new " + " ".join("%d 0 %d" % (i, i) for i in range(12))), S("mesh_new " + " ".join("%d 0 %d" % (i, i) for i in range(13))),
     S("mesh_new 99999 -99999 99999 -99999 99999 -99999 0 0 0"), S("mesh_new 100000 0 0 0 0 0 0 0 0"), S("mesh_new 0 0 0 -100000 0 0 0 0 0"), S("mesh_new 0 0 100000 0 0 0 0 0 0"), S("mesh_new 0 0 0 0 0 0 0 0 -100000"),
     S("mesh_new 1 2 x 4 5 6 7 8 9"), S("mesh_new 1 2 3 4 5 6 7 8 1.5"), S("mesh_new 1 2 3 4 5 6 7 8 +9"), S("mesh_new 1 2 3 4 5 6 7 8 \t9"), S("mesh_new 1 2 3 4 5 6 7 8 9\xa0"), S("mesh_new"), S("mesh_new 1 2 3 4 5 6 7 8 9", "mesh_new 0 0 0 1 1 1 2 2 2"),
     S("mesh_new 1 2 3 4 5 6 7 8 9", "undo", "mesh_new 0 0 0 1 1 1 2 2 2"), S("mesh_new 1 2 3 4 5 6 7 8 9 ", "mesh_new  1 2 3 4 5 6 7 8 9")] +
    [ur(MESH5, "mesh_delete_points 1 1", "mesh_delete_points 1 1", "mesh_delete_points 1 1", "mesh_delete_points 1 2"), ur(MESH5, "mesh_delete_points 1 5", "mesh_new 1 1 1 2 2 2 3 3 3", "mesh_delete_points 2 1", "mesh_delete_points 1 2 3"),
     S(MESH5, "mesh_delete_points 1 2 3", "undo", "redo"), S(MESH5, "mesh_delete_points 1 1 2 3", "undo")])

W_H = "window_new 0 0 100 0 30 7"
W_V = "window_new 5 0 5 100 8 20"
row("D8-ARCHICAD-CENSUS-0154", "ArchicadWindowOrientationFlip", "window_flip", "Window Orientation Flip (Door and Window Tool)",
    "mirrors window k across the centre line of its horizontal or vertical wall (the coordinate across the wall becomes twice the wall's coordinate minus its own, the one along the wall stays) and toggles its flipped flag, so a second flip restores it, refused for a missing window, a malformed number, or a mirrored coordinate beyond 99999 in absolute value; it answers the new position and flag, in one undo step",
    "walls that are not axis-parallel, reveal and hinge handling and the reference program's door swing",
    [S(W_H, "window_flip 1"), S(W_H, "window_flip 1", "window_flip 1"), S(W_V, "window_flip 1"), S(W_V, "window_flip 1", "window_flip 1"), S("window_new 0 0 100 0 30 0", "window_flip 1"), S("window_new 5 0 5 100 5 20", "window_flip 1"),
     S("window_new 100 0 0 0 30 -7", "window_flip 1"), S("window_new 5 100 5 0 2 20", "window_flip 1"), S("window_new 0 -50 100 -50 0 -20", "window_flip 1"), S("window_new 0 -50 100 -50 100 -80", "window_flip 1"),
     S("window_new 0 99999 100 99999 50 99999", "window_flip 1"), S("window_new 0 99999 100 99999 50 99998", "window_flip 1"), S("window_new 0 99999 100 99999 50 -99999", "window_flip 1"), S("window_new 0 99999 100 99999 50 -99998", "window_flip 1"),
     S("window_new 0 50000 100 50000 50 -49999", "window_flip 1"), S("window_new 0 50000 100 50000 50 -50000", "window_flip 1"), S("window_new 0 50000 100 50000 50 -49998", "window_flip 1"),
     S("window_new 99999 0 99999 100 -99999 5", "window_flip 1"), S("window_new 99999 0 99999 100 99999 5", "window_flip 1"), S("window_new 99999 0 99999 100 99998 5", "window_flip 1"),
     S("window_new -99999 0 -99999 100 99999 5", "window_flip 1"), S("window_new -99999 0 -99999 100 -99998 5", "window_flip 1"), S("window_new 0 -99999 100 -99999 50 99999", "window_flip 1"), S("window_new 0 -99999 100 -99999 50 99998", "window_flip 1"),
     S(W_H, W_V, "window_flip 2"), S(W_H, W_V, "window_flip 1", "window_flip 2", "window_flip 1"), S(W_H, "window_flip 2"), S(W_H, "window_flip 0"), S(W_H, "window_flip -1"), S("window_flip 1"), S(W_H, "window_flip 999999999")] +
    junk(W_H, "window_flip", ["1"]) +
    [S("window_new 0 0 100 0 0 7"), S("window_new 0 0 100 0 100 7"), S("window_new 0 0 100 0 -1 7"), S("window_new 0 0 100 0 101 7"), S("window_new 5 0 5 100 8 0"), S("window_new 5 0 5 100 8 100"), S("window_new 5 0 5 100 8 -1"),
     S("window_new 5 0 5 100 8 101"), S("window_new 100 0 0 0 100 3"), S("window_new 100 0 0 0 0 3"), S("window_new 100 0 0 0 101 3"), S("window_new 5 100 5 0 5 0"), S("window_new 5 100 5 0 5 101"), S("window_new 0 0 100 100 5 5"),
     S("window_new 0 0 0 0 0 0"), S("window_new 0 0 100 0"), S("window_new 0 0 100 0 5 5 5"), S("window_new 0 0 100 0 5 x"), S("window_new 0 0 100 0 5 1.5"), S("window_new 0 0 100 0 5 +1"), S("window_new 0 0 100 0 5 \t1"),
     S("window_new 0 0 100 0 100000 0"), S("window_new 0 0 100000 0 5 0"), S("window_new 0 0 -100000 0 -5 0"), S("window_new 0 100000 100 100000 5 0"), S("window_new 0 0 100 0 5 100000"), S("window_new 0 0 100 0 5 -100000"),
     S("window_new 0 0 100 0 5 3", "window_new 5 0 5 100 5 3"), S("window_new 0 0 100 0 5 3", "undo", "window_new 5 0 5 100 5 3"), S("window_new 0 0 100 0 5 3 "), S("window_new  0 0 100 0 5 3")] +
    [ur(W_H, "window_flip 1", "window_flip 1", "window_flip 1", "window_flip 1"), ur(W_V, "window_flip 1", W_H, "window_flip 2", "window_flip 1"),
     S(W_H, "window_flip 1", "undo", "redo"), S(W_H, "window_flip 5", "undo")])

# ------------------------------------------------------------------------------------------------------------------------------ profile, origin, revert, view
SELSQ = [SQ, "select 1"]
row("D8-ARCHICAD-CENSUS-0026", "ArchicadCreateProfileFromSelection", "profile_create", "Create Profile from Selection (Design)",
    "stores the outline of the selected polygon (nodes and edge bulges, in the polygon's order) as a profile with the given name (1 to 32 letters, digits, underscore or minus; no two names equal ignoring letter case), refused when no polygon is selected, the name is malformed or taken, or the argument count is wrong; it answers the name and the doubled area, in one undo step; select is not an undo step",
    "profiles with holes, the profile manager's library, preview and the reference program's complex-profile file",
    [S(SELSQ, "profile_create Wall1"), S(SELSQ, "profile_create W"), S(SELSQ, "profile_create A_b-1"), S(SELSQ, "profile_create " + "n" * 32), S(SELSQ, "profile_create " + "n" * 33), S(SELSQ, "profile_create 0"), S(SELSQ, "profile_create -"),
     S(SELSQ, "profile_create _"), S(SELSQ, "profile_create a.b"), S(SELSQ, "profile_create a,b"), S(SELSQ, "profile_create a/b"), S(SELSQ, "profile_create a:b"), S(SELSQ, "profile_create a@b"), S(SELSQ, "profile_create a[b"), S(SELSQ, "profile_create a`b"),
     S(SELSQ, "profile_create a{b"), S(SELSQ, "profile_create \xe4"), S(SELSQ, "profile_create \xa0"), S(SELSQ, "profile_create a\xa0"), S(SELSQ, "profile_create \tW"), S(SELSQ, "profile_create W\t"), S(SELSQ, "profile_create W\r"), S(SELSQ, "profile_create \fW"),
     S(SELSQ, "profile_create \x1fW"), S(SELSQ, "profile_create W\x00"), S(SELSQ, "profile_create \x7fW"), S(SELSQ, "profile_create /"), S(SELSQ, "profile_create @"), S(SELSQ, "profile_create ["), S(SELSQ, "profile_create `"), S(SELSQ, "profile_create {"),
     S(SELSQ, "profile_create :"), S(SELSQ, "profile_create ."), S(SELSQ, "profile_create Wall1", "profile_create wall1"), S(SELSQ, "profile_create Wall1", "profile_create WALL1"), S(SELSQ, "profile_create Wall1", "profile_create Wall2"),
     S(SELSQ, "profile_create Wall1", "profile_create Wall1"), S(SELSQ, "profile_create Zz", "profile_create zZ"), S(SELSQ, "profile_create AZ", "profile_create az"), S(SELSQ, "profile_create A", "profile_create B", "profile_create a"),
     S(SQ, "profile_create W"), S(SQ, "select 1", "select none", "profile_create W"), S(SQ, "select 1", "profile_create W", "select none", "profile_create X"), S(SQ, "select 2"), S(SQ, "select 0"), S(SQ, "select -1"), S(SQ, "select none"),
     S(SQ, "select None"), S(SQ, "select NONE"), S(SQ, "select 1", "select 1"), S(SQ, "select"), S(SQ, "select 1 2"), S(SQ, "select x"), S(SQ, "select 1.5"), S(SQ, "select 1234567890"), S(SQ, "select 999999999"), S(SQ, "select \t1"), S(SQ, "select 1\xa0"),
     S(SQ, "select 1", "undo"), S(SQ, "select 1", "select none", "undo", "redo"), S(SQ, "select 1", LS, "select 2", "profile_create L1", "profile_create L2"), S(LS, SQ, "select 2", "profile_create Sq", "select 1", "profile_create Ls"),
     S(SQ, "curve_edge 1 1 3", "select 1", "profile_create C1"), S(TR, "select 1", "profile_create T"), S(SQ, "select 1", "move_node 1 1 2 2", "profile_create M", "move_node 1 1 1 1"), S("poly_new 0 0 0 10 10 10 10 0", "select 1", "profile_create Cw"),
     S(SELSQ, "undo", "profile_create W"), S(SELSQ, "undo"), S(SELSQ, "profile_create W", "undo"), S(SELSQ, "profile_create W", "undo", "select 1"), S("profile_create W"), S("profile_create"), S(SELSQ, "profile_create"), S(SELSQ, "profile_create A B"),
     S(SELSQ, "profile_create  A"), S(SELSQ, "profile_create A "), S(SELSQ, "PROFILE_CREATE A"), S(SELSQ, "profile_create ", "profile_create A")] +
    [ur(SELSQ, "profile_create A", "profile_create B", "profile_create C", "profile_create D"), ur(S(LS, "select 1"), "profile_create A", "poly_new 0 0 5 0 5 5", "profile_create C", "profile_create D"),
     S(SELSQ, "profile_create W", "undo", "redo"), S(SELSQ, "profile_create W!", "undo")])

row("D8-ARCHICAD-CENSUS-0037", "ArchicadLocalOrigin", "local_origin", "Local Origin (View > Grid and Editing Plane)",
    "sets the input origin to the whole-number point x y (coordinates up to 99999 in absolute value), after which the point command places the cursor at the origin plus the typed point (the result must stay within 99999), refused when the origin is already there or the numbers are malformed or out of range; it answers the new origin, in one undo step; point is an undo step too",
    "the on-screen axes, snapping to the local origin and the reference program's temporary grid",
    [S("local_origin 10 20"), S("local_origin 0 0"), S("local_origin -5 7", "point 1 2"), S("local_origin 10 20", "point 1 2", "point -10 -20"), S("local_origin 10 20", "local_origin 10 20"), S("local_origin 10 20", "local_origin 10 21"),
     S("local_origin 10 20", "local_origin 11 20"), S("local_origin 10 20", "local_origin 0 0"), S("local_origin 0 5"), S("local_origin 5 0"), S("local_origin 99999 99999"), S("local_origin -99999 -99999"), S("local_origin 100000 0"), S("local_origin 0 100000"),
     S("local_origin -100000 0"), S("local_origin 0 -100000"), S("local_origin 99999 0", "point 1 0"), S("local_origin 99999 0", "point 0 0"), S("local_origin 99999 0", "point -1 0"), S("local_origin 99999 0", "point -199998 0"),
     S("local_origin 99999 0", "point -199999 0"), S("local_origin 0 99999", "point 0 1"), S("local_origin 0 99999", "point 0 0"), S("local_origin -99999 0", "point -1 0"), S("local_origin -99999 0", "point 1 0"), S("local_origin 0 -99999", "point 0 -1"),
     S("local_origin 0 -99999", "point 0 1"), S("point 99999 99999"), S("point 100000 0"), S("point 0 100000"), S("point -99999 -99999"), S("point -100000 0"), S("point 0 -100000"), S("point 1 2", "point 3 4"), S("point 0 0"), S("point 0 1"), S("point 1 0"),
     S("point 1 2", "local_origin 5 5", "point 1 2"), S("point 1"), S("point 1 2 3"), S("point"), S("point x 1"), S("point 1 x"), S("point 1.5 1"), S("point 1 +1"), S("point \t1 1"), S("point 1 1\xa0"), S("point 1 1 "), S("point  1 1"), S("point 1234567890 1"), S("POINT 1 1"),
     S("local_origin"), S("local_origin 1"), S("local_origin 1 2 3"), S("local_origin x 1"), S("local_origin 1 x"), S("local_origin 1.5 1"), S("local_origin 1 +1"), S("local_origin -"), S("local_origin 1 -"), S("local_origin \t1 1"), S("local_origin 1 1\xa0"),
     S("local_origin \r1 1"), S("local_origin 1 \f1"), S("local_origin \x001 1"), S("local_origin 1 \x1f1"), S("local_origin 1234567890 1"), S("local_origin 1 -1234567890"), S("local_origin  1 1"), S("local_origin 1 1 "), S("LOCAL_ORIGIN 1 1"), S("local_origin 999999999 0"),
     S("local_origin 3 4", "undo"), S("local_origin 3 4", "undo", "redo"), S("local_origin 3 4", "point 1 1", "undo", "undo", "redo", "redo")] +
    [ur(S(), "local_origin 1 1", "local_origin 2 2", "local_origin 3 3", "local_origin 4 4"), ur(S("local_origin 5 5"), "point 1 1", "local_origin 2 2", "point 3 3", "local_origin 6 6"),
     S("local_origin 1 1", "local_origin 2 2", "undo", "undo", "local_origin 3 3", "redo")])

row("D8-ARCHICAD-CENSUS-0618", "ArchicadTrackerOriginReset", "tracker_reset", "Tracker Origin Reset (Tracker)",
    "sets the tracker origin to the current cursor point (the point command places the cursor at the input origin plus a typed point), so the relative input becomes 0 0 and later points show their offset from it, refused when the tracker origin is already at the cursor; it answers the new tracker origin, in one undo step",
    "the on-screen tracker, keyboard shortcuts and the reference program's relative-input modes",
    [S("tracker_reset"), S("point 5 5", "tracker_reset"), S("point 5 5", "tracker_reset", "tracker_reset"), S("point 5 5", "tracker_reset", "point 7 9"), S("point 5 5", "tracker_reset", "point 7 9", "tracker_reset"),
     S("point 5 5", "tracker_reset", "point 5 5", "tracker_reset"), S("point 5 5", "tracker_reset", "point 0 0", "tracker_reset"), S("point 0 5", "tracker_reset"), S("point 5 0", "tracker_reset"), S("point -3 -4", "tracker_reset", "point 3 4"),
     S("local_origin 10 10", "point 5 5", "tracker_reset", "local_origin 0 0", "point 1 1", "tracker_reset"), S("point 99999 99999", "tracker_reset"), S("point -99999 -99999", "tracker_reset", "point 99999 99999"),
     S("point 1 1", "tracker_reset", "undo"), S("point 1 1", "tracker_reset", "undo", "redo"), S("point 1 1", "tracker_reset", "undo", "tracker_reset"), S("point 1 1", "undo", "tracker_reset"), S("point 1 1", "tracker_reset", "undo", "undo", "tracker_reset"),
     S("point 1 1", "tracker_reset x"), S("point 1 1", "tracker_reset 1"), S("point 1 1", "tracker_reset "), S("point 1 1", "TRACKER_RESET"), S("point 1 1", "tracker_reset\t"), S("point 1 1", "tracker_reset\xa0"), S("point 1 1", " tracker_reset"), S("point 1 1", "tracker_reset  1")] +
    [ur("point 1 1", "tracker_reset", "point 2 2", "tracker_reset", "point 3 3"), ur(S("point 4 4", "tracker_reset"), "point 5 6", "tracker_reset", "point 7 8", "tracker_reset"),
     S("point 1 1", "tracker_reset", "point 2 2", "tracker_reset", "undo", "undo", "tracker_reset", "redo"), S("point 1 1", "point 2 2", "tracker_reset", "undo", "undo", "undo", "undo", "tracker_reset")])

row("D8-ARCHICAD-CENSUS-0006", "ArchicadRevertToLastSaved", "revert", "Revert to Last Saved (File)",
    "returns the document to the state remembered by the save command (the empty document before the first save), the selection kept when its polygon still exists, refused when the document equals the remembered one; it is one undo step, so undo brings back the edited document; save is not an undo step",
    "files on disk, the unsaved-changes prompt, libraries and the reference program's reload of linked content",
    [S("revert"), S(SQ, "revert"), S(SQ, "save", "revert"), S(SQ, "save", "move_node 1 1 1 1", "revert"), S(SQ, "save", "move_node 1 1 1 1", "revert", "revert"), S(SQ, "save", "move_node 1 1 1 1", "move_node 1 1 -1 -1", "revert"),
     S(SQ, "save", "move_node 1 1 1 1", "revert", "undo"), S(SQ, "save", "move_node 1 1 1 1", "revert", "undo", "redo"), S(SQ, "save", "move_node 1 1 1 1", "revert", "undo", "revert"), S(SQ, "move_node 1 1 1 1", "save", "revert"),
     S(SQ, "save", SQ, "select 2", "revert"), S(SQ, "save", SQ, "select 1", "revert"), S(SQ, "save", "select 1", "revert"), S(SQ, "select 1", "save", SQ, "revert"), S(SQ, "save", SQ, "revert", "undo", "revert", "undo"),
     S(SQ, "save", "window_new 0 0 10 0 5 5", "point 1 1", "local_origin 3 3", "tracker_reset", "revert"), S(SQ, "save", "local_origin 3 3", "revert"), S(SQ, "save", "point 3 3", "revert"), S(SQ, "save", "point 3 3", "tracker_reset", "revert"),
     S(SQ, "save", MESH5, "revert"), S(SQ, "save", "morph_new 1 0 5", "revert"), S(SQ, "save", "select 1", "profile_create P", "revert"), S(SQ, "save", "curve_edge 1 1 3", "revert"), S(SQ, "save", "curve_edge 1 1 3", "curve_edge 1 1 0", "revert"),
     S(SQ, "save", "save", "revert"), S(SQ, "save", "move_node 1 1 1 1", "save", "revert"), S(SQ, "save", "move_node 1 1 1 1", "save", "move_node 1 1 -1 -1", "revert"), S(SQ, "save", "move_node 1 1 1 1", "undo", "revert"),
     S(SQ, "save", "move_node 1 1 1 1", "undo", "redo", "revert"), S(SQ, "save", "fit_window", "revert"), S(SQ, "save", "move_node 1 1 1 1", "fit_window", "revert"), S("save", SQ, "revert", "poly_new 0 0 2 0 2 2"),
     S(SQ, "save x"), S(SQ, "save 1"), S(SQ, "save "), S(SQ, "move_node 1 1 1 1", "revert x"), S(SQ, "move_node 1 1 1 1", "revert 1"), S(SQ, "move_node 1 1 1 1", "REVERT"), S(SQ, "move_node 1 1 1 1", "revert\t"), S(SQ, "move_node 1 1 1 1", "revert "),
     S(SQ, "move_node 1 1 1 1", "revert\xa0"), S(SQ, "move_node 1 1 1 1", "revert\r"), S(SQ, "move_node 1 1 1 1", "revert\x1f"), S(SQ, "move_node 1 1 1 1", "revert\f"), S(SQ, "SAVE"), S(SQ, "save\t")] +
    [ur(S(SQ, "save"), "move_node 1 1 1 1", "revert", "move_node 1 2 1 0", "move_node 1 3 0 1"), ur(S(LS, "save"), "poly_new 0 0 4 0 4 4", "poly_new 0 0 5 0 5 5", "poly_new 0 0 6 0 6 6", "revert"),
     S(SQ, "save", "move_node 1 1 1 1", "undo", "revert"), S(SQ, "save", "move_node 1 1 1 1", "revert", "undo", "undo", "redo", "redo")])

QUAD = "poly_new 0 0 10 0 10 10 0 10"
row("D8-ARCHICAD-CENSUS-0028", "ArchicadFitInWindow", "fit_window", "Fit in Window (View > Zoom)",
    "sets the view to the bounding box of all polygon nodes (twice the centre as a whole-number pair, zoom the smaller of 1000 over the box width and 600 over the box height as an exact fraction) and remembers the earlier view, refused when there is no polygon; it is not an undo step and leaves the document as it was",
    "curved edges, other element kinds, screen margins and the reference program's animated zoom",
    [S(QUAD, "fit_window"), S("poly_new 0 0 1000 0 1000 10 0 10", "fit_window"), S("poly_new 0 0 10 0 10 1000 0 1000", "fit_window"), S("poly_new 0 0 7 0 7 3 0 3", "fit_window"), S("poly_new 0 0 3 0 3 7 0 7", "fit_window"),
     S("poly_new 0 0 1000 0 1000 600 0 600", "fit_window"), S("poly_new 0 0 1000 0 1000 599 0 599", "fit_window"), S("poly_new 0 0 1000 0 1000 601 0 601", "fit_window"), S("poly_new 0 0 999 0 999 600 0 600", "fit_window"),
     S("poly_new 0 0 1001 0 1001 600 0 600", "fit_window"), S("poly_new 0 0 1 0 1 1 0 1", "fit_window"), S("poly_new 0 0 99999 0 99999 99999 0 99999", "fit_window"), S("poly_new -99999 -99999 99999 -99999 99999 99999 -99999 99999", "fit_window"),
     S("poly_new -20 -10 -4 -10 -4 -2 -20 -2", "fit_window"), S("poly_new -3 -3 3 -3 3 4 -3 4", "fit_window"), S("poly_new 0 0 30 0 0 40", "fit_window"), S("poly_new 0 0 30 0 0 40", "poly_new 100 100 130 100 100 120", "fit_window"),
     S(QUAD, "poly_new 100 0 110 0 110 10 100 10", "fit_window"), S(QUAD, "poly_new 0 100 10 100 10 110 0 110", "fit_window"), S(QUAD, "poly_new -50 -50 -40 -50 -40 -40 -50 -40", "fit_window"), S(QUAD, "fit_window", "poly_new 0 0 100 0 100 10 0 10", "fit_window"),
     S(QUAD, "fit_window", "fit_window"), S(QUAD, "fit_window", "fit_window", "fit_window"), S(QUAD, "curve_edge 1 1 3", "fit_window"), S(QUAD, "morph_new 1 0 99", "fit_window"), S(MESH5, "fit_window"), S(QUAD, "move_node 1 1 -5 -5", "fit_window"),
     S("fit_window"), S(MESH5, "fit_window"), S(QUAD, "fit_window", "undo"), S(QUAD, "fit_window", "undo", "redo"), S(QUAD, "fit_window", "save", "revert"), S(QUAD, "save", "move_node 1 1 1 1", "fit_window", "revert", "fit_window"),
     S(QUAD, "fit_window", "move_node 1 1 1 1", "undo", "fit_window"), S(QUAD, "fit_window x"), S(QUAD, "fit_window 1"), S(QUAD, "fit_window "), S(QUAD, "FIT_WINDOW"), S(QUAD, "fit_window\t"), S(QUAD, "fit_window\xa0"), S(QUAD, "fit_window\r"),
     S(QUAD, "fit_window\f"), S(QUAD, "fit_window\x1f"), S(QUAD, " fit_window"), S(QUAD, "fit_window  "), S(QUAD, "fit_windows")] +
    [S(QUAD, "poly_new 0 0 4 0 4 4 0 4", "poly_new 0 0 5 0 5 5 0 5", "poly_new 0 0 6 0 6 6 0 6", "undo", "undo", "fit_window", "redo", "fit_window", "redo", "fit_window"),
     S(QUAD, "fit_window", "poly_new 50 50 60 50 60 60 50 60", "fit_window", "undo", "fit_window", "redo", "undo", "undo", "fit_window", "redo", "redo")])

row("D8-ARCHICAD-CENSUS-0029", "ArchicadFitSelectionInWindow", "fit_selection", "Fit Selection in Window (View > Zoom)",
    "sets the view to the bounding box of the nodes of the selected polygon only (twice the centre as a whole-number pair, zoom the smaller of 1000 over the box width and 600 over the box height as an exact fraction) and remembers the earlier view, refused when no polygon is selected; it is not an undo step and leaves the document as it was",
    "selections of several elements or other element kinds, margins and the reference program's animated zoom",
    [S(QUAD, "select 1", "fit_selection"), S(QUAD, "fit_selection"), S(QUAD, "select 1", "select none", "fit_selection"), S(QUAD, "poly_new 100 100 130 100 100 120", "select 2", "fit_selection"), S(QUAD, "poly_new 100 100 130 100 100 120", "select 1", "fit_selection"),
     S(QUAD, "poly_new 100 100 130 100 100 120", "select 2", "fit_selection", "select 1", "fit_selection"), S(QUAD, "poly_new 100 100 130 100 100 120", "select 2", "fit_selection", "fit_window"), S(QUAD, "poly_new 100 100 130 100 100 120", "fit_window", "select 2", "fit_selection"),
     S("poly_new 0 0 1000 0 1000 10 0 10", "select 1", "fit_selection"), S("poly_new 0 0 10 0 10 1000 0 1000", "select 1", "fit_selection"), S("poly_new 0 0 7 0 7 3 0 3", "select 1", "fit_selection"), S("poly_new 0 0 1000 0 1000 600 0 600", "select 1", "fit_selection"),
     S("poly_new 0 0 1000 0 1000 599 0 599", "select 1", "fit_selection"), S("poly_new 0 0 1000 0 1000 601 0 601", "select 1", "fit_selection"), S("poly_new -20 -10 -4 -10 -4 -2 -20 -2", "select 1", "fit_selection"),
     S("poly_new 0 0 30 0 0 40", "select 1", "fit_selection"), S(QUAD, "select 1", "move_node 1 1 -5 -5", "fit_selection"), S(QUAD, "select 1", "move_node 1 3 0 -9", "fit_selection"),
     S(QUAD, "select 1", "fit_selection", "undo"), S(QUAD, "select 1", "fit_selection", "undo", "redo"), S(QUAD, "select 1", "fit_selection", "fit_selection"), S(QUAD, "poly_new 100 100 130 100 100 120", "select 2", "undo", "fit_selection"),
     S(QUAD, "poly_new 100 100 130 100 100 120", "select 2", "undo", "fit_selection", "redo", "fit_selection"), S("fit_selection"), S(QUAD, "select 1", "fit_selection x"), S(QUAD, "select 1", "fit_selection "), S(QUAD, "select 1", "FIT_SELECTION"),
     S(QUAD, "select 1", "fit_selection\t"), S(QUAD, "select 1", "fit_selection\xa0"), S(QUAD, "select 1", "fit_selection\r"), S(QUAD, "select 1", "fit_selection\x1f"), S(QUAD, "select 1", "fit_selections"), S(QUAD, "select 1", " fit_selection")] +
    [S(QUAD, "select 1", "poly_new 0 0 4 0 4 4 0 4", "poly_new 0 0 5 0 5 5 0 5", "poly_new 0 0 6 0 6 6 0 6", "undo", "undo", "fit_selection", "redo", "fit_selection", "redo", "fit_selection"),
     S(QUAD, "select 1", "fit_selection", "poly_new 50 50 60 50 60 60 50 60", "select 2", "fit_selection", "undo", "fit_selection", "redo", "undo", "undo", "fit_selection", "redo", "redo")])

row("D8-ARCHICAD-CENSUS-0030", "ArchicadPreviousZoom", "previous_zoom", "Previous Zoom (View > Zoom)",
    "returns the view to the one before the latest fit_window or fit_selection (the views are remembered one per fit, last in first out; the starting view is centre 0 0 at zoom 1), refused when there is none; it is not an undo step and leaves the document as it was",
    "the zoom states of pan and wheel zoom, the 3D window and the reference program's zoom history length",
    [S("previous_zoom"), S(QUAD, "previous_zoom"), S(QUAD, "fit_window", "previous_zoom"), S(QUAD, "fit_window", "previous_zoom", "previous_zoom"), S(QUAD, "fit_window", "previous_zoom", "fit_window", "previous_zoom"),
     S(QUAD, "poly_new 100 100 130 100 100 120", "fit_window", "select 2", "fit_selection", "previous_zoom"), S(QUAD, "poly_new 100 100 130 100 100 120", "fit_window", "select 2", "fit_selection", "previous_zoom", "previous_zoom"),
     S(QUAD, "poly_new 100 100 130 100 100 120", "fit_window", "select 2", "fit_selection", "previous_zoom", "previous_zoom", "previous_zoom"), S(QUAD, "poly_new 100 100 130 100 100 120", "select 1", "fit_selection", "select 2", "fit_selection", "fit_window", "previous_zoom", "previous_zoom", "previous_zoom"),
     S(QUAD, "fit_window", "fit_window", "fit_window", "previous_zoom", "previous_zoom", "previous_zoom", "previous_zoom"), S(QUAD, "fit_window", "previous_zoom", "undo"), S(QUAD, "fit_window", "previous_zoom", "undo", "redo"),
     S(QUAD, "fit_window", "undo", "previous_zoom"), S(QUAD, "fit_window", "move_node 1 1 -3 -3", "fit_window", "undo", "previous_zoom", "previous_zoom"), S(QUAD, "fit_window", "poly_new 0 0 50 0 50 5 0 5", "fit_window", "previous_zoom", "undo", "previous_zoom"),
     S(QUAD, "fit_window", "previous_zoom", "previous_zoom"), S(QUAD, "fit_window", "previous_zoom x"), S(QUAD, "fit_window", "previous_zoom 1"), S(QUAD, "fit_window", "previous_zoom "), S(QUAD, "fit_window", "PREVIOUS_ZOOM"), S(QUAD, "fit_window", "previous_zoom\t"),
     S(QUAD, "fit_window", "previous_zoom\xa0"), S(QUAD, "fit_window", "previous_zoom\r"), S(QUAD, "fit_window", "previous_zoom\x1f"), S(QUAD, "fit_window", " previous_zoom"), S(QUAD, "fit_window", "previous_zooms"),
     S(QUAD, "fit_window", "save", "poly_new 0 0 9 0 9 9 0 9", "revert", "previous_zoom")] +
    [S(QUAD, "poly_new 0 0 4 0 4 4 0 4", "poly_new 0 0 5 0 5 5 0 5", "fit_window", "poly_new 0 0 6 0 6 6 0 6", "undo", "undo", "previous_zoom", "fit_window", "previous_zoom", "redo", "previous_zoom", "redo"),
     S(QUAD, "fit_window", "poly_new 50 50 60 50 60 60 50 60", "fit_window", "undo", "previous_zoom", "undo", "previous_zoom", "redo", "redo", "previous_zoom")])

# ------------------------------------------------------------------------------------------------------------------------------ build
# support command cases (creation of polygons and prisms, undo and redo words) are attached to the polygon rows of the same file by the generator
EXTRA_POLY = [S("poly_new 0 0 10 0 10 10 0 10"), S("poly_new 0 0 0 10 10 10 10 0"), S("poly_new 0 0 10 0 0 10"), S("poly_new 0 0 10 0 10 0"), S("poly_new 0 0 10 0"), S("poly_new 0 0 10 0 10"), S("poly_new 0 0 10 0 10 10 0"),
              S("poly_new"), S("poly_new 0 0 10 0 5 5 5 5 5 5"), S("poly_new 0 0 99999 0 99999 99999"), S("poly_new -99999 -99999 99999 -99999 99999 99999"), S("poly_new 0 0 100000 0 0 1"), S("poly_new 0 0 -100000 0 0 1"), S("poly_new 0 0 1 0 0 100000"),
              S("poly_new 0 0 1 0 0 -100000"), S("poly_new 0 0 1 0 0 x"), S("poly_new 0 0 1 0 0 1.5"), S("poly_new 0 0 1 0 0 +1"), S("poly_new 0 0 1 0 0 \t1"), S("poly_new 0 0 1 0 0 1\xa0"), S("poly_new 0 0 1 0 0 1234567890"),
              S("poly_new " + " ".join("%d %d" % p for p in [(0, 0), (12, 0), (12, 1), (11, 1), (11, 2), (10, 2), (10, 3), (9, 3), (9, 4), (8, 4), (8, 5), (0, 5)])),
              S("poly_new " + " ".join("%d %d" % p for p in [(0, 0), (13, 0), (13, 1), (12, 1), (12, 2), (11, 2), (11, 3), (10, 3), (10, 4), (9, 4), (9, 5), (8, 5), (0, 6)])),
              S("poly_new 0 0 4 0 4 4 0 4 "), S("poly_new  0 0 4 0 4 4 0 4"), S("poly_new 0 0 4 0 4 4 0 4", "undo"), S("poly_new 0 0 4 0 4 4 0 4", "undo", "redo", "redo"), S("undo"), S("redo"), S("undo x"), S("redo 1"), S("UNDO"), S("undo\t"), S("redo\xa0"),
              S("", "undo"), S(" "), S("poly_new 0 0 4 0 4 4 0 4", "bogus 1"), S("poly_new 0 0 4 0 4 4 0 4", "poly 1"), S("poly_new\t0 0 4 0 4 4 0 4"), S("poly_new\xa00 0 4 0 4 4 0 4"), S("POLY_NEW 0 0 4 0 4 4 0 4"),
              S("poly_new 0 0 4 0 4 4 0 4", "poly_new 0 0 5 0 5 5 0 5", "poly_new 0 0 6 0 6 6 0 6", "undo", "undo", "poly_new 0 0 7 0 7 7 0 7", "redo", "undo", "undo", "redo", "redo", "redo"),
              S("poly_new 0 0 4 0 4 4 0 4", "select 1", "undo", "select 1"), S("poly_new 0 0 4 0 4 4 0 4", "select 1", "undo", "fit_selection"), S("poly_new 0 0 4 0 4 4 0 4", "select 1", "undo", "redo", "fit_selection")]
EXTRA_MORPH = [S(SQ, "morph_new 1 0 1"), S(SQ, "morph_new 1 -5 5"), S(SQ, "morph_new 1 5 5"), S(SQ, "morph_new 1 5 4"), S(SQ, "morph_new 1 0 99999"), S(SQ, "morph_new 1 -99999 0"), S(SQ, "morph_new 1 0 100000"), S(SQ, "morph_new 1 -100000 0"),
               S(SQ, "morph_new 1 -99999 99999"), S(SQ, "morph_new 2 0 1"), S(SQ, "morph_new 0 0 1"), S(SQ, "morph_new -1 0 1"), S("morph_new 1 0 1"), S(SQ, "morph_new 1 0"), S(SQ, "morph_new 1 0 1 1"), S(SQ, "morph_new 1 0 x"), S(SQ, "morph_new 1 x 1"),
               S(SQ, "morph_new x 0 1"), S(SQ, "morph_new 1 0 1.5"), S(SQ, "morph_new 1 0 +1"), S(SQ, "morph_new 1 0 \t1"), S(SQ, "morph_new 1 0 1\xa0"), S(SQ, "morph_new 1 0 1234567890"), S(LS, "morph_new 1 -3 4"), S(TR, "morph_new 1 0 2"),
               S(SQ, "curve_edge 1 1 3", "morph_new 1 0 2"), S(SQ, "morph_new 1 0 1", "morph_new 1 0 2"), S(SQ, "morph_new 1 0 1", "undo", "morph_new 1 0 2"), S(SQ, "morph_new 1 0 1", "move_node 1 1 5 5", "morph_new 1 0 1"), S(SQ, "morph_new 1 0 1 ", "morph_new  1 0 1"),
               S(SQ, "MORPH_NEW 1 0 1"), S(SQ, "morph_new 1 0 1", "undo", "redo", "redo"), S(SQ, "morph_new 1 0 1", "morph_new 1 0 2", "morph_new 1 0 3", "undo", "undo", "morph_new 1 0 4", "redo", "undo", "undo", "redo", "redo", "redo")]


def with_cases(rid, extra):
    for r in ROWS:
        if r["id"] == rid:
            r["cases"] = r["cases"] + extra
            return
    raise KeyError(rid)


with_cases("D8-ARCHICAD-CENSUS-0600", EXTRA_POLY)
with_cases("D8-ARCHICAD-CENSUS-0107", EXTRA_MORPH)


UNIT = "poly_new 0 0 1 0 1 1 0 1"
MUNIT = [UNIT, "morph_new 1 0 3"]
with_cases("D8-ARCHICAD-CENSUS-0607", [S(UNIT, "move_edge 1 %d %d" % (i, d)) for i in (1, 2, 3, 4) for d in (1, 2, -1)] + [S("poly_new 0 0 3 0 0 1", "move_edge 1 3 -2"), S("poly_new 0 0 3 0 0 1", "move_edge 1 3 -3"), S("poly_new 0 0 3 0 0 1", "move_edge 1 3 -1")])
with_cases("D8-ARCHICAD-CENSUS-0102", [S(MUNIT, "pull_face 1 s%d 1" % i) for i in (1, 2, 3, 4)])
with_cases("D8-ARCHICAD-CENSUS-0104", [S(MUNIT, "offset_face 1 s%d %d" % (i, d)) for i in (1, 2, 3, 4) for d in (1, -1)])
with_cases("D8-ARCHICAD-CENSUS-0605", [S(UNIT, "chamfer 1 %d 1" % i) for i in (1, 2, 3, 4)] + [S(RC, "chamfer 1 1 20"), S(RC, "chamfer 1 1 19"), S(RC, "chamfer 1 1 21"), S(RC, "chamfer 1 2 21"), S(RC, "chamfer 1 2 19"), S(RC, "chamfer 1 4 19"), S(RC, "chamfer 1 4 20"), S(RC, "chamfer 1 3 20"), S(RC, "chamfer 1 3 19")])
with_cases("D8-ARCHICAD-CENSUS-0600", [S("poly_new 0 0 1 0 0 1"), S("poly_new 0 0 0 1 1 0"), S("poly_new 0 0 0 1 1 0", "delete_node 1 1")])
with_cases("D8-ARCHICAD-CENSUS-0026", [S(SELSQ, "profile_create 09azAZ_-"), S(SELSQ, "profile_create 9"), S(SELSQ, "profile_create Z"), S(SELSQ, "profile_create z"), S(SELSQ, "profile_create A"), S(SELSQ, "profile_create a"), S(SELSQ, "profile_create 0")])
with_cases("D8-ARCHICAD-CENSUS-0154", [S("window_new 0 -50 100 -50 -10 -50"), S("window_new 0 -50 100 -50 110 -50"), S("window_new 0 -50 100 -50 0 -50"), S("window_new 0 -50 100 -50 100 -50"), S("window_new -50 0 -50 100 -50 -10"),
                                       S("window_new -50 0 -50 100 -50 110"), S("window_new -50 0 -50 100 -60 0"), S("window_new 0 50 100 50 -10 50"), S("window_new 0 50 100 50 110 50"), S("window_new 50 0 50 100 50 -10"), S("window_new 50 0 50 100 50 110"),
                                       S("window_new 0 -50 -100 -50 -110 -50"), S("window_new 0 -50 -100 -50 10 -50"), S("window_new -50 0 -50 -100 -50 10"), S("window_new -50 0 -50 -100 -50 -110")])


OBL1 = "poly_new 0 0 10 0 14 4 0 4"
OBL2 = "poly_new 0 0 4 0 4 14 0 10"
with_cases("D8-ARCHICAD-CENSUS-0600", [S("poly_new " + " ".join(str(100000 * sg if q == j else (0 if q % 2 else (0, 10, 5)[q // 2])) for q in range(6))) for j in range(6) for sg in (1, -1)] +
            [S("poly_new " + " ".join(str(100000 if q == j else 0 if q < 2 else (q + 1)) for q in range(24))) for j in (22, 23, 12, 13)] + [S("poly_new 99999 -99999 -99999 99999 0 0"), S("poly_new 99999 99999 -99999 99999 0 -99999")])
with_cases("D8-ARCHICAD-CENSUS-0115", [S("mesh_new 1 2 3 4 5 6"), S("mesh_new 1 2 3 4 5 6 7 8"), S(MESH5, "mesh_delete_points 1 1 2 3", "mesh_delete_points 1 4")])
with_cases("D8-ARCHICAD-CENSUS-0605", [S(OBL1, "chamfer 1 %d 1" % i) for i in (1, 2, 3, 4)] + [S(OBL2, "chamfer 1 %d 1" % i) for i in (1, 2, 3, 4)] + [S("poly_new 0 0 4 0 4 4 0 4 -4 8", "chamfer 1 1 1")])


# ------------------------------------------------------------------------------------------------------------------------------ run the oracle
def run_case(lines):
    m = O.Model()
    steps = []
    prev = m.dump()
    pu, pr = 0, 0
    for ln in lines:
        ok, msg = m.run(ln)
        now = m.dump()
        probe = copy.deepcopy(m)
        un_ok, _ = probe.run("undo") if m.undo else (False, "")
        uprev = probe.dump() if un_ok else now
        rec = ok and ln.split(" ")[0] not in ("undo", "redo") and len(m.undo) == pu + 1 and len(m.redo) == 0
        steps.append({"cmd": ln, "ok": ok, "msg": msg, "dump": now, "prev": prev, "uprev": uprev, "u": len(m.undo), "r": len(m.redo), "pu": pu, "pr": pr, "rec": rec})
        prev, pu, pr = now, len(m.undo), len(m.redo)
    return steps


def cstr(t):
    out = []
    for ch in t:
        o = ord(ch)
        if ch == "\\":
            out.append("\\\\")
        elif ch == '"':
            out.append('\\"')
        elif ch == "\n":
            out.append("\\n")
        elif o < 32 or o >= 127:
            out.append("\\%03o" % o)
        elif ch == "?":
            out.append("\\?")
        else:
            out.append(ch)
    return '"' + "".join(out) + '"'


def self_checks():
    """closed-form relations that must hold in the model itself (an independent cross-check of the oracle against the formulas of the table)"""
    m = O.Model()
    m.run(SQ)
    base = 200
    m2 = copy.deepcopy(m)
    ok, msg = m2.run("chamfer 1 1 3")
    assert ok and msg == "chamfer: area2 %d" % (base - 9), msg
    m3 = copy.deepcopy(m)
    m3.run("morph_new 1 0 5")
    ok, msg = m3.run("pull_face 1 s1 4")
    assert ok and msg == "pull_face: volume2 %d" % ((200 + 2 * 10 * 4) * 5), msg
    ok, msg = m3.run("split_morph 1 2")
    assert ok and msg.endswith(" ".join(str(x) for x in [(200 + 80) * 2, (200 + 80) * 3])), msg
    m4 = copy.deepcopy(m)
    ok, msg = m4.run("curve_edge 1 1 5")
    assert ok and msg == "curve_edge: radius 5"
    ok, msg = m4.run("curve_edge 1 2 1")
    assert ok and msg == "curve_edge: radius 13"


def main():
    self_checks()
    pool, pool_idx = [], {}

    def pid(t):
        if t not in pool_idx:
            pool_idx[t] = len(pool)
            pool.append(t)
        return pool_idx[t]
    rows_out, data = [], []
    seen = set()
    total_steps = 0
    for idx, r in enumerate(ROWS):
        assert r["id"] not in seen
        seen.add(r["id"])
        cases = []
        nsteps = 0
        for lines in r["cases"]:
            st = run_case(lines)
            nsteps += len(st)
            cases.append("{" + ", ".join('{%s, %d, %s, %s, %d, %d, %d, %d, %d, %d, %d, %s}' % (
                cstr(s["cmd"]), len(s["cmd"]), "true" if s["ok"] else "false", cstr(s["msg"]), pid(s["dump"]), pid(s["prev"]), pid(s["uprev"]), s["u"], s["r"], s["pu"], s["pr"],
                "true" if s["rec"] else "false") for s in st) + "}")
        total_steps += nsteps
        data.append((r, cases))
        stmt = "Dino 8 keeps the %s feature as the command %s of its geometry edit model: it %s; it takes only the declared arguments and refuses every other call that has a well-formed command name (no padding, no empty word) with a message that starts with the command name, leaving the document and the undo list as they were." % (
            r["name"], r["cmd"], r["effect"])
        sid = 2411 + idx
        rows_out.append({"id": r["id"], "test": "extra::FamCensusOneHundredThree" + r["test"], "program": "archicad", "op": "the model command %s: %s" % (r["cmd"], r["effect"]),
                         "statement": stmt, "split_id": "D8-ARCHICAD-SPLITB-%d" % sid, "rest": r["rest"],
                         "corpus": "fam_censusonehundredthree_tests.cpp: %d scripted calls of the model command %s and its setup (accepted, refused, undone, redone) replayed against the independent model's texts" % (nsteps, r["cmd"]),
                         "tolerance": {"class": "EXACT", "threshold": "document texts, refusal messages and depths compared exactly"},
                         "clauses": CLAUSES,
                         "notes": "P2 census103 2026-12-31: test extra::FamCensusOneHundredThree%s in dino8-kernel/tests/extra/fam_censusonehundredthree_tests.cpp, tables from tools/xo/family_harness/gen_censusonehundredthree.py (oracle: censusonehundredthree_oracle.py, a Python model of the geometry edit commands with a copied-state undo journal, areas by triangle fans and radii by exact fractions); clauses c1, c2, c3 all asserted; narrowed to the model command %s of the geometry edit model, remainder in open row %s" % (
                             r["test"], r["cmd"], "D8-ARCHICAD-SPLITB-%d" % sid)})
    h = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredthree.py - do not edit; regenerate with the script.",
         "// Case tables of the census103 family. Every expected text comes from tools/xo/family_harness/censusonehundredthree_oracle.py.", "#pragma once", "",
         "#include <vector>", "", '#include "../fam_censusonehundredthree_types.h"', "", "namespace fam_censusonehundredthree {", "",
         "inline const std::vector<const char*> k_texts = {"]
    h += ["    %s," % cstr(t) for t in pool]
    h += ["};", "", "inline const std::vector<DocRow> k_doc_rows = {"]
    for r, cases in data:
        h.append("    {%s, {%s}}," % (cstr(r["id"]), ",\n      ".join(cases)))
    h += ["};", "", "}  // namespace fam_censusonehundredthree", ""]
    open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusonehundredthree_data.h"), "w").write("\n".join(h))
    t = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredthree.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each replays only its own row's scripted calls from data/fam_censusonehundredthree_data.h through fam_censusonehundredthree_support.h.",
         '#include "data/fam_censusonehundredthree_data.h"', '#include "fam_censusonehundredthree_support.h"', '#include "test_registry.h"', ""]
    for r, _ in data:
        t.append("D8_EXTRA_TEST(FamCensusOneHundredThree%s) {" % r["test"])
        for c in ("c1", "c2", "c3"):
            t.append("  // clause: %s %s" % (r["id"], c))
            t.append('  fam_censusonehundredthree::CheckDoc("%s", %d);' % (r["id"], int(c[1])))
        t.append("}")
        t.append("")
    open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusonehundredthree_tests.cpp"), "w").write("\n".join(t))
    json.dump(rows_out, open(os.path.join(HERE, "censusonehundredthree_rows.json"), "w"), indent=1)
    print("rows %d, texts %d, cases %d, steps %d" % (len(ROWS), len(pool), sum(len(r["cases"]) for r in ROWS), total_steps))


if __name__ == "__main__":
    main()
