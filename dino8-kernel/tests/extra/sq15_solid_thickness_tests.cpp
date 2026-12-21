// SQ15 mesh squad: the thickness property of 2D objects (D8-AUTOCAD-SOLID3D-0142, narrowed to the geometry of the swept wall).
// Oracles: the lateral area of a swept wall is (curve length) x (thickness) when the sweep is perpendicular to the curve's plane (circle 2 pi r h, arc
// r theta h, line L h, closed polyline perimeter x h) and also for a line swept along a direction perpendicular to it; the wall's extent along the frame's
// Z axis is [0, h] for a positive thickness and [-h, 0] for a negative one; for a frame tilted about X by 30 degrees (Z axis (0, -sin 30, cos 30)) a circle
// of radius 1 in the frame's XY plane swept by 2 spans y in [-cos 30 - 2 sin 30, cos 30] and z in [-sin 30, sin 30 + 2 cos 30] (derived from
// the circle (cos t, sin t cos 30, sin t sin 30) plus the sweep).
#include <cmath>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/brep.h"
#include "dino8/kernel/curve.h"
#include "dino8/kernel/mesh_sq15.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;

const char* W(const char* fmt, double a = 0, double b = 0, double c = 0, double d = 0) {
  static char buf[8][300];
  static int slot = 0;
  slot = (slot + 1) % 8;
  std::snprintf(buf[slot], sizeof buf[slot], fmt, a, b, c, d);
  return buf[slot];
}

NurbsCurve FromOn(const ON_Curve& c) {
  ON_NurbsCurve nc;
  c.GetNurbForm(nc);
  NurbsCurve out;
  out.raw() = nc;
  return out;
}

ON_BoundingBox Tight(const Brep& b) {
  ON_BoundingBox box;
  b.raw().GetTightBoundingBox(box);
  return box;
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

constexpr double kPi = 3.14159265358979323846;

}  // namespace

// Clause list: (1) a circle of radius 2 with thickness 5 is a wall of area 2 pi r h = 20 pi spanning z 0 to 5, and it is open (not a solid); (2) a negative thickness
// -5 goes downward: z -5 to 0, same area; (3) a line of length 4 with thickness 3: area 12, box x 0..4, z 0..3; (4) a quarter arc of radius 3 with thickness 2: area
// 3 pi, box x 0..3, y 0..3, z 0..2; (5) a closed square polyline of side 2 with thickness 1.5: area 8 x 1.5 = 12, box z 0..1.5; (6) the frame decides the direction: a
// tilted frame sweeps along its own Z axis, a unit circle in its XY plane with thickness 2 gives the box derived in the header and area 2 pi x 2; (7) zero,
// NaN or infinite thickness and a frame with a zero Z axis are refused.
D8_EXTRA_TEST(Sq15ThicknessSweepsA2dObjectAlongTheFrameZAxis) {
  const ON_Plane wcs = ON_Plane::World_xy;
  {
    const NurbsCurve circle = FromOn(ON_ArcCurve(ON_Circle(wcs, 2.0)));
    const Brep up = ExtrudeWithThickness(circle, wcs, 5.0);
    const ON_BoundingBox b = Tight(up);
    d8test::Check(std::abs(up.Area() - 20.0 * kPi) < 1e-5, W("circle r 2, thickness 5: wall area 20 pi = %.5f (got %.5f)", 20.0 * kPi, up.Area()));
    d8test::Check(std::abs(b.m_min.z - 0.0) < 1e-6 && std::abs(b.m_max.z - 5.0) < 1e-6 && std::abs(b.m_max.x - 2.0) < 1e-6 && std::abs(b.m_min.y + 2.0) < 1e-6,
                  W("circle r 2, thickness 5: box z 0..5, x and y +-2 (got z %.4f..%.4f)", b.m_min.z, b.m_max.z));
    d8test::Check(!up.raw().IsSolid(), "the wall is open: no end caps, not a solid");
    const Brep down = ExtrudeWithThickness(circle, wcs, -5.0);
    const ON_BoundingBox d = Tight(down);
    d8test::Check(std::abs(down.Area() - 20.0 * kPi) < 1e-5 && std::abs(d.m_min.z + 5.0) < 1e-6 && std::abs(d.m_max.z) < 1e-6, W("circle r 2, thickness -5: area 20 pi and box z -5..0 (got %.4f..%.4f)", d.m_min.z, d.m_max.z));
  }
  {
    const NurbsCurve line = FromOn(ON_LineCurve(ON_3dPoint(0, 0, 0), ON_3dPoint(4, 0, 0)));
    const Brep w = ExtrudeWithThickness(line, wcs, 3.0);
    const ON_BoundingBox b = Tight(w);
    d8test::Check(std::abs(w.Area() - 12.0) < 1e-6 && std::abs(b.m_max.x - 4.0) < 1e-6 && std::abs(b.m_min.z) < 1e-6 && std::abs(b.m_max.z - 3.0) < 1e-6 && std::abs(b.m_max.y) < 1e-6 && std::abs(b.m_min.y) < 1e-6,
                  W("line of 4, thickness 3: area 12, box x 0..4, y 0, z 0..3 (got area %.5f)", w.Area()));
  }
  {
    ON_Arc arc(ON_Circle(wcs, 3.0), ON_Interval(0.0, kPi / 2.0));
    const NurbsCurve c = FromOn(ON_ArcCurve(arc));
    const Brep w = ExtrudeWithThickness(c, wcs, 2.0);
    const ON_BoundingBox b = Tight(w);
    d8test::Check(std::abs(w.Area() - 3.0 * kPi) < 1e-5 && std::abs(b.m_max.x - 3.0) < 1e-6 && std::abs(b.m_max.y - 3.0) < 1e-6 && std::abs(b.m_min.x) < 1e-6 && std::abs(b.m_min.y) < 1e-6 && std::abs(b.m_max.z - 2.0) < 1e-6,
                  W("quarter arc r 3, thickness 2: area 3 pi = %.5f (got %.5f), box 0..3 x 0..3 x 0..2", 3.0 * kPi, w.Area()));
  }
  {
    ON_Polyline pl;
    pl.Append(ON_3dPoint(0, 0, 0));
    pl.Append(ON_3dPoint(2, 0, 0));
    pl.Append(ON_3dPoint(2, 2, 0));
    pl.Append(ON_3dPoint(0, 2, 0));
    pl.Append(ON_3dPoint(0, 0, 0));
    const NurbsCurve c = FromOn(ON_PolylineCurve(pl));
    const Brep w = ExtrudeWithThickness(c, wcs, 1.5);
    const ON_BoundingBox b = Tight(w);
    d8test::Check(std::abs(w.Area() - 12.0) < 1e-6 && std::abs(b.m_max.z - 1.5) < 1e-6 && std::abs(b.m_min.z) < 1e-6 && !w.raw().IsSolid(), W("square polyline side 2, thickness 1.5: wall area 12, open, z 0..1.5 (got area %.5f)", w.Area()));
  }
  {
    // frame tilted about X by 30 degrees.
    const double c30 = std::cos(kPi / 6.0), s30 = 0.5;
    ON_Plane ucs(ON_3dPoint(0, 0, 0), ON_3dVector(1, 0, 0), ON_3dVector(0, c30, s30));
    const NurbsCurve circle = FromOn(ON_ArcCurve(ON_Circle(ucs, 1.0)));
    const Brep w = ExtrudeWithThickness(circle, ucs, 2.0);
    const ON_BoundingBox b = Tight(w);
    d8test::Check(std::abs(w.Area() - 4.0 * kPi) < 1e-5, W("circle swept along the tilted frame's Z axis: area 2 pi r h = %.5f (got %.5f)", 4.0 * kPi, w.Area()));
    d8test::Check(std::abs(b.m_min.y - (-c30 - 2.0 * s30)) < 1e-4 && std::abs(b.m_max.y - c30) < 1e-4 && std::abs(b.m_min.z + s30) < 1e-4 && std::abs(b.m_max.z - (s30 + 2.0 * c30)) < 1e-4,
                  W("tilted frame: y in [-1.866, 0.866], z in [-0.5, 2.232] (got y %.4f..%.4f, z %.4f..%.4f)", b.m_min.y, b.m_max.y, b.m_min.z, b.m_max.z));
    // a line along X swept perpendicular to it by the tilted frame: area 4 x 3 whatever the tilt, top edge at 3 (0, -sin 30, cos 30).
    const NurbsCurve line = FromOn(ON_LineCurve(ON_3dPoint(0, 0, 0), ON_3dPoint(4, 0, 0)));
    const Brep lw = ExtrudeWithThickness(line, ucs, 3.0);
    const ON_BoundingBox lb = Tight(lw);
    d8test::Check(std::abs(lw.Area() - 12.0) < 1e-6 && std::abs(lb.m_min.y + 3.0 * s30) < 1e-6 && std::abs(lb.m_max.z - 3.0 * c30) < 1e-6, W("line swept by the tilted frame: area 12, y down to -1.5, z up to 2.598 (got y %.4f z %.4f)", lb.m_min.y, lb.m_max.z));
  }
  {
    const NurbsCurve line = FromOn(ON_LineCurve(ON_3dPoint(0, 0, 0), ON_3dPoint(4, 0, 0)));
    ON_Plane flat = ON_Plane::World_xy;
    flat.zaxis = ON_3dVector(0, 0, 0);
    d8test::Check(Throws([&] { ExtrudeWithThickness(line, wcs, 0.0); }) && Throws([&] { ExtrudeWithThickness(line, wcs, std::nan("")); }) &&
                      Throws([&] { ExtrudeWithThickness(line, wcs, INFINITY); }) && Throws([&] { ExtrudeWithThickness(line, flat, 1.0); }),
                  "thickness 0, NaN or infinite, and a frame with no Z axis are refused");
  }
}
