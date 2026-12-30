#pragma once

// Mesh and object operators of the meshobj family: ordered stacks with an active item (modifiers and the like), material slots with the
// face assignments they renumber, hair-curve sets (point counts, cyclic flags, positions, tilts) with their editing operators, and polygon
// soup edits (delete, extrude vertices, selection-mode flush, edge marks). Headless logic. Every function returns a new value and leaves its
// input alone; every refusal is a std::invalid_argument. The models are the plain readings written on each function; they do not claim to
// reproduce any other application's output.

#include <utility>
#include <vector>

namespace dino8::kernel::meshobj {

struct P3 {
  double x = 0.0, y = 0.0, z = 0.0;
};

// ---- ordered stacks ------------------------------------------------------------------------------------------------------------------
// ids: the items in order (each id once); active: the index of the active item or -1. A stack is valid when the ids are distinct, the active
// index is -1 or inside the list, and an empty list has active -1; every function below refuses an invalid stack. The active index follows
// its item: whenever the items move, the same item stays active.
struct Stack {
  std::vector<int> ids;
  int active = -1;
};

// Appends `id` and makes it active. Refuses an id that is already present.
Stack StackAdd(const Stack& stack, int id);
// Removes the item at `index`. The active item stays active; when the active item itself is removed the item that moves into its place
// becomes active (the last one when it was last), -1 when none is left. Refuses an index outside the list.
Stack StackRemove(const Stack& stack, int index);
// Swaps the item at `index` with its neighbour above (step -1) or below (step +1); at either end nothing changes. Refuses a step other
// than -1 or +1 and an index outside the list.
Stack StackMove(const Stack& stack, int index, int step);
// Takes the item at `index` out and puts it back so that it stands at `target`; the others keep their order. Refuses an index or a target
// outside the list.
Stack StackMoveToIndex(const Stack& stack, int index, int target);
// Removes every item (the active index becomes -1).
Stack StackClear(const Stack& stack);
// Makes the item at `index` active. Refuses an index outside the list.
Stack StackSetActive(const Stack& stack, int index);

// ---- material slots ------------------------------------------------------------------------------------------------------------------
// The slots form a Stack; face_slot holds, per face, the index of the slot the face uses (0 when there is no slot; otherwise 0..slots-1).
struct SlotAssign {
  Stack slots;
  std::vector<int> face_slot;
};
// Adds a slot at the end (active); faces keep their slot index. Refuses a duplicate id.
SlotAssign SlotAdd(const SlotAssign& state, int id);
// Removes the slot at `index`: a face on a later slot moves down by one, a face on the removed slot goes to the slot before it (to slot 0
// when it was the first one). Refuses an index outside the list.
SlotAssign SlotRemove(const SlotAssign& state, int index);
// Swaps the slot at `index` with its neighbour (step -1 or +1; no change at an end); the faces follow their slot. Same refusals as StackMove.
SlotAssign SlotMove(const SlotAssign& state, int index, int step);
// Removes every slot; every face goes to slot 0.
SlotAssign SlotRemoveAll(const SlotAssign& state);

// ---- hair curves ---------------------------------------------------------------------------------------------------------------------
// counts: points per curve (each >= 1); cyclic and selected: one flag per curve; pos and tilt: one entry per point, curve after curve. A
// cyclic curve has at least 3 points. Every function refuses an inconsistent set.
struct Curves {
  std::vector<int> counts;
  std::vector<char> cyclic;
  std::vector<char> selected;
  std::vector<P3> pos;
  std::vector<double> tilt;
};

// Flips the cyclic flag of every selected curve that has at least 3 points; other curves stay.
Curves CurvesToggleCyclic(const Curves& curves);
// Removes the selected curves; nothing is selected afterwards.
Curves CurvesDelete(const Curves& curves);
// Appends a copy of every selected curve (in order) after all curves; the copies are selected and the originals are not.
Curves CurvesDuplicate(const Curves& curves);
// Reverses the point order (positions and tilts) of every selected curve.
Curves CurvesReverse(const Curves& curves);
// Puts `cuts` (>= 1, at most 64) new points between each two neighbouring points of every selected curve, at the fractions k/(cuts+1) of the
// segment (positions and tilts interpolate linearly); a cyclic curve also gets them on its closing segment. Selection and flags stay.
Curves CurvesSubdivide(const Curves& curves, int cuts);
// Sets the tilt of every point of every selected curve to 0.
Curves CurvesClearTilt(const Curves& curves);
// first: the selected curves (still selected); second: the others (not selected); each in the original order.
std::pair<Curves, Curves> CurvesSeparate(const Curves& curves);
// One cyclic selected curve of n >= 3 points at angles 2 pi k / n on the circle of radius r > 0 about the origin in the plane z = 0, tilts 0.
Curves CurvesAddCircle(int n, double radius);
// Point selection (one flag per point): adds the first `first` and the last `last` points (each >= 0, capped at the curve's length) of every
// curve that is not cyclic; a cyclic curve has no ends and stays.
std::vector<char> PointsSelectEnds(const Curves& curves, const std::vector<char>& point_selected, int first, int last);
// Select More: a point is selected afterwards when it or a neighbour along its curve was selected (the neighbours of a cyclic curve wrap).
std::vector<char> PointsSelectMore(const Curves& curves, const std::vector<char>& point_selected);
// Select Less: a point stays selected only when it was selected and so were all its neighbours (a point with no neighbour stays).
std::vector<char> PointsSelectLess(const Curves& curves, const std::vector<char>& point_selected);

// ---- polygon soup --------------------------------------------------------------------------------------------------------------------
// Faces of three or more distinct corners in range. The edges of a soup are its undirected corner pairs (a < b) without repeats, in
// ascending (a, b) order.
struct Soup {
  std::vector<P3> v;
  std::vector<std::vector<int>> f;
};
std::vector<std::pair<int, int>> EdgeList(const Soup& soup);

enum class DeleteKind { Vertices, Edges, Faces };
// Vertices: `items` are vertex ids; the vertices and every face using one are removed and the remaining vertices are renumbered in order.
// Edges: `items` are pairs (a, b) of an existing edge (an even count); every face that has such an edge is removed, vertices stay.
// Faces: `items` are face ids; those faces are removed, vertices stay. Repeats count once. Refuses ids out of range, an odd count of edge
// items and an edge that is not in the soup.
Soup SoupDelete(const Soup& soup, DeleteKind kind, const std::vector<int>& items);

struct ExtrudedVertices {
  std::vector<P3> v;
  std::vector<int> new_vertices;
  std::vector<std::pair<int, int>> new_edges;
};
// Every listed vertex (repeats once, ascending order) gets a copy at the same place appended to the vertex list, joined to it by one new
// edge (original, copy). Faces are unchanged. Refuses an id out of range.
ExtrudedVertices SoupExtrudeVertices(const Soup& soup, const std::vector<int>& vertices);

enum class SelectMode { Vertex, Edge, Face };
// Carries a selection from one element kind to another (flags per vertex, per edge in EdgeList order, per face). To a larger element
// (vertex -> edge, vertex -> face, edge -> face): selected when all its corners/edges are selected. To a smaller element: selected when it belongs to a
// selected larger element (edge -> vertex: an endpoint; face -> vertex: a corner; face -> edge: a side). Same kind: unchanged.
std::vector<char> SelectionFlush(const Soup& soup, SelectMode from, SelectMode to, const std::vector<char>& flags);

struct EdgeMarks {
  std::vector<char> seam;
  std::vector<char> sharp;
};
enum class MarkKind { Seam, Sharp };
// Sets (clear false) or clears (clear true) the flag of the chosen kind on every selected edge; the other flag and the other edges stay.
EdgeMarks MarkEdges(const EdgeMarks& marks, const std::vector<char>& selected_edges, MarkKind kind, bool clear);

}  // namespace dino8::kernel::meshobj
