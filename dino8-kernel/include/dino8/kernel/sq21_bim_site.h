// SQ21 bim: small site, model-structure and editing rules (header only, standard library only). Written from plane geometry and the cited
// Register statements.
//   - flipping the shared diagonal of two terrain triangles
//   - dividing a rectangular face into a grid by a number of divisions or a fixed distance with a justification
//   - temporary snap points on an edge (halves, divisions, percentage, distance from an endpoint or the midpoint)
//   - the story stack (name, elevation, height to the story above)
//   - instance marks that count per category and warn about a duplicate
#pragma once

#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <vector>

namespace dino8 {
namespace kernel {
namespace sq21 {

// ---------------------------------------------------------------------------------------------------------------------------
// Flip edge. Two triangles (counter-clockwise in plan, vertex indexes into the point list) that share one edge are replaced by the two
// triangles on the other diagonal of their quadrilateral. The quadrilateral has to be strictly convex in plan, otherwise the new
// diagonal would leave it: no flip. The new triangles are counter-clockwise too.
struct TerrainPt {
  double x = 0, y = 0, z = 0;
};
struct Tri3 {
  int a = 0, b = 0, c = 0;
};
struct FlipResult {
  bool ok = false;
  Tri3 first, second;
};
inline double Cross2(const TerrainPt& o, const TerrainPt& p, const TerrainPt& q) { return (p.x - o.x) * (q.y - o.y) - (p.y - o.y) * (q.x - o.x); }
inline FlipResult FlipEdge(const std::vector<TerrainPt>& pts, const Tri3& t0, const Tri3& t1) {
  FlipResult r;
  const int n = static_cast<int>(pts.size());
  const int v0[3] = {t0.a, t0.b, t0.c}, v1[3] = {t1.a, t1.b, t1.c};
  for (int i = 0; i < 3; ++i)
    if (v0[i] < 0 || v0[i] >= n || v1[i] < 0 || v1[i] >= n) return r;
  if (!(Cross2(pts[t0.a], pts[t0.b], pts[t0.c]) > 0) || !(Cross2(pts[t1.a], pts[t1.b], pts[t1.c]) > 0)) return r;
  int shared0[3], nshared = 0, only0 = -1, only1 = -1;
  for (int i = 0; i < 3; ++i) {
    bool in1 = false;
    for (int j = 0; j < 3; ++j) in1 = in1 || v0[i] == v1[j];
    if (in1) shared0[nshared++] = v0[i];
    else only0 = v0[i];
  }
  if (nshared != 2) return r;
  for (int j = 0; j < 3; ++j)
    if (v1[j] != shared0[0] && v1[j] != shared0[1]) only1 = v1[j];
  if (only0 < 0 || only1 < 0) return r;
  // the two shared vertices must lie on opposite sides of the new diagonal (only0, only1); then the quadrilateral is strictly convex
  // (the two outer vertices are on opposite sides of the shared edge because the triangles are counter-clockwise and distinct)
  const double s0 = Cross2(pts[only0], pts[only1], pts[shared0[0]]), s1 = Cross2(pts[only0], pts[only1], pts[shared0[1]]);
  if (!(s0 * s1 < 0)) return r;
  const int lo = s0 > 0 ? shared0[1] : shared0[0];  // the shared vertex to the right of only0 -> only1
  const int le = s0 > 0 ? shared0[0] : shared0[1];  // the one on its left
  r.first = {only0, lo, only1};   // counter-clockwise: the right vertex first, then the far one
  r.second = {only0, only1, le};
  r.ok = Cross2(pts[r.first.a], pts[r.first.b], pts[r.first.c]) > 0 && Cross2(pts[r.second.a], pts[r.second.b], pts[r.second.c]) > 0;
  return r;
}

// ---------------------------------------------------------------------------------------------------------------------------
// Grid lines along one side of a rectangular face of length `extent`, as positions from the start of the side. Number: `value` equal
// divisions (value + 1 lines, including both borders). Distance: lines every `value`; the justification says where they start:
// Beginning at the start (0, d, 2d, ...), End at the end (extent, extent - d, ...), Center on the middle (extent / 2 and the lines
// at multiples of d on both sides). Lines are inside the side, borders included; the result is ascending.
enum class DivideMode { Number, Distance };
enum class Justify { Beginning, Center, End };
struct AxisDivision {
  DivideMode mode = DivideMode::Number;
  double value = 1;  // Number: a whole number >= 1; Distance: the spacing > 0
  Justify justify = Justify::Beginning;
};
inline std::vector<double> GridLines(double extent, const AxisDivision& d) {
  std::vector<double> out;
  if (!(extent > 0) || !(d.value > 0)) return out;
  if (d.mode == DivideMode::Number) {
    const int n = static_cast<int>(d.value);
    if (n < 1 || static_cast<double>(n) != d.value) return out;
    for (int k = 0; k <= n; ++k) out.push_back(extent * k / n);
    return out;
  }
  const double eps = 1e-9 * extent;
  if (d.justify == Justify::Beginning) {
    for (int k = 0; k * d.value <= extent + eps; ++k) out.push_back(std::min(k * d.value, extent));
  } else if (d.justify == Justify::End) {
    for (int k = 0; k * d.value <= extent + eps; ++k) out.push_back(std::max(extent - k * d.value, 0.0));
    std::reverse(out.begin(), out.end());
  } else {
    const double mid = extent / 2;
    for (int k = 0; k * d.value <= mid + eps; ++k) {
      out.push_back(std::min(mid + k * d.value, extent));
      if (k > 0) out.push_back(std::max(mid - k * d.value, 0.0));
    }
    std::sort(out.begin(), out.end());
  }
  return out;
}

// ---------------------------------------------------------------------------------------------------------------------------
// Temporary snap points on a hovered edge from a to b. Rule kinds:
//   Halves       the midpoint
//   Divisions    value (a whole number from 2 to 100) equal parts: the value - 1 points between the ends
//   Percentage   points at value percent (0 < value < 100) of the edge length, again and again (value, 2 x value, ...) from the reference
//   Distance     points at the distance `value` (> 0), again and again (value, 2 x value, ...) from the reference
// The reference is the start, the end or the midpoint of the edge; from the midpoint the points run to both sides. Only points strictly
// between the two ends count (the ends have their own snaps). A rule that would give more than 1000 points from one reference gives none.
// The result is ordered from a to b.
enum class EdgeSnapKind { Halves, Divisions, Percentage, Distance };
enum class EdgeRef { Start, End, Mid };
struct EdgeSnapRule {
  EdgeSnapKind kind = EdgeSnapKind::Halves;
  double value = 0;
  EdgeRef from = EdgeRef::Start;
};
struct SnapPt {
  double x = 0, y = 0, z = 0;
};
inline std::vector<SnapPt> EdgeSnapPoints(const SnapPt& a, const SnapPt& b, const EdgeSnapRule& rule) {
  std::vector<SnapPt> out;
  const double dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
  const double len = std::sqrt(dx * dx + dy * dy + dz * dz);
  if (!(len > 0)) return out;
  std::vector<double> t;  // parameters 0..1 along the edge
  double step = 0;        // the offset as a fraction of the edge
  if (rule.kind == EdgeSnapKind::Percentage) {
    if (!(rule.value > 0 && rule.value < 100)) return out;
    step = rule.value / 100.0;
  } else if (rule.kind == EdgeSnapKind::Distance) {
    if (!(rule.value > 0)) return out;
    step = rule.value / len;
  }
  switch (rule.kind) {
    case EdgeSnapKind::Halves: t.push_back(0.5); break;
    case EdgeSnapKind::Divisions: {
      const int n = static_cast<int>(rule.value);
      if (n < 2 || n > 100 || static_cast<double>(n) != rule.value) return out;
      for (int k = 1; k < n; ++k) t.push_back(static_cast<double>(k) / n);
      break;
    }
    case EdgeSnapKind::Percentage:
    case EdgeSnapKind::Distance: {
      const double reach = rule.from == EdgeRef::Mid ? 0.5 : 1.0;  // how far from the reference the edge goes
      if (reach / step > 1000.0) return out;
      for (int k = 1; k * step < reach - 1e-9; ++k) {
        if (rule.from == EdgeRef::Start) t.push_back(k * step);
        else if (rule.from == EdgeRef::End) t.push_back(1.0 - k * step);
        else {
          t.push_back(0.5 - k * step);
          t.push_back(0.5 + k * step);
        }
      }
      break;
    }
  }
  std::sort(t.begin(), t.end());
  for (double u : t) out.push_back({a.x + dx * u, a.y + dy * u, a.z + dz * u});
  return out;
}

// ---------------------------------------------------------------------------------------------------------------------------
// The story stack. Every story has a name, an elevation (to project zero) and the height to the story above. The stories keep the order
// they are given in and normally stand on each other: elevation(i + 1) = elevation(i) + height(i). Changing the height of a story
// moves every story above it by the change; changing the elevation of a story moves that story only, its own height and the height of
// the story below follow (a story has to stay strictly between its neighbours, otherwise the change is refused).
struct Story {
  std::string name;
  double elevation = 0;
  double height = 0;  // to the story above; for the top story its own storey height
};
class StoryStack {
 public:
  // Builds a stack from the lowest elevation and the heights, bottom to top. Names must be non-empty and different; heights > 0.
  bool Build(const std::vector<std::string>& names, double base_elevation, const std::vector<double>& heights) {
    if (names.empty() || names.size() != heights.size()) return false;
    for (size_t i = 0; i < names.size(); ++i) {
      if (names[i].empty() || !(heights[i] > 0)) return false;
      for (size_t j = 0; j < i; ++j)
        if (names[j] == names[i]) return false;
    }
    stories_.clear();
    double e = base_elevation;
    for (size_t i = 0; i < names.size(); ++i) {
      stories_.push_back({names[i], e, heights[i]});
      e += heights[i];
    }
    return true;
  }
  const std::vector<Story>& Stories() const { return stories_; }
  int Index(const std::string& name) const {
    for (size_t i = 0; i < stories_.size(); ++i)
      if (stories_[i].name == name) return static_cast<int>(i);
    return -1;
  }
  bool SetHeight(const std::string& name, double height) {
    const int i = Index(name);
    if (i < 0 || !(height > 0)) return false;
    const double delta = height - stories_[static_cast<size_t>(i)].height;
    stories_[static_cast<size_t>(i)].height = height;
    for (size_t k = static_cast<size_t>(i) + 1; k < stories_.size(); ++k) stories_[k].elevation += delta;
    return true;
  }
  bool SetElevation(const std::string& name, double elevation) {
    const int i = Index(name);
    if (i < 0) return false;
    const size_t k = static_cast<size_t>(i);
    if (k > 0 && !(elevation > stories_[k - 1].elevation)) return false;
    if (k + 1 < stories_.size() && !(elevation < stories_[k + 1].elevation)) return false;
    if (k > 0) stories_[k - 1].height = elevation - stories_[k - 1].elevation;
    if (k + 1 < stories_.size()) stories_[k].height = stories_[k + 1].elevation - elevation;
    stories_[k].elevation = elevation;
    return true;
  }
  bool Rename(const std::string& name, const std::string& to) {
    const int i = Index(name);
    if (i < 0 || to.empty()) return false;
    if (to != name && Index(to) >= 0) return false;
    stories_[static_cast<size_t>(i)].name = to;
    return true;
  }

 private:
  std::vector<Story> stories_;
};

// ---------------------------------------------------------------------------------------------------------------------------
// Instance marks. Every placement in a category gets the next whole number of that category (1, 2, 3, ...) as its mark; a mark typed by
// the user is accepted even when another element of the category already carries it, and the answer says so (a warning, not a refusal).
// The counter of a category only counts placements.
struct MarkResult {
  bool ok = false;
  bool duplicate = false;  // another element of the same category has this mark
  std::string mark;
};
class MarkRegistry {
 public:
  MarkResult Place(const std::string& id, const std::string& category) {
    MarkResult r;
    if (id.empty() || category.empty() || elements_.count(id)) return r;
    const int n = ++counter_[category];
    const std::string m = std::to_string(n);
    r.duplicate = Used(category, m, id);
    elements_[id] = {category, m};
    r.mark = m;
    r.ok = true;
    return r;
  }
  MarkResult SetMark(const std::string& id, const std::string& mark) {
    MarkResult r;
    auto it = elements_.find(id);
    if (it == elements_.end() || mark.empty()) return r;
    r.duplicate = Used(it->second.first, mark, id);
    it->second.second = mark;
    r.mark = mark;
    r.ok = true;
    return r;
  }
  std::string Mark(const std::string& id) const {
    auto it = elements_.find(id);
    return it == elements_.end() ? std::string() : it->second.second;
  }

 private:
  bool Used(const std::string& category, const std::string& mark, const std::string& except) const {
    for (const auto& kv : elements_)
      if (kv.first != except && kv.second.first == category && kv.second.second == mark) return true;
    return false;
  }
  std::map<std::string, int> counter_;
  std::map<std::string, std::pair<std::string, std::string>> elements_;  // id -> (category, mark)
};

// ---------------------------------------------------------------------------------------------------------------------------
// Raise or lower selected elements along Z. Only the selected elements move, by the typed amount. With the option on, every moved
// element gets the home story its new elevation falls in: the highest story whose elevation is not above it (the story elevation itself
// belongs to that story); an element that ends up below the lowest story keeps its home story. With the option off the home stories stay.
struct ElementZ {
  std::string id;
  double z = 0;
  std::string home_story;
};
inline int HomeStoryIndex(const StoryStack& stack, double z) {
  int found = -1;
  const std::vector<Story>& s = stack.Stories();
  for (size_t i = 0; i < s.size(); ++i)
    if (s[i].elevation <= z) found = static_cast<int>(i);
  return found;
}
inline std::vector<ElementZ> RaiseLower(const std::vector<ElementZ>& elements, const std::vector<std::string>& selected, double dz, bool reassign_home_story, const StoryStack& stack) {
  std::vector<ElementZ> out = elements;
  for (ElementZ& e : out) {
    if (std::find(selected.begin(), selected.end(), e.id) == selected.end()) continue;
    e.z += dz;
    if (!reassign_home_story) continue;
    const int h = HomeStoryIndex(stack, e.z);
    if (h >= 0) e.home_story = stack.Stories()[static_cast<size_t>(h)].name;
  }
  return out;
}

// ---------------------------------------------------------------------------------------------------------------------------
// Rotate about a centre. A positive angle turns counter-clockwise (degrees). Multiples of 90 degrees are exact. The angle can be typed
// or taken graphically: the signed turn from the direction centre -> from to the direction centre -> to, in (-180, 180]. With the copy
// option the original points stay and the rotated points follow them; without it only the rotated points remain. The quick step turns by
// 90 degrees to the left (+1) or to the right (-1).
struct Pt2 {
  double x = 0, y = 0;
};
inline Pt2 RotatePoint(const Pt2& p, const Pt2& c, double angle_deg) {
  double a = std::fmod(angle_deg, 360.0);
  if (a < 0) a += 360.0;
  double cs, sn;
  if (a == 0.0) { cs = 1; sn = 0; }
  else if (a == 90.0) { cs = 0; sn = 1; }
  else if (a == 180.0) { cs = -1; sn = 0; }
  else if (a == 270.0) { cs = 0; sn = -1; }
  else {
    const double r = a * 3.14159265358979323846 / 180.0;
    cs = std::cos(r);
    sn = std::sin(r);
  }
  const double dx = p.x - c.x, dy = p.y - c.y;
  return {c.x + dx * cs - dy * sn, c.y + dx * sn + dy * cs};
}
inline std::vector<Pt2> RotateSelection(const std::vector<Pt2>& pts, const Pt2& c, double angle_deg, bool copy) {
  std::vector<Pt2> out;
  if (copy) out = pts;
  for (const Pt2& p : pts) out.push_back(RotatePoint(p, c, angle_deg));
  return out;
}
struct GraphicAngle {
  bool ok = false;
  double degrees = 0;
};
inline GraphicAngle AngleFromPoints(const Pt2& c, const Pt2& from, const Pt2& to) {
  GraphicAngle g;
  const double ax = from.x - c.x, ay = from.y - c.y, bx = to.x - c.x, by = to.y - c.y;
  if ((ax == 0 && ay == 0) || (bx == 0 && by == 0)) return g;
  const double cross = ax * by - ay * bx, dot = ax * bx + ay * by;
  g.degrees = std::atan2(cross, dot) * 180.0 / 3.14159265358979323846;
  if (cross == 0 && dot < 0) g.degrees = 180.0;  // exactly opposite directions: 180, never -180
  g.ok = true;
  return g;
}
inline double QuickRotateStep(int direction) { return direction > 0 ? 90.0 : -90.0; }

// ---------------------------------------------------------------------------------------------------------------------------
// Linear array. The members start at the original element and follow the displacement given from the original to the second member
// (Second) or to the last member (Last); the count includes the original and is at least 2. With the constrain option the
// displacement is reduced to its larger component (a tie keeps the horizontal one), so the row is horizontal or vertical.
enum class ArrayMoveTo { Second, Last };
struct LinearArrayInput {
  Pt2 origin;
  Pt2 displacement;
  int count = 2;
  ArrayMoveTo move_to = ArrayMoveTo::Second;
  bool constrain = false;
};
inline std::vector<Pt2> LinearArray(const LinearArrayInput& in) {
  std::vector<Pt2> out;
  if (in.count < 2) return out;
  Pt2 d = in.displacement;
  if (in.constrain) {
    if (std::fabs(d.x) >= std::fabs(d.y)) d.y = 0;
    else d.x = 0;
  }
  const double div = in.move_to == ArrayMoveTo::Last ? static_cast<double>(in.count - 1) : 1.0;
  for (int i = 0; i < in.count; ++i) out.push_back({in.origin.x + d.x * i / div, in.origin.y + d.y * i / div});
  return out;
}

}  // namespace sq21
}  // namespace kernel
}  // namespace dino8
