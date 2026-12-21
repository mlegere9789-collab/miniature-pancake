// SQ15 mesh squad: shelling a planar solid into a hollow wall (D8-AUTOCAD-SOLID3D-0149, narrowed to inward shells of convex planar solids).
//
// Oracles (derived by hand before reading the implementation):
//  * a box a x b x c shelled inward by wall t with no opening has a closed cavity box (a - 2t)(b - 2t)(c - 2t); with one face removed the cavity
//    stops at the removed face's own plane, so the cavity is (a - 2t)(b - 2t)(c - t) for the top; the wall volume is the box minus the cavity;
//  * a regular triangular prism of inradius r (side 2 sqrt 3 r) and height H shelled by t has a cavity prism of inradius r - t and height H - 2t
//    (H - t with the top removed), cross-section area 3 sqrt 3 (r - t)^2;
//  * each kept face has a parallel inner face at distance exactly t (the wall thickness), found here by looking at the planes of the result;
//  * the volume is measured from the faces' own polygons with the divergence theorem written in this file.
#include <algorithm>
#include <cmath>
#include <set>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/boolean.h"
#include "dino8/kernel/brep.h"
#include "dino8/kernel/convex_hull.h"
#include "test_registry.h"

namespace {

using dino8::kernel::Brep;
using dino8::kernel::Point3d;
using dino8::kernel::ShellConvexPlanar;
using dino8::kernel::Vector3d;

const char* W(const char* fmt, double a = 0, double b = 0, double c = 0, double d = 0) {
  static char buf[8][300];
  static int slot = 0;
  slot = (slot + 1) % 8;
  std::snprintf(buf[slot], sizeof buf[slot], fmt, a, b, c, d);
  return buf[slot];
}

// Volume by the divergence theorem over the planar faces' polygons.
double PolyVolume(const Brep& b) {
  double v = 0;
  for (const auto& f : b.PlanarFaces()) {
    for (size_t i = 1; i + 1 < f.loop.size(); ++i) {
      const Point3d &p = f.loop[0], &q = f.loop[i], &r = f.loop[i + 1];
      v += (p.x * (q.y * r.z - q.z * r.y) - p.y * (q.x * r.z - q.z * r.x) + p.z * (q.x * r.y - q.y * r.x)) / 6.0;
    }
  }
  return v;
}

// Index of the face with the outward normal n (unit) whose polygon plane offset n.p is `offset`; -1 if none.
int FaceWithNormal(const Brep& b, Vector3d n, double offset) {
  const auto faces = b.PlanarFaces();
  for (size_t i = 0; i < faces.size(); ++i) {
    const Vector3d fn = faces[i].plane.zaxis;
    if ((fn - n).Length() < 1e-9 && std::abs(n * (faces[i].loop[0] - Point3d::Origin) - offset) < 1e-9) return static_cast<int>(i);
  }
  return -1;
}

// Plane signatures (unit normal rounded, offset rounded) of every face of the result.
std::multiset<std::vector<long long>> Planes(const Brep& b) {
  std::multiset<std::vector<long long>> out;
  for (const auto& f : b.PlanarFaces()) {
    const Vector3d n = f.plane.zaxis;
    const double off = n * (f.loop[0] - Point3d::Origin);
    out.insert({std::llround(n.x * 1e6), std::llround(n.y * 1e6), std::llround(n.z * 1e6), std::llround(off * 1e6)});
  }
  return out;
}
std::vector<long long> Sig(double nx, double ny, double nz, double off) { return {std::llround(nx * 1e6), std::llround(ny * 1e6), std::llround(nz * 1e6), std::llround(off * 1e6)}; }

template <typename F>
bool Throws(F&& f) {
  try {
    f();
  } catch (const std::invalid_argument&) {
    return true;
  }
  return false;
}

}  // namespace

// Clause list: (1) box 10 x 8 x 6 shelled by 1.5 with the top removed: volume 480 - 7 x 5 x 4.5 = 322.5, 5 kept faces twice plus 4 rim quads = 14 faces;
// (2) wall thickness: the inner copy of every kept face is parallel to it at distance 1.5 (planes x = 1.5 and 8.5, y = 1.5 and 6.5, z = 1.5 present with
// the cavity-facing normal) and the removed face's plane z = 6 holds the 4 rim quads; (3) no opening: closed cavity, volume 480 - 7 x 5 x 3 = 375, 12 faces;
// (4) top and bottom both removed: 270; (5) a triangular prism shelled by 0.4 with the top removed has the cavity prism of inradius r - t; (6) the inward
// offset is refused at or beyond the half thickness of the thinnest direction (closed shell, t = 3 for the 6 high box) and accepted just below (t = 2.9: volume 480
// - 4.2 x 2.2 x 0.2), zero, negative, NaN thickness and an out-of-range removed face are refused; (7) negative control: the opening really is open (the volume
// of the open-top shell is larger than the closed one by the cavity column 7 x 5 x 1.5).
D8_EXTRA_TEST(Sq15ShellOffsetsEveryFaceInwardAndOpensTheRemovedFaces) {
  const Brep box = Brep::Box(0, 0, 0, 10, 8, 6);
  const Brep boxw = Brep::BoxWelded(0, 0, 0, 10, 8, 6);
  const double t = 1.5;
  const int top = FaceWithNormal(boxw, Vector3d(0, 0, 1), 6.0), bottom = FaceWithNormal(boxw, Vector3d(0, 0, -1), 0.0);
  d8test::Check(top >= 0 && bottom >= 0 && top != bottom, "fixture: the top and bottom faces of the welded box are found by their normals");
  d8test::Check(std::abs(PolyVolume(boxw) - 480.0) < 1e-9, "fixture: the box has volume 10 x 8 x 6 = 480");
  // (1), (2)
  {
    const Brep shell = ShellConvexPlanar(boxw, {top}, t);
    const double cavity = 7.0 * 5.0 * 4.5;
    d8test::Check(std::abs(PolyVolume(shell) - (480.0 - cavity)) < 1e-9, W("open-top shell volume 480 - 7 x 5 x 4.5 = 322.5 (got %.6f)", PolyVolume(shell)));
    d8test::Check(shell.FaceCount() == 14, W("open-top shell has 5 x 2 + 4 rim quads = 14 faces (got %.0f)", shell.FaceCount()));
    const auto planes = Planes(shell);
    // outer planes
    bool outer = planes.count(Sig(1, 0, 0, 10)) == 1 && planes.count(Sig(-1, 0, 0, 0)) == 1 && planes.count(Sig(0, 1, 0, 8)) == 1 && planes.count(Sig(0, -1, 0, 0)) == 1 &&
                 planes.count(Sig(0, 0, -1, 0)) == 1;
    // inner copies face the cavity (reversed normals) at distance t from the outer ones
    bool inner = planes.count(Sig(-1, 0, 0, -8.5)) == 1 && planes.count(Sig(1, 0, 0, 1.5)) == 1 && planes.count(Sig(0, -1, 0, -6.5)) == 1 && planes.count(Sig(0, 1, 0, 1.5)) == 1 &&
                 planes.count(Sig(0, 0, 1, 1.5)) == 1;
    d8test::Check(outer, "open-top shell: the five outer planes x = 10 and 0, y = 8 and 0, z = 0 are present once each");
    d8test::Check(inner, "open-top shell: the inner planes x = 8.5 and 1.5, y = 6.5 and 1.5, z = 1.5 face the cavity, exactly 1.5 inside");
    d8test::Check(planes.count(Sig(0, 0, 1, 6)) == 4, "open-top shell: the 4 rim quads lie in the removed face's plane z = 6 (the top itself is gone)");
  }
  // (3)
  {
    const Brep closed = ShellConvexPlanar(boxw, {}, t);
    d8test::Check(std::abs(PolyVolume(closed) - (480.0 - 7.0 * 5.0 * 3.0)) < 1e-9 && closed.FaceCount() == 12, W("closed shell: volume 375, 12 faces (got %.6f, %.0f)", PolyVolume(closed), closed.FaceCount()));
    const Brep open = ShellConvexPlanar(boxw, {top}, t);
    d8test::Check(PolyVolume(open) < PolyVolume(closed) + 1e-9 && std::abs(PolyVolume(closed) - PolyVolume(open) - 7.0 * 5.0 * 1.5) < 1e-9,
                  "negative control: opening the top frees the cavity column 7 x 5 x 1.5 (closed shell is heavier by exactly that)");
  }
  // (4)
  {
    const Brep tube = ShellConvexPlanar(boxw, {top, bottom}, t);
    d8test::Check(std::abs(PolyVolume(tube) - (480.0 - 7.0 * 5.0 * 6.0)) < 1e-9, W("top and bottom removed: 480 - 7 x 5 x 6 = 270 (got %.6f)", PolyVolume(tube)));
  }
  // (5) triangular prism, inradius 1, height 4, wall 0.4, top removed.
  {
    const double r = 1.0, H = 4.0, th = 0.4;
    const double R = 2.0 * r;  // circumradius of an equilateral triangle is twice its inradius
    std::vector<Point3d> pts;
    for (int k = 0; k < 3; ++k) {
      const double a = 2.0 * 3.14159265358979323846 * k / 3.0 + 3.14159265358979323846 / 2.0;
      pts.push_back(Point3d(R * std::cos(a), R * std::sin(a), 0.0));
      pts.push_back(Point3d(R * std::cos(a), R * std::sin(a), H));
    }
    const Brep prism = dino8::kernel::ExactConvexHull(pts);
    const double area = 3.0 * std::sqrt(3.0) * r * r;
    d8test::Check(std::abs(PolyVolume(prism) - area * H) < 1e-9, W("fixture: prism volume 3 sqrt 3 r^2 H = %.6f", area * H));
    const int ptop = FaceWithNormal(prism, Vector3d(0, 0, 1), H);
    d8test::Check(ptop >= 0, "fixture: the prism's top face is found");
    const Brep shell = ShellConvexPlanar(prism, {ptop}, th);
    const double cavity = 3.0 * std::sqrt(3.0) * (r - th) * (r - th) * (H - th);
    d8test::Check(std::abs(PolyVolume(shell) - (area * H - cavity)) < 1e-9, W("triangular prism shell: volume %.6f (closed form %.6f)", PolyVolume(shell), area * H - cavity));
    d8test::Check(shell.FaceCount() == 4 * 2 + 3, W("triangular prism shell: 4 kept faces twice + 3 rim quads = 11 faces (got %.0f)", shell.FaceCount()));
  }
  // (6)
  {
    d8test::Check(Throws([&] { ShellConvexPlanar(boxw, {}, 3.0); }), "closed shell with the wall at half the 6 unit thickness is refused");
    const Brep thin = ShellConvexPlanar(boxw, {}, 2.9);
    d8test::Check(std::abs(PolyVolume(thin) - (480.0 - 4.2 * 2.2 * 0.2)) < 1e-9, W("closed shell with wall 2.9: volume 480 - 4.2 x 2.2 x 0.2 (got %.6f)", PolyVolume(thin)));
    d8test::Check(Throws([&] { ShellConvexPlanar(boxw, {top}, 0.0); }) && Throws([&] { ShellConvexPlanar(boxw, {top}, -1.0); }) && Throws([&] { ShellConvexPlanar(boxw, {top}, std::nan("")); }),
                  "wall thickness 0, negative or NaN is refused");
    d8test::Check(Throws([&] { ShellConvexPlanar(boxw, {17}, t); }) && Throws([&] { ShellConvexPlanar(boxw, {-1}, t); }), "a removed face index out of range is refused");
  }
  (void)box;
}
