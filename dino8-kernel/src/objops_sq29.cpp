#include "dino8/kernel/objops_sq29.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>

namespace dino8::kernel {
namespace {

[[noreturn]] void Refuse(const char* what) { throw std::invalid_argument(what); }

void CheckSize(std::size_t got, std::size_t want, const char* what) {
  if (got != want) Refuse(what);
}

void CheckFinite(const std::vector<double>& v) {
  for (double d : v)
    if (!std::isfinite(d)) Refuse("coordinate is not finite");
}

void CheckEdges(int count, const std::vector<ElementEdge>& edges) {
  if (count < 0) Refuse("negative element count");
  for (const ElementEdge& e : edges) {
    if (e.first < 0 || e.first >= count || e.second < 0 || e.second >= count) Refuse("edge endpoint out of range");
    if (e.first == e.second) Refuse("edge joins an element to itself");
  }
}

void CheckGraph(int count, const std::vector<ElementEdge>& edges, const ElementFlags& selected) {
  CheckEdges(count, edges);
  CheckSize(selected.size(), static_cast<std::size_t>(count), "flag list size differs from the element count");
}

void CheckChains(int total, const std::vector<PointChain>& chains, const ElementFlags& selected) {
  if (total < 0) Refuse("negative point count");
  CheckSize(selected.size(), static_cast<std::size_t>(total), "flag list size differs from the point count");
  ElementFlags used(selected.size(), false);
  for (const PointChain& c : chains) {
    if (c.count < 1 || c.first < 0 || c.first + c.count > total) Refuse("chain outside the points");
    for (int i = c.first; i < c.first + c.count; ++i) {
      if (used.at(i)) Refuse("two chains share a point");
      used.at(i) = true;
    }
  }
}

ElementFlags Combine(const ElementFlags& selected, const ElementFlags& hit, PickMode mode) {
  ElementFlags out;
  for (std::size_t i = 0; i < selected.size(); ++i) {
    if (mode == PickMode::Set) out.push_back(hit.at(i));
    else if (mode == PickMode::Add) out.push_back(selected.at(i) || hit.at(i));
    else out.push_back(selected.at(i) && !hit.at(i));
  }
  return out;
}

void CheckPoints(const std::vector<double>& x, const std::vector<double>& y, const ElementFlags& selected) {
  CheckSize(x.size(), y.size(), "x and y differ in size");
  CheckSize(selected.size(), x.size(), "flag list size differs from the point count");
  CheckFinite(x);
  CheckFinite(y);
}

std::uint64_t SplitMix(std::uint64_t& state) {
  state += 0x9E3779B97F4A7C15ULL;
  std::uint64_t z = state;
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
  return z ^ (z >> 31);
}

}  // namespace

ElementFlags SelectAllElements(const ElementFlags& selected, SelectAllMode mode) {
  bool any = false;
  for (bool b : selected) any = any || b;
  ElementFlags out;
  for (bool b : selected) {
    if (mode == SelectAllMode::Toggle) out.push_back(!any);
    else if (mode == SelectAllMode::Select) out.push_back(true);
    else if (mode == SelectAllMode::Deselect) out.push_back(false);
    else out.push_back(!b);
  }
  return out;
}

ElementFlags SelectMoreElements(int count, const std::vector<ElementEdge>& edges, const ElementFlags& selected) {
  CheckGraph(count, edges, selected);
  ElementFlags out = selected;
  for (const ElementEdge& e : edges) {
    if (selected.at(e.first)) out.at(e.second) = true;
    if (selected.at(e.second)) out.at(e.first) = true;
  }
  return out;
}

ElementFlags SelectLessElements(int count, const std::vector<ElementEdge>& edges, const ElementFlags& selected) {
  CheckGraph(count, edges, selected);
  ElementFlags out = selected;
  for (const ElementEdge& e : edges) {
    if (!selected.at(e.first)) out.at(e.second) = false;
    if (!selected.at(e.second)) out.at(e.first) = false;
  }
  return out;
}

ElementFlags SelectRandomElements(const ElementFlags& selected, double ratio, std::uint64_t seed, bool deselect) {
  if (!(ratio >= 0.0 && ratio <= 1.0)) Refuse("ratio outside [0, 1]");
  ElementFlags out;
  std::uint64_t state = seed;
  for (bool was : selected) {
    const double u = static_cast<double>(SplitMix(state) >> 11) * (1.0 / 9007199254740992.0);
    out.push_back(u < ratio ? !deselect : was);
  }
  return out;
}

ElementFlags SelectSimilarElements(const std::vector<double>& values, const ElementFlags& selected, SimilarCompare compare, double threshold) {
  CheckSize(values.size(), selected.size(), "value list size differs from the flag list");
  CheckFinite(values);
  if (!std::isfinite(threshold) || threshold < 0.0) Refuse("threshold is negative or not finite");
  std::vector<double> chosen;
  for (std::size_t i = 0; i < values.size(); ++i)
    if (selected.at(i)) chosen.push_back(values.at(i));
  ElementFlags out = selected;
  if (chosen.empty()) return out;
  const double lo = *std::min_element(chosen.begin(), chosen.end());
  const double hi = *std::max_element(chosen.begin(), chosen.end());
  for (std::size_t i = 0; i < values.size(); ++i) {
    bool similar = false;
    if (compare == SimilarCompare::Greater) {
      similar = values.at(i) >= lo;
    } else if (compare == SimilarCompare::Less) {
      similar = values.at(i) <= hi;
    } else {
      for (double c : chosen) similar = similar || std::fabs(values.at(i) - c) <= threshold;
    }
    if (similar) out.at(i) = true;
  }
  return out;
}

std::vector<int> MirrorPartners(const std::vector<std::string>& names) {
  static const char* const kSuffix[8] = {".L", ".R", ".l", ".r", "_L", "_R", "_l", "_r"};
  std::vector<int> out;
  for (const std::string& n : names) {
    int partner = -1;
    const std::string tail = n.size() >= 2 ? n.substr(n.size() - 2) : std::string();
    for (int k = 0; k < 8; ++k) {
      if (tail != kSuffix[k]) continue;
      const std::string flipped = n.substr(0, n.size() - 2) + kSuffix[k ^ 1];
      for (std::size_t j = 0; j < names.size() && partner < 0; ++j)
        if (names.at(j) == flipped) partner = static_cast<int>(j);
    }
    out.push_back(partner);
  }
  return out;
}

ElementFlags SelectMirrorElements(const std::vector<int>& partners, const ElementFlags& selected, bool extend) {
  CheckSize(partners.size(), selected.size(), "partner list size differs from the flag list");
  for (int p : partners)
    if (p < -1 || p >= static_cast<int>(partners.size())) Refuse("partner out of range");
  ElementFlags out = extend ? selected : ElementFlags(selected.size(), false);
  for (std::size_t i = 0; i < selected.size(); ++i)
    if (selected.at(i) && partners.at(i) >= 0) out.at(partners.at(i)) = true;
  return out;
}

namespace {
void CheckVisibility(const ElementFlags& hidden, const ElementFlags& selected) {
  CheckSize(hidden.size(), selected.size(), "hidden and selected lists differ in size");
  for (std::size_t i = 0; i < hidden.size(); ++i)
    if (hidden.at(i) && selected.at(i)) Refuse("an element is both hidden and selected");
}
}  // namespace

VisibilityState HideElements(const ElementFlags& hidden, const ElementFlags& selected, bool unselected) {
  CheckVisibility(hidden, selected);
  VisibilityState out;
  for (std::size_t i = 0; i < hidden.size(); ++i) {
    const bool now_hidden = hidden.at(i) || selected.at(i) != unselected;
    out.hidden.push_back(now_hidden);
    out.selected.push_back(selected.at(i) && !now_hidden);
  }
  return out;
}

VisibilityState RevealElements(const ElementFlags& hidden, const ElementFlags& selected, bool select) {
  CheckVisibility(hidden, selected);
  VisibilityState out;
  for (std::size_t i = 0; i < hidden.size(); ++i) {
    out.hidden.push_back(false);
    out.selected.push_back(selected.at(i) || (select && hidden.at(i)));
  }
  return out;
}

ElementFlags SelectChainNeighbours(int total, const std::vector<PointChain>& chains, const ElementFlags& selected, bool next) {
  CheckChains(total, chains, selected);
  ElementFlags out = selected;
  for (const PointChain& c : chains) {
    for (int k = 0; k < c.count; ++k) {
      if (!selected.at(c.first + k)) continue;
      int to = k + (next ? 1 : -1);
      if (to < 0 || to >= c.count) {
        if (!c.cyclic) continue;
        to = (to + c.count) % c.count;
      }
      out.at(c.first + to) = true;
    }
  }
  return out;
}

ElementFlags ToggleChainEnds(int total, const std::vector<PointChain>& chains, const ElementFlags& selected, bool last) {
  CheckChains(total, chains, selected);
  ElementFlags out = selected;
  for (const PointChain& c : chains) {
    const int at = last ? c.first + c.count - 1 : c.first;
    out.at(at) = !out.at(at);
  }
  return out;
}

ElementFlags CheckerDeselectElements(const ElementFlags& selected, int skip, int nth, int offset) {
  if (skip < 1 || nth < 1) Refuse("skip and nth must be at least 1");
  const long long period = static_cast<long long>(skip) + nth;
  ElementFlags out;
  long long rank = 0;
  for (bool was : selected) {
    const long long phase = ((rank + offset) % period + period) % period;
    out.push_back(was && phase < nth);
    if (was) ++rank;
  }
  return out;
}

ElementFlags SelectHierarchyElements(const std::vector<int>& parents, const ElementFlags& selected, bool towards_children, bool extend) {
  const int n = static_cast<int>(parents.size());
  CheckSize(selected.size(), parents.size(), "flag list size differs from the parent list");
  for (int i = 0; i < n; ++i) {
    if (parents.at(i) < -1 || parents.at(i) >= n) Refuse("parent out of range");
    if (parents.at(i) == i) Refuse("element is its own parent");
  }
  // Every element must reach a root: roots are resolved first, then each element whose parent is resolved, until nothing changes.
  ElementFlags resolved(parents.size(), false);
  for (bool changed = true; changed;) {
    changed = false;
    for (int i = 0; i < n; ++i) {
      if (resolved.at(i) || (parents.at(i) >= 0 && !resolved.at(parents.at(i)))) continue;
      resolved.at(i) = true;
      changed = true;
    }
  }
  for (bool r : resolved)
    if (!r) Refuse("parent list has a cycle");
  ElementFlags found(parents.size(), false);
  for (int i = 0; i < n; ++i) {
    if (towards_children) {
      if (parents.at(i) >= 0 && selected.at(parents.at(i))) found.at(i) = true;
    } else if (selected.at(i) && parents.at(i) >= 0) {
      found.at(parents.at(i)) = true;
    }
  }
  bool any = false;
  for (bool b : found) any = any || b;
  if (!any) return selected;
  if (extend)
    for (int i = 0; i < n; ++i) found.at(i) = found.at(i) || selected.at(i);
  return found;
}

ElementFlags BoxSelectPoints(const std::vector<double>& x, const std::vector<double>& y, const ElementFlags& selected, double x0, double y0, double x1,
                             double y1, PickMode mode) {
  CheckPoints(x, y, selected);
  if (!std::isfinite(x0) || !std::isfinite(y0) || !std::isfinite(x1) || !std::isfinite(y1)) Refuse("corner is not finite");
  const double lx = std::min(x0, x1), hx = std::max(x0, x1);
  const double ly = std::min(y0, y1), hy = std::max(y0, y1);
  ElementFlags hit;
  for (std::size_t i = 0; i < x.size(); ++i) hit.push_back(x.at(i) >= lx && x.at(i) <= hx && y.at(i) >= ly && y.at(i) <= hy);
  return Combine(selected, hit, mode);
}

ElementFlags CircleSelectPoints(const std::vector<double>& x, const std::vector<double>& y, const ElementFlags& selected, double cx, double cy,
                                double radius, PickMode mode) {
  CheckPoints(x, y, selected);
  if (!std::isfinite(cx) || !std::isfinite(cy) || !std::isfinite(radius) || radius < 0.0) Refuse("centre or radius is not valid");
  ElementFlags hit;
  for (std::size_t i = 0; i < x.size(); ++i) {
    const double dx = x.at(i) - cx, dy = y.at(i) - cy;
    hit.push_back(dx * dx + dy * dy <= radius * radius);
  }
  return Combine(selected, hit, mode);
}

ElementFlags LassoSelectPoints(const std::vector<double>& x, const std::vector<double>& y, const ElementFlags& selected, const std::vector<double>& poly_x,
                               const std::vector<double>& poly_y, PickMode mode) {
  CheckPoints(x, y, selected);
  CheckSize(poly_x.size(), poly_y.size(), "polygon x and y differ in size");
  if (poly_x.size() < 3) Refuse("polygon needs three points");
  CheckFinite(poly_x);
  CheckFinite(poly_y);
  const std::size_t m = poly_x.size();
  ElementFlags hit;
  for (std::size_t i = 0; i < x.size(); ++i) {
    bool inside = false;
    for (std::size_t a = 0, b = m - 1; a < m; b = a++) {
      if ((poly_y.at(a) > y.at(i)) == (poly_y.at(b) > y.at(i))) continue;
      const double cross_x = poly_x.at(a) + (y.at(i) - poly_y.at(a)) * (poly_x.at(b) - poly_x.at(a)) / (poly_y.at(b) - poly_y.at(a));
      if (x.at(i) < cross_x) inside = !inside;
    }
    hit.push_back(inside);
  }
  return Combine(selected, hit, mode);
}

ElementFlags SelectFacesByWinding(const std::vector<double>& u, const std::vector<double>& v, const std::vector<std::vector<int>>& faces,
                                  bool counter_clockwise) {
  CheckSize(u.size(), v.size(), "u and v differ in size");
  CheckFinite(u);
  CheckFinite(v);
  ElementFlags out;
  for (const std::vector<int>& loop : faces) {
    if (loop.size() < 3) Refuse("face needs three corners");
    for (int idx : loop)
      if (idx < 0 || idx >= static_cast<int>(u.size())) Refuse("face index out of range");
    double twice_area = 0.0;
    for (std::size_t k = 0; k < loop.size(); ++k) {
      const int a = loop.at(k), b = loop.at((k + 1) % loop.size());
      twice_area += u.at(a) * v.at(b) - u.at(b) * v.at(a);
    }
    out.push_back(counter_clockwise ? twice_area > 0.0 : twice_area < 0.0);
  }
  return out;
}

ElementFlags SelectTilePoints(const std::vector<double>& u, const std::vector<double>& v, int tile_u, int tile_v) {
  CheckSize(u.size(), v.size(), "u and v differ in size");
  CheckFinite(u);
  CheckFinite(v);
  ElementFlags out;
  for (std::size_t i = 0; i < u.size(); ++i) out.push_back(std::floor(u.at(i)) == tile_u && std::floor(v.at(i)) == tile_v);
  return out;
}

ElementFlags SelectSplitCorners(const std::vector<int>& vertex_ids, const std::vector<double>& u, const std::vector<double>& v, double eps) {
  CheckSize(vertex_ids.size(), u.size(), "vertex ids and u differ in size");
  CheckSize(vertex_ids.size(), v.size(), "vertex ids and v differ in size");
  CheckFinite(u);
  CheckFinite(v);
  if (!std::isfinite(eps) || eps < 0.0) Refuse("eps is negative or not finite");
  for (int id : vertex_ids)
    if (id < 0) Refuse("negative vertex id");
  ElementFlags out(vertex_ids.size(), false);
  for (std::size_t i = 0; i < out.size(); ++i)
    for (std::size_t j = 0; j < out.size(); ++j)
      if (vertex_ids.at(i) == vertex_ids.at(j) && (std::fabs(u.at(i) - u.at(j)) > eps || std::fabs(v.at(i) - v.at(j)) > eps)) out.at(i) = true;
  return out;
}

std::vector<int> ShortestPathElements(int count, const std::vector<ElementEdge>& edges, const std::vector<double>& costs, int from, int to) {
  CheckEdges(count, edges);
  CheckSize(costs.size(), edges.size(), "cost count differs from the edge count");
  for (double c : costs)
    if (!std::isfinite(c) || c < 0.0) Refuse("cost is negative or not finite");
  if (from < 0 || from >= count || to < 0 || to >= count) Refuse("endpoint out of range");
  const double inf = std::numeric_limits<double>::infinity();
  std::vector<double> dist(count, inf);
  std::vector<int> prev(count, from);
  ElementFlags done(count, false);
  dist.at(from) = 0.0;
  for (;;) {
    int at = count;  // the unfinished element with the smallest distance, the lowest index winning a tie
    for (int i = 0; i < count; ++i)
      if (!done.at(i) && (at == count || dist.at(i) < dist.at(at))) at = i;
    if (at == count || dist.at(at) == inf) break;
    done.at(at) = true;
    for (std::size_t e = 0; e < edges.size(); ++e) {
      int other = count;
      if (edges.at(e).first == at) other = edges.at(e).second;
      else if (edges.at(e).second == at) other = edges.at(e).first;
      if (other != count && dist.at(at) + costs.at(e) < dist.at(other)) {
        dist.at(other) = dist.at(at) + costs.at(e);
        prev.at(other) = at;
      }
    }
  }
  std::vector<int> path;
  if (dist.at(to) < inf) {
    for (int at = to;; at = prev.at(at)) {
      path.insert(path.begin(), at);
      if (at == from) break;
    }
  }
  return path;
}

}  // namespace dino8::kernel
