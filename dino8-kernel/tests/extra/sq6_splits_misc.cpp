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

// H7: z = 1/2 ka (x - 1)^2 + 1/2 k2 (y - 1/2)^2 over x in [0, 1] (the patch on the left of the edge x = 1): the x part has the Bezier heights ka/2, 0, 0 (value ka/2 at x = 0,
// zero value and zero slope at x = 1), the y part as above.
NurbsSurface CurvedLeft(double ka, double k2) {
  std::vector<Point3d> g;
  const double f[3] = {ka / 2, 0, 0}, h[3] = {k2 / 8, -k2 / 8, k2 / 8}, y[3] = {0, 0.5, 1}, x[3] = {0.0, 0.5, 1.0};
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
  // H7 hardening. (1) Both patches curved across the edge: a z = ka (x-1)^2/2 + ..., b z = k1 (x-1)^2/2 + ..., k2 = 0.8. At the middle of the edge (z_y = 0) the cross-edge normal
  // curvatures are ka and k1 and the Gaussian curvatures ka k2 and k1 k2, so the differences are |k1 - ka| and |k1 - ka| k2 (the largest, at y = 1/2):
  //   ka 0.3, k1 0.8 -> 0.5, 0.4;  ka 0.8, k1 0.3 -> 0.5, 0.4 (the difference is unsigned);  ka -0.3, k1 0.5 -> 0.8, 0.64 (a concave and a convex patch: the values subtract, they do not add).
  auto measure2 = [&](double ka, double k1, double k2, NurbsSurface::EdgeContinuityMeasure& mm) {
    const NurbsSurface a = CurvedLeft(ka, k2), b = Paraboloid(k1, k2);
    return b.MeasureEdgeContinuity(a, 0, false, 9, mm) == Result::Ok;
  };
  NurbsSurface::EdgeContinuityMeasure q;
  d8test::Check(measure2(0.3, 0.8, 0.8, q) && Near(q.max_cross_curvature_diff, 0.5, tol) && Near(q.max_gaussian_diff, 0.4, tol) && q.max_position_gap < 1e-6 && q.max_tangent_angle < 1e-6,
                "ka 0.3, k1 0.8: cross difference 0.5, Gaussian difference 0.4");
  d8test::Check(measure2(0.8, 0.3, 0.8, q) && Near(q.max_cross_curvature_diff, 0.5, tol) && Near(q.max_gaussian_diff, 0.4, tol), "ka 0.8, k1 0.3: the same differences (unsigned)");
  d8test::Check(measure2(-0.3, 0.5, 0.8, q) && Near(q.max_cross_curvature_diff, 0.8, tol) && Near(q.max_gaussian_diff, 0.64, tol), "ka -0.3 (concave), k1 0.5: differences 0.8 and 0.64");
  d8test::Check(measure2(0.5, 0.5, 0.8, q) && q.max_cross_curvature_diff < tol && q.max_gaussian_diff < tol && measure2(-0.5, 0.5, 0.8, q) && Near(q.max_cross_curvature_diff, 1.0, tol) && Near(q.max_gaussian_diff, 0.8, tol),
                "equal curvatures on both sides (0.5 and 0.5): G2, both differences 0; opposite curvatures (-0.5 and 0.5): 1 and 0.8");
  // (2) The roles of the two patches are exchangeable: measuring the cylinder against the paraboloid, whose edge is at the MINIMUM of its u domain (x = 1), gives the same values.
  {
    const NurbsSurface a = CylinderAlongX(0.8), b = Paraboloid(0.5, 0.8);
    NurbsSurface::EdgeContinuityMeasure r;
    d8test::Check(a.MeasureEdgeContinuity(b, 0, true, 9, r) == Result::Ok && Near(r.max_cross_curvature_diff, 0.5, tol) && Near(r.max_gaussian_diff, 0.4, tol) && r.max_position_gap < 1e-6 && r.max_tangent_angle < 1e-6,
                  "the same pair measured from the other patch (its edge at the minimum of u): 0.5 and 0.4");
  }
  // (3) The edge along the first parameter: the same patches with x and y exchanged have the shared edge at y = 1, v = max of the first patch (direction 1, at max): the same 0.5 and 0.4.
  {
    std::vector<Point3d> ga, gb;  // u runs along y, v along x: the control nets of CylinderAlongX / Paraboloid with the coordinates (x, y, z) -> (y, x, z) and the net transposed
    const double k1 = 0.5, k2 = 0.8;
    const double hc[3] = {k2 / 8, -k2 / 8, k2 / 8}, y3[3] = {0, 0.5, 1}, f[3] = {0, 0, k1 / 2}, x3[3] = {1.0, 1.5, 2.0};
    for (int j = 0; j < 3; ++j)
      for (double x : {0.0, 1.0}) ga.push_back(P(y3[j], x, hc[j]));
    for (int j = 0; j < 3; ++j)
      for (int i = 0; i < 3; ++i) gb.push_back(P(y3[j], x3[i], f[i] + hc[j]));
    const NurbsSurface a = NurbsSurface::FromControlGrid(ga, 3, 2, 2, 1), b = NurbsSurface::FromControlGrid(gb, 3, 3, 2, 2);
    NurbsSurface::EdgeContinuityMeasure r;
    d8test::Check(b.MeasureEdgeContinuity(a, 1, false, 9, r) == Result::Ok && r.max_position_gap < 1e-6 && Near(r.max_cross_curvature_diff, 0.5, tol) && Near(r.max_gaussian_diff, 0.4, tol),
                  "the edge along the first parameter (direction 1, at the maximum): the same 0.5 and 0.4");
  }
  // (4) The values are the LARGEST over the samples and the samples run over the whole edge including both ends: with 2 samples only the end points y = 0 and y = 1 are measured, where
  // z_y = -+ k2/2 = -+0.4: cross difference k1 / sqrt(1 + 0.16) = 0.4642..., Gaussian difference k1 k2 / (1 + 0.16)^2 = 0.2973...; 9 samples include the middle: 0.5 and 0.4; 3 samples
  // (y = 0, 1/2, 1) already reach the maximum. The sample count is reported.
  {
    const NurbsSurface a = CylinderAlongX(0.8), b = Paraboloid(0.5, 0.8);
    NurbsSurface::EdgeContinuityMeasure r2, r3, r9;
    d8test::Check(b.MeasureEdgeContinuity(a, 0, false, 2, r2) == Result::Ok && r2.samples == 2 && Near(r2.max_cross_curvature_diff, 0.5 / std::sqrt(1.16), tol) && Near(r2.max_gaussian_diff, 0.4 / (1.16 * 1.16), tol),
                  "2 samples (the end points of the edge): 0.5 / sqrt 1.16 and 0.4 / 1.16^2");
    d8test::Check(b.MeasureEdgeContinuity(a, 0, false, 3, r3) == Result::Ok && r3.samples == 3 && Near(r3.max_cross_curvature_diff, 0.5, tol) && Near(r3.max_gaussian_diff, 0.4, tol) &&
                      b.MeasureEdgeContinuity(a, 0, false, 9, r9) == Result::Ok && r9.samples == 9,
                  "3 samples reach the middle of the edge: 0.5 and 0.4; the number of samples is reported");
    d8test::Check(r2.max_cross_curvature_diff < r3.max_cross_curvature_diff && r2.max_gaussian_diff < r3.max_gaussian_diff, "the larger sample set gives the larger maximum");
    bool few = false, dir = false;
    try { b.MeasureEdgeContinuity(a, 0, false, 1, r2); } catch (const std::invalid_argument&) { few = true; }
    try { b.MeasureEdgeContinuity(a, 2, false, 9, r2); } catch (const std::invalid_argument&) { dir = true; }
    d8test::Check(few && dir, "a single sample and a direction other than 0 or 1 are refused");
  }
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
  // H7 hardening. (1) Split at other places: a cut at the quarter point of the 10 line gives 2.5 and 7.5; the piece lengths always add up to the original, and the cut point is the
  // shared end. A cut inside the SECOND segment of a polyline (0,0,0) (4,0,0) (4,3,0) at 3/4 of the domain (parameter between the corner and the end) gives 4 + 1.5 and 1.5. Cuts just inside
  // the ends are accepted. A cut outside the domain is refused.
  {
    NurbsCurve q1, q2;
    d8test::Check(line.Split(At(line, 0.25), q1, q2) == Result::Ok && Near(q1.Length(), 2.5, 1e-9) && Near(q2.Length(), 7.5, 1e-9) && q1.PointAt(q1.Domain().max).DistanceTo(q2.PointAt(q2.Domain().min)) < 1e-9 &&
                      q1.PointAt(q1.Domain().min).DistanceTo(P(0, 0, 0)) < 1e-9 && q2.PointAt(q2.Domain().max).DistanceTo(P(10, 0, 0)) < 1e-9,
                  "Split at a quarter: 2.5 and 7.5, the first piece starts at the original start, the second ends at the original end");
    NurbsCurve c1, c2;
    d8test::Check(corner.Split(At(corner, 0.75), c1, c2) == Result::Ok && Near(c1.LengthToTolerance(1e-12), 5.5, 1e-9) && Near(c2.LengthToTolerance(1e-12), 1.5, 1e-9) && c1.PointAt(c1.Domain().max).DistanceTo(P(4, 1.5, 0)) < 1e-9,
                  "Split of the polyline at 3/4 of its domain: pieces 5.5 (4 + 1.5) and 1.5 meeting at (4, 1.5, 0)");
    NurbsCurve e1, e2;
    d8test::Check(line.Split(At(line, 0.001), e1, e2) == Result::Ok && Near(e1.Length() + e2.Length(), 10.0, 1e-9) && line.Split(At(line, 0.999), e1, e2) == Result::Ok && Near(e1.Length() + e2.Length(), 10.0, 1e-9) &&
                      line.Split(line.Domain().min - 1.0, e1, e2) == Result::Failed && line.Split(line.Domain().max + 1.0, e1, e2) == Result::Failed,
                  "cuts just inside either end are accepted and keep the total length; cuts outside the domain are refused");
    // a curved curve: the quarter circle of radius 2 (length pi) cut at 1/3 of its domain: the two lengths add up to pi, the pieces meet at the circle point, and the radius stays 2
    const ON_Arc quarter(ON_Circle(ON_Plane(ON_3dPoint(0, 0, 0), ON_3dVector(0, 0, 1)), 2.0), ON_PI / 2.0);
    ON_NurbsCurve qn;
    quarter.GetNurbForm(qn);
    NurbsCurve arc;
    arc.raw() = qn;
    NurbsCurve a1, a2;
    const double ta = At(arc, 1.0 / 3.0);
    const Point3d cut = arc.PointAt(ta);
    d8test::Check(arc.Split(ta, a1, a2) == Result::Ok && Near(a1.LengthToTolerance(1e-12) + a2.LengthToTolerance(1e-12), 2.0 * 3.14159265358979323846 / 2.0, 1e-9) &&
                      a1.PointAt(a1.Domain().max).DistanceTo(cut) < 1e-9 && a2.PointAt(a2.Domain().min).DistanceTo(cut) < 1e-9 && Near(std::sqrt(cut.x * cut.x + cut.y * cut.y), 2.0, 1e-9) &&
                      a1.PointAt(a1.Domain().min).DistanceTo(P(2, 0, 0)) < 1e-9 && a2.PointAt(a2.Domain().max).DistanceTo(P(0, 2, 0)) < 1e-9 && a1.Length() > 0.5 && a2.Length() > 0.5,
                  "Split of a quarter circle of radius 2: lengths add up to pi, the pieces meet on the circle, the ends are (2,0,0) and (0,2,0)");
  }
  // (2) Explode Curve: the segments of the open polyline (0,0,0) (4,0,0) (4,3,0) are two lines from vertex to vertex, in order, with consecutive parameter intervals that cover the domain;
  // the closed triangle (0,0,0) (3,0,0) (3,4,0) (0,0,0) is three lines of lengths 3, 4 and 5 in order. The rectangle's segments run from corner to corner in order and
  // their intervals are contiguous (the end of one is the start of the next) from the domain start to the domain end.
  {
    const std::vector<CurveSegment> two = corner.Segments();
    d8test::Check(two.size() == 2 && two[0].shape.kind == CurveKind::Line && two[1].shape.kind == CurveKind::Line && two[0].shape.line.from.DistanceTo(ON_3dPoint(0, 0, 0)) < 1e-9 &&
                      two[0].shape.line.to.DistanceTo(ON_3dPoint(4, 0, 0)) < 1e-9 && two[1].shape.line.from.DistanceTo(ON_3dPoint(4, 0, 0)) < 1e-9 && two[1].shape.line.to.DistanceTo(ON_3dPoint(4, 3, 0)) < 1e-9 &&
                      Near(two[0].t0, corner.Domain().min, 1e-12) && Near(two[0].t1, two[1].t0, 1e-12) && Near(two[1].t1, corner.Domain().max, 1e-12),
                  "Explode Curve of the open polyline: two lines (0,0,0)-(4,0,0) and (4,0,0)-(4,3,0), the intervals follow each other and cover the domain");
    const NurbsCurve three = NurbsCurve::FromControlPoints(std::vector<Point3d>{P(0, 0, 0), P(3, 0, 0), P(3, 4, 0), P(0, 0, 0)}, 1);
    const std::vector<CurveSegment> tri = three.Segments();
    d8test::Check(tri.size() == 3 && Near(tri[0].shape.line.Length(), 3.0, 1e-9) && Near(tri[1].shape.line.Length(), 4.0, 1e-9) && Near(tri[2].shape.line.Length(), 5.0, 1e-9) &&
                      Near(tri[0].t1, tri[1].t0, 1e-12) && Near(tri[1].t1, tri[2].t0, 1e-12) && Near(tri[0].t0, three.Domain().min, 1e-12) && Near(tri[2].t1, three.Domain().max, 1e-12),
                  "a closed triangle polyline gives three lines of lengths 3, 4 and 5 in order, tiling the domain");
    bool contiguous = segs.size() == 4 && Near(segs[0].t0, rect.Domain().min, 1e-12) && Near(segs[3].t1, rect.Domain().max, 1e-12);
    for (size_t i = 0; i + 1 < segs.size(); ++i) contiguous = contiguous && Near(segs[i].t1, segs[i + 1].t0, 1e-12);
    const ON_3dPoint corners[5] = {ON_3dPoint(0, 0, 0), ON_3dPoint(3, 0, 0), ON_3dPoint(3, 2, 0), ON_3dPoint(0, 2, 0), ON_3dPoint(0, 0, 0)};
    for (size_t i = 0; i < segs.size() && i < 4; ++i) contiguous = contiguous && segs[i].shape.line.from.DistanceTo(corners[i]) < 1e-9 && segs[i].shape.line.to.DistanceTo(corners[i + 1]) < 1e-9;
    d8test::Check(contiguous, "the four rectangle segments run corner to corner in order and their intervals are contiguous over the whole domain");
    // a four-vertex open polyline with a straight run: (0,0,0) (1,0,0) (2,0,0) (2,1,0) gives pieces for every EDGE: three lines of length 1
    const NurbsCurve run = NurbsCurve::FromControlPoints(std::vector<Point3d>{P(0, 0, 0), P(1, 0, 0), P(2, 0, 0), P(2, 1, 0)}, 1);
    const std::vector<CurveSegment> rs = run.Segments();
    d8test::Check(rs.size() == 3 && Near(rs[0].shape.line.Length(), 1.0, 1e-9) && Near(rs[1].shape.line.Length(), 1.0, 1e-9) && Near(rs[2].shape.line.Length(), 1.0, 1e-9), "one segment per edge even where two edges are collinear: three lines of length 1");
  }
  // (3) Reverse Faces on triangles and on a mixed mesh. The unit tetrahedron (0,0,0) (1,0,0) (0,1,0) (0,0,1) with outward faces (0,2,1) (0,1,3) (0,3,2) (1,2,3) has volume 1/6; reversed
  // -1/6; every face normal (the cross product of two edges, written here) is negated and every face stays a triangle (the fourth corner is the third). The square pyramid with the base
  // quad (corners (0,0,0) (0,1,0) (1,1,0) (1,0,0), facing down) and four triangles to the apex (0.5,0.5,1): volume 1/3, reversed -1/3, quad and triangles keep their kind.
  {
    Mesh tet;
    for (const auto& v : std::vector<std::vector<float>>{{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}) tet.raw().m_V.Append(ON_3fPoint(v[0], v[1], v[2]));
    for (const auto& f : std::vector<std::vector<int>>{{0, 2, 1}, {0, 1, 3}, {0, 3, 2}, {1, 2, 3}}) {
      ON_MeshFace face;
      face.vi[0] = f[0]; face.vi[1] = f[1]; face.vi[2] = f[2]; face.vi[3] = f[2];
      tet.raw().m_F.Append(face);
    }
    const Mesh rt = tet.FlipNormals();
    bool negated = rt.raw().FaceCount() == 4, triangles = true;
    for (int i = 0; i < 4 && i < rt.raw().FaceCount(); ++i) {
      auto tri_normal = [](const Mesh& m, int k) {
        const ON_MeshFace& f = m.raw().m_F[k];
        const ON_3fPoint &a = m.raw().m_V[f.vi[0]], &b = m.raw().m_V[f.vi[1]], &c = m.raw().m_V[f.vi[2]];
        return ON_CrossProduct(ON_3dVector(b.x - a.x, b.y - a.y, b.z - a.z), ON_3dVector(c.x - a.x, c.y - a.y, c.z - a.z));
      };
      const ON_3dVector n0 = tri_normal(tet, i), n1 = tri_normal(rt, i);
      negated = negated && Near(n1.x, -n0.x, 1e-9) && Near(n1.y, -n0.y, 1e-9) && Near(n1.z, -n0.z, 1e-9);
      triangles = triangles && !rt.raw().m_F[i].IsQuad();
    }
    d8test::Check(Near(tet.Volume(), 1.0 / 6.0, 1e-9) && Near(rt.Volume(), -1.0 / 6.0, 1e-9) && negated && triangles && Near(rt.FlipNormals().Volume(), 1.0 / 6.0, 1e-9),
                  "Reverse Faces of the tetrahedron: volume 1/6 -> -1/6 -> 1/6, every normal negated, every face still a triangle");
    Mesh pyr;
    for (const auto& v : std::vector<std::vector<float>>{{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}, {0.5f, 0.5f, 1}}) pyr.raw().m_V.Append(ON_3fPoint(v[0], v[1], v[2]));
    {
      ON_MeshFace base;
      base.vi[0] = 0; base.vi[1] = 3; base.vi[2] = 2; base.vi[3] = 1;
      pyr.raw().m_F.Append(base);
    }
    for (const auto& f : std::vector<std::vector<int>>{{0, 1, 4}, {1, 2, 4}, {2, 3, 4}, {3, 0, 4}}) {
      ON_MeshFace face;
      face.vi[0] = f[0]; face.vi[1] = f[1]; face.vi[2] = f[2]; face.vi[3] = f[2];
      pyr.raw().m_F.Append(face);
    }
    const Mesh rp = pyr.FlipNormals();
    int quads = 0, tris = 0;
    for (int i = 0; i < rp.raw().FaceCount(); ++i) (rp.raw().m_F[i].IsQuad() ? quads : tris)++;
    d8test::Check(Near(pyr.Volume(), 1.0 / 3.0, 1e-9) && Near(rp.Volume(), -1.0 / 3.0, 1e-9) && quads == 1 && tris == 4 && rp.raw().FaceCount() == 5 && rp.raw().VertexCount() == 5,
                  "Reverse Faces of the square pyramid: volume 1/3 -> -1/3, one quad and four triangles remain, the same five vertices");
  }
}
