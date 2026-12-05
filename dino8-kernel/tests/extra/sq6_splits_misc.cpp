// Register rows of the SPLIT remainder: the curvature (G2) values of the edge continuity measurement, and the Split, Explode Curve and Reverse Faces clauses of the
// SketchUp divide/split/explode row.
//
// Oracle: closed forms. For the continuity values the surfaces are graphs z = f(x, y) of polynomials (a parabolic cylinder and a paraboloid, built exactly as
// quadratic Bezier nets), whose normal curvature across an edge and Gaussian curvature follow from the second partial derivatives written out in the comment. For the
// curve and mesh clauses the lengths, the segment lists and the volume sign are counted by hand.
#include <cmath>
#include <vector>

#include "dino8/kernel/curve.h"
#include "dino8/kernel/mesh.h"
#include "dino8/kernel/surface.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;

bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
Point3d P(double x, double y, double z) { return Point3d(x, y, z); }
double At(const NurbsCurve& c, double f) { return c.Domain().min + f * (c.Domain().max - c.Domain().min); }

// z = 1/2 k2 (y - 1/2)^2 over x in [0, 1], y in [0, 1]: a parabolic cylinder along x. As a Bezier quadratic in y the heights are k2/8, -k2/8, k2/8.
NurbsSurface CylinderAlongX(double k2) {
  std::vector<Point3d> g;
  const double h[3] = {k2 / 8, -k2 / 8, k2 / 8}, y[3] = {0, 0.5, 1};
  for (double x : {0.0, 1.0})
    for (int j = 0; j < 3; ++j) g.push_back(P(x, y[j], h[j]));
  return NurbsSurface::FromControlGrid(g, 2, 3, 1, 2);
}

// z = 1/2 k1 (x - 1)^2 + 1/2 k2 (y - 1/2)^2 over x in [1, 2], y in [0, 1]: the x part has the Bezier heights 0, 0, k1/2, the y part as above (a sum of two one-variable
// polynomials is the tensor net with the sum of the heights).
NurbsSurface Paraboloid(double k1, double k2) {
  std::vector<Point3d> g;
  const double f[3] = {0, 0, k1 / 2}, h[3] = {k2 / 8, -k2 / 8, k2 / 8}, y[3] = {0, 0.5, 1}, x[3] = {1.0, 1.5, 2.0};
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) g.push_back(P(x[i], y[j], f[i] + h[j]));
  return NurbsSurface::FromControlGrid(g, 3, 3, 2, 2);
}

Mesh UnitCube() {
  Mesh m;
  for (int z = 0; z < 2; ++z)
    for (int y = 0; y < 2; ++y)
      for (int x = 0; x < 2; ++x) m.raw().m_V.Append(ON_3fPoint(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z)));
  const int q[6][4] = {{0, 2, 3, 1}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}, {4, 5, 7, 6}};
  for (const auto& f : q) {
    ON_MeshFace face;
    for (int k = 0; k < 4; ++k) face.vi[k] = f[k];
    m.raw().m_F.Append(face);
  }
  return m;
}

// Face normal by the cross product of the two diagonals of the quad (written here).
ON_3dVector FaceNormal(const Mesh& m, int i) {
  const ON_MeshFace& f = m.raw().m_F[i];
  const ON_3fPoint &a = m.raw().m_V[f.vi[0]], &b = m.raw().m_V[f.vi[1]], &c = m.raw().m_V[f.vi[2]], &d = m.raw().m_V[f.vi[3]];
  const ON_3dVector d1(c.x - a.x, c.y - a.y, c.z - a.z), d2(d.x - b.x, d.y - b.y, d.z - b.z);
  return ON_CrossProduct(d1, d2);
}
}  // namespace

// D8-RHINO-SURF-0128 (the G2 values of the edge continuity measurement). Patch a is the parabolic cylinder z = k2 (y - 1/2)^2 / 2 over x in [0,1] (curvature k2 along
// the edge x = 1, none across it); patch b is the paraboloid z = k1 (x - 1)^2 / 2 + k2 (y - 1/2)^2 / 2 over x in [1,2]. On the shared edge both have the same height and
// slope z_y, and z_x = 0 for both, so G0 and G1 hold. Across the edge (direction x, where z_x = 0) the normal curvature is z_xx / sqrt(1 + z_y^2): k1 / sqrt(1 + z_y^2) for b, 0
// for a, largest at y = 1/2 where z_y = 0: k1. The Gaussian curvature K = (z_xx z_yy - z_xy^2) / (1 + z_x^2 + z_y^2)^2 is k1 k2 / (1 + z_y^2)^2 for b and 0 for a, largest at
// y = 1/2: k1 k2. With k1 = 0.5, k2 = 0.8: cross-curvature difference 0.5, Gaussian difference 0.4. With k1 = 0 (b continues a's profile) both are 0; with k1 = 1: 1 and 0.8.
// With k2 = 0 (a flat strip next to a parabolic cylinder of k1 = 0.5): 0.5 and 0.
D8_EXTRA_TEST(Sq6SplSurfaceEdgeContinuityCurvatureValues) {
  const double tol = 1e-4;
  auto measure = [&](double k1, double k2, NurbsSurface::EdgeContinuityMeasure& m) {
    const NurbsSurface a = CylinderAlongX(k2), b = Paraboloid(k1, k2);
    return b.MeasureEdgeContinuity(a, 0, false, 9, m) == Result::Ok;
  };
  NurbsSurface::EdgeContinuityMeasure m;
  d8test::Check(measure(0.5, 0.8, m) && m.max_position_gap < 1e-6 && m.max_tangent_angle < 1e-6, "k1 0.5, k2 0.8: the patches meet with G0 and G1");
  d8test::Check(Near(m.max_cross_curvature_diff, 0.5, tol) && Near(m.max_gaussian_diff, 0.4, tol), "k1 0.5, k2 0.8: cross-edge curvature difference 0.5, Gaussian difference 0.4");
  d8test::Check(measure(0.0, 0.8, m) && m.max_cross_curvature_diff < tol && m.max_gaussian_diff < tol, "k1 0: a patch that continues the profile is G2 (both differences 0)");
  d8test::Check(measure(1.0, 0.8, m) && Near(m.max_cross_curvature_diff, 1.0, tol) && Near(m.max_gaussian_diff, 0.8, tol), "k1 1: differences 1 and 0.8");
  d8test::Check(measure(0.5, 0.0, m) && Near(m.max_cross_curvature_diff, 0.5, tol) && m.max_gaussian_diff < tol, "a flat strip next to a parabolic cylinder: cross difference 0.5, Gaussian 0");
  NurbsSurface::EdgeContinuityMeasure m2;
  d8test::Check(measure(0.5, 0.8, m) && measure(1.0, 0.8, m2) && m2.max_cross_curvature_diff > m.max_cross_curvature_diff + 0.4, "negative control: doubling k1 doubles the measured difference");
}

// D8-SKETCHUP-DRAW-0042 (Split, Explode Curve, Reverse Faces). Split: the line (0,0,0)-(10,0,0) cut at x = 4 gives two curves of lengths 4 and 6 that meet at (4,0,0); the
// original keeps its length 10; a cut at either end is refused. A polyline (0,0,0) (4,0,0) (4,3,0) cut at its corner gives lengths 4 and 3. Explode Curve: the closed rectangle
// polyline 3 x 2 gives four line segments of lengths 3, 2, 3, 2 (total 10) whose parameter intervals tile the domain; an open line is one segment. Reverse Faces: the unit
// cube has volume +1 and every face normal pointing away from the centre (0.5, 0.5, 0.5); after reversing the volume is -1, every face normal is the negative of what it was, the
// area is the same, and reversing again restores volume +1 and the normals.
D8_EXTRA_TEST(Sq6SplSketchupSplitExplodeReverseFaces) {
  const NurbsCurve line = NurbsCurve::FromControlPoints(std::vector<Point3d>{P(0, 0, 0), P(10, 0, 0)}, 1);
  NurbsCurve left, right;
  d8test::Check(line.Split(At(line, 0.4), left, right) == Result::Ok && Near(left.Length(), 4.0, 1e-9) && Near(right.Length(), 6.0, 1e-9) &&
                    left.PointAt(left.Domain().max).DistanceTo(P(4, 0, 0)) < 1e-9 && right.PointAt(right.Domain().min).DistanceTo(P(4, 0, 0)) < 1e-9 && Near(line.Length(), 10.0, 1e-9),
                "Split of the 10 long line at x = 4: pieces of 4 and 6 meeting at (4,0,0), the original untouched");
  NurbsCurve l2, r2;
  d8test::Check(line.Split(line.Domain().min, l2, r2) == Result::Failed && line.Split(line.Domain().max, l2, r2) == Result::Failed, "negative control: a cut at either end of the curve is refused");
  const NurbsCurve corner = NurbsCurve::FromControlPoints(std::vector<Point3d>{P(0, 0, 0), P(4, 0, 0), P(4, 3, 0)}, 1);
  NurbsCurve cl, cr;
  const double tcorner = corner.Domain().min + (corner.Domain().max - corner.Domain().min) * 0.5;
  d8test::Check(corner.Split(tcorner, cl, cr) == Result::Ok && Near(cl.Length(), 4.0, 1e-9) && Near(cr.Length(), 3.0, 1e-9), "Split of the polyline at its corner: lengths 4 and 3");
  const NurbsCurve rect = NurbsCurve::FromControlPoints(std::vector<Point3d>{P(0, 0, 0), P(3, 0, 0), P(3, 2, 0), P(0, 2, 0), P(0, 0, 0)}, 1);
  const std::vector<CurveSegment> segs = rect.Segments();
  double total = 0, covered = 0;
  bool lines = segs.size() == 4;
  for (const CurveSegment& s : segs) {
    lines = lines && s.shape.kind == CurveKind::Line;
    total += s.shape.line.Length();
    covered += s.t1 - s.t0;
  }
  const double want[4] = {3, 2, 3, 2};
  for (size_t i = 0; i < segs.size() && i < 4; ++i) lines = lines && Near(segs[i].shape.line.Length(), want[i], 1e-9);
  d8test::Check(lines && Near(total, 10.0, 1e-9) && Near(covered, rect.Domain().max - rect.Domain().min, 1e-9), "Explode Curve of the 3 x 2 rectangle: four line segments 3, 2, 3, 2 tiling the domain");
  d8test::Check(line.Segments().size() == 1, "an open straight line is one segment (nothing to explode)");
  const Mesh cube = UnitCube();
  const Mesh flipped = cube.FlipNormals();
  bool outward = true, inward = true, back = true;
  const ON_3dVector centre(0.5, 0.5, 0.5);
  for (int i = 0; i < 6; ++i) {
    const ON_MeshFace& f = cube.raw().m_F[i];
    ON_3dVector mid(0, 0, 0);
    for (int k = 0; k < 4; ++k) mid += ON_3dVector(cube.raw().m_V[f.vi[k]].x, cube.raw().m_V[f.vi[k]].y, cube.raw().m_V[f.vi[k]].z) * 0.25;
    const ON_3dVector n = FaceNormal(cube, i), nf = FaceNormal(flipped, i), nb = FaceNormal(flipped.FlipNormals(), i);
    outward = outward && ON_DotProduct(n, mid - centre) > 0;
    inward = inward && ON_DotProduct(nf, mid - centre) < 0 && Near(nf.x, -n.x, 1e-9) && Near(nf.y, -n.y, 1e-9) && Near(nf.z, -n.z, 1e-9);
    back = back && Near(nb.x, n.x, 1e-9) && Near(nb.y, n.y, 1e-9) && Near(nb.z, n.z, 1e-9);
  }
  d8test::Check(Near(cube.Volume(), 1.0, 1e-9) && outward, "the unit cube has volume +1 and outward face normals");
  d8test::Check(Near(flipped.Volume(), -1.0, 1e-9) && inward && flipped.raw().VertexCount() == 8, "Reverse Faces: volume -1, every normal negated, same vertices");
  d8test::Check(Near(flipped.FlipNormals().Volume(), 1.0, 1e-9) && back, "reversing twice restores volume +1 and the normals");
}
