#include "dino8/kernel/meshobj_sq32.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <set>
#include <stdexcept>
#include <utility>
#include <vector>

namespace dino8::kernel::meshobj {

namespace {

// ---- stacks
void CheckStack(const Stack& s) {
  const int n = static_cast<int>(s.ids.size());
  if (s.active < -1 || s.active >= n) throw std::invalid_argument("stack: active index out of range");
  if (n == 0 && s.active != -1) throw std::invalid_argument("stack: empty stack must have no active item");
  std::set<int> seen(s.ids.begin(), s.ids.end());
  if (seen.size() != s.ids.size()) throw std::invalid_argument("stack: repeated id");
}

void CheckIndex(const Stack& s, int index) {
  if (index < 0 || index >= static_cast<int>(s.ids.size())) throw std::invalid_argument("stack: index out of range");
}

// where the item that stood at `old_index` stands after the swap of `index` and `index + step` (unchanged outside the pair)
int SwappedIndex(int old_index, int index, int other) {
  if (old_index == index) return other;
  if (old_index == other) return index;
  return old_index;
}

// ---- curves
void CheckCurves(const Curves& c) {
  const std::size_t n = c.counts.size();
  if (c.cyclic.size() != n || c.selected.size() != n) throw std::invalid_argument("curves: flag count differs from curve count");
  std::size_t total = 0;
  for (std::size_t i = 0; i < n; ++i) {
    if (c.counts[i] < 1) throw std::invalid_argument("curves: a curve needs at least one point");
    if (c.cyclic[i] && c.counts[i] < 3) throw std::invalid_argument("curves: a cyclic curve needs at least 3 points");
    total += static_cast<std::size_t>(c.counts[i]);
  }
  if (c.pos.size() != total || c.tilt.size() != total) throw std::invalid_argument("curves: point count differs from the sum of the counts");
}

void CheckPointFlags(const Curves& c, const std::vector<char>& flags) {
  CheckCurves(c);
  if (flags.size() != c.pos.size()) throw std::invalid_argument("curves: one flag per point needed");
}

// appends curve `i` of `src` to `dst`
void CopyCurve(const Curves& src, std::size_t i, std::size_t first, bool selected, Curves* dst) {
  const std::size_t count = static_cast<std::size_t>(src.counts[i]);
  dst->counts.push_back(src.counts[i]);
  dst->cyclic.push_back(src.cyclic[i]);
  dst->selected.push_back(selected ? 1 : 0);
  for (std::size_t k = 0; k < count; ++k) {
    dst->pos.push_back(src.pos[first + k]);
    dst->tilt.push_back(src.tilt[first + k]);
  }
}

P3 Lerp(const P3& a, const P3& b, double t) {
  P3 r;
  r.x = a.x + (b.x - a.x) * t;
  r.y = a.y + (b.y - a.y) * t;
  r.z = a.z + (b.z - a.z) * t;
  return r;
}

// ---- soups
void CheckSoup(const Soup& s) {
  const int nv = static_cast<int>(s.v.size());
  for (const std::vector<int>& face : s.f) {
    if (face.size() < 3) throw std::invalid_argument("soup: a face needs at least 3 corners");
    std::set<int> seen;
    for (int c : face) {
      if (c < 0 || c >= nv) throw std::invalid_argument("soup: corner out of range");
      if (!seen.insert(c).second) throw std::invalid_argument("soup: repeated corner");
    }
  }
}

std::pair<int, int> Key(int a, int b) { return a < b ? std::make_pair(a, b) : std::make_pair(b, a); }

}  // namespace

// ================================================================== stacks
Stack StackAdd(const Stack& stack, int id) {
  CheckStack(stack);
  for (int existing : stack.ids) {
    if (existing == id) throw std::invalid_argument("stack: id already present");
  }
  Stack r = stack;
  r.ids.push_back(id);
  r.active = static_cast<int>(r.ids.size()) - 1;
  return r;
}

Stack StackRemove(const Stack& stack, int index) {
  CheckStack(stack);
  CheckIndex(stack, index);
  Stack r = stack;
  r.ids.erase(r.ids.begin() + index);
  const int n = static_cast<int>(r.ids.size());
  if (stack.active == index) {
    r.active = n == 0 ? -1 : std::min(index, n - 1);
  } else if (stack.active > index) {
    r.active = stack.active - 1;
  }
  return r;
}

Stack StackMove(const Stack& stack, int index, int step) {
  CheckStack(stack);
  if (step != -1 && step != 1) throw std::invalid_argument("stack: step must be -1 or 1");
  CheckIndex(stack, index);
  const int other = index + step;
  if (other < 0 || other >= static_cast<int>(stack.ids.size())) return stack;
  Stack r = stack;
  std::swap(r.ids[static_cast<std::size_t>(index)], r.ids[static_cast<std::size_t>(other)]);
  if (stack.active >= 0) r.active = SwappedIndex(stack.active, index, other);
  return r;
}

Stack StackMoveToIndex(const Stack& stack, int index, int target) {
  CheckStack(stack);
  CheckIndex(stack, index);
  CheckIndex(stack, target);
  Stack r = stack;
  const int moved = r.ids[static_cast<std::size_t>(index)];
  r.ids.erase(r.ids.begin() + index);
  r.ids.insert(r.ids.begin() + target, moved);
  if (stack.active >= 0) {
    const int active_id = stack.ids[static_cast<std::size_t>(stack.active)];
    r.active = static_cast<int>(std::find(r.ids.begin(), r.ids.end(), active_id) - r.ids.begin());
  }
  return r;
}

Stack StackClear(const Stack& stack) {
  CheckStack(stack);
  return Stack();
}

Stack StackSetActive(const Stack& stack, int index) {
  CheckStack(stack);
  CheckIndex(stack, index);
  Stack r = stack;
  r.active = index;
  return r;
}

// ================================================================== material slots
namespace {
void CheckSlots(const SlotAssign& s) {
  CheckStack(s.slots);
  const int top = std::max(static_cast<int>(s.slots.ids.size()) - 1, 0);
  for (int f : s.face_slot) {
    if (f < 0 || f > top) throw std::invalid_argument("slots: a face uses a slot that does not exist");
  }
}
}  // namespace

SlotAssign SlotAdd(const SlotAssign& state, int id) {
  CheckSlots(state);
  SlotAssign r = state;
  r.slots = StackAdd(state.slots, id);
  return r;
}

SlotAssign SlotRemove(const SlotAssign& state, int index) {
  CheckSlots(state);
  SlotAssign r = state;
  r.slots = StackRemove(state.slots, index);
  for (int& f : r.face_slot) {
    if (f > index) {
      f = f - 1;
    } else if (f == index) {
      f = std::max(index - 1, 0);
    }
  }
  return r;
}

SlotAssign SlotMove(const SlotAssign& state, int index, int step) {
  CheckSlots(state);
  SlotAssign r = state;
  r.slots = StackMove(state.slots, index, step);
  const int other = index + step;
  if (other < 0 || other >= static_cast<int>(state.slots.ids.size())) return r;
  for (int& f : r.face_slot) f = SwappedIndex(f, index, other);
  return r;
}

SlotAssign SlotRemoveAll(const SlotAssign& state) {
  CheckSlots(state);
  SlotAssign r;
  r.face_slot.assign(state.face_slot.size(), 0);
  return r;
}

// ================================================================== curves
Curves CurvesToggleCyclic(const Curves& curves) {
  CheckCurves(curves);
  Curves r = curves;
  for (std::size_t i = 0; i < r.counts.size(); ++i) {
    if (r.selected[i] && r.counts[i] >= 3) r.cyclic[i] = r.cyclic[i] ? 0 : 1;
  }
  return r;
}

Curves CurvesDelete(const Curves& curves) {
  CheckCurves(curves);
  Curves r;
  std::size_t first = 0;
  for (std::size_t i = 0; i < curves.counts.size(); ++i) {
    if (!curves.selected[i]) CopyCurve(curves, i, first, false, &r);
    first += static_cast<std::size_t>(curves.counts[i]);
  }
  return r;
}

Curves CurvesDuplicate(const Curves& curves) {
  CheckCurves(curves);
  Curves r;
  std::size_t first = 0;
  for (std::size_t i = 0; i < curves.counts.size(); ++i) {
    CopyCurve(curves, i, first, false, &r);
    first += static_cast<std::size_t>(curves.counts[i]);
  }
  first = 0;
  for (std::size_t i = 0; i < curves.counts.size(); ++i) {
    if (curves.selected[i]) CopyCurve(curves, i, first, true, &r);
    first += static_cast<std::size_t>(curves.counts[i]);
  }
  return r;
}

Curves CurvesReverse(const Curves& curves) {
  CheckCurves(curves);
  Curves r = curves;
  std::size_t first = 0;
  for (std::size_t i = 0; i < curves.counts.size(); ++i) {
    const std::size_t count = static_cast<std::size_t>(curves.counts[i]);
    if (curves.selected[i]) {
      std::reverse(r.pos.begin() + static_cast<std::ptrdiff_t>(first), r.pos.begin() + static_cast<std::ptrdiff_t>(first + count));
      std::reverse(r.tilt.begin() + static_cast<std::ptrdiff_t>(first), r.tilt.begin() + static_cast<std::ptrdiff_t>(first + count));
    }
    first += count;
  }
  return r;
}

Curves CurvesSubdivide(const Curves& curves, int cuts) {
  CheckCurves(curves);
  if (cuts < 1 || cuts > 64) throw std::invalid_argument("curves: cuts must be 1..64");
  Curves r;
  std::size_t first = 0;
  for (std::size_t i = 0; i < curves.counts.size(); ++i) {
    const std::size_t m = static_cast<std::size_t>(curves.counts[i]);
    if (!curves.selected[i]) {
      CopyCurve(curves, i, first, false, &r);
      r.selected.back() = curves.selected[i];
      first += m;
      continue;
    }
    const std::size_t segments = curves.cyclic[i] ? m : m - 1;
    int produced = 0;
    for (std::size_t s = 0; s < segments; ++s) {
      const std::size_t a = first + s;
      const std::size_t b = first + (s + 1) % m;
      r.pos.push_back(curves.pos[a]);
      r.tilt.push_back(curves.tilt[a]);
      ++produced;
      for (int k = 1; k <= cuts; ++k) {
        const double t = static_cast<double>(k) / static_cast<double>(cuts + 1);
        r.pos.push_back(Lerp(curves.pos[a], curves.pos[b], t));
        r.tilt.push_back(curves.tilt[a] + (curves.tilt[b] - curves.tilt[a]) * t);
        ++produced;
      }
    }
    if (!curves.cyclic[i]) {
      r.pos.push_back(curves.pos[first + m - 1]);
      r.tilt.push_back(curves.tilt[first + m - 1]);
      ++produced;
    }
    r.counts.push_back(produced);
    r.cyclic.push_back(curves.cyclic[i]);
    r.selected.push_back(curves.selected[i]);
    first += m;
  }
  return r;
}

Curves CurvesClearTilt(const Curves& curves) {
  CheckCurves(curves);
  Curves r = curves;
  std::size_t first = 0;
  for (std::size_t i = 0; i < curves.counts.size(); ++i) {
    const std::size_t count = static_cast<std::size_t>(curves.counts[i]);
    if (curves.selected[i]) {
      for (std::size_t k = 0; k < count; ++k) r.tilt[first + k] = 0.0;
    }
    first += count;
  }
  return r;
}

std::pair<Curves, Curves> CurvesSeparate(const Curves& curves) {
  CheckCurves(curves);
  std::pair<Curves, Curves> r;
  std::size_t first = 0;
  for (std::size_t i = 0; i < curves.counts.size(); ++i) {
    if (curves.selected[i]) {
      CopyCurve(curves, i, first, true, &r.first);
    } else {
      CopyCurve(curves, i, first, false, &r.second);
    }
    first += static_cast<std::size_t>(curves.counts[i]);
  }
  return r;
}

Curves CurvesAddCircle(int n, double radius) {
  if (n < 3) throw std::invalid_argument("circle: at least 3 points");
  if (!(radius > 0.0) || !std::isfinite(radius)) throw std::invalid_argument("circle: radius must be positive and finite");
  const double pi = std::acos(-1.0);
  Curves r;
  r.counts.push_back(n);
  r.cyclic.push_back(1);
  r.selected.push_back(1);
  for (int k = 0; k < n; ++k) {
    const double angle = 2.0 * pi * static_cast<double>(k) / static_cast<double>(n);
    P3 p;
    p.x = radius * std::cos(angle);
    p.y = radius * std::sin(angle);
    r.pos.push_back(p);
    r.tilt.push_back(0.0);
  }
  return r;
}

std::vector<char> PointsSelectEnds(const Curves& curves, const std::vector<char>& point_selected, int first, int last) {
  CheckPointFlags(curves, point_selected);
  if (first < 0 || last < 0) throw std::invalid_argument("curves: end counts must not be negative");
  std::vector<char> r = point_selected;
  std::size_t start = 0;
  for (std::size_t i = 0; i < curves.counts.size(); ++i) {
    const int m = curves.counts[i];
    if (!curves.cyclic[i]) {
      for (int k = 0; k < m; ++k) {
        if (k < first || k >= m - last) r[start + static_cast<std::size_t>(k)] = 1;
      }
    }
    start += static_cast<std::size_t>(m);
  }
  return r;
}

std::vector<char> PointsSelectMore(const Curves& curves, const std::vector<char>& point_selected) {
  CheckPointFlags(curves, point_selected);
  std::vector<char> r = point_selected;
  std::size_t start = 0;
  for (std::size_t i = 0; i < curves.counts.size(); ++i) {
    const int m = curves.counts[i];
    for (int k = 0; k < m; ++k) {
      const bool has_prev = k > 0 || curves.cyclic[i];
      const bool has_next = k + 1 < m || curves.cyclic[i];
      const int prev = (k + m - 1) % m;
      const int next = (k + 1) % m;
      if (has_prev && point_selected[start + static_cast<std::size_t>(prev)]) r[start + static_cast<std::size_t>(k)] = 1;
      if (has_next && point_selected[start + static_cast<std::size_t>(next)]) r[start + static_cast<std::size_t>(k)] = 1;
    }
    start += static_cast<std::size_t>(m);
  }
  return r;
}

std::vector<char> PointsSelectLess(const Curves& curves, const std::vector<char>& point_selected) {
  CheckPointFlags(curves, point_selected);
  std::vector<char> r = point_selected;
  std::size_t start = 0;
  for (std::size_t i = 0; i < curves.counts.size(); ++i) {
    const int m = curves.counts[i];
    for (int k = 0; k < m; ++k) {
      const bool has_prev = k > 0 || curves.cyclic[i];
      const bool has_next = k + 1 < m || curves.cyclic[i];
      const int prev = (k + m - 1) % m;
      const int next = (k + 1) % m;
      if (has_prev && !point_selected[start + static_cast<std::size_t>(prev)]) r[start + static_cast<std::size_t>(k)] = 0;
      if (has_next && !point_selected[start + static_cast<std::size_t>(next)]) r[start + static_cast<std::size_t>(k)] = 0;
    }
    start += static_cast<std::size_t>(m);
  }
  return r;
}

// ================================================================== soups
std::vector<std::pair<int, int>> EdgeList(const Soup& soup) {
  CheckSoup(soup);
  std::set<std::pair<int, int>> edges;
  for (const std::vector<int>& face : soup.f) {
    for (std::size_t k = 0; k < face.size(); ++k) edges.insert(Key(face[k], face[(k + 1) % face.size()]));
  }
  return std::vector<std::pair<int, int>>(edges.begin(), edges.end());
}

Soup SoupDelete(const Soup& soup, DeleteKind kind, const std::vector<int>& items) {
  CheckSoup(soup);
  const int nv = static_cast<int>(soup.v.size());
  const int nf = static_cast<int>(soup.f.size());
  Soup r;
  if (kind == DeleteKind::Vertices) {
    std::vector<char> gone(soup.v.size(), 0);
    for (int id : items) {
      if (id < 0 || id >= nv) throw std::invalid_argument("delete: vertex out of range");
      gone[static_cast<std::size_t>(id)] = 1;
    }
    std::vector<int> renumber(soup.v.size(), -1);
    for (int i = 0; i < nv; ++i) {
      if (gone[static_cast<std::size_t>(i)]) continue;
      renumber[static_cast<std::size_t>(i)] = static_cast<int>(r.v.size());
      r.v.push_back(soup.v[static_cast<std::size_t>(i)]);
    }
    for (const std::vector<int>& face : soup.f) {
      bool keep = true;
      for (int c : face) {
        if (gone[static_cast<std::size_t>(c)]) keep = false;
      }
      if (!keep) continue;
      std::vector<int> mapped;
      for (int c : face) mapped.push_back(renumber[static_cast<std::size_t>(c)]);
      r.f.push_back(mapped);
    }
    return r;
  }
  r.v = soup.v;
  if (kind == DeleteKind::Faces) {
    std::vector<char> gone(soup.f.size(), 0);
    for (int id : items) {
      if (id < 0 || id >= nf) throw std::invalid_argument("delete: face out of range");
      gone[static_cast<std::size_t>(id)] = 1;
    }
    for (int i = 0; i < nf; ++i) {
      if (!gone[static_cast<std::size_t>(i)]) r.f.push_back(soup.f[static_cast<std::size_t>(i)]);
    }
    return r;
  }
  if (items.size() % 2 != 0) throw std::invalid_argument("delete: edges are given as pairs");
  const std::vector<std::pair<int, int>> edges = EdgeList(soup);
  std::set<std::pair<int, int>> doomed;
  for (std::size_t i = 0; i < items.size(); i += 2) {
    const std::pair<int, int> key = Key(items[i], items[i + 1]);
    if (!std::binary_search(edges.begin(), edges.end(), key)) throw std::invalid_argument("delete: no such edge");
    doomed.insert(key);
  }
  for (const std::vector<int>& face : soup.f) {
    bool keep = true;
    for (std::size_t k = 0; k < face.size(); ++k) {
      if (doomed.count(Key(face[k], face[(k + 1) % face.size()]))) keep = false;
    }
    if (keep) r.f.push_back(face);
  }
  return r;
}

ExtrudedVertices SoupExtrudeVertices(const Soup& soup, const std::vector<int>& vertices) {
  CheckSoup(soup);
  const int nv = static_cast<int>(soup.v.size());
  std::set<int> chosen;
  for (int id : vertices) {
    if (id < 0 || id >= nv) throw std::invalid_argument("extrude: vertex out of range");
    chosen.insert(id);
  }
  ExtrudedVertices r;
  r.v = soup.v;
  for (int id : chosen) {
    const int copy = static_cast<int>(r.v.size());
    r.v.push_back(soup.v[static_cast<std::size_t>(id)]);
    r.new_vertices.push_back(copy);
    r.new_edges.emplace_back(id, copy);
  }
  return r;
}

std::vector<char> SelectionFlush(const Soup& soup, SelectMode from, SelectMode to, const std::vector<char>& flags) {
  CheckSoup(soup);
  const std::vector<std::pair<int, int>> edges = EdgeList(soup);
  const auto count_of = [&](SelectMode m) -> std::size_t {
    if (m == SelectMode::Vertex) return soup.v.size();
    if (m == SelectMode::Edge) return edges.size();
    return soup.f.size();
  };
  if (flags.size() != count_of(from)) throw std::invalid_argument("flush: flag count differs from the element count");
  if (from == to) return flags;
  const auto edge_index = [&](int a, int b) -> std::size_t {
    return static_cast<std::size_t>(std::lower_bound(edges.begin(), edges.end(), Key(a, b)) - edges.begin());
  };
  std::vector<char> r(count_of(to), 0);
  if (from == SelectMode::Vertex && to == SelectMode::Edge) {
    for (std::size_t i = 0; i < edges.size(); ++i) {
      if (flags[static_cast<std::size_t>(edges[i].first)] && flags[static_cast<std::size_t>(edges[i].second)]) r[i] = 1;
    }
  } else if (from == SelectMode::Vertex && to == SelectMode::Face) {
    for (std::size_t i = 0; i < soup.f.size(); ++i) {
      bool all = true;
      for (int c : soup.f[i]) {
        if (!flags[static_cast<std::size_t>(c)]) all = false;
      }
      r[i] = all ? 1 : 0;
    }
  } else if (from == SelectMode::Edge && to == SelectMode::Vertex) {
    for (std::size_t i = 0; i < edges.size(); ++i) {
      if (!flags[i]) continue;
      r[static_cast<std::size_t>(edges[i].first)] = 1;
      r[static_cast<std::size_t>(edges[i].second)] = 1;
    }
  } else if (from == SelectMode::Edge && to == SelectMode::Face) {
    for (std::size_t i = 0; i < soup.f.size(); ++i) {
      const std::vector<int>& face = soup.f[i];
      bool all = true;
      for (std::size_t k = 0; k < face.size(); ++k) {
        if (!flags[edge_index(face[k], face[(k + 1) % face.size()])]) all = false;
      }
      r[i] = all ? 1 : 0;
    }
  } else if (from == SelectMode::Face && to == SelectMode::Vertex) {
    for (std::size_t i = 0; i < soup.f.size(); ++i) {
      if (!flags[i]) continue;
      for (int c : soup.f[i]) r[static_cast<std::size_t>(c)] = 1;
    }
  } else {
    for (std::size_t i = 0; i < soup.f.size(); ++i) {
      if (!flags[i]) continue;
      const std::vector<int>& face = soup.f[i];
      for (std::size_t k = 0; k < face.size(); ++k) r[edge_index(face[k], face[(k + 1) % face.size()])] = 1;
    }
  }
  return r;
}

EdgeMarks MarkEdges(const EdgeMarks& marks, const std::vector<char>& selected_edges, MarkKind kind, bool clear) {
  if (marks.seam.size() != marks.sharp.size() || selected_edges.size() != marks.seam.size()) {
    throw std::invalid_argument("marks: the lists differ in length");
  }
  EdgeMarks r = marks;
  std::vector<char>& target = kind == MarkKind::Seam ? r.seam : r.sharp;
  for (std::size_t i = 0; i < selected_edges.size(); ++i) {
    if (selected_edges[i]) target[i] = clear ? 0 : 1;
  }
  return r;
}

}  // namespace dino8::kernel::meshobj
