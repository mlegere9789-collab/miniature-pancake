// SQ22 r2: extra assertions for rows that the mutation gate found weakly covered: the grid-line tolerance of the face-division row, the stale-output clearing of the Bezier
// decomposition of a surface, and the oblique neighbours of press and pull. Expected values are derived in the comment above each test.
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/boolean.h"
#include "dino8/kernel/brep.h"
#include "dino8/kernel/convex_hull.h"
#include "dino8/kernel/sq21_bim_site.h"
#include "dino8/kernel/surface.h"
#include "test_registry.h"

namespace {
using dino8::kernel::Brep;
using dino8::kernel::NurbsSurface;
using dino8::kernel::Point3d;
using dino8::kernel::Result;
using dino8::kernel::Vector3d;
using namespace dino8::kernel::sq21;

double PolyVolume22(const Brep& b) {
  double v = 0;
  for (const auto& f : b.PlanarFaces())
    for (size_t i = 1; i + 1 < f.loop.size(); ++i) {
      const Point3d &p = f.loop[0], &q = f.loop[i], &r = f.loop[i + 1];
      v += (p.x * (q.y * r.z - q.z * r.y) - p.y * (q.x * r.z - q.z * r.x) + p.z * (q.x * r.y - q.y * r.x)) / 6.0;
    }
  return v;
}

int FaceWithNormal22(const Brep& b, Vector3d n, double offset) {
  const auto faces = b.PlanarFaces();
  for (size_t i = 0; i < faces.size(); ++i)
    if ((faces[i].plane.zaxis - n).Length() < 1e-9 && std::abs(n * (faces[i].loop[0] - Point3d::Origin) - offset) < 1e-9) return static_cast<int>(i);
  return -1;
}
}  // namespace

// D8-REVIT-MASS-0010 (the end tolerance of a distance grid). Statement: a rectangular face is divided into a grid along each side by a fixed number of divisions or a
// fixed distance, the distance grid starting at the beginning, the middle or the end of the side.
// Oracle: the lines of a distance grid are the multiples k d (from the beginning) that do not pass the end of the side; their count is floor(L/d) + 1 in exact arithmetic.
// (1) A spacing a hair longer than the side (L = 10, d = 10.000005, five millionths over) leaves ONE line: the beginning 0, the end 10 or the middle 5 (a multiple of the
// spacing must not be moved back onto the border when it lies outside it by more than rounding noise). (2) A long side whose last line lies on the border only up to
// rounding: L = 4096.4 with d = 1.1 has 3724 whole steps (4096.4 = 3724 x 1.1 in decimal) and so 3725 lines, first 0 and last exactly 4096.4 (the double product 3724 * 1.1 is
// a few 1e-13 above 4096.4, so the border must absorb noise that grows with the length of the side). From the end the same grid mirrored: first exactly 0, last 4096.4.
D8_EXTRA_TEST(Sq22R2DistanceGridKeepsTheBorderLineOfALongSideAndDropsALineJustBeyondIt) {
  AxisDivision d;
  d.mode = DivideMode::Distance;
  d.value = 10.000005;
  d.justify = Justify::Beginning;
  const std::vector<double> b = GridLines(10.0, d);
  d8test::Check(b.size() == 1 && b[0] == 0.0, "distance 10.000005 on a side of 10, from the beginning: the single line 0 (no line moved onto the border)");
  d.justify = Justify::End;
  const std::vector<double> e = GridLines(10.0, d);
  d8test::Check(e.size() == 1 && e[0] == 10.0, "the same from the end: the single line 10");
  d.justify = Justify::Center;
  const std::vector<double> c = GridLines(10.0, d);
  d8test::Check(c.size() == 1 && c[0] == 5.0, "the same from the middle: the single line 5");
  d.value = 1.1;
  d.justify = Justify::Beginning;
  const std::vector<double> lb = GridLines(4096.4, d);
  bool exact = lb.size() == 3725;
  for (size_t k = 0; k + 1 < lb.size() && exact; ++k) exact = std::fabs(lb[k] - 1.1 * static_cast<double>(k)) < 1e-9;
  d8test::Check(exact && lb.front() == 0.0 && lb.back() == 4096.4, "4096.4 in steps of 1.1 from the beginning: 3725 lines k x 1.1, the last exactly on the border");
  d.justify = Justify::End;
  const std::vector<double> le = GridLines(4096.4, d);
  bool mirrored = le.size() == 3725;
  for (size_t k = 0; k < le.size() && mirrored; ++k) mirrored = std::fabs(le[le.size() - 1 - k] - (4096.4 - 1.1 * static_cast<double>(k))) < 1e-9;
  d8test::Check(mirrored && le.front() == 0.0 && le.back() == 4096.4, "from the end: 3725 lines 4096.4 - k x 1.1, the first exactly 0 (noise does not drop it)");
  d.justify = Justify::Center;
  d.value = 1.1;
  const std::vector<double> lc = GridLines(4096.4, d);
  // lines at 2048.2 + k 1.1 and 2048.2 - k 1.1 inside the side: 2048.2 / 1.1 = 1862 whole steps each way, so 1 + 2 x 1862 = 3725 lines, symmetric about the middle
  bool sym = lc.size() == 3725;
  for (size_t k = 0; k < lc.size() && sym; ++k) sym = std::fabs(lc[k] + lc[lc.size() - 1 - k] - 4096.4) < 1e-9;
  d8test::Check(sym && std::fabs(lc[lc.size() / 2] - 2048.2) < 1e-9 && std::fabs(lc.front() - 0.0) < 1e-9 && std::fabs(lc.back() - 4096.4) < 1e-9, "from the middle: 3725 lines symmetric about 2048.2, the outermost on the two borders");
}

// D8-RHINO-SURF-0008 (stale output). Statement: convert a NURBS curve or surface into Bezier spans without changing its shape. Oracle: the result of a call is
// exactly the list of patches of THAT surface, whatever the list held before: a 4 x 3 span bicubic (7 x 6 control points) gives 12 patches also when the list passed in
// already holds five unrelated entries, and a single-span surface gives one patch (not one plus the old entries) and reports that nothing changed. Every patch is a
// 4 x 4 single-span bicubic whose domain is its own span cell (the knots are uniform 0..4 and 0..3, so the cell of patch (ui, vi) is [ui, ui + 1] x [vi, vi + 1]).
D8_EXTRA_TEST(Sq22R2DecomposeToBeziersReplacesWhateverTheOutputListHeld) {
  std::vector<Point3d> grid;
  const int nu = 7, nv = 6;
  for (int i = 0; i < nu; ++i)
    for (int j = 0; j < nv; ++j) grid.push_back(Point3d(1.5 * i, 2.0 * j, std::sin(0.9 * i) * std::cos(0.7 * j) + 0.1 * i * j));
  const NurbsSurface s = NurbsSurface::FromControlGrid(grid, nu, nv, 3, 3);
  std::vector<NurbsSurface> patches(5, s);
  d8test::Check(s.DecomposeToBeziers(patches) == Result::Ok && patches.size() == 12, "stale list of five: the decomposition gives exactly 12 patches, not 17");
  bool cells = patches.size() == 12;
  const auto du = s.Domain(0), dv = s.Domain(1);
  // the spans are the distinct interior knots: the domain divided into 4 and 3 cells of equal width (uniform clamped knots from FromControlGrid)
  const double wu = (du.max - du.min) / 4.0, wv = (dv.max - dv.min) / 3.0;
  for (size_t k = 0; k < patches.size() && cells; ++k) {
    const size_t ui = k % 4, vi = k / 4;
    const auto pu = patches[k].Domain(0), pv = patches[k].Domain(1);
    cells = patches[k].CVCountU() == 4 && patches[k].CVCountV() == 4 && std::fabs(pu.min - (du.min + wu * static_cast<double>(ui))) < 1e-9 && std::fabs(pu.max - (du.min + wu * static_cast<double>(ui + 1))) < 1e-9 &&
            std::fabs(pv.min - (dv.min + wv * static_cast<double>(vi))) < 1e-9 && std::fabs(pv.max - (dv.min + wv * static_cast<double>(vi + 1))) < 1e-9;
  }
  d8test::Check(cells, "each of the 12 patches is 4 x 4 and covers its own cell, vi outer and ui inner");
  const NurbsSurface single = NurbsSurface::FromControlGrid({Point3d(0, 0, 0), Point3d(0, 1, 1), Point3d(0, 2, 0), Point3d(1, 0, 1), Point3d(1, 1, 3), Point3d(1, 2, 0), Point3d(2, 0, 0), Point3d(2, 1, 1), Point3d(2, 2, 2)}, 3, 3, 2, 2);
  std::vector<NurbsSurface> stale(4, s);
  d8test::Check(single.DecomposeToBeziers(stale) == Result::NoOpAlreadySatisfied && stale.size() == 1 && stale[0].CVCountU() == 3 && stale[0].CVCountV() == 3, "a single-span surface with a stale list of four: exactly one patch and no change reported");
}

// D8-AUTOCAD-SOLID3D-0013 (pyramid: every neighbour oblique and triangular; and a pull of the full depth). Statement: pushing a planar face out by a distance adds a slab, pulling it in removes
// it, a pull deeper than the solid is refused. Oracle: a square pyramid with the 2 x 2 base on z = 0 and the apex (0, 0, 2) has volume 4 x 2 / 3. Pulling the base up by d
// leaves the part above the plane z = d, a similar pyramid of height 2 - d and base side 2 (2 - d)/2 = 2 - d, so its volume is (2 - d)^3 / 3: d = 0.5 gives 1.125, d = 1
// gives 1/3. The side walls are all oblique triangles, which is what the slanted retrim of the new cap has to handle. The box 4 x 3 x 2 pulled by exactly its own height (2.0)
// would leave a flat sheet of zero volume, which is refused like the deeper pulls; 1.5 leaves 4 x 3 x 0.5 = 6.
D8_EXTRA_TEST(Sq22R2PressPullOnAPyramidAndAPullOfTheWholeDepth) {
  std::vector<Point3d> pts = {Point3d(-1, -1, 0), Point3d(1, -1, 0), Point3d(1, 1, 0), Point3d(-1, 1, 0), Point3d(0, 0, 2)};
  const Brep pyr = dino8::kernel::ExactConvexHull(pts);
  d8test::Check(std::abs(PolyVolume22(pyr) - 8.0 / 3.0) < 1e-9, "fixture: the pyramid has volume 8/3");
  const int base = FaceWithNormal22(pyr, Vector3d(0, 0, -1), 0.0);
  d8test::Check(base >= 0, "fixture: the base face is found");
  if (base >= 0) {
    const Brep p5 = dino8::kernel::PushPullFace(pyr, base, -0.5);
    d8test::Check(std::abs(PolyVolume22(p5) - 1.125) < 1e-9, "pyramid base pulled up by 0.5: volume (2 - 0.5)^3 / 3 = 1.125");
    const Brep p1 = dino8::kernel::PushPullFace(pyr, base, -1.0);
    d8test::Check(std::abs(PolyVolume22(p1) - 1.0 / 3.0) < 1e-9, "pyramid base pulled up by 1: volume 1/3");
  }
  const Brep box = Brep::BoxWelded(0, 0, 0, 4, 3, 2);
  const int top = FaceWithNormal22(box, Vector3d(0, 0, 1), 2.0);
  bool whole = false;
  try {
    dino8::kernel::PushPullFace(box, top, -2.0);
  } catch (const std::invalid_argument&) {
    whole = true;
  }
  d8test::Check(top >= 0 && whole, "a pull of exactly the box height (2.0) is refused: nothing would be left");
  d8test::Check(top >= 0 && std::abs(PolyVolume22(dino8::kernel::PushPullFace(box, top, -1.5)) - 6.0) < 1e-9, "a pull of 1.5 on the 2 high box leaves 4 x 3 x 0.5 = 6");
}

// D8-AUTOCAD-SOLID3D-0013 (the planes of the new side walls). Statement: pushing a planar face out by a distance adds the slab of face area times distance; the result is a closed solid.
// Oracle: pushing the top of the 4 x 3 x 2 box (z = 2) out by 5 gives the box 4 x 3 x 7, whose centroid is (2, 1.5, 3.5) and whose ten faces are axis parallel; every face of a convex solid
// has a unit normal that points away from the centroid (outward) and a plane that holds all of its own vertices. So for every face: |normal| = 1 (1e-12), the normal equals one of
// the six axis directions (1e-9), normal . (face centre - solid centre) > 0, and each loop vertex lies on the plane through loop[0] with that normal (1e-9).
D8_EXTRA_TEST(Sq22R2PushedSideWallsHaveUnitOutwardNormalsAndAPlaneThatHoldsTheirLoop) {
  const Brep box = Brep::BoxWelded(0, 0, 0, 4, 3, 2);
  const int top = FaceWithNormal22(box, Vector3d(0, 0, 1), 2.0);
  d8test::Check(top >= 0, "fixture: the top face is found");
  if (top < 0) return;
  const Brep pushed = dino8::kernel::PushPullFace(box, top, 5.0);
  const auto faces = pushed.PlanarFaces();
  d8test::Check(faces.size() == 10, "ten faces after the push");
  const Vector3d axes[6] = {Vector3d(1, 0, 0), Vector3d(-1, 0, 0), Vector3d(0, 1, 0), Vector3d(0, -1, 0), Vector3d(0, 0, 1), Vector3d(0, 0, -1)};
  bool unit = true, axis_parallel = true, outward = true, planar = true;
  for (const auto& f : faces) {
    const Vector3d n = f.plane.zaxis;
    unit = unit && std::fabs(n.Length() - 1.0) < 1e-12;
    bool on_axis = false;
    for (const Vector3d& a : axes) on_axis = on_axis || (n - a).Length() < 1e-9;
    axis_parallel = axis_parallel && on_axis;
    double cx = 0, cy = 0, cz = 0;
    for (const Point3d& p : f.loop) { cx += p.x; cy += p.y; cz += p.z; }
    const double k = static_cast<double>(f.loop.size());
    outward = outward && n.x * (cx / k - 2.0) + n.y * (cy / k - 1.5) + n.z * (cz / k - 3.5) > 0.0;
    for (const Point3d& p : f.loop) planar = planar && std::fabs(n * (p - f.loop[0])) < 1e-9;
  }
  d8test::Check(unit, "every face normal has length 1 (the new side walls too)");
  d8test::Check(axis_parallel, "every face normal is one of the six axis directions");
  d8test::Check(outward, "every face normal points away from the centre of the solid");
  d8test::Check(planar, "every loop vertex lies on the plane through the first vertex with the face normal");
}
