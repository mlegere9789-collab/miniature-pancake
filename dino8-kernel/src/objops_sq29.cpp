#include "dino8/kernel/objops_sq29.h"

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

void CheckGraph(int count, const std::vector<ElementEdge>& edges, const ElementFlags& selected) {
  if (count < 0) Refuse("negative element count");
  CheckSize(selected.size(), static_cast<std::size_t>(count), "flag list size differs from the element count");
  for (const ElementEdge& e : edges) {
    if (e.first < 0 || e.first >= count || e.second < 0 || e.second >= count) Refuse("edge endpoint out of range");
    if (e.first == e.second) Refuse("edge joins an element to itself");
  }
}

void CheckChains(int total, const std::vector<PointChain>& chains, const ElementFlags& selected) {
  if (total < 0) Refuse("negative point count");
  CheckSize(selected.size(), static_cast<std::size_t>(total), "flag list size differs from the point count");
  ElementFlags used(selected.size(), false);
  for (const PointChain& c : chains) {
    if (c.count < 1 || c.first < 0 || c.first + c.count > total) Refuse("chain outside the points");
    for (int i = c.first; i < c.first + c.count; ++i) {
      if (used[i]) Refuse("two chains share a point");
      used[i] = true;
    }
  }
}

ElementFlags Combine(const ElementFlags& selected, const ElementFlags& hit, PickMode mode) {
  ElementFlags out(selected.size(), false);
  for (std::size_t i = 0; i < out.size(); ++i) {
    if (mode == PickMode::Set) out[i] = hit[i];
    else if (mode == PickMode::Add) out[i] = selected[i] || hit[i];
    else out[i] = selected[i] && !hit[i];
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
  ElementFlags out(selected.size(), false);
  bool any = false;
  for (bool b : selected) any = any || b;
  for (std::size_t i = 0; i < out.size(); ++i) {
    if (mode == SelectAllMode::Toggle) out[i] = !any;
    else if (mode == SelectAllMode::Select) out[i] = true;
    else if (mode == SelectAllMode::Invert) out[i] = !selected[i];
  }
  return out;
}

ElementFlags SelectMoreElements(int count, const std::vector<ElementEdge>& edges, const ElementFlags& selected) {
  CheckGraph(count, edges, selected);
  ElementFlags out = selected;
  for (const ElementEdge& e : edges) {
    if (selected[e.first]) out[e.second] = true;
    if (selected[e.second]) out[e.first] = true;
  }
  return out;
}

ElementFlags SelectLessElements(int count, const std::vector<ElementEdge>& edges, const ElementFlags& selected) {
  CheckGraph(count, edges, selected);
  ElementFlags out = selected;
  for (const ElementEdge& e : edges) {
    if (!selected[e.first]) out[e.second] = false;
    if (!selected[e.second]) out[e.first] = false;
  }
  return out;
}

ElementFlags SelectRandomElements(const ElementFlags& selected, double ratio, std::uint64_t seed, bool deselect) {
  if (!(ratio >= 0.0 && ratio <= 1.0)) Refuse("ratio outside [0, 1]");
  ElementFlags out = selected;
  std::uint64_t state = seed;
  for (std::size_t i = 0; i < out.size(); ++i) {
    const double u = static_cast<double>(SplitMix(state) >> 11) * (1.0 / 9007199254740992.0);
    if (u < ratio) out[i] = !deselect;
  }
  return out;
}

ElementFlags SelectSimilarElements(const std::vector<double>& values, const ElementFlags& selected, SimilarCompare compare, double threshold) {
  CheckSize(values.size(), selected.size(), "value list size differs from the flag list");
  CheckFinite(values);
  if (!std::isfinite(threshold) || threshold < 0.0) Refuse("threshold is negative or not finite");
  ElementFlags out = selected;
  bool any = false;
  double lo = 0.0, hi = 0.0;
  for (std::size_t i = 0; i < values.size(); ++i) {
    if (!selected[i]) continue;
    if (!any || values[i] < lo) lo = values[i];
    if (!any || values[i] > hi) hi = values[i];
    any = true;
  }
  if (!any) return out;
  for (std::size_t i = 0; i < values.size(); ++i) {
    if (compare == SimilarCompare::Greater) {
      if (values[i] >= lo) out[i] = true;
    } else if (compare == SimilarCompare::Less) {
      if (values[i] <= hi) out[i] = true;
    } else {
      for (std::size_t j = 0; j < values.size(); ++j)
        if (selected[j] && std::fabs(values[i] - values[j]) <= threshold) out[i] = true;
    }
  }
  return out;
}

std::vector<int> MirrorPartners(const std::vector<std::string>& names) {
  static const char* const kSuffix[8] = {".L", ".R", ".l", ".r", "_L", "_R", "_l", "_r"};
  std::vector<int> out(names.size(), -1);
  for (std::size_t i = 0; i < names.size(); ++i) {
    const std::string& n = names[i];
    if (n.size() < 2) continue;
    const std::string tail = n.substr(n.size() - 2);
    for (int k = 0; k < 8; ++k) {
      if (tail != kSuffix[k]) continue;
      const std::string flipped = n.substr(0, n.size() - 2) + kSuffix[k ^ 1];
      for (std::size_t j = 0; j < names.size(); ++j)
        if (names[j] == flipped) {
          out[i] = static_cast<int>(j);
          break;
        }
    }
  }
  return out;
}

ElementFlags SelectMirrorElements(const std::vector<int>& partners, const ElementFlags& selected, bool extend) {
  CheckSize(partners.size(), selected.size(), "partner list size differs from the flag list");
  for (int p : partners)
    if (p < -1 || p >= static_cast<int>(partners.size())) Refuse("partner out of range");
  ElementFlags out = extend ? selected : ElementFlags(selected.size(), false);
  for (std::size_t i = 0; i < selected.size(); ++i)
    if (selected[i] && partners[i] >= 0) out[partners[i]] = true;
  return out;
}

namespace {
void CheckVisibility(const ElementFlags& hidden, const ElementFlags& selected) {
  CheckSize(hidden.size(), selected.size(), "hidden and selected lists differ in size");
  for (std::size_t i = 0; i < hidden.size(); ++i)
    if (hidden[i] && selected[i]) Refuse("an element is both hidden and selected");
}
}  // namespace

VisibilityState HideElements(const ElementFlags& hidden, const ElementFlags& selected, bool unselected) {
  CheckVisibility(hidden, selected);
  VisibilityState out{hidden, selected};
  for (std::size_t i = 0; i < hidden.size(); ++i) {
    if (selected[i] != unselected) out.hidden[i] = true;
    if (out.hidden[i]) out.selected[i] = false;
  }
  return out;
}

VisibilityState RevealElements(const ElementFlags& hidden, const ElementFlags& selected, bool select) {
  CheckVisibility(hidden, selected);
  VisibilityState out{ElementFlags(hidden.size(), false), selected};
  for (std::size_t i = 0; i < hidden.size(); ++i)
    if (select && hidden[i]) out.selected[i] = true;
  return out;
}

ElementFlags SelectChainNeighbours(int total, const std::vector<PointChain>& chains, const ElementFlags& selected, bool next) {
  CheckChains(total, chains, selected);
  ElementFlags out = selected;
  for (const PointChain& c : chains) {
    for (int k = 0; k < c.count; ++k) {
      if (!selected[c.first + k]) continue;
      int to = k + (next ? 1 : -1);
      if (to < 0 || to >= c.count) {
        if (!c.cyclic) continue;
        to = (to + c.count) % c.count;
      }
      out[c.first + to] = true;
    }
  }
  return out;
}

ElementFlags ToggleChainEnds(int total, const std::vector<PointChain>& chains, const ElementFlags& selected, bool last) {
  CheckChains(total, chains, selected);
  ElementFlags out = selected;
  for (const PointChain& c : chains) {
    const int at = last ? c.first + c.count - 1 : c.first;
    out[at] = !out[at];
  }
  return out;
}

ElementFlags CheckerDeselectElements(const ElementFlags& selected, int skip, int nth, int offset) {
  if (skip < 1 || nth < 1) Refuse("skip and nth must be at least 1");
  const long long period = static_cast<long long>(skip) + nth;
  ElementFlags out = selected;
  long long rank = 0;
  for (std::size_t i = 0; i < out.size(); ++i) {
    if (!selected[i]) continue;
    const long long phase = ((rank + offset) % period + period) % period;
    out[i] = phase < nth;
    ++rank;
  }
  return out;
}

ElementFlags SelectHierarchyElements(const std::vector<int>& parents, const ElementFlags& selected, bool towards_children, bool extend) {
  const int n = static_cast<int>(parents.size());
  CheckSize(selected.size(), parents.size(), "flag list size differs from the parent list");
  for (int i = 0; i < n; ++i) {
    if (parents[i] < -1 || parents[i] >= n) Refuse("parent out of range");
    if (parents[i] == i) Refuse("element is its own parent");
  }
  for (int i = 0; i < n; ++i) {
    int at = i, steps = 0;
    while (at >= 0 && steps <= n) {
      at = parents[at];
      ++steps;
    }
    if (at >= 0) Refuse("parent list has a cycle");
  }
  ElementFlags found(parents.size(), false);
  bool any = false;
  for (int i = 0; i < n; ++i) {
    if (towards_children) {
      if (parents[i] >= 0 && selected[parents[i]]) found[i] = true;
    } else if (selected[i] && parents[i] >= 0) {
      found[parents[i]] = true;
    }
  }
  for (bool b : found) any = any || b;
  if (!any) return selected;
  if (extend)
    for (int i = 0; i < n; ++i) found[i] = found[i] || selected[i];
  return found;
}

ElementFlags BoxSelectPoints(const std::vector<double>& x, const std::vector<double>& y, const ElementFlags& selected, double x0, double y0, double x1,
                             double y1, PickMode mode) {
  CheckPoints(x, y, selected);
  if (!std::isfinite(x0) || !std::isfinite(y0) || !std::isfinite(x1) || !std::isfinite(y1)) Refuse("corner is not finite");
  const double lx = x0 < x1 ? x0 : x1, hx = x0 < x1 ? x1 : x0;
  const double ly = y0 < y1 ? y0 : y1, hy = y0 < y1 ? y1 : y0;
  ElementFlags hit(x.size(), false);
  for (std::size_t i = 0; i < x.size(); ++i) hit[i] = x[i] >= lx && x[i] <= hx && y[i] >= ly && y[i] <= hy;
  return Combine(selected, hit, mode);
}

ElementFlags CircleSelectPoints(const std::vector<double>& x, const std::vector<double>& y, const ElementFlags& selected, double cx, double cy,
                                double radius, PickMode mode) {
  CheckPoints(x, y, selected);
  if (!std::isfinite(cx) || !std::isfinite(cy) || !std::isfinite(radius) || radius < 0.0) Refuse("centre or radius is not valid");
  ElementFlags hit(x.size(), false);
  for (std::size_t i = 0; i < x.size(); ++i) {
    const double dx = x[i] - cx, dy = y[i] - cy;
    hit[i] = dx * dx + dy * dy <= radius * radius;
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
  ElementFlags hit(x.size(), false);
  for (std::size_t i = 0; i < x.size(); ++i) {
    bool inside = false;
    for (std::size_t a = 0, b = m - 1; a < m; b = a++) {
      if ((poly_y[a] > y[i]) == (poly_y[b] > y[i])) continue;
      const double cross_x = poly_x[a] + (y[i] - poly_y[a]) * (poly_x[b] - poly_x[a]) / (poly_y[b] - poly_y[a]);
      if (x[i] < cross_x) inside = !inside;
    }
    hit[i] = inside;
  }
  return Combine(selected, hit, mode);
}

ElementFlags SelectFacesByWinding(const std::vector<double>& u, const std::vector<double>& v, const std::vector<std::vector<int>>& faces,
                                  bool counter_clockwise) {
  CheckSize(u.size(), v.size(), "u and v differ in size");
  CheckFinite(u);
  CheckFinite(v);
  ElementFlags out(faces.size(), false);
  for (std::size_t f = 0; f < faces.size(); ++f) {
    const std::vector<int>& loop = faces[f];
    if (loop.size() < 3) Refuse("face needs three corners");
    double twice_area = 0.0;
    for (std::size_t k = 0; k < loop.size(); ++k) {
      const int a = loop[k], b = loop[(k + 1) % loop.size()];
      if (a < 0 || b < 0 || a >= static_cast<int>(u.size()) || b >= static_cast<int>(u.size())) Refuse("face index out of range");
      twice_area += u[a] * v[b] - u[b] * v[a];
    }
    out[f] = counter_clockwise ? twice_area > 0.0 : twice_area < 0.0;
  }
  return out;
}

ElementFlags SelectTilePoints(const std::vector<double>& u, const std::vector<double>& v, int tile_u, int tile_v) {
  CheckSize(u.size(), v.size(), "u and v differ in size");
  CheckFinite(u);
  CheckFinite(v);
  ElementFlags out(u.size(), false);
  for (std::size_t i = 0; i < u.size(); ++i) out[i] = std::floor(u[i]) == tile_u && std::floor(v[i]) == tile_v;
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
      if (vertex_ids[i] == vertex_ids[j] && (std::fabs(u[i] - u[j]) > eps || std::fabs(v[i] - v[j]) > eps)) out[i] = true;
  return out;
}

std::vector<int> ShortestPathElements(int count, const std::vector<ElementEdge>& edges, const std::vector<double>& costs, int from, int to) {
  CheckGraph(count, edges, ElementFlags(static_cast<std::size_t>(count < 0 ? 0 : count), false));
  CheckSize(costs.size(), edges.size(), "cost count differs from the edge count");
  for (double c : costs)
    if (!std::isfinite(c) || c < 0.0) Refuse("cost is negative or not finite");
  if (from < 0 || from >= count || to < 0 || to >= count) Refuse("endpoint out of range");
  const double inf = std::numeric_limits<double>::infinity();
  std::vector<double> dist(count, inf);
  std::vector<int> prev(count, -1);
  ElementFlags done(count, false);
  dist[from] = 0.0;
  for (int round = 0; round < count; ++round) {
    int at = -1;
    for (int i = 0; i < count; ++i)
      if (!done[i] && dist[i] < inf && (at < 0 || dist[i] < dist[at])) at = i;
    if (at < 0) break;
    done[at] = true;
    for (std::size_t e = 0; e < edges.size(); ++e) {
      int other = -1;
      if (edges[e].first == at) other = edges[e].second;
      else if (edges[e].second == at) other = edges[e].first;
      if (other >= 0 && dist[at] + costs[e] < dist[other]) {
        dist[other] = dist[at] + costs[e];
        prev[other] = at;
      }
    }
  }
  std::vector<int> path;
  if (dist[to] == inf) return path;
  for (int at = to; at >= 0; at = prev[at]) path.insert(path.begin(), at);
  return path;
}

}  // namespace dino8::kernel
