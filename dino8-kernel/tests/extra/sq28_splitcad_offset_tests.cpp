// SQ28 splitcad: offset of an open polyline (row D8-AUTOCAD-SPLIT-0045, narrowed). Kernel code under test: cad2d_sq11_geom.h (OffsetOpenPolyline, NearestSegmentOffset, ResolveOffsetDistance).
// Oracle: data/sq28_splitcad_data.h from tools/xo/family_harness/gen_splitcad.py: the offset lines of the pieces are written down from the unit normals and their crossings solved by Cramer's rule; the
// arc join is checked in the generator to have radius equal to the distance about the corner; the nearest piece comes from the clamped point-to-segment distance.
#include <string>
#include <vector>

#include "data/sq28_splitcad_data.h"
#include "dino8/kernel/cad2d_sq11_geom.h"
#include "sq28_splitcad_support.h"
#include "test_registry.h"

namespace {
namespace c2 = dino8::kernel::cad2d;
using c2::P2;
std::vector<P2> Pts(const std::vector<double>& v) {
  std::vector<P2> p;
  for (std::size_t i = 0; i + 1 < v.size(); i += 2) p.push_back({v[i], v[i + 1]});
  return p;
}
std::vector<double> Flat(const std::vector<c2::PlineVertex>& v) {
  std::vector<double> o;
  for (const c2::PlineVertex& p : v) { o.push_back(p.p.x); o.push_back(p.p.y); o.push_back(p.bulge); }
  return o;
}
}  // namespace

D8_EXTRA_TEST(Sq28SplitcadOffsetOfOpenPolylinesAndTheThroughPointDistance) {
  // clause: D8-AUTOCAD-SPLIT-0045 1
  // An open polyline of two or more points is offset by a distance (zero or more) to its left (side +1) or right (side -1): every piece moves along its unit normal; on the inside of a turn the offset pieces
  // are cut at their crossing, and the offset is refused when that crossing lies beyond either offset piece by more than 1e-9 (a distance too large for the corner); on the outside the gap is closed by the
  // gap type: 0 extends both pieces to their crossing, 1 joins them by an arc about the corner point (bulge tan(turn / 4), negative for a right turn), 2 by a straight chamfer; a bend under 1e-12 is
  // straight, a reversal, a zero-length piece, fewer than two points, a negative distance, a side other than +-1 and a gap type outside 0..2 are refused with the result left untouched.
  for (const sq28data::OffsetCase& c : sq28data::kOffset) {
    std::vector<c2::PlineVertex> out = {{{-99, -99}, -99}};
    const bool ok = c2::sq11::OffsetOpenPolyline(Pts(c.pts), c.dist, c.side, c.gap, out);
    std::string why;
    bool same = ok == c.ok;
    if (same && c.ok) same = sq28::NearVec(Flat(out), c.out, 1e-9, &why);
    if (same && !c.ok) same = out.size() == 1 && out[0].p.x == -99;
    sq28::Report("offset", c.label, same, why.empty() ? "wrong acceptance or result untouched" : why);
  }
  // By hand, the polyline (0,0)-(10,0)-(10,10) offset by 3: to the left (the inside of this left turn) the first piece moves to y = 3 and the second to x = 7: (0,3), (7,3), (7,10); to the right (outside)
  // y = -3 and x = 13, extended to their crossing: (0,-3), (13,-3), (13,10).
  std::vector<c2::PlineVertex> out;
  const std::vector<P2> el = {{0, 0}, {10, 0}, {10, 10}};
  sq28::Report("offset by hand", "left side of a left turn",
               c2::sq11::OffsetOpenPolyline(el, 3, 1, 0, out) && sq28::NearVec(Flat(out), {0, 3, 0, 7, 3, 0, 7, 10, 0}, 1e-12, nullptr), "wrong vertices");
  sq28::Report("offset by hand", "right side of a left turn, extended",
               c2::sq11::OffsetOpenPolyline(el, 3, -1, 0, out) && sq28::NearVec(Flat(out), {0, -3, 0, 13, -3, 0, 13, 10, 0}, 1e-12, nullptr), "wrong vertices");
  // clause: D8-AUTOCAD-SPLIT-0045 2
  // The distance and side of a through point: the distance from the point to the nearest piece (clamped to the piece), the side being +1 left of the direction of travel of that piece, -1 right and 0 on its line;
  // among equally near pieces the first decides; fewer than two points gives nothing.
  for (const sq28data::NearCase& c : sq28data::kNear) {
    double d = -5;
    int side = 7;
    const bool ok = c2::sq11::NearestSegmentOffset(Pts(c.pts), {c.qx, c.qy}, d, side);
    const bool same = ok == c.ok && (c.ok ? sq28::Near(d, c.dist, 1e-12) && side == c.side : d == -5 && side == 7);
    sq28::Report("nearest piece", c.label, same, "wrong distance, side or acceptance");
  }
  // clause: D8-AUTOCAD-SPLIT-0045 3
  // OFFSETDIST gives the default distance when it is 0 or more (0 included); any negative value (the default is -1) means the distance of the through point is used.
  c2::sv::Store s(false);
  sq28::Report("offset distance", "default: the through-point distance", c2::sq11::ResolveOffsetDistance(s, 4.25) == 4.25, "wrong distance");
  s.SetNumber("OFFSETDIST", 7);
  sq28::Report("offset distance", "OFFSETDIST 7 wins", c2::sq11::ResolveOffsetDistance(s, 4.25) == 7, "wrong distance");
  s.SetNumber("OFFSETDIST", 0);
  sq28::Report("offset distance", "OFFSETDIST 0 wins", c2::sq11::ResolveOffsetDistance(s, 4.25) == 0, "wrong distance");
}
