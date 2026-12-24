#pragma once

// Wave 29 object-operations family: the selection arithmetic behind Blender-style select, hide and pick operators, written as plain set
// arithmetic on flag lists (one flag per element of a scene, a curve, a bone set, a UV island or a mesh). Headless logic; every function
// returns a new value and throws std::invalid_argument for inconsistent arguments. The models are the readings named on each function;
// they do not claim to reproduce any other application's operator output.

#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel {

using ElementFlags = std::vector<bool>;
using ElementEdge = std::pair<int, int>;

// (De)select All: Toggle selects everything when nothing is selected and clears everything otherwise (an empty list stays empty); Select sets every
// flag; Deselect clears every flag; Invert flips every flag.
enum class SelectAllMode { Toggle, Select, Deselect, Invert };
ElementFlags SelectAllElements(const ElementFlags& selected, SelectAllMode mode);

// Select More: an element is selected afterwards when it was selected or shares an edge with a selected element. `edges` joins two different
// elements of 0..count-1 in both directions; a repeated edge is allowed. Throws for a flag list that is not `count` long, an endpoint outside
// 0..count-1 or an edge from an element to itself.
ElementFlags SelectMoreElements(int count, const std::vector<ElementEdge>& edges, const ElementFlags& selected);

// Select Less: an element stays selected only when it was selected and every element it shares an edge with is selected too (an element with no
// edge stays selected). Same errors as SelectMoreElements.
ElementFlags SelectLessElements(int count, const std::vector<ElementEdge>& edges, const ElementFlags& selected);

// Select Random with a fixed pattern: element i is picked when the i-th number of the splitmix64 stream started from `seed` (that number's top 53
// bits divided by 2^53) is below `ratio`. Without `deselect` the picked elements are added to the selection; with it they are removed. Ratio 0
// picks nothing and ratio 1 picks everything; a larger ratio picks a superset of what a smaller one picks. Throws for a ratio outside [0, 1].
ElementFlags SelectRandomElements(const ElementFlags& selected, double ratio, std::uint64_t seed, bool deselect);

// Select Similar: with Equal an element joins the selection when its value is within `threshold` (inclusive) of the value of some selected
// element; with Greater when it is not below the smallest selected value; with Less when it is not above the largest selected value. The old
// selection stays; with nothing selected nothing is added. Throws for a size mismatch, a non-finite value or a negative or non-finite threshold.
enum class SimilarCompare { Equal, Greater, Less };
ElementFlags SelectSimilarElements(const std::vector<double>& values, const ElementFlags& selected, SimilarCompare compare, double threshold);

// Mirror partners by name: a name that ends in one of the side suffixes .L .R .l .r _L _R _l _r has the suffix swapped with its opposite
// (.L with .R, .l with .r, _L with _R, _l with _r); the partner is the first element with exactly that name. An element without such a suffix,
// or whose swapped name no element carries, has partner -1.
std::vector<int> MirrorPartners(const std::vector<std::string>& names);

// Select Mirror: the partners of the selected elements (partner -1 is ignored); with `extend` the old selection stays, otherwise the result is the
// partners alone. Throws for a size mismatch or a partner outside -1..count-1.
ElementFlags SelectMirrorElements(const std::vector<int>& partners, const ElementFlags& selected, bool extend);

// What hiding and revealing do to a scene: hidden elements are never selected.
struct VisibilityState {
  ElementFlags hidden;
  ElementFlags selected;
};

// Hide Selected (or, with `unselected`, Hide Unselected): the chosen elements become hidden and every hidden element is deselected. The elements
// hidden before stay hidden. Throws for a size mismatch or an element that is both hidden and selected.
VisibilityState HideElements(const ElementFlags& hidden, const ElementFlags& selected, bool unselected);

// Reveal Hidden: nothing is hidden afterwards; with `select` the elements that were hidden become selected, otherwise the selection is unchanged.
// Same errors as HideElements.
VisibilityState RevealElements(const ElementFlags& hidden, const ElementFlags& selected, bool select);

// A run of control points `first .. first + count - 1` of a spline; `cyclic` joins its last point to its first.
struct PointChain {
  int first = 0;
  int count = 0;
  bool cyclic = false;
};

// Select Next / Select Previous: the successor (with `next`) or predecessor of every selected point joins the selection; the last point of a
// cyclic chain has the first as successor and the first the last as predecessor, an open chain has none beyond its ends. The old selection stays.
// Throws for a flag list that is not `total` long, a chain with count below 1 or outside 0..total-1, or two chains that share a point.
ElementFlags SelectChainNeighbours(int total, const std::vector<PointChain>& chains, const ElementFlags& selected, bool next);

// (De)select First / Last: the first (or last, with `last`) point of every chain has its flag flipped; others are unchanged. Same errors.
ElementFlags ToggleChainEnds(int total, const std::vector<PointChain>& chains, const ElementFlags& selected, bool last);

// Checker Deselect: the selected elements, counted in index order from rank 0, form a repeating pattern of `nth` kept followed by `skip`
// deselected, shifted by `offset`: the element of rank r stays selected when ((r + offset) mod (skip + nth)) < nth (the remainder taken as
// non-negative). Elements that were not selected stay unselected. Throws for skip or nth below 1.
ElementFlags CheckerDeselectElements(const ElementFlags& selected, int skip, int nth, int offset);

// Select Hierarchy on elements with a parent list (-1 = no parent): towards the parents, the parents of the selected elements; towards the
// children, the elements whose parent is selected. When nothing is found the selection stays as it was; otherwise the result is what was found,
// plus the old selection with `extend`. Throws for a size mismatch, a parent outside -1..count-1, an element that is its own parent or a cycle.
ElementFlags SelectHierarchyElements(const std::vector<int>& parents, const ElementFlags& selected, bool towards_children, bool extend);

// How a hit list combines with the old selection: Set (the hits alone), Add (old or hit), Subtract (old and not hit).
enum class PickMode { Set, Add, Subtract };

// Box Select on points (x[i], y[i]): a point is hit when it lies inside or on the rectangle with the two given opposite corners (any order).
ElementFlags BoxSelectPoints(const std::vector<double>& x, const std::vector<double>& y, const ElementFlags& selected, double x0, double y0, double x1,
                             double y1, PickMode mode);

// Circle Select: a point is hit when its distance to the centre is at most the radius (the boundary included). Throws for a negative radius.
ElementFlags CircleSelectPoints(const std::vector<double>& x, const std::vector<double>& y, const ElementFlags& selected, double cx, double cy,
                                double radius, PickMode mode);

// Lasso Select: a point is hit when it is inside the closed polygon (poly_x[i], poly_y[i]) by the even-odd rule. The result for a point on the
// polygon's boundary is not defined by this model. Throws for fewer than three polygon points.
ElementFlags LassoSelectPoints(const std::vector<double>& x, const std::vector<double>& y, const ElementFlags& selected, const std::vector<double>& poly_x,
                               const std::vector<double>& poly_y, PickMode mode);

// Select by Winding: one flag per face (each face a loop of indices into the UV points): a face is selected when the signed area of its UV
// polygon (shoelace sum) is positive (counter-clockwise, with `counter_clockwise`) or negative (clockwise); a zero-area face is never selected.
// Throws for a face with fewer than three corners, an index out of range or a size mismatch of x and y.
ElementFlags SelectFacesByWinding(const std::vector<double>& u, const std::vector<double>& v, const std::vector<std::vector<int>>& faces,
                                  bool counter_clockwise);

// Select Tile: a UV point is in tile (tile_u, tile_v) when floor(u) == tile_u and floor(v) == tile_v (a point on a tile's lower or left edge
// belongs to that tile). Throws for a size mismatch or a non-finite coordinate.
ElementFlags SelectTilePoints(const std::vector<double>& u, const std::vector<double>& v, int tile_u, int tile_v);

// Select Split: one flag per face corner; corner k belongs to mesh vertex vertex_ids[k] and has UV (u[k], v[k]). A corner is selected when
// another corner of the same mesh vertex differs from it by more than `eps` in u or in v. Throws for a size mismatch, a negative id, a
// non-finite coordinate or a negative eps.
ElementFlags SelectSplitCorners(const std::vector<int>& vertex_ids, const std::vector<double>& u, const std::vector<double>& v, double eps);

// Shortest Path Pick: the vertices of a cheapest path from `from` to `to` over `edges`, each with its non-negative cost in `costs`; empty when
// no path exists. Which of several equally cheap paths is returned is not defined by this model; a path from an element to itself is that element.
// Throws for an endpoint or vertex outside 0..count-1, a cost count that differs from the edge count, or a negative or non-finite cost.
std::vector<int> ShortestPathElements(int count, const std::vector<ElementEdge>& edges, const std::vector<double>& costs, int from, int to);

}  // namespace dino8::kernel
