#pragma once

// SQ23 drafting: clean-up of a set of line strokes before hand-off (header only, namespace dino8::kernel::cad2d::sq23). Written from plane geometry.
// CleanStrokes takes straight strokes (two end points, a depth and a style) and returns them without
//  * zero-length strokes (length not above the tolerance);
//  * coincident strokes (the same stroke twice, in either direction): one is kept;
//  * collinear strokes that overlap, touch or are separated by a gap not above the tolerance: they become one stroke from the lowest to the highest end.
// Two strokes are merged only when they have the same style, depths within the tolerance, and both end points of one lie within the tolerance of the line of the first stroke of
// the group (the group's reference line). The strokes that remain are ordered by depth from the farthest (largest depth) to the nearest, so that nearer strokes are drawn
// last; strokes of equal depth keep the order in which their groups first appeared in the input, and within a group the lower end first.
// The report counts what happened and reads "N strokes in, M out: Z zero-length removed, D duplicates removed, K merged".

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_units_calc.h"

namespace dino8::kernel::cad2d::sq23 {

struct Stroke {
  P2 a, b;
  double depth = 0;  // the distance from the viewer: larger is farther
  int style = 0;     // line style, colour or layer: strokes of different styles are never merged
};
struct CleanReport {
  size_t input = 0, output = 0, zero_length = 0, duplicates = 0, merged = 0;
  std::string Text() const {
    return std::to_string(input) + " strokes in, " + std::to_string(output) + " out: " + std::to_string(zero_length) + " zero-length removed, " + std::to_string(duplicates) +
           " duplicates removed, " + std::to_string(merged) + " merged";
  }
};
struct CleanResult {
  bool ok = false;
  std::vector<Stroke> strokes;
  CleanReport report;
};

inline CleanResult CleanStrokes(const std::vector<Stroke>& in, double tol = 1e-9) {
  CleanResult r;
  if (!(tol >= 0) || !std::isfinite(tol)) return r;
  r.report.input = in.size();
  struct Piece { double lo, hi; P2 plo, phi; };
  struct Group {
    P2 origin;
    P2 dir;  // unit direction of the reference line
    double depth;
    int style;
    std::vector<Piece> pieces;
  };
  std::vector<Group> groups;
  for (const Stroke& s : in) {
    const double len = Dist(s.a, s.b);
    if (!(len > tol)) { ++r.report.zero_length; continue; }
    Group* g = nullptr;
    for (Group& cand : groups) {
      if (cand.style != s.style || std::fabs(cand.depth - s.depth) > tol) continue;
      const double da = std::fabs((s.a.x - cand.origin.x) * cand.dir.y - (s.a.y - cand.origin.y) * cand.dir.x);
      const double db = std::fabs((s.b.x - cand.origin.x) * cand.dir.y - (s.b.y - cand.origin.y) * cand.dir.x);
      if (da <= tol && db <= tol) { g = &cand; break; }
    }
    if (!g) {
      groups.push_back({s.a, {(s.b.x - s.a.x) / len, (s.b.y - s.a.y) / len}, s.depth, s.style, {}});
      g = &groups.back();
    }
    const double ta = (s.a.x - g->origin.x) * g->dir.x + (s.a.y - g->origin.y) * g->dir.y;
    const double tb = (s.b.x - g->origin.x) * g->dir.x + (s.b.y - g->origin.y) * g->dir.y;
    Piece p = ta <= tb ? Piece{ta, tb, s.a, s.b} : Piece{tb, ta, s.b, s.a};
    // The same stroke twice (both ends within the tolerance), in either direction.
    bool dup = false;
    for (const Piece& q : g->pieces)
      if (std::fabs(q.lo - p.lo) <= tol && std::fabs(q.hi - p.hi) <= tol) { dup = true; break; }
    if (dup) { ++r.report.duplicates; continue; }
    g->pieces.push_back(p);
  }
  struct Out { Stroke s; size_t group; double lo; };
  std::vector<Out> outs;
  for (size_t gi = 0; gi < groups.size(); ++gi) {
    Group& g = groups[gi];
    std::sort(g.pieces.begin(), g.pieces.end(), [](const Piece& x, const Piece& y) { return x.lo < y.lo; });
    std::vector<Piece> merged;
    for (const Piece& p : g.pieces) {
      if (!merged.empty() && p.lo <= merged.back().hi + tol) {
        ++r.report.merged;
        if (p.hi > merged.back().hi) { merged.back().hi = p.hi; merged.back().phi = p.phi; }
      } else {
        merged.push_back(p);
      }
    }
    for (const Piece& p : merged) outs.push_back({{p.plo, p.phi, g.depth, g.style}, gi, p.lo});
  }
  std::stable_sort(outs.begin(), outs.end(), [](const Out& x, const Out& y) { return x.s.depth > y.s.depth; });
  for (const Out& o : outs) r.strokes.push_back(o.s);
  r.report.output = r.strokes.size();
  r.ok = true;
  return r;
}

}  // namespace dino8::kernel::cad2d::sq23
