#include "dino8/kernel/sq24_bim_arch.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace dino8::kernel {

double PolygonArea(const std::vector<P2>& p) {
  double a = 0;
  const size_t n = p.size();
  for (size_t i = 0; i < n; ++i) {
    const P2& u = p[i];
    const P2& v = p[(i + 1) % n];
    a += u.x * v.y - v.x * u.y;
  }
  return std::fabs(a) / 2.0;
}

RoomProps ComputeRoom(const Room2D& r) {
  RoomProps p;
  if (r.floor.size() < 3) {
    p.error = "a room needs at least three floor vertices";
    return p;
  }
  if (!(r.height > 0)) {
    p.error = "the floor-to-ceiling height must be positive";
    return p;
  }
  p.area = PolygonArea(r.floor);
  if (!(p.area > 0)) {
    p.error = "the floor has no area";
    return p;
  }
  const size_t n = r.floor.size();
  for (size_t i = 0; i < n; ++i) p.perimeter += std::hypot(r.floor[(i + 1) % n].x - r.floor[i].x, r.floor[(i + 1) % n].y - r.floor[i].y);
  p.volume = p.area * r.height;
  p.ok = true;
  return p;
}

StoryProps ComputeStory(const Story& s) {
  StoryProps p;
  if (s.rooms.empty()) {
    p.error = "a story needs rooms";
    return p;
  }
  if (s.multiplier < 1) {
    p.error = "the multiplier must be at least 1";
    return p;
  }
  if (s.floor_to_floor < 0) {
    p.error = "negative floor-to-floor height";
    return p;
  }
  double tallest = 0;
  for (const Room2D& r : s.rooms) {
    const RoomProps rp = ComputeRoom(r);
    if (!rp.ok) {
      p.error = "room " + r.name + ": " + rp.error;
      return p;
    }
    p.floor_area += rp.area;
    p.volume += rp.volume;
    tallest = std::fmax(tallest, r.height);
  }
  if (s.floor_to_floor > 0 && s.floor_to_floor < tallest) {
    p.error = "the floor-to-floor height is below the tallest room";
    return p;
  }
  p.floor_to_floor = s.floor_to_floor > 0 ? s.floor_to_floor : tallest;
  p.total_area = p.floor_area * s.multiplier;
  p.total_volume = p.volume * s.multiplier;
  p.total_height = p.floor_to_floor * s.multiplier;
  p.ok = true;
  return p;
}

BuildingProps ComputeBuilding(const std::vector<Story>& stories) {
  BuildingProps b;
  if (stories.empty()) {
    b.error = "no stories";
    return b;
  }
  double z = 0;
  for (const Story& s : stories) {
    const StoryProps p = ComputeStory(s);
    if (!p.ok) {
      b.error = "story " + s.name + ": " + p.error;
      b.base_elevation.clear();
      return b;
    }
    b.base_elevation.push_back(z);
    z += p.total_height;
    b.total_area += p.total_area;
    b.total_volume += p.total_volume;
  }
  b.total_height = z;
  b.ok = true;
  return b;
}

std::vector<Story> SplitEndStories(const std::vector<Story>& stories) {
  std::vector<Story> out;
  if (stories.empty()) return out;
  for (const Story& s : stories) {
    if (s.multiplier < 1) return std::vector<Story>();
  }
  const size_t last = stories.size() - 1;
  for (size_t i = 0; i < stories.size(); ++i) {
    const Story& s = stories[i];
    const bool first = i == 0, top = i == last;
    if (!first && !top) {
      out.push_back(s);
      continue;
    }
    if (first && top) {
      if (s.multiplier == 1) {
        Story one = s;
        one.ground_contact = true;
        one.roof_exposed = true;
        out.push_back(one);
        continue;
      }
      Story bottom = s;
      bottom.name = s.name + "_bottom";
      bottom.multiplier = 1;
      bottom.ground_contact = true;
      bottom.roof_exposed = false;
      out.push_back(bottom);
      if (s.multiplier > 2) {
        Story mid = s;
        mid.name = s.name + "_middle";
        mid.multiplier = s.multiplier - 2;
        mid.ground_contact = false;
        mid.roof_exposed = false;
        out.push_back(mid);
      }
      Story roof = s;
      roof.name = s.name + "_top";
      roof.multiplier = 1;
      roof.ground_contact = false;
      roof.roof_exposed = true;
      out.push_back(roof);
      continue;
    }
    if (first) {
      Story bottom = s;
      bottom.multiplier = 1;
      bottom.ground_contact = true;
      if (s.multiplier > 1) {
        bottom.name = s.name + "_bottom";
        out.push_back(bottom);
        Story rest = s;
        rest.multiplier = s.multiplier - 1;
        out.push_back(rest);
      } else {
        out.push_back(bottom);
      }
    } else {
      Story roof = s;
      roof.multiplier = 1;
      roof.roof_exposed = true;
      if (s.multiplier > 1) {
        Story rest = s;
        rest.multiplier = s.multiplier - 1;
        out.push_back(rest);
        roof.name = s.name + "_top";
        out.push_back(roof);
      } else {
        out.push_back(roof);
      }
    }
  }
  return out;
}

RailLayout LayOutRailing(const std::vector<double>& segment_lengths, RailMode mode, double pattern, int divisions, bool continue_across_nodes) {
  RailLayout r;
  if (segment_lengths.empty()) {
    r.error = "no segments";
    return r;
  }
  if (mode != RailMode::FixedDivisions && !(pattern > 0)) {
    r.error = "the pattern length must be positive";
    return r;
  }
  if (mode == RailMode::FixedDivisions && divisions < 1) {
    r.error = "at least one division is needed";
    return r;
  }
  double run_start = 0;
  for (double len : segment_lengths) {
    if (!(len > 0)) {
      r.error = "a segment length must be positive";
      r.segments.clear();
      return r;
    }
    RailSegment seg;
    seg.length = len;
    const double eps = 1e-9;
    if (mode == RailMode::FixedLength) {
      seg.pattern_length = pattern;
      seg.patterns = static_cast<int>(std::floor(len / pattern + eps));
      seg.remainder = len - seg.patterns * pattern;
      if (seg.remainder < eps) seg.remainder = 0;
      const double phase = continue_across_nodes ? run_start : 0.0;
      // posts where (phase + position) is a multiple of the pattern, strictly inside the segment
      long long k = static_cast<long long>(std::floor(phase / pattern + eps)) + 1;
      if (std::fabs(phase / pattern - std::round(phase / pattern)) < eps) k = static_cast<long long>(std::llround(phase / pattern)) + 1;
      for (;; ++k) {
        const double pos = static_cast<double>(k) * pattern - phase;
        if (pos >= len - eps) break;
        if (pos > eps) seg.inner_posts.push_back(pos);
      }
    } else {
      int n = divisions;
      if (mode == RailMode::Stretch) {
        n = static_cast<int>(std::floor(len / pattern + 0.5));
        if (n < 1) n = 1;
      }
      seg.patterns = n;
      seg.pattern_length = len / n;
      for (int i = 1; i < n; ++i) seg.inner_posts.push_back(len * i / n);
    }
    run_start += len;
    r.segments.push_back(seg);
  }
  r.ok = true;
  return r;
}

namespace {
// Intersection of two infinite lines p + t d and q + s e; false when parallel.
bool IntersectLines(const P2& p, const P2& d, const P2& q, const P2& e, P2& out) {
  const double den = d.x * e.y - d.y * e.x;
  if (std::fabs(den) < 1e-12 * std::hypot(d.x, d.y) * std::hypot(e.x, e.y)) return false;
  const double t = ((q.x - p.x) * e.y - (q.y - p.y) * e.x) / den;
  out = {p.x + t * d.x, p.y + t * d.y};
  return true;
}
}  // namespace

bool WallLoopBoundary(const std::vector<Wall>& walls, const std::vector<int>& chain, std::vector<P2>& out) {
  const size_t n = chain.size();
  if (n < 3) return false;
  for (int w : chain) {
    if (w < 0 || w >= static_cast<int>(walls.size())) return false;
    if (walls[static_cast<size_t>(w)].a.x == walls[static_cast<size_t>(w)].b.x && walls[static_cast<size_t>(w)].a.y == walls[static_cast<size_t>(w)].b.y) return false;
  }
  // the inside of the loop: find the orientation of the polygon of centre-line intersections, then shift each wall inwards by half its thickness
  std::vector<P2> centre(n);
  for (size_t i = 0; i < n; ++i) {
    const Wall& w = walls[static_cast<size_t>(chain[i])];
    const Wall& v = walls[static_cast<size_t>(chain[(i + 1) % n])];
    if (!IntersectLines(w.a, {w.b.x - w.a.x, w.b.y - w.a.y}, v.a, {v.b.x - v.a.x, v.b.y - v.a.y}, centre[i])) return false;
  }
  double signed2 = 0;
  for (size_t i = 0; i < n; ++i) {
    const P2& u = centre[i];
    const P2& v = centre[(i + 1) % n];
    signed2 += u.x * v.y - v.x * u.y;
  }
  const double side = signed2 > 0 ? 1.0 : -1.0;  // counter-clockwise: the inside is to the left of the travel direction
  std::vector<P2> pts(n);
  // wall i runs between the corner i - 1 and the corner i of the centre polygon; shifted line of wall i
  struct Line { P2 p, d; };
  std::vector<Line> shifted(n);
  for (size_t i = 0; i < n; ++i) {
    const Wall& w = walls[static_cast<size_t>(chain[i])];
    const P2 from = centre[(i + n - 1) % n], to = centre[i];
    const double dx = to.x - from.x, dy = to.y - from.y, len = std::hypot(dx, dy);
    if (!(len > 0)) return false;
    const double nx = -dy / len * side, ny = dx / len * side;  // unit normal towards the inside
    const double off = w.thickness / 2.0;
    shifted[i] = {{from.x + nx * off, from.y + ny * off}, {dx, dy}};
  }
  for (size_t i = 0; i < n; ++i) {
    // corner i joins shifted wall i and shifted wall i + 1
    if (!IntersectLines(shifted[i].p, shifted[i].d, shifted[(i + 1) % n].p, shifted[(i + 1) % n].d, pts[i])) return false;
  }
  out = pts;
  return true;
}

bool MakeAutomaticZone(const std::string& name, const std::vector<Wall>& walls, const std::vector<int>& chain, Zone& out) {
  std::vector<P2> b;
  if (!WallLoopBoundary(walls, chain, b)) return false;
  out.name = name;
  out.automatic = true;
  out.walls = chain;
  out.boundary = b;
  out.area = PolygonArea(b);
  return true;
}

Zone MakeManualZone(const std::string& name, const std::vector<P2>& polygon) {
  Zone z;
  z.name = name;
  z.automatic = false;
  z.boundary = polygon;
  z.area = PolygonArea(polygon);
  return z;
}

ZoneUpdate UpdateZones(std::vector<Zone>& zones, const std::vector<Wall>& walls) {
  ZoneUpdate u;
  for (size_t i = 0; i < zones.size(); ++i) {
    Zone& z = zones[i];
    if (!z.automatic) {
      ++u.manual;
      u.manual_index.push_back(static_cast<int>(i));
      continue;
    }
    std::vector<P2> b;
    if (!WallLoopBoundary(walls, z.walls, b)) {
      ++u.failed;
      u.failed_index.push_back(static_cast<int>(i));
      continue;
    }
    z.boundary = b;
    z.area = PolygonArea(b);
    ++u.updated;
    u.updated_index.push_back(static_cast<int>(i));
  }
  return u;
}

namespace {
std::pair<int, int> Key(int a, int b) { return a < b ? std::make_pair(a, b) : std::make_pair(b, a); }
bool ValidMesh(const MorphMesh& m) {
  for (const std::vector<int>& f : m.faces) {
    if (f.size() < 3) return false;
    for (int v : f) {
      if (v < 0 || v >= static_cast<int>(m.vertices.size())) return false;
    }
  }
  return true;
}
}  // namespace

SolidReport CheckSolid(const MorphMesh& m) {
  SolidReport r;
  if (!ValidMesh(m) || m.faces.empty()) return r;
  r.valid_input = true;
  std::map<std::pair<int, int>, int> uses;
  for (const std::vector<int>& f : m.faces) {
    for (size_t i = 0; i < f.size(); ++i) ++uses[Key(f[i], f[(i + 1) % f.size()])];
  }
  r.edge_count = static_cast<int>(uses.size());
  for (const auto& e : uses) {
    if (e.second != 2) {
      r.offending_edges.push_back(e.first);
      r.offending_face_counts.push_back(e.second);
    }
  }
  r.solid = r.offending_edges.empty();
  return r;
}

double MorphVolume(const MorphMesh& m) {
  if (!CheckSolid(m).solid) return 0.0;
  double v = 0;
  for (const std::vector<int>& f : m.faces) {
    const std::array<double, 3>& a = m.vertices[static_cast<size_t>(f[0])];
    for (size_t i = 1; i + 1 < f.size(); ++i) {
      const std::array<double, 3>& b = m.vertices[static_cast<size_t>(f[i])];
      const std::array<double, 3>& c = m.vertices[static_cast<size_t>(f[i + 1])];
      v += (a[0] * (b[1] * c[2] - b[2] * c[1]) - a[1] * (b[0] * c[2] - b[2] * c[0]) + a[2] * (b[0] * c[1] - b[1] * c[0])) / 6.0;
    }
  }
  return std::fabs(v);
}

bool Solidify(MorphMesh& m) {
  if (!ValidMesh(m) || m.faces.empty()) return false;
  std::map<std::pair<int, int>, int> uses;
  std::map<std::pair<int, int>, std::pair<int, int>> directed;  // free edge -> (from, to) as used by its face
  for (const std::vector<int>& f : m.faces) {
    for (size_t i = 0; i < f.size(); ++i) {
      const int a = f[i], b = f[(i + 1) % f.size()];
      ++uses[Key(a, b)];
      directed[Key(a, b)] = {a, b};
    }
  }
  std::map<int, int> next;  // for the cap, the loop runs against the used direction: to -> from
  std::map<int, int> degree;
  for (const auto& e : uses) {
    if (e.second > 2) return false;
    if (e.second == 1) {
      const std::pair<int, int> d = directed[e.first];
      if (next.count(d.second)) return false;
      next[d.second] = d.first;
      ++degree[d.first];
      ++degree[d.second];
    }
  }
  if (next.empty()) return true;  // nothing to close
  for (const auto& d : degree) {
    if (d.second != 2) return false;
  }
  std::vector<std::vector<int>> caps;
  std::map<int, bool> seen;
  for (const auto& start : next) {
    if (seen[start.first]) continue;
    std::vector<int> loop;
    int cur = start.first;
    while (!seen[cur]) {
      seen[cur] = true;
      loop.push_back(cur);
      const auto it = next.find(cur);
      if (it == next.end()) return false;
      cur = it->second;
    }
    if (cur != start.first || loop.size() < 3) return false;
    caps.push_back(loop);
  }
  for (const std::vector<int>& c : caps) m.faces.push_back(c);
  return true;
}

}  // namespace dino8::kernel
