// SQ21 outscape: decal rows. Header under test: dino8/kernel/outscape_sq21.h (DecalProject, DecalSizeFromImage, DecalComposite, ApplyDecals).
// Rows: D8-ENSCAPE-DECAL-0001 (projection along the decal direction inside a box, a square decal is square on a wall), -0002 (opacity blends with the
// surface), -0003 (the decal wraps a curved surface inside its box), -0004 (size in model units, proportions kept), -0005 (later decals on top, no
// flicker), -0006 (the image alpha limits the decal to its drawn shape).
// Every expected value below is worked by hand in the comments from the projection geometry (orthogonal projection onto the decal plane) and the
// "over" blend c' = s + (d - s) a o; nothing is read back from the functions under test.
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_sq21.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;
constexpr double kPiT = 3.14159265358979323846;
constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();
constexpr double kInf = std::numeric_limits<double>::infinity();

bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }
void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
std::string S(double v) { char b[64]; std::snprintf(b, sizeof b, "%g", v); return b; }
bool SameRgb(const os::Rgb3& a, const os::Rgb3& b, double tol) { return Near(a.r, b.r, tol) && Near(a.g, b.g, tol) && Near(a.b, b.b, tol); }
bool BitRgb(const os::Rgb3& a, const os::Rgb3& b) { return a.r == b.r && a.g == b.g && a.b == b.b; }

// The decal of the wall tests: centred on (2, 3, 1), projecting along +y, image to the right along +x and up along +z.
os::DecalFrame WallDecal(double w, double h, double depth) {
  os::DecalFrame f;
  f.centre = {2.0, 3.0, 1.0};
  f.right = {1, 0, 0};
  f.up = {0, 0, 1};
  f.dir = {0, 1, 0};
  f.width = w;
  f.height = h;
  f.depth = depth;
  return f;
}

}  // namespace

// ---- D8-ENSCAPE-DECAL-0001 -------------------------------------------------------------------------------------------------
// Clauses: (1) a point of the box is projected along the decal's own direction onto the image: u = (p - c).right / width + 1/2, v = 1/2 - (p - c).up / height
// (v counts down from the top edge). Hand values for the 2 x 2 decal at (2, 3, 1) on the wall y = 3: the centre is (0.5, 0.5), the top left corner (1, 3, 2) is
// (0, 0), the bottom right (3, 3, 0) is (1, 1), (3, 3, 2) is (1, 0), (1, 3, 0) is (0, 1), the point (2.5, 3, 1.5) is (0.75, 0.25).
// (2) a square decal on the wall appears square: one metre along the wall is the same 1/2 of the image across and down. (3) the projection is along the
// direction: moving a point along dir (inside the box depth) does not change u and v. (4) the box is closed on all six sides: the faces x = c +- w/2,
// z = c +- h/2 and y = c +- depth/2 are inside, a hair beyond them is outside, and outside gives u = v = 0. (5) a turned decal (right = +y, up = +z, dir = +x on
// the wall x = 3) maps (c.x, c.y + 0.5, c.z + 0.25) to (0.75, 0.375). (6) a 4 x 1 decal maps x / 4 and z / 1: (c.x + 1, c.z - 0.25) is (0.75, 0.75). (7) a
// box whose width, height or depth is zero, negative or not finite, and a point that is not finite, are never inside.
D8_EXTRA_TEST(Sq21OutscapeDecalProjectsAlongItsDirectionWithinABox) {
  const os::DecalFrame f = WallDecal(2.0, 2.0, 0.5);
  struct Case { os::Pt3 p; double u, v; };
  const Case cases[] = {{{2, 3, 1}, 0.5, 0.5}, {{1, 3, 2}, 0.0, 0.0}, {{3, 3, 0}, 1.0, 1.0}, {{3, 3, 2}, 1.0, 0.0}, {{1, 3, 0}, 0.0, 1.0}, {{2.5, 3, 1.5}, 0.75, 0.25}};
  for (const Case& c : cases) {
    const os::DecalUv r = os::DecalProject(f, c.p);
    Chk(r.inside && Near(r.u, c.u) && Near(r.v, c.v), "wall point (" + S(c.p.x) + ", " + S(c.p.z) + ") maps to (" + S(c.u) + ", " + S(c.v) + ")");
  }
  // (2) one metre right is half the image across, one metre up is half the image up: the square decal stays square
  const os::DecalUv c0 = os::DecalProject(f, {2.0, 3.0, 1.0}), cx = os::DecalProject(f, {3.0, 3.0, 1.0}), cz = os::DecalProject(f, {2.0, 3.0, 2.0});
  Chk(Near(cx.u - c0.u, 0.5) && Near(c0.v - cz.v, 0.5), "one metre right and one metre up each move the image coordinates by half the image");
  // (3) along the direction nothing changes
  for (double y : {2.75, 2.9, 3.0, 3.1, 3.25}) {
    const os::DecalUv r = os::DecalProject(f, {2.5, y, 1.5});
    Chk(r.inside && Near(r.u, 0.75) && Near(r.v, 0.25), "moving along the projection direction keeps the image point (y = " + S(y) + ")");
  }
  // (4) the six faces
  Chk(os::DecalProject(f, {3.0, 3.0, 1.0}).inside && !os::DecalProject(f, {3.0 + 1e-9, 3.0, 1.0}).inside, "the right face is in, a hair beyond it is out");
  Chk(os::DecalProject(f, {1.0, 3.0, 1.0}).inside && !os::DecalProject(f, {1.0 - 1e-9, 3.0, 1.0}).inside, "the left face is in, a hair beyond it is out");
  Chk(os::DecalProject(f, {2.0, 3.0, 2.0}).inside && !os::DecalProject(f, {2.0, 3.0, 2.0 + 1e-9}).inside, "the top face is in, a hair beyond it is out");
  Chk(os::DecalProject(f, {2.0, 3.0, 0.0}).inside && !os::DecalProject(f, {2.0, 3.0, -1e-9}).inside, "the bottom face is in, a hair beyond it is out");
  Chk(os::DecalProject(f, {2.0, 3.25, 1.0}).inside && !os::DecalProject(f, {2.0, 3.25 + 1e-9, 1.0}).inside, "the far face is in, a hair beyond it is out");
  Chk(os::DecalProject(f, {2.0, 2.75, 1.0}).inside && !os::DecalProject(f, {2.0, 2.75 - 1e-9, 1.0}).inside, "the near face is in, a hair beyond it is out");
  const os::DecalUv outside = os::DecalProject(f, {9.0, 3.0, 1.0});
  Chk(!outside.inside && outside.u == 0.0 && outside.v == 0.0, "outside the box the coordinates stay 0");
  // (5) a turned decal on the wall x = 3
  os::DecalFrame t = WallDecal(2.0, 2.0, 0.5);
  t.right = {0, 1, 0};
  t.up = {0, 0, 1};
  t.dir = {1, 0, 0};
  const os::DecalUv tu = os::DecalProject(t, {2.0, 3.5, 1.25});
  Chk(tu.inside && Near(tu.u, 0.75) && Near(tu.v, 0.375), "a decal turned to face along x maps (c.y + 0.5, c.z + 0.25) to (0.75, 0.375)");
  Chk(!os::DecalProject(t, {2.0, 4.1, 1.0}).inside && os::DecalProject(t, {2.0, 4.0, 1.0}).inside, "the turned decal's width runs along y");
  // (6) a wide decal
  const os::DecalFrame wide = WallDecal(4.0, 1.0, 0.5);
  const os::DecalUv wu = os::DecalProject(wide, {3.0, 3.0, 0.75});
  Chk(wu.inside && Near(wu.u, 0.75) && Near(wu.v, 0.75), "a 4 x 1 decal maps x / 4 and z / 1");
  Chk(!os::DecalProject(wide, {2.0, 3.0, 1.6}).inside && os::DecalProject(wide, {3.9, 3.0, 1.4}).inside, "the 4 x 1 box is 4 wide and 1 high");
  // (7) unusable boxes and points
  for (double bad : {0.0, -1.0, kNaN, kInf}) {
    Chk(!os::DecalProject(WallDecal(bad, 2.0, 0.5), {2, 3, 1}).inside, "a width of " + S(bad) + " never contains a point");
    Chk(!os::DecalProject(WallDecal(2.0, bad, 0.5), {2, 3, 1}).inside, "a height of " + S(bad) + " never contains a point");
    Chk(!os::DecalProject(WallDecal(2.0, 2.0, bad), {2, 3, 1}).inside, "a depth of " + S(bad) + " never contains a point");
  }
  Chk(!os::DecalProject(f, {kNaN, 3, 1}).inside && !os::DecalProject(f, {2, kInf, 1}).inside && !os::DecalProject(f, {2, 3, kNaN}).inside, "a point that is not finite is outside");
}

// ---- D8-ENSCAPE-DECAL-0003 -------------------------------------------------------------------------------------------------
// Clauses: a decal projected along +y onto a cylinder (axis z, radius 1, through the origin) covers the part of its front that lies inside the box and follows
// the surface. Box: centre (0, -0.8, 0.5), width 2, height 1, depth 0.4, so |y + 0.8| <= 0.2. The front point at angle phi (from the -y direction towards +x) is
// (sin phi, -cos phi, z). It lies in the box when -cos phi <= -0.6 (y at most -0.6; y >= -1 always), that is cos phi >= 0.6, |phi| <= 53.1301 degrees (3-4-5
// triangle: sin 0.8, cos 0.6). Its image u is sin(phi) / 2 + 1/2 (so 0.9 at the edge angle and 0.5 + 0.5 sin phi in between, bunching up toward the sides as
// the surface turns away) and v = 1/2 - (z - 0.5) / 1. The back of the cylinder (y > 0) is never covered and the sweep from -80 to 80 degrees in one degree
// steps is covered exactly for |phi| <= 53 degrees (the 54 degree point has cos 0.5878 < 0.6). A decal that is too shallow (depth 0.1, covering only
// cos phi >= 0.9, |phi| <= 25.84 degrees) covers less; the image coordinate runs the same way along the axis.
D8_EXTRA_TEST(Sq21OutscapeDecalWrapsACylinderInsideItsProjectionBox) {
  os::DecalFrame f;
  f.centre = {0.0, -0.8, 0.5};
  f.right = {1, 0, 0};
  f.up = {0, 0, 1};
  f.dir = {0, 1, 0};
  f.width = 2.0;
  f.height = 1.0;
  f.depth = 0.4;
  int covered = 0;
  for (int deg = -80; deg <= 80; ++deg) {
    const double phi = deg * kPiT / 180.0;
    const os::DecalUv r = os::DecalProject(f, {std::sin(phi), -std::cos(phi), 0.75});
    const bool expectInside = std::abs(deg) <= 53;
    Chk(r.inside == expectInside, "the surface point at " + S(deg) + " degrees is " + (expectInside ? "covered" : "not covered"));
    if (r.inside) {
      ++covered;
      Chk(Near(r.u, std::sin(phi) / 2.0 + 0.5, 1e-12) && Near(r.v, 0.25, 1e-12), "the image point at " + S(deg) + " degrees follows the surface (u = sin(phi)/2 + 1/2, v = 1/4)");
    }
  }
  Chk(covered == 107, "107 of the 161 sampled degrees are covered (-53 to 53)");
  Chk(Near(os::DecalProject(f, {std::sin(53.0 * kPiT / 180.0), -std::cos(53.0 * kPiT / 180.0), 0.5}).u, 0.8993177550236464, 1e-12), "the 53 degree point has u = sin(53)/2 + 1/2 = 0.899318");
  Chk(!os::DecalProject(f, {0.0, 1.0, 0.5}).inside && !os::DecalProject(f, {0.6, 0.8, 0.5}).inside, "the back of the cylinder is not covered");
  // along the axis the image runs up: z = 0.5 + 0.5 is v = 0 and z = 0 is v = 1
  Chk(Near(os::DecalProject(f, {0.0, -1.0, 1.0}).v, 0.0) && Near(os::DecalProject(f, {0.0, -1.0, 0.0}).v, 1.0) && !os::DecalProject(f, {0.0, -1.0, 1.01}).inside, "along the axis the image runs from the top (v = 0) to the bottom (v = 1) and ends at the box");
  // a shallower box covers a smaller sector
  os::DecalFrame shallow = f;
  shallow.depth = 0.1;
  shallow.centre = {0.0, -0.95, 0.5};  // |y + 0.95| <= 0.05: y in [-1, -0.9], so cos phi >= 0.9
  Chk(os::DecalProject(shallow, {std::sin(25.0 * kPiT / 180.0), -std::cos(25.0 * kPiT / 180.0), 0.5}).inside && !os::DecalProject(shallow, {std::sin(26.0 * kPiT / 180.0), -std::cos(26.0 * kPiT / 180.0), 0.5}).inside,
      "a depth of 0.1 covers up to 25.84 degrees only");
  // the closed box: a surface point exactly on a side face is covered (the point (0.5, -sqrt(3)/2, 0.5) is on the unit cylinder, x = width/2 for a 1 wide decal), a hair beyond it is not
  os::DecalFrame narrow = f;
  narrow.width = 1.0;
  narrow.depth = 2.0;
  narrow.centre = {0.0, -0.5, 0.5};
  Chk(os::DecalProject(narrow, {0.5, -0.8660254037844386, 0.5}).inside && Near(os::DecalProject(narrow, {0.5, -0.8660254037844386, 0.5}).u, 1.0, 1e-12) && !os::DecalProject(narrow, {0.5 + 1e-9, -0.8660254037844386, 0.5}).inside && os::DecalProject(narrow, {-0.5, -0.8660254037844386, 0.5}).inside && !os::DecalProject(narrow, {-0.5 - 1e-9, -0.8660254037844386, 0.5}).inside,
      "a 1 wide decal covers the cylinder points with |x| <= 0.5 including the face itself (u = 1 there)");
  // a box of unusable size or a point that is not finite covers nothing of the surface
  for (double bad : {0.0, -1.0, kNaN, kInf}) {
    os::DecalFrame b1 = f, b2 = f, b3 = f;
    b1.width = bad;
    b2.height = bad;
    b3.depth = bad;
    Chk(!os::DecalProject(b1, {0.0, -1.0, 0.5}).inside && !os::DecalProject(b2, {0.0, -1.0, 0.5}).inside && !os::DecalProject(b3, {0.0, -1.0, 0.5}).inside, "a decal box with an unusable size (" + S(bad) + ") covers nothing");
    Chk(!os::DecalProject(b1, {0.0, -0.8, 0.5}).inside && !os::DecalProject(b2, {0.0, -0.8, 0.5}).inside && !os::DecalProject(b3, {0.0, -0.8, 0.5}).inside, "not even the centre of a box with an unusable size (" + S(bad) + ") is covered");
  }
  Chk(!os::DecalProject(f, {kNaN, -1.0, 0.5}).inside && !os::DecalProject(f, {0.0, kNaN, 0.5}).inside && !os::DecalProject(f, {0.0, -1.0, kInf}).inside && !os::DecalProject(f, {0.0, -1.0, kNaN}).inside, "a surface point that is not finite is not covered");
}

// ---- D8-ENSCAPE-DECAL-0004 -------------------------------------------------------------------------------------------------
// Clauses: the size comes in model units; with only the width given the height is width x imageHeight / imageWidth, with only the height given the width is
// height x imageWidth / imageHeight; both given are used as given; neither given gives 1 unit of width. Hand values: a 2:1 image (200 x 100 px) with width 1 is
// 1 x 0.5; with height 0.3 it is 0.6 x 0.3; a tall 100 x 300 image with width 1 is 1 x 3 and with height 1.5 it is 0.5 x 1.5; both given 2 and 0.25 stay 2 x 0.25 (the
// user may distort); neither gives 1 x 0.5 for the 2:1 image and 1 x 3 for the tall one; a width that is not above 0 or not finite counts as not given
// (-1 with height 0.3 is 0.6 x 0.3; NaN and infinity likewise); an image with a side below 1 pixel gives 0 x 0. The image size in pixels does not change the
// result of one aspect (1000 x 500 is the same as 200 x 100); a one pixel wide or high image is a valid image (1 x 100 with width 1 is 1 x 100, 100 x 1 is 1 x 0.01).
D8_EXTRA_TEST(Sq21OutscapeDecalSizeKeepsTheImageProportions) {
  struct Case { int iw, ih; double w, h, ew, eh; };
  const Case cases[] = {
      {200, 100, 1.0, kNaN, 1.0, 0.5},   {200, 100, kNaN, 0.3, 0.6, 0.3},  {100, 300, 1.0, kNaN, 1.0, 3.0},   {100, 300, kNaN, 1.5, 0.5, 1.5},
      {200, 100, 2.0, 0.25, 2.0, 0.25},  {200, 100, kNaN, kNaN, 1.0, 0.5}, {100, 300, kNaN, kNaN, 1.0, 3.0},  {200, 100, -1.0, 0.3, 0.6, 0.3},
      {200, 100, kInf, 0.3, 0.6, 0.3},   {200, 100, 1.0, kInf, 1.0, 0.5},   {200, 100, kNaN, kInf, 1.0, 0.5},   {200, 100, 0.0, 0.3, 0.6, 0.3},   {200, 100, 1.0, -2.0, 1.0, 0.5},   {200, 100, 1.0, 0.0, 1.0, 0.5},
      {1000, 500, 1.0, kNaN, 1.0, 0.5},  {300, 300, 0.8, kNaN, 0.8, 0.8},  {300, 300, kNaN, 0.8, 0.8, 0.8},   {0, 100, 1.0, kNaN, 0.0, 0.0},
      {100, 0, 1.0, 1.0, 0.0, 0.0},      {-5, 100, 1.0, kNaN, 0.0, 0.0},
      {1, 100, 1.0, kNaN, 1.0, 100.0},   {100, 1, 1.0, kNaN, 1.0, 0.01},     {1, 1, 0.8, kNaN, 0.8, 0.8},       {1, 100, kNaN, 5.0, 0.05, 5.0},
  };
  for (const Case& c : cases) {
    const os::DecalSize s = os::DecalSizeFromImage(c.iw, c.ih, c.w, c.h);
    Chk(Near(s.width, c.ew, 1e-12) && Near(s.height, c.eh, 1e-12),
        "image " + S(c.iw) + " x " + S(c.ih) + " with " + S(c.w) + ", " + S(c.h) + " gives " + S(c.ew) + " x " + S(c.eh) + " (got " + S(s.width) + " x " + S(s.height) + ")");
  }
}

// ---- D8-ENSCAPE-DECAL-0002 -------------------------------------------------------------------------------------------------
// Clauses (surface (0.2, 0.4, 0.6), decal colour (0.8, 0.0, 1.0), image alpha 1): opacity 0 shows the surface exactly (bit for bit); opacity 1 shows the decal
// exactly; opacity 1/2 gives the mean (0.5, 0.2, 0.8); 1/4 gives s + (d - s)/4 = (0.35, 0.3, 0.7); 3/4 gives (0.65, 0.1, 0.9); the blend is linear in opacity (the
// midpoint of the colours at 0.25 and 0.75 is the colour at 0.5); an opacity above 1 counts as 1, below 0 as 0, and unknown (NaN) as 0; each channel blends on
// its own (a channel where the decal equals the surface does not move); on a white surface a black decal at opacity 0.3 gives 0.7.
D8_EXTRA_TEST(Sq21OutscapeDecalOpacityBlendsWithTheSurfaceAndZeroShowsTheSurface) {
  const os::Rgb3 s{0.2, 0.4, 0.6}, d{0.8, 0.0, 1.0};
  Chk(BitRgb(os::DecalComposite(s, d, 1.0, 0.0), s), "opacity 0 shows the surface only");
  Chk(BitRgb(os::DecalComposite(s, d, 1.0, 1.0), d), "opacity 1 shows the decal only");
  Chk(SameRgb(os::DecalComposite(s, d, 1.0, 0.5), {0.5, 0.2, 0.8}, 1e-12), "opacity 0.5 is the mean of surface and decal");
  Chk(SameRgb(os::DecalComposite(s, d, 1.0, 0.25), {0.35, 0.3, 0.7}, 1e-12), "opacity 0.25");
  Chk(SameRgb(os::DecalComposite(s, d, 1.0, 0.75), {0.65, 0.1, 0.9}, 1e-12), "opacity 0.75");
  const os::Rgb3 a = os::DecalComposite(s, d, 1.0, 0.25), b = os::DecalComposite(s, d, 1.0, 0.75), m = os::DecalComposite(s, d, 1.0, 0.5);
  Chk(SameRgb({(a.r + b.r) / 2, (a.g + b.g) / 2, (a.b + b.b) / 2}, m, 1e-12), "the blend is linear in the opacity");
  Chk(BitRgb(os::DecalComposite(s, d, 1.0, 7.0), d), "an opacity above 1 counts as 1");
  Chk(BitRgb(os::DecalComposite(s, d, 1.0, -3.0), s), "an opacity below 0 counts as 0");
  Chk(BitRgb(os::DecalComposite(s, d, 1.0, kNaN), s), "an unknown opacity counts as 0");
  Chk(Near(os::DecalComposite({1, 1, 1}, {0, 0, 0}, 1.0, 0.3).g, 0.7, 1e-12), "a black decal at 0.3 on white gives 0.7");
  const os::Rgb3 same = os::DecalComposite({0.4, 0.5, 0.6}, {0.4, 0.9, 0.6}, 1.0, 0.5);
  Chk(same.r == 0.4 && same.b == 0.6 && Near(same.g, 0.7, 1e-12), "a channel where decal and surface agree does not move");
}

// ---- D8-ENSCAPE-DECAL-0006 -------------------------------------------------------------------------------------------------
// Clauses: the weight of the decal is image alpha x opacity: alpha 0 shows the surface unchanged whatever the opacity and whatever colour the transparent pixel
// holds (black or white: straight alpha, so a black fully transparent pixel does not darken anything); alpha 1 at opacity 1 shows the decal; alpha 1/2 at opacity 1 is the
// mean; alpha 1/2 at opacity 1/2 has weight 1/4 giving (0.35, 0.3, 0.7); alpha is limited to 0..1 (2 counts as 1, -1 and NaN as 0). A 4 x 4 image whose drawn shape is
// the plus sign (alpha 1 in the middle two columns and the middle two rows, 0 in the four corners, 1/2 on nothing) laid over a grey surface (0.5) as a red decal
// at opacity 1 gives red exactly in the 12 plus pixels and the grey exactly (bit for bit) in the 4 corner pixels; at opacity 0.5 the plus pixels are the
// mean (0.75, 0.25, 0.25) and the corners still grey.
D8_EXTRA_TEST(Sq21OutscapeDecalImageAlphaLimitsItToTheDrawnShape) {
  const os::Rgb3 s{0.2, 0.4, 0.6}, d{0.8, 0.0, 1.0};
  for (double op : {0.0, 0.3, 1.0}) {
    Chk(BitRgb(os::DecalComposite(s, d, 0.0, op), s), "alpha 0 shows the surface at opacity " + S(op));
    Chk(BitRgb(os::DecalComposite(s, {0, 0, 0}, 0.0, op), s) && BitRgb(os::DecalComposite(s, {1, 1, 1}, 0.0, op), s), "a transparent pixel's own colour does not matter at opacity " + S(op));
  }
  Chk(BitRgb(os::DecalComposite(s, d, 1.0, 1.0), d), "alpha 1 at opacity 1 shows the decal");
  Chk(SameRgb(os::DecalComposite(s, d, 0.5, 1.0), {0.5, 0.2, 0.8}, 1e-12), "alpha 0.5 at opacity 1 is the mean");
  Chk(SameRgb(os::DecalComposite(s, d, 0.5, 0.5), {0.35, 0.3, 0.7}, 1e-12), "alpha 0.5 at opacity 0.5 has weight 0.25");
  Chk(BitRgb(os::DecalComposite(s, d, 2.0, 1.0), d) && BitRgb(os::DecalComposite(s, d, -1.0, 1.0), s) && BitRgb(os::DecalComposite(s, d, kNaN, 1.0), s), "alpha is limited to 0..1 and unknown counts as 0");
  const double alpha[4][4] = {{0, 1, 1, 0}, {1, 1, 1, 1}, {1, 1, 1, 1}, {0, 1, 1, 0}};
  const os::Rgb3 grey{0.5, 0.5, 0.5}, red{1.0, 0.0, 0.0};
  int plus = 0, corner = 0;
  for (int y = 0; y < 4; ++y)
    for (int x = 0; x < 4; ++x) {
      const os::Rgb3 full = os::DecalComposite(grey, red, alpha[y][x], 1.0);
      const os::Rgb3 half = os::DecalComposite(grey, red, alpha[y][x], 0.5);
      if (alpha[y][x] == 1.0) {
        ++plus;
        Chk(BitRgb(full, red) && SameRgb(half, {0.75, 0.25, 0.25}, 1e-12), "a pixel of the drawn shape shows the decal (" + S(x) + ", " + S(y) + ")");
      } else {
        ++corner;
        Chk(BitRgb(full, grey) && BitRgb(half, grey), "a pixel outside the drawn shape shows the surface exactly (" + S(x) + ", " + S(y) + ")");
      }
    }
  Chk(plus == 12 && corner == 4, "twelve pixels in the plus, four corners");
}

// ---- D8-ENSCAPE-DECAL-0005 -------------------------------------------------------------------------------------------------
// Clauses: layers are drawn in ascending (order, id) whatever their place in the list, each over the result of the earlier ones. Surface (0.2, 0.4, 0.6), red
// decal (1, 0, 0) with alpha 0.5 at order 1, blue decal (0, 0, 1) with alpha 0.25 at order 2: after red s + (d - s) 0.5 = (0.6, 0.2, 0.3), then blue over that with weight 0.25:
// (0.45, 0.15, 0.475). Swapping the order keys gives blue first (0.15, 0.3, 0.7) then red at 0.5 (0.575, 0.15, 0.35): another colour, so the order matters. Opaque layers: the
// later one hides the earlier one completely (blue on red is blue). All 6 permutations of three layers in the list give the same bits. Equal order keys are
// ordered by id (id 1 below id 2) whatever the list order. Negative order keys draw below zero ones. An empty list leaves the surface. Repeating the call gives the
// same bits (nothing depends on the frame).
D8_EXTRA_TEST(Sq21OutscapeLaterDecalsDrawAboveEarlierOnesInAStableOrder) {
  const os::Rgb3 s{0.2, 0.4, 0.6};
  os::DecalLayer red;
  red.order = 1;
  red.id = 1;
  red.colour = {1, 0, 0};
  red.alpha = 0.5;
  os::DecalLayer blue;
  blue.order = 2;
  blue.id = 2;
  blue.colour = {0, 0, 1};
  blue.alpha = 0.25;
  Chk(SameRgb(os::ApplyDecals(s, {red, blue}), {0.45, 0.15, 0.475}, 1e-12), "red then blue gives (0.45, 0.15, 0.475)");
  Chk(SameRgb(os::ApplyDecals(s, {blue, red}), {0.45, 0.15, 0.475}, 1e-12), "the list order does not matter: blue listed first is still drawn second");
  os::DecalLayer redTop = red, blueBottom = blue;
  redTop.order = 3;
  blueBottom.order = 0;
  Chk(SameRgb(os::ApplyDecals(s, {redTop, blueBottom}), {0.575, 0.15, 0.35}, 1e-12), "with the keys swapped red is on top: (0.575, 0.15, 0.35)");
  os::DecalLayer opaqueRed = red, opaqueBlue = blue;
  opaqueRed.alpha = 1.0;
  opaqueBlue.alpha = 1.0;
  Chk(BitRgb(os::ApplyDecals(s, {opaqueRed, opaqueBlue}), opaqueBlue.colour), "an opaque later decal hides the earlier one");
  Chk(BitRgb(os::ApplyDecals(s, {opaqueBlue, opaqueRed}), opaqueBlue.colour), "even when listed first");
  os::DecalLayer green;
  green.order = -5;
  green.id = 3;
  green.colour = {0, 1, 0};
  green.alpha = 1.0;
  const os::Rgb3 ref = os::ApplyDecals(s, {green, red, blue});
  // by hand: green opaque (0,1,0); red at 0.5: (0.5, 0.5, 0); blue at 0.25: (0.375, 0.375, 0.25)
  Chk(SameRgb(ref, {0.375, 0.375, 0.25}, 1e-12), "three layers: green (order -5), red (1), blue (2) give (0.375, 0.375, 0.25)");
  const std::vector<os::DecalLayer> three = {green, red, blue};
  const int perms[6][3] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};
  for (const auto& p : perms) Chk(BitRgb(os::ApplyDecals(s, {three[p[0]], three[p[1]], three[p[2]]}), ref), "the permutation " + S(p[0]) + S(p[1]) + S(p[2]) + " gives the same bits");
  os::DecalLayer a = red, b = blue;
  a.order = b.order = 4;
  a.id = 1;
  b.id = 2;
  const os::Rgb3 tie = os::ApplyDecals(s, {a, b});
  Chk(SameRgb(tie, {0.45, 0.15, 0.475}, 1e-12) && BitRgb(tie, os::ApplyDecals(s, {b, a})), "equal order keys: id 2 draws above id 1, whatever the list order");
  Chk(BitRgb(os::ApplyDecals(s, {}), s), "no layers leave the surface");
  os::DecalLayer half = red;
  half.alpha = 1.0;
  half.opacity = 0.5;
  Chk(SameRgb(os::ApplyDecals(s, {half}), {0.6, 0.2, 0.3}, 1e-12), "a layer's opacity counts: red at opacity 0.5 over the surface gives (0.6, 0.2, 0.3)");
  half.opacity = 0.0;
  Chk(BitRgb(os::ApplyDecals(s, {half, blue}), os::ApplyDecals(s, {blue})), "a layer of opacity 0 changes nothing");
  os::DecalLayer over = red;
  over.alpha = 3.0;
  over.opacity = 2.0;
  Chk(BitRgb(os::ApplyDecals(s, {over}), red.colour), "alpha and opacity above 1 count as 1: the decal itself, not an extrapolation");
  over.alpha = kNaN;
  over.opacity = 1.0;
  Chk(BitRgb(os::ApplyDecals(s, {over, blue}), os::ApplyDecals(s, {blue})), "an unknown alpha counts as 0: the layer changes nothing");
  Chk(BitRgb(os::ApplyDecals(s, {red, blue}), os::ApplyDecals(s, {red, blue})), "calling again gives the same bits");
}
