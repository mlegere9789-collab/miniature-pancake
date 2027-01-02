// SQ15 mesh squad: press and pull (D8-AUTOCAD-SOLID3D-0013, narrowed to the geometry of the result: extruding a closed planar profile and pushing or pulling a planar face
// of a solid, repeatedly). Oracles: a prism has volume (profile area) x (height); pushing a planar face of area A out by d adds the slab A d; pulling it in by d removes A d (as long
// as d is less than the depth of the solid there); the volumes are summed from the faces' own polygons (divergence theorem written here), and the prism of an extruded profile from
// the triple products of its tessellation.
#include <cmath>
#include <set>
#include <string>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/boolean.h"
#include "dino8/kernel/brep.h"
#include "dino8/kernel/convex_hull.h"
#include "dino8/kernel/curve.h"
#include "sq10_mesh_support.h"
#include "test_registry.h"

namespace {

using dino8::kernel::Brep;
using dino8::kernel::Point3d;
using dino8::kernel::Vector3d;

const char* W(const char* fmt, double a = 0, double b = 0, double c = 0, double d = 0) { return sq10::W(fmt, a, b, c, d); }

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

int FaceWithNormal(const Brep& b, Vector3d n, double offset) {
  const auto faces = b.PlanarFaces();
  for (size_t i = 0; i < faces.size(); ++i) {
    const Vector3d fn = faces[i].plane.zaxis;
    if ((fn - n).Length() < 1e-9 && std::abs(n * (faces[i].loop[0] - Point3d::Origin) - offset) < 1e-9) return static_cast<int>(i);
  }
  return -1;
}

double MaxZ(const Brep& b) {
  double z = -1e300;
  for (const auto& f : b.PlanarFaces())
    for (const Point3d& p : f.loop) z = std::max(z, p.z);
  return z;
}

template <typename F>
bool ThrowsWith(F&& f, const char* what) {
  try {
    f();
  } catch (const std::invalid_argument& e) {
    return std::string(e.what()).find(what) != std::string::npos;
  }
  return false;
}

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

// Clause list: (1) a closed planar profile extruded by h is a closed solid of volume area x h (L shape of area 6 by 2.5: 15; square 2 by 3: 12) and a negative direction gives the same
// volume below the profile plane; (2) pushing the top of a 4 x 3 x 2 box out by 5 gives 84, 10 faces and the new top at z = 7; (3) pulling it in by 1 gives 12, 6 faces and the top at z = 1;
// (4) repeating: a push of 2 then of 3 on the new top equals one push of 5 (84); a push of 5 followed by a pull of 4 equals a push of 1 (volume 36); (5) on a non-box solid (a regular
// triangular prism of inradius 1, height 4) a side face of area 2 sqrt 3 x 4 pushed by 0.5 adds 4 sqrt 3 = 6.928; (6) pulling a side face of the triangular prism by 0.3 removes the trapezoid slab 4 (2 sqrt 3 d - d^2 / sqrt 3), its neighbours being oblique; (7) the first face of a box and the triangular caps of the prism (three corners) can be pushed and pulled; (8) a zero or non-finite distance and a face index out of range are
// refused, and so is a pull deeper than the solid.
D8_EXTRA_TEST(Sq15PressPullExtrudesProfilesAndMovesPlanarFaces) {
  using dino8::kernel::NurbsCurve;
  {
    ON_Polyline pl;
    const double L[7][2] = {{0, 0}, {4, 0}, {4, 1}, {1, 1}, {1, 3}, {0, 3}, {0, 0}};
    for (const auto& q : L) pl.Append(ON_3dPoint(q[0], q[1], 0));
    ON_NurbsCurve nc;
    ON_PolylineCurve(pl).GetNurbForm(nc);
    NurbsCurve prof;
    prof.raw() = nc;
    const Brep up = Brep::Extrude(prof, Vector3d(0, 0, 2.5), true);
    const auto m = up.TessellateToClosedMesh(24, 1);
    d8test::Check(std::abs(sq10::SignedVolume(m) - 15.0) < 1e-4, W("L profile (area 6) extruded by 2.5: volume 15 (got %.6f)", sq10::SignedVolume(m)));
    const Brep down = Brep::Extrude(prof, Vector3d(0, 0, -2.5), true);
    const auto md = down.TessellateToClosedMesh(24, 1);
    d8test::Check(std::abs(sq10::SignedVolume(md) - 15.0) < 1e-4, W("the same profile extruded downward by 2.5: volume 15 (got %.6f)", sq10::SignedVolume(md)));
  }
  const Brep box = Brep::BoxWelded(0, 0, 0, 4, 3, 2);
  const int top = FaceWithNormal(box, Vector3d(0, 0, 1), 2.0);
  d8test::Check(top >= 0 && std::abs(PolyVolume(box) - 24.0) < 1e-12, "fixture: box 4 x 3 x 2 with its top face found");
  {
    const Brep pushed = dino8::kernel::PushPullFace(box, top, 5.0);
    d8test::Check(std::abs(PolyVolume(pushed) - 84.0) < 1e-9 && pushed.FaceCount() == 10 && std::abs(MaxZ(pushed) - 7.0) < 1e-9, W("push the top by 5: volume 84, 10 faces, top at z = 7 (got %.6f, %.0f faces)", PolyVolume(pushed), pushed.FaceCount()));
    const Brep pulled = dino8::kernel::PushPullFace(box, top, -1.0);
    d8test::Check(std::abs(PolyVolume(pulled) - 12.0) < 1e-9 && pulled.FaceCount() == 6 && std::abs(MaxZ(pulled) - 1.0) < 1e-9, W("pull the top by 1: volume 12, 6 faces, top at z = 1 (got %.6f, %.0f faces)", PolyVolume(pulled), pulled.FaceCount()));
    const int top2 = FaceWithNormal(dino8::kernel::PushPullFace(box, top, 2.0), Vector3d(0, 0, 1), 4.0);
    d8test::Check(top2 >= 0, "the first push of 2 leaves a top face at z = 4");
    const Brep twice = dino8::kernel::PushPullFace(dino8::kernel::PushPullFace(box, top, 2.0), top2, 3.0);
    d8test::Check(std::abs(PolyVolume(twice) - 84.0) < 1e-9 && std::abs(MaxZ(twice) - 7.0) < 1e-9, "push 2 then 3 on the new top equals one push of 5: volume 84, top at z = 7");
    const int top5 = FaceWithNormal(pushed, Vector3d(0, 0, 1), 7.0);
    const Brep back = dino8::kernel::PushPullFace(pushed, top5, -4.0);
    d8test::Check(top5 >= 0 && std::abs(PolyVolume(back) - 36.0) < 1e-9 && std::abs(MaxZ(back) - 3.0) < 1e-9 && back.FaceCount() == 10, "push 5 then pull 4 on the new top equals a push of 1: volume 36, top z = 3");
  }
  {
    const double R = 2.0, H = 4.0;
    std::vector<Point3d> pts;
    for (int k = 0; k < 3; ++k) {
      const double a = 2.0 * 3.14159265358979323846 * k / 3.0 + 3.14159265358979323846 / 2.0;
      pts.push_back(Point3d(R * std::cos(a), R * std::sin(a), 0.0));
      pts.push_back(Point3d(R * std::cos(a), R * std::sin(a), H));
    }
    const Brep prism = dino8::kernel::ExactConvexHull(pts);
    // the side face with outward normal (1, 0, 0)... the vertex at 90 degrees is (0, 2), the other two at 210 and 330: the face opposite the vertex (0, 2) has normal (0, -1, 0) at y = -1.
    const int side = FaceWithNormal(prism, Vector3d(0, -1, 0), 1.0);
    d8test::Check(side >= 0, "fixture: the triangular prism's side face with normal (0, -1, 0) at distance 1 is found");
    const Brep pushed = dino8::kernel::PushPullFace(prism, side, 0.5);
    const double area = 2.0 * std::sqrt(3.0) * H;
    d8test::Check(std::abs(PolyVolume(pushed) - (3.0 * std::sqrt(3.0) * 1.0 * H + area * 0.5)) < 1e-9, W("triangular prism side face pushed by 0.5: volume + 4 sqrt 3 = %.6f (got %.6f)", 3.0 * std::sqrt(3.0) * H + area * 0.5, PolyVolume(pushed)));
  }
  {
    // pulling a side face of the triangular prism (oblique neighbours at 60 degrees) removes the trapezoid slab, not the rectangle: the width of the section at height y above the
    // pulled face is 2 sqrt 3 - 2 y / sqrt 3, so the area removed is 2 sqrt 3 d - d^2 / sqrt 3 and the volume removed is 4 times that: d = 0.3 gives 3.949 (the rectangle slab 4 x 2 sqrt 3 x 0.3 = 4.157 is not the answer).
    const double R = 2.0, H = 4.0;
    std::vector<Point3d> pts;
    for (int k = 0; k < 3; ++k) {
      const double a = 2.0 * 3.14159265358979323846 * k / 3.0 + 3.14159265358979323846 / 2.0;
      pts.push_back(Point3d(R * std::cos(a), R * std::sin(a), 0.0));
      pts.push_back(Point3d(R * std::cos(a), R * std::sin(a), H));
    }
    const Brep prism = dino8::kernel::ExactConvexHull(pts);
    const int side = FaceWithNormal(prism, Vector3d(0, -1, 0), 1.0);
    const double d = 0.3;
    const double removed = H * (2.0 * std::sqrt(3.0) * d - d * d / std::sqrt(3.0));
    const Brep pulled = dino8::kernel::PushPullFace(prism, side, -d);
    d8test::Check(side >= 0 && std::abs(PolyVolume(pulled) - (3.0 * std::sqrt(3.0) * H - removed)) < 1e-9, W("triangular prism side pulled by 0.3: volume %.6f (closed form, trapezoid slab)", 3.0 * std::sqrt(3.0) * H - removed));
    const int moved = FaceWithNormal(pulled, Vector3d(0, -1, 0), 1.0 - d);
    d8test::Check(moved >= 0, "the pulled face now lies on the plane y = -(1 - 0.3)");
  }
  {
    // the first face of the solid (index 0, whatever its direction) and the triangular caps of the prism (faces of 3 corners): a push adds the slab face area x distance, a pull removes it.
    const auto faces = box.PlanarFaces();
    double area0 = 0;
    for (size_t i = 1; i + 1 < faces[0].loop.size(); ++i) area0 += 0.5 * ON_CrossProduct(faces[0].loop[i] - faces[0].loop[0], faces[0].loop[i + 1] - faces[0].loop[0]).Length();
    const Brep up0 = dino8::kernel::PushPullFace(box, 0, 1.0), dn0 = dino8::kernel::PushPullFace(box, 0, -0.5);
    d8test::Check(area0 > 0 && std::abs(PolyVolume(up0) - (24.0 + area0 * 1.0)) < 1e-9 && std::abs(PolyVolume(dn0) - (24.0 - area0 * 0.5)) < 1e-9,
                  W("face 0 (area %.1f): pushed by 1 adds its area, pulled by 0.5 removes half of it (volumes %.6f and %.6f)", area0, PolyVolume(up0), PolyVolume(dn0)));
    const double R = 2.0, H = 4.0;
    std::vector<Point3d> pts;
    for (int k = 0; k < 3; ++k) {
      const double a = 2.0 * 3.14159265358979323846 * k / 3.0 + 3.14159265358979323846 / 2.0;
      pts.push_back(Point3d(R * std::cos(a), R * std::sin(a), 0.0));
      pts.push_back(Point3d(R * std::cos(a), R * std::sin(a), H));
    }
    const Brep prism = dino8::kernel::ExactConvexHull(pts);
    const int cap = FaceWithNormal(prism, Vector3d(0, 0, 1), H);
    const double cap_area = 3.0 * std::sqrt(3.0), whole = cap_area * H;
    d8test::Check(cap >= 0 && prism.PlanarFaces()[static_cast<size_t>(cap)].loop.size() == 3 && std::abs(PolyVolume(dino8::kernel::PushPullFace(prism, cap, 1.0)) - (whole + cap_area)) < 1e-9 &&
                      std::abs(PolyVolume(dino8::kernel::PushPullFace(prism, cap, -1.0)) - (whole - cap_area)) < 1e-9,
                  "the triangular cap (3 corners) of the prism pushed by 1 adds 3 sqrt 3 and pulled by 1 removes it");
  }
  d8test::Check(ThrowsWith([&] { dino8::kernel::PushPullFace(box, top, 0.0); }, "nonzero, finite") && ThrowsWith([&] { dino8::kernel::PushPullFace(box, top, std::nan("")); }, "nonzero, finite") &&
                    ThrowsWith([&] { dino8::kernel::PushPullFace(box, top, INFINITY); }, "nonzero, finite"),
                "a zero, NaN or infinite distance is refused with the reason 'nonzero, finite'");
  d8test::Check(ThrowsWith([&] { dino8::kernel::PushPullFace(box, 99, 1.0); }, "out of range") && ThrowsWith([&] { dino8::kernel::PushPullFace(box, 6, 1.0); }, "out of range") &&
                    ThrowsWith([&] { dino8::kernel::PushPullFace(box, -1, 1.0); }, "out of range"),
                "a face index out of range (-1, 6 = the face count, 99) is refused");
  d8test::Check(Throws([&] { dino8::kernel::PushPullFace(box, top, -3.0); }), "a pull of 3 on the 2 high box (deeper than the solid) is refused");
}
