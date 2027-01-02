// SQ16 drafting: the vertex list of a helix (cad2d_sq11_geom.h, HelixPoints) checked for the row of the helix command: cylindrical, conical and flat forms, the turns given directly or by the turn
// height, the twist direction, and the refused input. The oracle is the geometry of each form (distance from the axis, height, accumulated turning angle), measured from the points, not the formula
// that makes them.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sq11_geom.h"
#include "test_registry.h"

namespace {
namespace c2 = dino8::kernel::cad2d;
using c2::V3;
using c2::sq11::HelixPoints;
using c2::sq11::HelixSpec;

const double kPi = 3.14159265358979323846;
bool Near(double a, double b, double t = 1e-9) { return std::fabs(a - b) <= t; }
double Axis(const V3& p) { return std::hypot(p.x, p.y); }
// The angle turned from point i to point i+1 about the Z axis, in (-pi, pi].
double Step(const V3& a, const V3& b) {
  double d = std::atan2(b.y, b.x) - std::atan2(a.y, a.x);
  while (d > kPi) d -= 2 * kPi;
  while (d <= -kPi) d += 2 * kPi;
  return d;
}
// The total angle turned along the points.
double Turned(const std::vector<V3>& p) {
  double s = 0;
  for (size_t i = 0; i + 1 < p.size(); ++i) s += Step(p[i], p[i + 1]);
  return s;
}

// D8-AUTOCAD-DRAW-0060: "Dino 8 must create helixes (open 2D or 3D spirals approximated by splines) from base radius, top radius, height, turns, turn height and twist direction, producing a cylindrical
// helix when radii are equal, conical when they differ and a flat spiral at height 0."
// Base radius 5, top radius 5, height 10, 4 turns, counter-clockwise: 4 turns of 32 points and the closing point, 129 points; every point is 5 from the axis (a cylinder), the height rises in equal steps of 10/128
// from 0 to 10, each step turns the angle by 2 pi / 32 so the total turned angle is 8 pi (4 turns), and the points at 0, 32, 64, 96, 128 are on the +X side at the heights 0, 2.5, 5, 7.5, 10. Radii 2 and 6, height 10,
// 4 turns (conical): the distance from the axis grows in equal steps, 2 + 4 i / 128. Height 0 with radii 2 and 6 and 3 turns (a flat spiral): 97 points, all at height 0, the distance from the centre 2 + 4 i / 96,
// the turned angle 6 pi. The turn height: height 12 with turn height 3 gives 12 / 3 = 4 turns (129 points, 8 pi), turn height 5 gives 2.4 turns (ceil(76.8) + 1 = 78 points, 4.8 pi). Clockwise: the turned angle is
// -8 pi and the first step is -2 pi / 32 (counter-clockwise it is +2 pi / 32). A negative height goes down to -10. A centre (3,4,5) moves every point by (3,4,5). Refused with a message and no points: both radii
// 0, a negative radius, 0 turns, a negative number of turns, 501 turns; 500 turns are accepted (16001 points); a turn height of 0 or a negative one with a height; a turn height with height 0.
D8_EXTRA_TEST(Sq16HelixCylindricalConicalAndFlat) {
  HelixSpec h;
  h.base_size = 5;
  h.top_size = 5;
  h.height = 10;
  h.turns = 4;
  std::string err;
  std::vector<V3> p = HelixPoints(h, &err);
  d8test::Check(p.size() == 129 && err.empty(), "cylindrical: 129 points");
  bool cyl = p.size() == 129;
  bool rising = p.size() == 129;
  bool steps = p.size() == 129;
  for (size_t i = 0; i < p.size(); ++i) {
    cyl = cyl && Near(Axis(p[i]), 5, 1e-12);
    rising = rising && Near(p[i].z, 10.0 * i / 128.0, 1e-12);
    if (i + 1 < p.size()) steps = steps && Near(Step(p[i], p[i + 1]), 2 * kPi / 32, 1e-12);
  }
  d8test::Check(cyl, "every point is 5 from the axis");
  d8test::Check(rising, "the height rises in equal steps from 0 to 10");
  d8test::Check(steps && Near(Turned(p), 8 * kPi, 1e-9), "each step turns 2 pi / 32; four turns in all");
  d8test::Check(Near(p[0].x, 5) && Near(p[0].y, 0) && Near(p[32].x, 5) && Near(p[32].y, 0, 1e-9) && Near(p[32].z, 2.5) && Near(p[64].z, 5) && Near(p[96].z, 7.5) && Near(p[128].x, 5) && Near(p[128].z, 10) && Near(p[64].x, 5, 1e-9),
                "the points at 0, 32, 64, 96, 128 are on the +X side at heights 0, 2.5, 5, 7.5, 10");
  // Conical.
  h.base_size = 2;
  h.top_size = 6;
  p = HelixPoints(h, &err);
  bool cone = p.size() == 129;
  for (size_t i = 0; i < p.size(); ++i) cone = cone && Near(Axis(p[i]), 2 + 4.0 * i / 128.0, 1e-12) && Near(p[i].z, 10.0 * i / 128.0, 1e-12);
  d8test::Check(cone && Near(Turned(p), 8 * kPi, 1e-9), "conical: the distance from the axis grows from 2 to 6 in equal steps, 4 turns");
  // Flat spiral.
  HelixSpec f;
  f.base_size = 2;
  f.top_size = 6;
  f.height = 0;
  f.turns = 3;
  p = HelixPoints(f, &err);
  bool flat = p.size() == 97 && err.empty();
  for (size_t i = 0; i < p.size(); ++i) flat = flat && Near(p[i].z, 0, 1e-12) && Near(Axis(p[i]), 2 + 4.0 * i / 96.0, 1e-12);
  d8test::Check(flat && Near(Turned(p), 6 * kPi, 1e-9), "height 0: a flat spiral of 97 points, all in the plane, the distance from the centre 2 to 6, 3 turns");
  // Turn height.
  HelixSpec t;
  t.base_size = 5;
  t.top_size = 5;
  t.height = 12;
  t.by_turn_height = true;
  t.turn_height = 3;
  p = HelixPoints(t, &err);
  d8test::Check(p.size() == 129 && Near(Turned(p), 8 * kPi, 1e-9) && Near(p.back().z, 12), "height 12, turn height 3: 4 turns");
  t.turn_height = 5;
  p = HelixPoints(t, &err);
  d8test::Check(p.size() == 78 && Near(Turned(p), 4.8 * kPi, 1e-9) && Near(p.back().z, 12), "height 12, turn height 5: 2.4 turns, 78 points");
  // Twist.
  HelixSpec cw = h;
  cw.base_size = 5;
  cw.top_size = 5;
  cw.clockwise = true;
  p = HelixPoints(cw, &err);
  std::vector<V3> ccw = HelixPoints([&] { HelixSpec s = cw; s.clockwise = false; return s; }(), &err);
  d8test::Check(p.size() == 129 && Near(Turned(p), -8 * kPi, 1e-9) && Near(Step(p[0], p[1]), -2 * kPi / 32, 1e-12) && Near(Step(ccw[0], ccw[1]), 2 * kPi / 32, 1e-12) && p[1].y < 0 && ccw[1].y > 0 && Near(p[1].x, ccw[1].x),
                "clockwise turns the other way: -8 pi, the second point below the X axis; counter-clockwise above");
  HelixSpec neg = cw;
  neg.clockwise = false;
  neg.height = -10;
  p = HelixPoints(neg, &err);
  d8test::Check(p.size() == 129 && Near(p.back().z, -10) && Near(p[64].z, -5) && Near(Turned(p), 8 * kPi, 1e-9), "a negative height goes down to -10");
  HelixSpec moved = neg;
  moved.height = 10;
  moved.centre = {3, 4, 5};
  p = HelixPoints(moved, &err);
  d8test::Check(p.size() == 129 && Near(p[0].x, 8) && Near(p[0].y, 4) && Near(p[0].z, 5) && Near(p[128].z, 15) && Near(std::hypot(p[40].x - 3, p[40].y - 4), 5, 1e-12), "a centre (3,4,5) moves the helix");
  // Refused.
  auto refused = [&](HelixSpec s) {
    std::string e;
    return HelixPoints(s, &e).empty() && !e.empty();
  };
  HelixSpec z = h;
  z.base_size = 0;
  z.top_size = 0;
  HelixSpec nr = h;
  nr.base_size = -1;
  HelixSpec t0 = h, tn = h, t501 = h, tok = h;
  t0.turns = 0;
  tn.turns = -2;
  t501.turns = 501;
  tok.turns = 500;
  HelixSpec th0 = t, thn = t, thz = t;
  th0.turn_height = 0;
  thn.turn_height = -3;
  thz.height = 0;
  d8test::Check(refused(z) && refused(nr) && refused(t0) && refused(tn) && refused(t501) && refused(th0) && refused(thn) && refused(thz), "both radii 0, a negative radius, 0, -2 and 501 turns, a turn height of 0 or less, a turn height with no height: refused");
  std::string e500;
  d8test::Check(HelixPoints(tok, &e500).size() == 16001 && e500.empty(), "500 turns are accepted: 16001 points");
}

}  // namespace
