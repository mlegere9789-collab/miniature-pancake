// SQ21 outscape: area light, line light and light shafts. Header under test: dino8/kernel/outscape_sq21.h.
// Rows: D8-ENSCAPE-LIGHT-0007 (rectangular area light: one face, settable size, colour, intensity, soft shadows), D8-ENSCAPE-LIGHT-0010 (line light radiates along
// its length with soft linear shadows), D8-ENSCAPE-FOG-0009 (light shafts through a slit in fog).
// Oracles: the closed form of the form factor from a differential element to a rectangle (Howell's catalogue: F = (1/2pi)[X/sqrt(1+X^2) atan(Y/sqrt(1+X^2)) +
// Y/sqrt(1+Y^2) atan(X/sqrt(1+Y^2))] for a rectangle with a corner above the element), the integral of 1/(d^2 + l^2)^2 for the tube, the geometry of a straight-edged
// screen between light and floor (a ramp whose width follows from similar triangles), and the single-scattering integral of a homogeneous fog (an exponential).
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_sq21.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;
constexpr double kPiT = 3.14159265358979323846;

bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }
bool Rel(double a, double b, double tol) { return std::fabs(a - b) <= tol * std::max(std::fabs(a), std::fabs(b)); }
void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
std::string S(double v) { char b[64]; std::snprintf(b, sizeof b, "%g", v); return b; }

// Form factor from a differential element facing up at the origin to a rectangle at height h whose corner is straight above it and which extends X h in x and Y h in y.
double CornerFormFactor(double X, double Y) {
  const double sx = std::sqrt(1.0 + X * X), sy = std::sqrt(1.0 + Y * Y);
  return (X / sx * std::atan(Y / sx) + Y / sy * std::atan(X / sy)) / (2.0 * kPiT);
}
// Signed corner term of the rectangle [0, x] x [0, y] at height h seen from the origin (negative coordinates mirror the rectangle).
double SignedCorner(double x, double y, double h) {
  const double sx = x < 0 ? -1.0 : 1.0, sy = y < 0 ? -1.0 : 1.0;
  return sx * sy * CornerFormFactor(std::fabs(x) / h, std::fabs(y) / h);
}
// Illuminance on the floor at (px, py) from a panel of flux phi, extent [x0,x1] x [y0,y1], at height h facing down: (phi / A) times the form factor by inclusion-exclusion.
double PanelFloorLux(double phi, double x0, double x1, double y0, double y1, double h, double px, double py) {
  const double F = SignedCorner(x1 - px, y1 - py, h) - SignedCorner(x0 - px, y1 - py, h) - SignedCorner(x1 - px, y0 - py, h) + SignedCorner(x0 - px, y0 - py, h);
  return phi / ((x1 - x0) * (y1 - y0)) * F;
}
os::RectLight Panel(double w, double h, double z, double lumens) {
  os::RectLight l;
  l.centre = {0, 0, z};
  l.normal = {0, 0, -1};
  l.right = {1, 0, 0};
  l.width = w;
  l.height = h;
  l.lumens = lumens;
  return l;
}
// Henyey-Greenstein written out for the oracle (Henyey and Greenstein 1941).
double Hg(double g, double c) { return (1.0 - g * g) / (4.0 * kPiT * std::pow(1.0 + g * g - 2.0 * g * c, 1.5)); }
struct V3 { double x, y, z; };

}  // namespace

// ---- D8-ENSCAPE-LIGHT-0007 -------------------------------------------------------------------------------------------------
// Clauses: (1) the light emits from one face only: the point on the front side is lit, the point at the same distance behind the panel gets 0, and a surface that faces away
// from the panel gets 0. (2) The illuminance on a floor point below a ceiling panel follows the closed form (phi / A) F with the rectangle form factor F: a 2 x 2 panel of 1000 lm at 1 m
// gives 138.5316 lux below its centre (F = 4 x 0.138532 = 0.554126), a 0.2 x 0.2 panel at 4 m gives 19.8778 lux (the point-source value 1000 / (pi 16) = 19.8944 within the
// far-field error), a 4 x 1 panel at 1.5 m gives 70.5217, and points off the axis (0.5, 0.25) and (3, 1) of a 2 x 1.5 panel at 2 m follow the same form factor by inclusion and exclusion; the grid
// integral agrees within 2e-4 relative. (3) The intensity is the flux: 2000 lm gives twice the lux, and in the far field the size does not change the lux at fixed flux (a 0.2 and a 0.4 panel at 4 m
// agree within 0.5 percent: 19.878 and 19.829) while the face luminance 1000 / (pi A) halves when the area doubles. (4) Colour: (1, 0.5, 0.25) times the lux per channel. (5) The panel's size sets how soft a
// shadow is: with a straight-edged screen 1 m above the floor and the 3 m high panel of width s, the visible fraction of the panel is a ramp 0.5 + 2 x / s (clamped) in the floor
// position x across the edge, so the penumbra is s / 2 wide (similar triangles: s x 1 / (3 - 1)): for s = 1, 2, 4 the fractions at the quarter points of the ramp are 0.25, 0.5, 0.75 and the
// ramp is 0 and 1 outside; a smaller panel gives a narrower penumbra (width 0.25 for s = 0.5 and 2 for s = 4). (6) A tilted edge (45 degrees, open side (1, 1)/sqrt 2) gives the corner-cut area of
// the square: fraction = (1 - t)^2 / 2 for t = c / s >= 0 and 1 - (1 + t)^2 / 2 for t < 0 with c = -2 (x + y); a panel turned a quarter turn (width along y) puts its width across a y-edge.
D8_EXTRA_TEST(Sq21OutscapeRectLightEmitsFromOneFaceWithSettableSizeColourIntensityAndSoftShadows) {
  const os::Pt3 up{0, 0, 1}, down{0, 0, -1};
  // (1) one face
  {
    const os::RectLight l = Panel(2.0, 2.0, 3.0, 1000.0);
    const double front = os::RectLightIlluminance(l, {0, 0, 2.0}, up);
    const double back = os::RectLightIlluminance(l, {0, 0, 4.0}, down);
    Chk(front > 100.0 && back == 0.0, "the point 1 m in front is lit and the point 1 m behind gets nothing");
    Chk(os::RectLightIlluminance(l, {0, 0, 2.0}, down) == 0.0, "a surface facing away from the panel gets nothing");
    Chk(os::RectLightIlluminance(l, {0, 0, 4.0}, up) == 0.0, "a point behind the panel gets nothing even with a normal toward it");
  }
  // (2) closed form
  struct Case { double w, h, z, phi, px, py; };
  const Case cases[] = {{2, 2, 1, 1000, 0, 0}, {0.2, 0.2, 4, 1000, 0, 0}, {4, 1, 1.5, 1000, 0, 0}, {2, 1.5, 2, 800, 0.5, 0.25}, {2, 1.5, 2, 800, 3, 1}, {1, 1, 0.5, 500, 0.2, -0.1}};
  for (const Case& c : cases) {
    const os::RectLight l = Panel(c.w, c.h, c.z, c.phi);
    const double got = os::RectLightIlluminance(l, {c.px, c.py, 0.0}, up);
    const double want = PanelFloorLux(c.phi, -c.w / 2, c.w / 2, -c.h / 2, c.h / 2, c.z, c.px, c.py);
    Chk(Rel(got, want, 2e-4), "panel " + S(c.w) + " x " + S(c.h) + " at " + S(c.z) + " m, floor point (" + S(c.px) + ", " + S(c.py) + "): " + S(want) + " lux (got " + S(got) + ")");
  }
  Chk(Rel(os::RectLightIlluminance(Panel(2, 2, 1, 1000), {0, 0, 0}, up), 138.5316, 2e-4), "the 2 x 2 panel at 1 m gives 138.5316 lux below its centre");
  Chk(Rel(os::RectLightIlluminance(Panel(0.2, 0.2, 4, 1000), {0, 0, 0}, up), 19.8778, 2e-4) && Rel(19.8778, 1000.0 / (kPiT * 16.0), 1e-3), "the 0.2 panel at 4 m is the point-source value within the far-field error");
  // (3) intensity and size
  const double e1 = os::RectLightIlluminance(Panel(2, 2, 1, 1000), {0, 0, 0}, up), e2 = os::RectLightIlluminance(Panel(2, 2, 1, 2000), {0, 0, 0}, up);
  Chk(Rel(e2, 2.0 * e1, 1e-12), "2000 lm gives twice the illuminance of 1000 lm");
  const double s1 = os::RectLightIlluminance(Panel(0.2, 0.2, 4, 1000), {0, 0, 0}, up), s2 = os::RectLightIlluminance(Panel(0.4, 0.4, 4, 1000), {0, 0, 0}, up);
  Chk(Rel(s1, s2, 5e-3) && s1 != s2, "in the far field the size hardly changes the illuminance at fixed flux (within 0.5 percent)");
  Chk(Near(os::RectLightLuminance(Panel(1, 1, 1, 1000)), 1000.0 / kPiT, 1e-9) && Near(os::RectLightLuminance(Panel(2, 1, 1, 1000)), 500.0 / kPiT, 1e-9), "the face luminance is flux / (pi area)");
  Chk(os::RectLightLuminance(Panel(0, 1, 1, 1000)) == 0.0 && os::RectLightIlluminance(Panel(0, 1, 1, 1000), {0, 0, 0}, up) == 0.0, "a panel without area gives no light");
  // (4) colour
  {
    os::RectLight l = Panel(2, 2, 1, 1000);
    l.colour = {1.0, 0.5, 0.25};
    const os::Rgb3 c = os::RectLightIrradianceColour(l, {0, 0, 0}, up);
    Chk(Near(c.r, e1, 1e-9) && Near(c.g, 0.5 * e1, 1e-9) && Near(c.b, 0.25 * e1, 1e-9), "the colour scales each channel of the illuminance");
    l.colour = {0.8, 0.4, 0.2};
    const os::Rgb3 c2 = os::RectLightIrradianceColour(l, {0, 0, 0}, up);
    Chk(Near(c2.r, 0.8 * e1, 1e-9) && Near(c2.g, 0.4 * e1, 1e-9) && Near(c2.b, 0.2 * e1, 1e-9), "a warm colour (0.8, 0.4, 0.2) scales red, green and blue by their own factors");
    // a single sample at the middle of the panel: E = L A cos cos / d^2 = (1000 / (pi 4)) 4 / 1 = 318.3099 lux at 1 m; the receiver in the panel itself (distance 0) adds nothing; a grid below 1 gives 0
    const os::RectLight one = Panel(2, 2, 1, 1000);
    Chk(Near(os::RectLightIlluminance(one, {0, 0, 0}, up, 1), 1000.0 / kPiT, 1e-9) && Near(os::RectLightIlluminance(one, {0, 0, 0}, up, 1), 318.3098861837907, 1e-9), "one sample at the panel middle gives 1000 / pi lux at 1 m");
    Chk(os::RectLightIlluminance(one, {0, 0, 1}, down, 1) == 0.0 && os::RectLightIlluminance(one, {0, 0, 0}, up, 0) == 0.0 && os::RectLightIlluminance(one, {0, 0, 0}, up, -3) == 0.0, "a receiver inside the panel's own sample gets nothing from it, and a grid below 1 gives 0");
    Chk(!std::isnan(os::RectLightIlluminance(one, {0, 0, 1}, up, 1)) && os::RectLightIlluminance(one, {0, 0, 1}, up, 1) == 0.0, "no division by a zero distance");
  }
  // (5) the penumbra ramp
  const os::EdgeScreen screen{1.0, 0.0, 0.0, 1.0, 0.0};  // blocks x < 0 at height 1
  for (double sz : {1.0, 2.0, 4.0}) {
    const os::RectLight l = Panel(sz, sz, 3.0, 1000.0);
    for (double f : {0.25, 0.5, 0.75}) {
      // the fraction is 0.5 + 2 x / s: the floor position for a given fraction is x = (f - 0.5) s / 2
      const double x = (f - 0.5) * sz / 2.0;
      Chk(Near(os::RectLightVisibleFraction(l, {x, 0.3, 0.0}, screen), f, 1e-12), "panel width " + S(sz) + ": " + S(f) + " of the panel is seen at x = " + S(x));
    }
    const double w = sz / 2.0;
    Chk(os::RectLightVisibleFraction(l, {-w / 2 - 0.01, 0, 0}, screen) == 0.0 && os::RectLightVisibleFraction(l, {w / 2 + 0.01, 0, 0}, screen) == 1.0, "outside the penumbra the panel is fully hidden or fully seen (width " + S(sz) + ")");
    Chk(os::RectLightVisibleFraction(l, {-w / 2 + 0.01 * w, 0, 0}, screen) > 0.0 && os::RectLightVisibleFraction(l, {w / 2 - 0.01 * w, 0, 0}, screen) < 1.0, "inside the penumbra it is partly seen (width " + S(sz) + ")");
  }
  {
    // penumbra width by bisection of the 0 and 1 ends: s = 0.5 gives 0.25 and s = 4 gives 2
    for (double sz : {0.5, 4.0}) {
      const os::RectLight l = Panel(sz, sz, 3.0, 1000.0);
      double lo = -5.0, hi = 5.0;
      for (int i = 0; i < 60; ++i) {
        const double m = (lo + hi) / 2.0;
        if (os::RectLightVisibleFraction(l, {m, 0, 0}, screen) > 0.0) hi = m; else lo = m;
      }
      const double startOfLight = hi;
      lo = -5.0;
      hi = 5.0;
      for (int i = 0; i < 60; ++i) {
        const double m = (lo + hi) / 2.0;
        if (os::RectLightVisibleFraction(l, {m, 0, 0}, screen) >= 1.0 - 1e-12) hi = m; else lo = m;
      }
      Chk(Near(hi - startOfLight, sz / 2.0, 1e-6), "the penumbra of a " + S(sz) + " wide panel is " + S(sz / 2.0) + " wide");
    }
  }
  // (5b) a receiver 0.5 m above the floor: similar triangles with the heights above it (screen 0.5, panel 2.5): the ramp is 0.5 + 4 x / s, width s / 4
  {
    const os::RectLight l = Panel(2.0, 2.0, 3.0, 1000.0);
    Chk(Near(os::RectLightVisibleFraction(l, {0.125, 0.0, 0.5}, screen), 0.75, 1e-12) && Near(os::RectLightVisibleFraction(l, {-0.125, 0.0, 0.5}, screen), 0.25, 1e-12) && os::RectLightVisibleFraction(l, {0.26, 0.0, 0.5}, screen) == 1.0 && os::RectLightVisibleFraction(l, {-0.26, 0.0, 0.5}, screen) == 0.0,
        "a receiver 0.5 m up has a ramp 0.5 + 2 x (panel width 2): the penumbra shrinks to s / 4 = 0.5");
  }
  // (6) a tilted edge and a turned panel
  {
    const double r = std::sqrt(0.5);
    const os::EdgeScreen diag{1.0, 0.0, 0.0, r, r};
    const double s = 2.0;
    const os::RectLight l = Panel(s, s, 3.0, 1000.0);
    for (double xy : {-0.6, -0.3, -0.1, 0.0, 0.1, 0.35, 0.7}) {
      const double c = -2.0 * (xy + 0.2);  // receiver (xy, 0.2): xl + yl >= c is seen
      const double t = c / s;
      const double want = t >= 1.0 ? 0.0 : (t <= -1.0 ? 1.0 : (t >= 0.0 ? (1.0 - t) * (1.0 - t) / 2.0 : 1.0 - (1.0 + t) * (1.0 + t) / 2.0));
      Chk(Near(os::RectLightVisibleFraction(l, {xy, 0.2, 0.0}, diag), want, 1e-12), "a 45 degree edge: receiver (" + S(xy) + ", 0.2) sees " + S(want));
    }
    os::RectLight turned = Panel(1.0, 3.0, 3.0, 1000.0);  // 1 wide along x, 3 along y
    turned.right = {0, 1, 0};                              // width 1 now along y, height 3 along x
    const os::EdgeScreen yEdge{1.0, 0.0, 0.0, 1.0, 0.0};
    // across the x edge the extent along x is 3 (the "height"): f = 0.5 + 2x/3
    Chk(Near(os::RectLightVisibleFraction(turned, {0.375, 0.0, 0.0}, yEdge), 0.5 + 2.0 * 0.375 / 3.0, 1e-12), "the turned panel's 3 m side lies along x: fraction 0.75 at x = 0.375");
  }
  Chk(os::RectLightVisibleFraction(Panel(0.0, 1.0, 3.0, 1000.0), {0, 0, 0}, screen) == 0.0 && os::RectLightVisibleFraction(Panel(1, 1, 0.5, 1000.0), {0, 0, 0}, screen) == 0.0, "a panel without area, or one below the screen, is not handled and returns 0");
}

// ---- D8-ENSCAPE-LIGHT-0010 -------------------------------------------------------------------------------------------------
// Clauses: a tube of length L and flux Phi radiates as a Lambertian cylinder: intensity per length lambda sin(psi) with lambda = Phi / (pi^2 L). (1) For a floor point below the middle of a tube at
// height d along x the illuminance is lambda [ (L/2) / (d^2 + L^2/4) + atan(L / (2 d)) / d ] (from the integral of d^2 / (d^2 + l^2)^2): L = 2, d = 3, 1000 lm gives 10.4994 lux
// (lambda = 50.6606; bracket 0.1 + atan(1/3)/3 = 0.20725). (2) Along the length: at x the illuminance is lambda d^2 [F(L/2 - x) - F(-L/2 - x)] with F(l) = l / (2 d^2 (d^2 + l^2)) + atan(l / d) / (2 d^3): it falls
// toward and beyond the ends but a point past the end is still lit (x = 1.5 for L = 2 is lit, less than at the middle). (3) The illuminance is proportional to the flux; the colour scales per channel;
// a tube of zero length gives nothing; a surface facing away from the tube gets nothing. (4) A skew tube from (-1, 0.5, 2) to (2, 1, 3) over the floor point (0.3, -0.2, 0) agrees with an
// independent Simpson integration (20000 intervals) within 1e-6 relative. (5) The shadow is stretched along the rod and hard across it: with a screen 1 m above the floor and a rod 3 m up of length 2
// along x, an edge across the rod (open side +x) gives a ramp 0.5 + 2 x / L with the penumbra L / 2 = 1 wide (fractions 0.25, 0.5, 0.75 at x = -0.25, 0, 0.25) and a 45 degree rod from (-1, -1, 3)
// to (1, 1, 3) has the ramp 0.5 + x (width 1 along x); an edge along the rod (open side +y) gives only 0 or 1: a floor point 0.01 beyond the edge line sees all of it, 0.01 short sees none, with
// nothing in between over 2000 positions. Outside the ramp the fraction is 0 or 1.
D8_EXTRA_TEST(Sq21OutscapeLineLightRadiatesAlongItsLengthWithSoftLinearShadows) {
  const os::Pt3 up{0, 0, 1};
  auto tube = [](double L, double z, double phi) {
    os::LineLight l;
    l.a = {-L / 2, 0, z};
    l.b = {L / 2, 0, z};
    l.lumens = phi;
    return l;
  };
  auto closedMid = [](double phi, double L, double d) {
    const double lambda = phi / (kPiT * kPiT * L);
    return lambda * ((L / 2) / (d * d + L * L / 4) + std::atan(L / (2 * d)) / d);
  };
  auto closedAt = [](double phi, double L, double d, double x) {
    const double lambda = phi / (kPiT * kPiT * L);
    auto F = [&](double l) { return l / (2 * d * d * (d * d + l * l)) + std::atan(l / d) / (2 * d * d * d); };
    return lambda * d * d * (F(L / 2 - x) - F(-L / 2 - x));
  };
  const double e = os::LineLightIlluminance(tube(2.0, 3.0, 1000.0), {0, 0, 0}, up);
  Chk(Rel(e, closedMid(1000.0, 2.0, 3.0), 1e-6) && Rel(closedMid(1000.0, 2.0, 3.0), 10.4994, 1e-5), "a 2 m tube of 1000 lm at 3 m gives 10.4994 lux below its middle (got " + S(e) + ")");
  for (double L : {0.5, 1.0, 4.0})
    for (double d : {0.5, 2.0}) Chk(Rel(os::LineLightIlluminance(tube(L, d, 700.0), {0, 0, 0}, up), closedMid(700.0, L, d), 2e-6), "tube length " + S(L) + " at " + S(d) + " m below its middle");
  double prev = 1e9;
  for (double x : {0.0, 0.5, 1.0, 1.5, 2.5, 4.0}) {
    const double got = os::LineLightIlluminance(tube(2.0, 3.0, 1000.0), {x, 0, 0}, up);
    Chk(Rel(got, closedAt(1000.0, 2.0, 3.0, x), 2e-6) && got > 0.0 && got < prev, "along the length at x = " + S(x) + " the illuminance is " + S(closedAt(1000.0, 2.0, 3.0, x)) + " and falls");
    prev = got;
  }
  Chk(os::LineLightIlluminance(tube(2.0, 3.0, 2000.0), {0, 0, 0}, up) == 2.0 * e || Rel(os::LineLightIlluminance(tube(2.0, 3.0, 2000.0), {0, 0, 0}, up), 2.0 * e, 1e-12), "twice the flux gives twice the illuminance");
  Chk(os::LineLightIlluminance(tube(2.0, 3.0, 1000.0), {0, 0, 0}, {0, 0, -1}) == 0.0, "a surface facing away gets nothing");
  Chk(os::LineLightIlluminance(tube(0.0, 3.0, 1000.0), {0, 0, 0}, up) == 0.0 && os::LineLightLength(tube(2.0, 3.0, 1)) == 2.0, "a tube of no length gives nothing");
  {
    os::LineLight l = tube(2.0, 3.0, 1000.0);
    l.colour = {1.0, 0.5, 0.25};
    Chk(l.colour.g == 0.5, "the colour of a tube is stored with it");
  }
  // (4) the skew tube against Simpson
  {
    os::LineLight l;
    l.a = {-1, 0.5, 2};
    l.b = {2, 1, 3};
    l.lumens = 1000.0;
    const double len = os::LineLightLength(l);
    const os::Pt3 ax = (l.b - l.a) * (1.0 / len), p{0.3, -0.2, 0.0};
    const double lambda = 1000.0 / (kPiT * kPiT * len);
    // d = p - q points from the tube to the floor (downward), cos at the floor = -n.d / r = -d.z / r
    auto g = [&](double s) {
      const os::Pt3 q = l.a + ax * s, d = p - q;
      const double r = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
      const double cosAxis = (d.x * ax.x + d.y * ax.y + d.z * ax.z) / r;
      return lambda * std::sqrt(1.0 - cosAxis * cosAxis) * (-d.z / r) / (r * r);
    };
    const int n = 20000;
    double sum = g(0) + g(len);
    for (int i = 1; i < n; ++i) sum += g(len * i / n) * (i % 2 ? 4.0 : 2.0);
    const double simpson = sum * (len / n) / 3.0;
    Chk(Rel(os::LineLightIlluminance(l, p, up), simpson, 1e-6), "a skew tube agrees with an independent Simpson integral (" + S(simpson) + ")");
  }
  // (5) the stretched shadow
  const os::EdgeScreen across{1.0, 0.0, 0.0, 1.0, 0.0};  // blocks x < 0
  const os::LineLight rod = tube(2.0, 3.0, 1000.0);
  for (double f : {0.25, 0.5, 0.75}) {
    const double x = (f - 0.5) * 2.0 / 2.0;  // fraction 0.5 + 2x/L = 0.5 + x
    Chk(Near(os::LineLightVisibleFraction(rod, {x, 0.4, 0.0}, across), f, 1e-12), "an edge across the rod: fraction " + S(f) + " at x = " + S(x));
  }
  Chk(os::LineLightVisibleFraction(rod, {-0.51, 0, 0}, across) == 0.0 && os::LineLightVisibleFraction(rod, {0.51, 0, 0}, across) == 1.0, "outside the ramp the rod is hidden or fully seen");
  {
    os::LineLight diagRod;
    diagRod.a = {-1, -1, 3};
    diagRod.b = {1, 1, 3};
    Chk(Near(os::LineLightVisibleFraction(diagRod, {0.25, 0.0, 0.0}, across), 0.75, 1e-12) && Near(os::LineLightVisibleFraction(diagRod, {-0.25, 0.0, 0.0}, across), 0.25, 1e-12), "a 45 degree rod: ramp 0.5 + x");
  }
  {
    // a receiver 0.5 m above the floor: crossing x = x_r (1 - k) + xl k with k = (1 - 0.5) / (3 - 0.5) = 0.2, so xl >= -4 x_r and the fraction is 0.5 + 2 x_r (L = 2)
    Chk(Near(os::LineLightVisibleFraction(rod, {0.125, 0.0, 0.5}, across), 0.5 + 4.0 * 0.125 / 2.0, 1e-12) && Near(os::LineLightVisibleFraction(rod, {-0.0625, 0.0, 0.5}, across), 0.5 - 4.0 * 0.0625 / 2.0, 1e-12),
        "a receiver 0.5 m up: ramp 0.5 + 2 x for the 2 m rod");
    os::LineLight halfBelow = rod;
    halfBelow.b.z = 0.9;  // one end below the screen at height 1
    os::LineLight otherBelow = rod;
    otherBelow.a.z = 0.9;
    Chk(os::LineLightVisibleFraction(halfBelow, {0.1, 0, 0}, across) == 0.0 && os::LineLightVisibleFraction(otherBelow, {0.1, 0, 0}, across) == 0.0 && os::LineLightVisibleFraction(rod, {0.1, 0, 1.5}, across) == 0.0, "a rod with an end below the screen, or a receiver above it, is not handled and returns 0");
  }
  {
    const os::EdgeScreen along{1.0, 0.0, 0.0, 0.0, 1.0};  // blocks y < 0, along the rod
    bool hard = true;
    for (int i = 0; i < 2000; ++i) {
      const double y = -0.5 + 1.0 * i / 1999.0;
      if (std::fabs(y) < 1e-9) continue;
      const double f = os::LineLightVisibleFraction(rod, {0.3, y, 0.0}, along);
      hard = hard && (y > 0 ? f == 1.0 : f == 0.0);
    }
    Chk(hard, "an edge along the rod gives a hard shadow: 0 on one side, 1 on the other");
  }
  Chk(os::LineLightVisibleFraction(tube(2.0, 0.5, 1000.0), {0, 0, 0}, across) == 0.0, "a rod below the screen is not handled and returns 0");
}

// ---- D8-ENSCAPE-FOG-0009 ---------------------------------------------------------------------------------------------------
// Clauses (wall in the plane y = 0 with a slit |x| <= 0.5 over all z; the sun to the -y side so the light travels along +y; sun illuminance E = 1000 lx; fog sigma_s 0.02, sigma_t 0.05 per metre):
// (1) a camera ray along +x at y = 3 from x = -2 crosses the beam (|x| <= 0.5) over t in [1.5, 2.5]; its scattered radiance is sigma_s p E (exp(-0.075) - exp(-0.125)) / sigma_t with p = 1/(4 pi) for
// isotropic fog: 1000 x 0.02 x (1/(4 pi)) x (0.927743 - 0.882497) / 0.05 = 1.44024 for the 10 m ray. (2) The shaft is bright only where the slit lets the sun in: a ray at y = 3 that stays beyond
// the slit (x from 1 to 4) gets 0, and the shaft/background ratio is infinite; on the sun side of the wall (y = -3) the same ray is lit along its whole length: sigma_s p E (1 - exp(-0.05 L)) / sigma_t.
// (3) Only inside fog: sigma_s = 0 (or sigma_t = 0, no sun) gives exactly 0. (4) Henyey-Greenstein: the phase is (1 - g^2) / (4 pi (1 + g^2 - 2 g cos)^1.5); for g = 0.6 a ray at 90 degrees to the light has
// 0.64 / (4 pi 1.36^1.5) and looking straight toward the sun (cos = 1) has 0.64 / (4 pi 0.16^1.5) = 0.79577: the same 6 m lit ray is 0.79577 / 0.032112 = 24.78 times brighter. (5) A slanted sun (0.6, -0.8, 0)
// shifts the beam: a point at depth y is lit when |x + 0.75 y| <= 0.5, so the ray along +x at y = 4 from x = -6 is lit for x in [-3.5, -2.5], t in [2.5, 3.5], with cos = toSun . ray = 0.6.
// (6) Against a brute-force midpoint integral of the same fog over 200000 steps and a test-owned lit test, three oblique rays agree within 5e-4 relative. (7) A ray that passes through the wall plane obliquely
// is lit on the sun side and in the beam only: the pieces add (a ray along (0.6, 0.8, 0) from (-3, -3, 0) of length 12 crosses the wall at t = 3.75).
D8_EXTRA_TEST(Sq21OutscapeFogShowsLightShaftsThroughASlitAndNowhereElse) {
  os::SlitWall wall;
  wall.point = {0, 0, 0};
  wall.wallNormal = {0, 1, 0};
  wall.slitCentre = {0, 0, 0};
  wall.slitAxis = {1, 0, 0};
  wall.halfWidth = 0.5;
  const os::Pt3 sun{0, -1, 0};  // toward the sun
  const os::FogMedium fog{0.02, 0.05, 0.0};
  const double E = 1000.0;
  const double iso = 1.0 / (4.0 * kPiT);
  {
    const double want = 0.02 * iso * E * (std::exp(-0.05 * 1.5) - std::exp(-0.05 * 2.5)) / 0.05;
    const double got = os::ShaftRadiance(fog, wall, sun, E, {-2, 3, 0}, {1, 0, 0}, 10.0);
    Chk(Rel(got, want, 1e-12) && Rel(want, 1.44024, 1e-5), "a ray across the beam collects " + S(want) + " (got " + S(got) + ")");
  }
  {
    Chk(os::ShaftRadiance(fog, wall, sun, E, {1, 3, 0}, {1, 0, 0}, 3.0) == 0.0, "a ray beside the beam behind the wall is dark");
    Chk(os::ShaftRadiance(fog, wall, sun, E, {-4, 3, 0}, {1, 0, 0}, 3.4) == 0.0, "a ray that stops short of the slit's edge is dark");
    const double lit = os::ShaftRadiance(fog, wall, sun, E, {-2, 3, 0}, {1, 0, 0}, 10.0);
    Chk(lit > 1.0, "the shaft is bright");
    const double want = 0.02 * iso * E * (1.0 - std::exp(-0.05 * 10.0)) / 0.05;
    Chk(Rel(os::ShaftRadiance(fog, wall, sun, E, {-2, -3, 0}, {1, 0, 0}, 10.0), want, 1e-12), "on the sun side of the wall the same ray is lit along its whole length: " + S(want));
    Chk(Rel(os::ShaftRadiance(fog, wall, sun, E, {0, 3, 5}, {0, 0, -1}, 5.0), 0.02 * iso * E * (1.0 - std::exp(-0.25)) / 0.05, 1e-12), "a ray inside the beam along the slit (z direction) is lit all along");
  }
  Chk(os::ShaftRadiance({0.0, 0.05, 0.0}, wall, sun, E, {-2, 3, 0}, {1, 0, 0}, 10.0) == 0.0, "without scattering there is nothing to see");
  Chk(os::ShaftRadiance({0.02, 0.0, 0.0}, wall, sun, E, {-2, 3, 0}, {1, 0, 0}, 10.0) == 0.0 && os::ShaftRadiance(fog, wall, sun, 0.0, {-2, 3, 0}, {1, 0, 0}, 10.0) == 0.0 && os::ShaftRadiance(fog, wall, sun, E, {-2, 3, 0}, {1, 0, 0}, 0.0) == 0.0, "no extinction coefficient, no sun or no length gives 0");
  {
    // the beam edge is part of the slit (closed), just beyond it is dark: a ray straight along +y at x = 0.5 is lit all along and at x = 0.5 + 1e-9 it is dark
    const double want = 0.02 * iso * E * (1.0 - std::exp(-0.05 * 4.0)) / 0.05;
    Chk(Rel(os::ShaftRadiance(fog, wall, sun, E, {0.5, 1, 0}, {0, 1, 0}, 4.0), want, 1e-12) && os::ShaftRadiance(fog, wall, sun, E, {0.5 + 1e-9, 1, 0}, {0, 1, 0}, 4.0) == 0.0 && os::ShaftRadiance(fog, wall, sun, E, {-0.5 - 1e-9, 1, 0}, {0, 1, 0}, 4.0) == 0.0,
        "the slit edge is lit, a hair beyond it is dark");
    // a slit away from the origin: slit centre (2, 0, 1) on a wall through (7, 0, 3): the ray along +x at y = 3 from x = -2 is lit for x in [1.5, 2.5], t in [3.5, 4.5]
    os::SlitWall off = wall;
    off.point = {7, 0, 3};
    off.slitCentre = {2, 0, 1};
    const double wantOff = 0.02 * iso * E * (std::exp(-0.05 * 3.5) - std::exp(-0.05 * 4.5)) / 0.05;
    Chk(Rel(os::ShaftRadiance(fog, off, sun, E, {-2, 3, 0}, {1, 0, 0}, 10.0), wantOff, 1e-12), "a slit off the origin puts the shaft at x from 1.5 to 2.5");
    // a wider slit: half width 1.25 lights x in [-1.25, 1.25]
    os::SlitWall wide = wall;
    wide.halfWidth = 1.25;
    Chk(Rel(os::ShaftRadiance(fog, wide, sun, E, {-2, 3, 0}, {1, 0, 0}, 10.0), 0.02 * iso * E * (std::exp(-0.05 * 0.75) - std::exp(-0.05 * 3.25)) / 0.05, 1e-12), "a slit of half width 1.25 lights t from 0.75 to 3.25");
    // sunlight along the wall plane never meets the wall: lit everywhere
    const os::Pt3 grazing{1, 0, 0};
    Chk(Rel(os::ShaftRadiance(fog, wall, grazing, E, {-2, 3, 0}, {0, 0, 1}, 5.0), 0.02 * iso * E * (1.0 - std::exp(-0.25)) / 0.05, 1e-12), "light parallel to the wall is not stopped by it");
    // negative coefficients or illuminance give nothing
    Chk(os::ShaftRadiance({-0.02, 0.05, 0.0}, wall, sun, E, {-2, 3, 0}, {1, 0, 0}, 10.0) == 0.0 && os::ShaftRadiance(fog, wall, sun, -5.0, {-2, 3, 0}, {1, 0, 0}, 10.0) == 0.0, "a negative scattering coefficient or illuminance gives nothing");
  }
  {
    // a wall that does not pass through the origin: the plane y = 2 (the ray at y = 1 is on the sun side and fully lit, the ray at y = 3 only inside the beam)
    os::SlitWall w2 = wall;
    w2.point = {0, 2, 0};
    w2.slitCentre = {0, 2, 0};
    const double fullLit = 0.02 * iso * E * (1.0 - std::exp(-0.05 * 10.0)) / 0.05, beam = 0.02 * iso * E * (std::exp(-0.05 * 1.5) - std::exp(-0.05 * 2.5)) / 0.05;
    Chk(Rel(os::ShaftRadiance(fog, w2, sun, E, {-2, 1, 0}, {1, 0, 0}, 10.0), fullLit, 1e-12) && Rel(os::ShaftRadiance(fog, w2, sun, E, {-2, 3, 0}, {1, 0, 0}, 10.0), beam, 1e-12) && os::ShaftRadiance(fog, w2, sun, E, {1, 3, 0}, {1, 0, 0}, 3.0) == 0.0,
        "a wall in the plane y = 2: the ray at y = 1 is lit all along, the ray at y = 3 only in the beam");
    // a ray that runs through the slit edge exactly where it crosses the wall (both planes at s = 1): from (-1.5, -1, 0) along (1, 1, 0)/sqrt 2 the ray is on the sun side for s < 1 and inside the beam
    // for 1 <= s <= 2 (x from -0.5 to 0.5 behind the wall), so it is lit for the whole of s in [0, 2], i.e. t in [0, 2 sqrt 2], and dark after
    const double r2 = std::sqrt(0.5);
    const double wantDiag = 0.02 * iso * E * (1.0 - std::exp(-0.05 * 2.0 * std::sqrt(2.0))) / 0.05;
    Chk(Rel(os::ShaftRadiance(fog, wall, sun, E, {-1.5, -1, 0}, {r2, r2, 0}, 4.0 * std::sqrt(2.0)), wantDiag, 1e-9) && wantDiag > 0.0, "a ray through the slit edge exactly at the wall is lit for the whole of its sun side and beam parts");
    // a ray that is almost parallel to the wall (direction y component 1e-12) still crosses it at t = 1: lit for t in [0, 1] (sun side) and [4.5, 5.5] (the beam |x| <= 0.5 behind the wall)
    const double eps = 1e-12, nrm = std::sqrt(1.0 + eps * eps);
    const double wantNear = 0.02 * iso * E / 0.05 * ((1.0 - std::exp(-0.05 * 1.0)) + (std::exp(-0.05 * 4.5) - std::exp(-0.05 * 5.5)));
    Chk(Rel(os::ShaftRadiance(fog, wall, sun, E, {-5, -eps, 0}, {1.0 / nrm, eps / nrm, 0}, 10.0), wantNear, 1e-9), "an almost parallel ray still crosses the wall: lit on the sun side and in the beam");
  }
  {
    const double g = 0.6;
    const double side = 0.64 / (4.0 * kPiT * std::pow(1.36, 1.5)), toward = 0.64 / (4.0 * kPiT * std::pow(0.16, 1.5));
    Chk(Near(os::HenyeyGreenstein(g, 0.0), side, 1e-12) && Near(os::HenyeyGreenstein(g, 1.0), toward, 1e-12) && Near(toward, 0.79577, 1e-5) && Near(os::HenyeyGreenstein(0.0, 0.3), iso, 1e-15), "Henyey-Greenstein values");
    os::FogMedium fg = fog;
    fg.g = g;
    const double across = os::ShaftRadiance(fg, wall, sun, E, {-2, 3, 0}, {1, 0, 0}, 10.0);
    Chk(Rel(across, 0.02 * side * E * (std::exp(-0.075) - std::exp(-0.125)) / 0.05, 1e-12), "the forward-scattering fog across the beam");
    // looking toward the sun: from (0, 10, 0) along -y: lit all the way (beam, then the sun side)
    const double look = os::ShaftRadiance(fg, wall, sun, E, {0, 10, 0}, {0, -1, 0}, 6.0);
    Chk(Rel(look, 0.02 * toward * E * (1.0 - std::exp(-0.3)) / 0.05, 1e-12), "looking toward the sun along the beam gives the forward peak of the phase function");
    Chk(look / (0.02 * side * E * (1.0 - std::exp(-0.3)) / 0.05) > 24.0, "the forward direction is much brighter than the side direction");
  }
  {
    const os::Pt3 slant{0.6, -0.8, 0.0};
    os::FogMedium fg = fog;
    fg.g = 0.6;
    const double want = 0.02 * Hg(0.6, 0.6) * E * (std::exp(-0.05 * 2.5) - std::exp(-0.05 * 3.5)) / 0.05;
    Chk(Rel(os::ShaftRadiance(fg, wall, slant, E, {-6, 4, 0}, {1, 0, 0}, 8.0), want, 1e-12), "a slanted sun shifts the beam: lit for t in [2.5, 3.5], scattering angle cosine 0.6");
    Chk(os::ShaftRadiance(fg, wall, slant, E, {-2, 4, 0}, {1, 0, 0}, 3.0) == 0.0, "the vertical beam's place is dark for the slanted sun");
  }
  {
    // (7) a ray through the wall plane: lit on the sun side and in the beam only
    os::FogMedium fg = fog;
    fg.g = 0.4;
    const double s = 0.6, c = 0.8;
    const double ph = Hg(0.4, -0.8);
    const double want = 0.02 * ph * E / 0.05 * ((1.0 - std::exp(-0.05 * 3.75)) + (std::exp(-0.05 * (2.5 / s)) - std::exp(-0.05 * (3.5 / s))));
    (void)c;
    Chk(Rel(os::ShaftRadiance(fg, wall, sun, E, {-3, -3, 0}, {0.6, 0.8, 0}, 12.0), want, 1e-12), "an oblique ray: lit before the wall (t to 3.75) and in the beam (t from 4.1667 to 5.8333)");
  }
  {
    // (6) a brute-force midpoint integral with a lit test of its own
    struct Ray { V3 o, d; double len; double g; V3 sun; };
    const Ray rays[] = {{{-5, 2, 1}, {0.8139, 0.5697, 0.1163}, 14.0, 0.3, {0.6, -0.8, 0.0}},
                        {{3, -2, 0.5}, {-0.3698, 0.9245, 0.0925}, 10.0, 0.0, {0.0, -1.0, 0.0}},
                        {{0.2, 6, -1}, {0.0940, -0.9407, 0.3135}, 9.0, -0.5, {-0.28, -0.96, 0.0}}};
    for (const Ray& r : rays) {
      const double dl = std::sqrt(r.d.x * r.d.x + r.d.y * r.d.y + r.d.z * r.d.z);
      const V3 d{r.d.x / dl, r.d.y / dl, r.d.z / dl};
      const int n = 200000;
      const double dt = r.len / n;
      const double cosA = r.sun.x * d.x + r.sun.y * d.y + r.sun.z * d.z;
      double sum = 0.0;
      for (int i = 0; i < n; ++i) {
        const double t = (i + 0.5) * dt;
        const V3 p{r.o.x + d.x * t, r.o.y + d.y * t, r.o.z + d.z * t};
        bool lit = true;
        if (p.y > 0.0) {
          const double ts = p.y / -r.sun.y;  // distance back to the wall along the sun direction
          const double hitX = p.x + r.sun.x * ts;
          lit = std::fabs(hitX) <= 0.5;
        }
        if (lit) sum += std::exp(-0.05 * t) * dt;
      }
      const double want = 0.02 * Hg(r.g, cosA) * E * sum;
      os::FogMedium fg = fog;
      fg.g = r.g;
      const double got = os::ShaftRadiance(fg, wall, os::Pt3{r.sun.x, r.sun.y, r.sun.z}, E, {r.o.x, r.o.y, r.o.z}, {d.x, d.y, d.z}, r.len);
      Chk(want > 0.0 && Rel(got, want, 5e-4), "an oblique ray agrees with the brute-force integral " + S(want) + " (got " + S(got) + ")");
    }
  }
}
