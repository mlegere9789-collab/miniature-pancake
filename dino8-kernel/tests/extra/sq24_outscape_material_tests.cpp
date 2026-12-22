// SQ24 outscape: material and light tests for the Register rows D8-ENSCAPE-MATERIAL-0014 (texture rotation and flip about the centre), -0011 (bump map slope to a
// perturbed normal with a height scale), -0022 (the back of a single sided surface is lit like its front) and D8-ENSCAPE-LIGHT-0029 (a photometric pattern combined with
// a light colour). Functions under test in dino8/kernel/outscape_sq24.h: TransformTexCoord, InverseTransformTexCoord, BumpNormalFromHeightMap, TwoSidedNormal,
// TwoSidedDiffuseFactor, IesIntensityWithColour, IesIntensityAtTemperature (and ParseIesLm63 / IesCandelaRotated of outscape_calc.h / outscape_sq21.h underneath).
// Oracles: rotation by hand (cos 30 = sqrt 3 / 2, quarter turns as offset swaps), the arctangent of a ramp slope and unit length of a normal, mirror symmetry of the
// lighting about the surface plane, the candela table of a hand written LM-63 file read cell by cell.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_sq24.h"
#include "dino8/kernel/outscape_sq21.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;
using os::Pt3;
using os::Rgb3;

void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
std::string S(double v) { char b[64]; std::snprintf(b, sizeof b, "%g", v); return b; }
bool NearUv(const os::TexCoord& p, double u, double v, double tol) { return Near(p.u, u, tol) && Near(p.v, v, tol); }

}  // namespace

// MATERIAL-0014. Clauses (texture centre (1/2, 1/2); the flips come first, then a counter-clockwise rotation about the centre; offsets from the centre are (du, dv)):
// the centre stays where it is for every angle and flip; 90 degrees takes the offset (du, dv) to (-dv, du): (0.8, 0.5) goes to (0.5, 0.8), (0.5, 0.8) to (0.2, 0.5), (0.7, 0.9) to
// (0.1, 0.7); 180 degrees gives (1 - u, 1 - v); 270 degrees (offset to (dv, -du)) takes (0.8, 0.5) to (0.5, 0.2); 0, 360 and 720 do nothing, -90 equals 270 and 450 equals 90; 30 degrees
// takes the offset (0.4, 0.2) to (0.4 cos 30 - 0.2 sin 30, 0.4 sin 30 + 0.2 cos 30) = (0.746410162, 0.873205081) with cos 30 = sqrt 3 / 2; a rotation keeps the distance from the
// centre and turns the direction by the angle (30, 100, 250 degrees); a flip in u gives (1 - u, v), a flip in v (u, 1 - v), both together equal a half turn; the flips come before the
// rotation (flip in u then 90 degrees takes (0.8, 0.5) to (0.5, 0.2), whereas the other order would give (0.5, 0.8)); the inverse transform undoes the transform for every point,
// angle and flip and the transform undoes the inverse; an angle that is not a number or is infinite counts as 0; the multiples of 90 degrees (including 450, 810, -270, 540, -180, 630, 720, -360) are exact, with no rounding error (the row's tolerance).
D8_EXTRA_TEST(Sq24OutscapeTextureRotatesAndFlipsAboutItsCentre) {
  const double tol = 1e-12;
  const double angles[] = {0.0, 30.0, 90.0, 137.5, 180.0, 270.0, -45.0};
  for (double a : angles)
    for (int f = 0; f < 4; ++f) {
      os::TexTransform t;
      t.rotationDeg = a; t.flipU = (f & 1) != 0; t.flipV = (f & 2) != 0;
      Chk(NearUv(os::TransformTexCoord({0.5, 0.5}, t), 0.5, 0.5, tol), "the centre stays at angle " + S(a) + " flips " + S(f));
      Chk(NearUv(os::InverseTransformTexCoord({0.5, 0.5}, t), 0.5, 0.5, tol), "the centre stays under the inverse at angle " + S(a) + " flips " + S(f));
    }
  os::TexTransform r90;
  r90.rotationDeg = 90.0;
  Chk(NearUv(os::TransformTexCoord({0.8, 0.5}, r90), 0.5, 0.8, tol), "90 degrees: (0.8, 0.5) goes to (0.5, 0.8)");
  Chk(NearUv(os::TransformTexCoord({0.5, 0.8}, r90), 0.2, 0.5, tol), "90 degrees: (0.5, 0.8) goes to (0.2, 0.5)");
  Chk(NearUv(os::TransformTexCoord({0.7, 0.9}, r90), 0.1, 0.7, tol), "90 degrees: (0.7, 0.9) goes to (0.1, 0.7)");
  os::TexTransform r180, r270, r0, r360, r720, rm90, r450;
  r180.rotationDeg = 180.0; r270.rotationDeg = 270.0; r360.rotationDeg = 360.0; r720.rotationDeg = 720.0; rm90.rotationDeg = -90.0; r450.rotationDeg = 450.0;
  Chk(NearUv(os::TransformTexCoord({0.8, 0.3}, r180), 0.2, 0.7, tol), "180 degrees: (0.8, 0.3) goes to (0.2, 0.7)");
  Chk(NearUv(os::TransformTexCoord({0.8, 0.5}, r270), 0.5, 0.2, tol), "270 degrees: (0.8, 0.5) goes to (0.5, 0.2)");
  Chk(NearUv(os::TransformTexCoord({0.8, 0.3}, r0), 0.8, 0.3, tol) && NearUv(os::TransformTexCoord({0.8, 0.3}, r360), 0.8, 0.3, tol) && NearUv(os::TransformTexCoord({0.8, 0.3}, r720), 0.8, 0.3, tol), "0, 360 and 720 degrees do nothing");
  Chk(NearUv(os::TransformTexCoord({0.8, 0.5}, rm90), 0.5, 0.2, tol), "-90 degrees equals 270");
  Chk(NearUv(os::TransformTexCoord({0.8, 0.5}, r450), 0.5, 0.8, tol), "450 degrees equals 90");
  os::TexTransform r30;
  r30.rotationDeg = 30.0;
  Chk(NearUv(os::TransformTexCoord({0.9, 0.7}, r30), 0.5 + 0.4 * 0.8660254037844386 - 0.2 * 0.5, 0.5 + 0.4 * 0.5 + 0.2 * 0.8660254037844386, tol), "30 degrees: (0.9, 0.7) goes to (0.746410162, 0.873205081)");
  const double pi = 3.14159265358979323846;
  for (double a : {30.0, 100.0, 250.0}) {
    os::TexTransform t;
    t.rotationDeg = a;
    const os::TexCoord q = os::TransformTexCoord({0.9, 0.7}, t);
    Chk(Near(std::hypot(q.u - 0.5, q.v - 0.5), std::hypot(0.4, 0.2), 1e-12), "a rotation by " + S(a) + " keeps the distance from the centre");
    double turn = std::atan2(q.v - 0.5, q.u - 0.5) - std::atan2(0.2, 0.4) - a * pi / 180.0;
    turn = std::fmod(turn + 3.0 * pi, 2.0 * pi) - pi;
    Chk(Near(turn, 0.0, 1e-12), "and turns the direction by " + S(a) + " degrees");
  }
  os::TexTransform fu, fv, fb, fur;
  fu.flipU = true; fv.flipV = true; fb.flipU = true; fb.flipV = true; fur.flipU = true; fur.rotationDeg = 90.0;
  Chk(NearUv(os::TransformTexCoord({0.8, 0.3}, fu), 0.2, 0.3, tol), "flip in u: (0.8, 0.3) goes to (0.2, 0.3)");
  Chk(NearUv(os::TransformTexCoord({0.8, 0.3}, fv), 0.8, 0.7, tol), "flip in v: (0.8, 0.3) goes to (0.8, 0.7)");
  Chk(NearUv(os::TransformTexCoord({0.8, 0.3}, fb), 0.2, 0.7, tol), "both flips equal a half turn");
  Chk(NearUv(os::TransformTexCoord({0.8, 0.5}, fur), 0.5, 0.2, tol), "the flip comes before the rotation: (0.8, 0.5) goes to (0.5, 0.2), not to (0.5, 0.8)");
  // inverse: every point, angle and flip
  bool roundTrip = true, roundTrip2 = true;
  for (double a : angles)
    for (int f = 0; f < 4; ++f)
      for (double u : {0.0, 0.13, 0.5, 0.77, 1.0})
        for (double v : {0.0, 0.31, 0.5, 0.92, 1.0}) {
          os::TexTransform t;
          t.rotationDeg = a; t.flipU = (f & 1) != 0; t.flipV = (f & 2) != 0;
          roundTrip = roundTrip && NearUv(os::InverseTransformTexCoord(os::TransformTexCoord({u, v}, t), t), u, v, 1e-12);
          roundTrip2 = roundTrip2 && NearUv(os::TransformTexCoord(os::InverseTransformTexCoord({u, v}, t), t), u, v, 1e-12);
        }
  Chk(roundTrip, "the inverse transform undoes the transform");
  Chk(roundTrip2, "the transform undoes the inverse transform");
  Chk(NearUv(os::InverseTransformTexCoord({0.5, 0.8}, r90), 0.8, 0.5, tol), "the inverse of the 90 degree turn takes (0.5, 0.8) back to (0.8, 0.5)");
  Chk(NearUv(os::InverseTransformTexCoord({0.5, 0.2}, fur), 0.8, 0.5, tol), "the inverse of flip then 90 degrees takes (0.5, 0.2) back to (0.8, 0.5)");
  // exactness (the row's tolerance is EXACT): the multiples of 90 degrees move the coordinates without any rounding error, also beyond one turn and below zero
  {
    bool exact = true;
    const double qa[] = {90.0, 450.0, 810.0, -270.0, 180.0, 540.0, -180.0, 270.0, -90.0, 630.0, 360.0, 720.0, -360.0, 0.0};
    const double ex_u[] = {0.5, 0.5, 0.5, 0.5, 0.0, 0.0, 0.0, 0.5, 0.5, 0.5, 1.0, 1.0, 1.0, 1.0};
    const double ex_v[] = {1.0, 1.0, 1.0, 1.0, 0.5, 0.5, 0.5, 0.0, 0.0, 0.0, 0.5, 0.5, 0.5, 0.5};
    for (int i = 0; i < 14; ++i) {
      os::TexTransform t;
      t.rotationDeg = qa[i];
      const os::TexCoord q = os::TransformTexCoord({1.0, 0.5}, t);  // the offset (0.5, 0) turned by qa[i]
      exact = exact && q.u == ex_u[i] && q.v == ex_v[i];
      const os::TexCoord q2 = os::InverseTransformTexCoord(q, t);
      exact = exact && q2.u == 1.0 && q2.v == 0.5;
    }
    Chk(exact, "the multiples of 90 degrees (90, 450, 810, -270, 180, 540, -180, 270, -90, 630, 360, 720, -360, 0) give exact coordinates and the inverse returns exactly");
  }
  os::TexTransform nan, inf;
  nan.rotationDeg = std::nan(""); inf.rotationDeg = std::numeric_limits<double>::infinity();
  Chk(NearUv(os::TransformTexCoord({0.8, 0.3}, nan), 0.8, 0.3, tol) && NearUv(os::TransformTexCoord({0.8, 0.3}, inf), 0.8, 0.3, tol), "an angle that is not a number or is infinite counts as 0");
  // negative controls: the quarter turns and the flips differ from each other
  Chk(!NearUv(os::TransformTexCoord({0.8, 0.5}, r90), 0.5, 0.2, 1e-3) && !NearUv(os::TransformTexCoord({0.8, 0.3}, fu), 0.8, 0.7, 1e-3), "90 degrees is not 270 and a flip in u is not a flip in v");
}

// MATERIAL-0011. Clauses (a height map h in length units, pixel pitch tw along +x and th along +y (rows), slope = central difference, scaled by the height scale s, normal
// (-sx, -sy, 1) / length): a ramp rising along +x with slope a = 0.5 and scale 1 tilts the normal by atan(0.5) = 26.565 degrees toward -x (n = (-0.5, 0, 1) / sqrt 1.25), with scale 2 by
// atan(1) = 45 degrees (n = (-0.7071, 0, 0.7071)), with scale 0 not at all (0, 0, 1), with scale -2 toward +x; the tilt is the same at every interior pixel and, because the edge uses the
// one sided difference, also at the edge pixels of a linear ramp; the pixel pitch matters (the same heights read with pitch 0.5 instead of 0.25 give half the slope); a ramp along the rows
// leans the normal along y with the pitch th and a diagonal ramp a x + b y gives (-a s, -b s, 1) / length; the normal always has length 1; a flat map is (0, 0, 1); a parabola
// h = (x tw)^2 has the exact slope 2 x tw at an interior pixel (central differences are exact for it) and the one sided slope tw at the edge pixel 0; a one pixel wide map has no x slope;
// a pixel outside the map, a map of the wrong size, a pitch that is not positive and a scale that is not a number give the flat normal.
D8_EXTRA_TEST(Sq24OutscapeBumpMapSlopeTiltsTheNormalByTheArctangent) {
  const int W = 9, H = 7;
  const double tw = 0.25, th = 0.5;
  const double pi = 3.14159265358979323846;
  auto ramp = [&](double a, double b) {  // heights a X + b Y with X = x tw, Y = y th
    std::vector<double> h(static_cast<size_t>(W) * H);
    for (int y = 0; y < H; ++y)
      for (int x = 0; x < W; ++x) h[static_cast<size_t>(y) * W + x] = 3.0 + a * x * tw + b * y * th;
    return h;
  };
  const std::vector<double> rx = ramp(0.5, 0.0);
  os::BumpVec n = os::BumpNormalFromHeightMap(rx, W, H, 4, 3, tw, th, 1.0);
  Chk(Near(n.x, -0.5 / std::sqrt(1.25), 1e-12) && Near(n.y, 0.0, 1e-12) && Near(n.z, 1.0 / std::sqrt(1.25), 1e-12), "slope 0.5, scale 1: n = (-0.5, 0, 1) / sqrt 1.25");
  Chk(Near(std::acos(n.z), std::atan(0.5), 1e-12) && Near(std::acos(n.z) * 180.0 / pi, 26.565051177, 1e-8), "the tilt is atan(0.5) = 26.565 degrees");
  n = os::BumpNormalFromHeightMap(rx, W, H, 4, 3, tw, th, 2.0);
  Chk(Near(n.x, -std::sqrt(0.5), 1e-12) && Near(n.z, std::sqrt(0.5), 1e-12) && Near(std::acos(n.z) * 180.0 / pi, 45.0, 1e-9), "slope 0.5, scale 2: the tilt is 45 degrees");
  n = os::BumpNormalFromHeightMap(rx, W, H, 4, 3, tw, th, 0.0);
  Chk(n.x == 0.0 && n.y == 0.0 && n.z == 1.0, "scale 0: the flat normal");
  n = os::BumpNormalFromHeightMap(rx, W, H, 4, 3, tw, th, -2.0);
  Chk(Near(n.x, std::sqrt(0.5), 1e-12) && Near(n.z, std::sqrt(0.5), 1e-12), "scale -2: the normal leans toward +x");
  bool same = true, unit = true;
  for (int y = 0; y < H; ++y)
    for (int x = 0; x < W; ++x) {
      const os::BumpVec m = os::BumpNormalFromHeightMap(rx, W, H, x, y, tw, th, 1.0);
      same = same && Near(m.x, -0.5 / std::sqrt(1.25), 1e-12) && Near(m.y, 0.0, 1e-12) && Near(m.z, 1.0 / std::sqrt(1.25), 1e-12);
      unit = unit && Near(m.x * m.x + m.y * m.y + m.z * m.z, 1.0, 1e-12);
    }
  Chk(same, "the tilt of a linear ramp is the same at every pixel, edges and corners included");
  Chk(unit, "the normal has length 1");
  n = os::BumpNormalFromHeightMap(rx, W, H, 4, 3, 0.5, th, 1.0);
  Chk(Near(n.x, -0.25 / std::sqrt(1.0625), 1e-12) && Near(n.z, 1.0 / std::sqrt(1.0625), 1e-12), "the same heights with the pitch 0.5 give the slope 0.25");
  const std::vector<double> ry = ramp(0.0, 0.8);
  n = os::BumpNormalFromHeightMap(ry, W, H, 5, 2, tw, th, 1.0);
  Chk(Near(n.x, 0.0, 1e-12) && Near(n.y, -0.8 / std::sqrt(1.64), 1e-12) && Near(n.z, 1.0 / std::sqrt(1.64), 1e-12), "a ramp along the rows leans the normal along y");
  const std::vector<double> rd = ramp(0.3, -0.4);
  n = os::BumpNormalFromHeightMap(rd, W, H, 2, 5, tw, th, 1.5);
  const double sx = 0.45, sy = -0.6, len = std::sqrt(sx * sx + sy * sy + 1.0);
  Chk(Near(n.x, -sx / len, 1e-12) && Near(n.y, -sy / len, 1e-12) && Near(n.z, 1.0 / len, 1e-12), "a diagonal ramp gives (-a s, -b s, 1) / length");
  {  // the one sided difference at an edge is exact for a linear ramp in y and in both directions too: every pixel of the three ramps, corners included, has the same normal
    bool sameY = true, sameD = true;
    const double ly = std::sqrt(1.64), ld = std::sqrt(1.0 + 0.45 * 0.45 + 0.6 * 0.6);
    for (int yy = 0; yy < H; ++yy)
      for (int xx = 0; xx < W; ++xx) {
        const os::BumpVec a = os::BumpNormalFromHeightMap(ry, W, H, xx, yy, tw, th, 1.0), b = os::BumpNormalFromHeightMap(rd, W, H, xx, yy, tw, th, 1.5);
        sameY = sameY && Near(a.x, 0.0, 1e-12) && Near(a.y, -0.8 / ly, 1e-12) && Near(a.z, 1.0 / ly, 1e-12);
        sameD = sameD && Near(b.x, -0.45 / ld, 1e-12) && Near(b.y, 0.6 / ld, 1e-12) && Near(b.z, 1.0 / ld, 1e-12);
      }
    Chk(sameY, "a ramp along the rows gives the same normal at every pixel, edge rows included");
    Chk(sameD, "a diagonal ramp gives the same normal at every pixel, corners included");
  }
  n = os::BumpNormalFromHeightMap(std::vector<double>(static_cast<size_t>(W) * H, 2.0), W, H, 3, 3, tw, th, 4.0);
  Chk(n.x == 0.0 && n.y == 0.0 && n.z == 1.0, "a flat map gives (0, 0, 1)");
  std::vector<double> par(static_cast<size_t>(W) * H);
  for (int y = 0; y < H; ++y)
    for (int x = 0; x < W; ++x) par[static_cast<size_t>(y) * W + x] = (x * tw) * (x * tw);
  n = os::BumpNormalFromHeightMap(par, W, H, 3, 2, tw, th, 1.0);
  Chk(Near(n.x, -(2.0 * 3 * tw) / std::sqrt(1.0 + 2.25), 1e-12), "a parabola has the exact slope 2 x tw at an interior pixel");
  n = os::BumpNormalFromHeightMap(par, W, H, 0, 2, tw, th, 1.0);
  Chk(Near(n.x, -tw / std::sqrt(1.0 + tw * tw), 1e-12), "at the edge pixel 0 the slope is the one sided tw");
  n = os::BumpNormalFromHeightMap(par, W, H, W - 1, 2, tw, th, 1.0);
  Chk(Near(n.x, -(((W - 1) * tw) * ((W - 1) * tw) - ((W - 2) * tw) * ((W - 2) * tw)) / tw / std::sqrt(1.0 + std::pow(((W - 1) * tw) * ((W - 1) * tw) - ((W - 2) * tw) * ((W - 2) * tw), 2) / (tw * tw)), 1e-12), "at the last pixel the slope is the one sided difference");
  const std::vector<double> col = {0.0, 1.0, 3.0};
  n = os::BumpNormalFromHeightMap(col, 1, 3, 0, 1, 1.0, 1.0, 1.0);
  Chk(Near(n.x, 0.0, 1e-12) && Near(n.y, -1.5 / std::sqrt(3.25), 1e-12), "a one pixel wide map has no x slope and the y slope (3 - 0) / 2");
  const std::vector<double> row = {0.0, 1.0, 3.0};
  n = os::BumpNormalFromHeightMap(row, 3, 1, 1, 0, 1.0, 1.0, 1.0);
  Chk(Near(n.y, 0.0, 1e-12) && Near(n.x, -1.5 / std::sqrt(3.25), 1e-12), "a one pixel high map has no y slope");
  auto flat = [](const os::BumpVec& v) { return v.x == 0.0 && v.y == 0.0 && v.z == 1.0; };
  Chk(flat(os::BumpNormalFromHeightMap(rx, W, H, -1, 3, tw, th, 1.0)) && flat(os::BumpNormalFromHeightMap(rx, W, H, W, 3, tw, th, 1.0)) && flat(os::BumpNormalFromHeightMap(rx, W, H, 4, -1, tw, th, 1.0)) && flat(os::BumpNormalFromHeightMap(rx, W, H, 4, H, tw, th, 1.0)), "a pixel outside the map gives the flat normal");
  Chk(flat(os::BumpNormalFromHeightMap(rx, W, H - 1, 4, 3, tw, th, 1.0)) && flat(os::BumpNormalFromHeightMap(std::vector<double>(), 0, 0, 0, 0, tw, th, 1.0)), "a map of the wrong size or without pixels gives the flat normal");
  Chk(flat(os::BumpNormalFromHeightMap(rx, W, H, 4, 3, 0.0, th, 1.0)) && flat(os::BumpNormalFromHeightMap(rx, W, H, 4, 3, tw, 0.0, 1.0)) && flat(os::BumpNormalFromHeightMap(rx, W, H, 4, 3, -tw, th, 1.0)) && flat(os::BumpNormalFromHeightMap(rx, W, H, 4, 3, tw, -1.0, 1.0)) && flat(os::BumpNormalFromHeightMap(rx, W, H, 4, 3, std::nan(""), th, 1.0)) && flat(os::BumpNormalFromHeightMap(rx, W, H, 4, 3, tw, std::nan(""), 1.0)) && flat(os::BumpNormalFromHeightMap(rx, W, H, 4, 3, std::numeric_limits<double>::infinity(), th, 1.0)) && flat(os::BumpNormalFromHeightMap(rx, W, H, 4, 3, tw, std::numeric_limits<double>::infinity(), 1.0)), "a pitch that is zero, negative, not a number or infinite gives the flat normal");
  Chk(flat(os::BumpNormalFromHeightMap(rx, W, H, 4, 3, tw, th, std::nan(""))) && flat(os::BumpNormalFromHeightMap(rx, W, H, 4, 3, tw, th, std::numeric_limits<double>::infinity())), "a scale that is not a finite number gives the flat normal");
  // the tilt grows with the scale (negative control for a scale that is ignored)
  double prev = -1.0;
  bool grows = true;
  for (double s : {0.25, 0.5, 1.0, 2.0, 8.0}) {
    const os::BumpVec m = os::BumpNormalFromHeightMap(rx, W, H, 4, 3, tw, th, s);
    const double tilt = std::acos(m.z);
    grows = grows && tilt > prev && Near(tilt, std::atan(0.5 * s), 1e-12);
    prev = tilt;
  }
  Chk(grows, "the tilt is atan(slope times scale) and grows with the scale");
}

// MATERIAL-0022. Clauses (plane with the stored normal (0, 0, 1); L the unit direction to the light, V to the viewer): with the viewer in front the diffuse factor is max(0, L.z); with the
// viewer behind (V.z < 0) the normal is reversed and the factor is max(0, -L.z), so a light behind the plane lights the back exactly as the mirror image of the same light lights the front
// (each of 8 light directions and 3 view directions on both sides, equal to the mirrored configuration within 1e-15); a light on the other side from the viewer gives 0 (front viewer, light
// behind and back viewer, light in front); a viewer exactly at grazing incidence (V.z = 0) keeps the stored normal; the normal returned for the back is exactly the reverse of the stored one and
// for the front exactly the stored one; the same for a tilted normal (0.6, 0, 0.8) with a viewer behind it, where the side is decided by the dot product with the normal (a viewer with z < 0 but a positive dot sees the front, one with z > 0 and a negative dot the back).
D8_EXTRA_TEST(Sq24OutscapeBackOfASingleSidedSurfaceIsLitLikeTheFront) {
  const Pt3 n{0, 0, 1};
  const std::vector<Pt3> lights = {{0, 0, 1}, {0.6, 0, 0.8}, {0, -0.6, 0.8}, {0.36, 0.48, 0.8}, {0.8, 0.6, 0}, {1, 0, 0}, {0.28, 0, 0.96}, {0.8, 0, 0.6}};
  const std::vector<Pt3> views = {{0, 0, 1}, {0.6, 0, 0.8}, {0.28, 0.0, 0.96}};
  bool mirror = true, front = true, backBack = true;
  for (const Pt3& l : lights)
    for (const Pt3& v : views) {
      const Pt3 lb{l.x, l.y, -l.z}, vb{v.x, v.y, -v.z};
      const double fr = os::TwoSidedDiffuseFactor(n, l, v);
      const double bk = os::TwoSidedDiffuseFactor(n, lb, vb);
      front = front && fr == std::max(0.0, l.z);
      backBack = backBack && Near(bk, std::max(0.0, l.z), 1e-15);
      mirror = mirror && Near(fr, bk, 1e-15);
    }
  Chk(front, "viewer in front: the factor is max(0, L.z)");
  Chk(backBack, "viewer behind and light behind: the factor is |L.z| of the mirrored light");
  Chk(mirror, "the back lit from behind equals the front lit from the front for the mirrored light and view");
  // a light on the other side from the viewer gives nothing
  bool none = true, nonePositive = true;
  for (const Pt3& l : lights)
    for (const Pt3& v : views) {
      if (l.z > 0.0) none = none && os::TwoSidedDiffuseFactor(n, Pt3{l.x, l.y, -l.z}, v) == 0.0;       // light behind, viewer in front
      if (l.z > 0.0) nonePositive = nonePositive && os::TwoSidedDiffuseFactor(n, l, Pt3{v.x, v.y, -v.z}) == 0.0;  // light in front, viewer behind
    }
  Chk(none, "light behind and viewer in front: no light");
  Chk(nonePositive, "light in front and viewer behind: no light");
  Chk(os::TwoSidedDiffuseFactor(n, Pt3{0, 0, -1}, Pt3{0, 0, -1}) == 1.0 && os::TwoSidedDiffuseFactor(n, Pt3{0, 0, 1}, Pt3{0, 0, -1}) == 0.0, "straight on from behind: 1 when the light is behind too, 0 when it is in front");
  const Pt3 back = os::TwoSidedNormal(n, Pt3{0, 0, -1}), fr = os::TwoSidedNormal(n, Pt3{0, 0, 1}), graze = os::TwoSidedNormal(n, Pt3{1, 0, 0});
  Chk(back.x == 0.0 && back.y == 0.0 && back.z == -1.0, "the normal seen from behind is reversed");
  Chk(fr.x == 0.0 && fr.y == 0.0 && fr.z == 1.0, "the normal seen from the front is kept");
  Chk(graze.z == 1.0, "at exactly grazing view the stored normal is kept");
  Chk(os::TwoSidedDiffuseFactor(n, Pt3{0.6, 0, 0.8}, Pt3{1, 0, 0}) == 0.8 && os::TwoSidedDiffuseFactor(n, Pt3{0.6, 0, -0.8}, Pt3{1, 0, 0}) == 0.0, "at grazing view the stored normal lights a light in front and not one behind");
  const Pt3 tilted{0.6, 0, 0.8};
  const Pt3 tb = os::TwoSidedNormal(tilted, Pt3{-0.1, 0, -0.99498743710662});
  Chk(tb.x == -0.6 && tb.y == 0.0 && tb.z == -0.8, "a tilted normal is reversed for a viewer behind it (dot product -0.06 - 0.796 < 0)");
  // the side is decided by the dot product with the stored normal, not by the sign of the view height: a viewer low on the sloped side (dot > 0 although its z < 0) sees the front, and one with z > 0
  // but dot < 0 sees the back: viewers (0.99, 0, -0.14106736) (dot 0.594 - 0.1129 = 0.481) and (-0.99, 0, 0.14106736) (dot -0.594 + 0.1129 = -0.481)
  const Pt3 lowFront = os::TwoSidedNormal(tilted, Pt3{0.99, 0, -0.14106735979665885}), highBack = os::TwoSidedNormal(tilted, Pt3{-0.99, 0, 0.14106735979665885});
  Chk(lowFront.x == 0.6 && lowFront.z == 0.8 && highBack.x == -0.6 && highBack.z == -0.8, "the side follows the dot product with the normal, not the sign of the view height");
  Chk(Near(os::TwoSidedDiffuseFactor(tilted, Pt3{-0.6, 0, -0.8}, Pt3{-0.1, 0, -0.99498743710662}), 1.0, 1e-15), "a viewer behind a tilted plane with the light straight behind it: factor 1");
  Chk(Near(os::TwoSidedDiffuseFactor(tilted, Pt3{0.6, 0, 0.8}, Pt3{-0.1, 0, -0.99498743710662}), 0.0, 1e-15), "and no light from the front side for that viewer");
}

namespace {
// Planckian radiator colour from first principles, scene-linear Rec.709, largest channel 1.
double Lobe(double l, double mu, double s1, double s2) { const double t = (l - mu) / (l < mu ? s1 : s2); return std::exp(-0.5 * t * t); }
Rgb3 PlanckRgb(double kelvin) {
  double X = 0.0, Y = 0.0, Z = 0.0;
  for (int nm = 360; nm <= 830; ++nm) {
    const double lm = nm * 1e-9, b = 1.0 / (std::pow(lm, 5.0) * (std::exp(1.4387769e-2 / (lm * kelvin)) - 1.0));
    X += b * (1.056 * Lobe(nm, 599.8, 37.9, 31.0) + 0.362 * Lobe(nm, 442.0, 16.0, 26.7) - 0.065 * Lobe(nm, 501.1, 20.4, 26.2));
    Y += b * (0.821 * Lobe(nm, 568.8, 46.9, 40.5) + 0.286 * Lobe(nm, 530.9, 16.3, 31.1));
    Z += b * (1.217 * Lobe(nm, 437.0, 11.8, 36.0) + 0.681 * Lobe(nm, 459.0, 26.0, 13.8));
  }
  X /= Y; Z /= Y; Y = 1.0;
  const double r = 3.2404542 * X - 1.5371385 * Y - 0.4985314 * Z, g = -0.9692660 * X + 1.8760108 * Y + 0.0415560 * Z, bl = 0.0556434 * X - 0.2040259 * Y + 1.0572252 * Z;
  const double m = std::max(r, std::max(g, bl));
  return {r / m, g / m, bl / m};
}
// A hand written LM-63 file: type C, absolute photometry, 3 vertical angles (0, 45, 90) and 5 horizontal angles (0, 90, 180, 270, 360), one candela column per horizontal angle.
const char* kIes5 =
    "IESNA:LM-63-2002\n[TEST] pattern\nTILT=NONE\n1 -1 1 3 5 1 2 0.1 0.1 0.05\n1 1 20\n0 45 90\n0 90 180 270 360\n"
    "100 60 20\n90 50 10\n80 40 5\n70 30 2\n100 60 20\n";
}  // namespace

// LIGHT-0029. Clauses (the candela table of the file above, read cell by cell: (v, h) = (0, 0) 100, (45, 0) 60, (90, 0) 20, (0, 90) 90, (45, 90) 50, (90, 90) 10, (0, 180) 80, (45, 180) 40,
// (90, 180) 5, (0, 270) 70, (45, 270) 30, (90, 270) 2): with the colour (1, 0.6, 0.2) the intensity at (45, 90) is (50, 30, 10) cd and at (0, 0) (100, 60, 20); with the white colour it is the
// bare candela in every channel; the pattern keeps its shape in each channel (the ratio of two directions is the same in red, green and blue: (45, 90) over (0, 0) is 0.5 in every channel
// of the white light) while the colour sets the channel ratios (green over red 0.6, blue over red 0.2 everywhere); between table angles the interpolated candela is the colour times
// (22.5, 0) = 80, (0, 45) = 95; turning the light by 90 degrees about its axis moves the pattern (the intensity at (45, 180) of the turned light is the colour times 50, the candela at (45, 90));
// a direction outside the vertical range of the table gives 0 in every channel whatever the colour; the colour of a blackbody at 2700 K tints the pattern warm (green and blue over red 0.423 and 0.0996 within 4 percent,
// red the largest channel, equal to the candela itself) and 9000 K cool (red and green over blue 0.674 and 0.740 within 4 percent), the largest channel always being the candela of the file, the reference colours from Planck's law and the Wyman fit of the CIE 1931 functions worked in the test; zero colour gives zero.
D8_EXTRA_TEST(Sq24OutscapePhotometricPatternTimesLightColour) {
  const os::IesProfile p = os::ParseIesLm63(kIes5);
  Chk(p.ok, "the hand written LM-63 file reads");
  const Rgb3 warm{1.0, 0.6, 0.2}, white{1.0, 1.0, 1.0};
  Rgb3 c = os::IesIntensityWithColour(p, 45.0, 90.0, 0.0, warm);
  Chk(Near(c.r, 50.0, 1e-9) && Near(c.g, 30.0, 1e-9) && Near(c.b, 10.0, 1e-9), "(45, 90) with the colour (1, 0.6, 0.2): (50, 30, 10) cd");
  c = os::IesIntensityWithColour(p, 0.0, 0.0, 0.0, warm);
  Chk(Near(c.r, 100.0, 1e-9) && Near(c.g, 60.0, 1e-9) && Near(c.b, 20.0, 1e-9), "(0, 0) with the colour (1, 0.6, 0.2): (100, 60, 20) cd");
  c = os::IesIntensityWithColour(p, 90.0, 180.0, 0.0, white);
  Chk(Near(c.r, 5.0, 1e-9) && Near(c.g, 5.0, 1e-9) && Near(c.b, 5.0, 1e-9), "(90, 180) with white light: the bare candela 5 in every channel");
  const double cells[4][3] = {{0, 0, 100}, {45, 90, 50}, {0, 180, 80}, {45, 270, 30}};
  for (const auto& k : cells) {
    const Rgb3 w = os::IesIntensityWithColour(p, k[0], k[1], 0.0, white), t = os::IesIntensityWithColour(p, k[0], k[1], 0.0, Rgb3{0.5, 0.25, 1.0});
    Chk(Near(w.r, k[2], 1e-9) && Near(w.g, k[2], 1e-9) && Near(w.b, k[2], 1e-9), "white light gives the bare candela at (" + S(k[0]) + ", " + S(k[1]) + ")");
    Chk(Near(t.r, 0.5 * k[2], 1e-9) && Near(t.g, 0.25 * k[2], 1e-9) && Near(t.b, k[2], 1e-9), "the colour (0.5, 0.25, 1) scales the channels at (" + S(k[0]) + ", " + S(k[1]) + ")");
  }
  const Rgb3 a = os::IesIntensityWithColour(p, 45.0, 90.0, 0.0, white), b = os::IesIntensityWithColour(p, 0.0, 0.0, 0.0, white);
  Chk(Near(a.r / b.r, 0.5, 1e-12) && Near(a.g / b.g, 0.5, 1e-12) && Near(a.b / b.b, 0.5, 1e-12), "the pattern keeps its shape: (45, 90) is half of (0, 0) in every channel");
  bool ratios = true;
  for (double v : {0.0, 22.5, 45.0, 90.0})
    for (double h : {0.0, 45.0, 90.0, 200.0}) {
      const Rgb3 w = os::IesIntensityWithColour(p, v, h, 0.0, warm);
      ratios = ratios && Near(w.g, 0.6 * w.r, 1e-12) && Near(w.b, 0.2 * w.r, 1e-12) && w.r > 0.0;
    }
  Chk(ratios, "the colour sets the channel ratios (green 0.6, blue 0.2 of red) in every direction");
  c = os::IesIntensityWithColour(p, 22.5, 0.0, 0.0, white);
  Chk(Near(c.r, 80.0, 1e-9), "between table angles (22.5, 0) is the mean of 100 and 60");
  c = os::IesIntensityWithColour(p, 0.0, 45.0, 0.0, white);
  Chk(Near(c.g, 95.0, 1e-9), "between table angles (0, 45) is the mean of 100 and 90");
  c = os::IesIntensityWithColour(p, 45.0, 180.0, 90.0, warm);
  Chk(Near(c.r, 50.0, 1e-9) && Near(c.g, 30.0, 1e-9) && Near(c.b, 10.0, 1e-9), "turned by 90 degrees the pattern of (45, 90) shows at (45, 180)");
  c = os::IesIntensityWithColour(p, 100.0, 0.0, 0.0, warm);
  Chk(c.r == 0.0 && c.g == 0.0 && c.b == 0.0, "outside the vertical range of the table there is no light, whatever the colour");
  c = os::IesIntensityWithColour(p, 0.0, 0.0, 0.0, Rgb3{0.0, 0.0, 0.0});
  Chk(c.r == 0.0 && c.g == 0.0 && c.b == 0.0, "a black colour gives no light");
  const Rgb3 w27 = os::IesIntensityAtTemperature(p, 0.0, 0.0, 0.0, 2700.0), w90 = os::IesIntensityAtTemperature(p, 0.0, 0.0, 0.0, 9000.0);
  // independent oracle for the blackbody colour: Planck's law integrated against the multi-lobe Gaussian fit of the CIE 1931 colour matching functions (Wyman, Sloan, Shirley 2013),
  // converted with the IEC 61966-2-1 matrix and scaled to a largest channel of 1 (worked here, not by the light code)
  const Rgb3 ref27 = PlanckRgb(2700.0), ref90 = PlanckRgb(9000.0);
  Chk(Near(ref27.g, 0.4230, 0.003) && Near(ref27.b, 0.0996, 0.003) && Near(ref90.r, 0.6739, 0.003) && Near(ref90.g, 0.7400, 0.003), "the reference blackbody colours are (1, 0.423, 0.0996) at 2700 K and (0.674, 0.740, 1) at 9000 K");
  Chk(Near(w27.r, 100.0, 1e-9) && Near(w27.g / w27.r, ref27.g, 0.04 * ref27.g) && Near(w27.b / w27.r, ref27.b, 0.04 * ref27.b), "2700 K tints the pattern warm: green and blue over red as the blackbody (within 4 percent), red the candela of the file");
  Chk(Near(w90.b, 100.0, 1e-9) && Near(w90.r / w90.b, ref90.r, 0.04 * ref90.r) && Near(w90.g / w90.b, ref90.g, 0.04 * ref90.g), "9000 K tints it cool: red and green over blue as the blackbody (within 4 percent), blue the candela of the file");
  Chk(w27.r / w27.b > 2.0 && w90.b / w90.r > 1.0, "the warm light is red over blue and the cool one blue over red");
  const Rgb3 w27b = os::IesIntensityAtTemperature(p, 45.0, 90.0, 0.0, 2700.0);
  Chk(Near(w27b.r / w27.r, 0.5, 1e-12) && Near(w27b.b / w27.b, 0.5, 1e-12), "the temperature colour keeps the pattern shape too");
  Chk(!(Near(w27.r, w27.b, 1.0)), "negative control: a warm light is not white");
}
