// Register rows of the SPLIT remainder that extend a calculation of the kernel by the clause the parent test left out: Degenerate Dissolve of zero-length edges
// (threshold), a roof plane from a pitch (arch_calc.h), the beam section justification and rotation, and the insulation of elbows and reducers (bim4_calc.h).
//
// Oracle: every expected value is a decimal literal or closed form worked out in the comment of the test (a plane through the eave, the section corners turned
// by hand, the torus-segment and frustum volume formulas), and the meshes are small enough to count and measure by hand.
#include <cmath>
#include <vector>

#include "dino8/kernel/arch_calc.h"
#include "dino8/kernel/bim4_calc.h"
#include "dino8/kernel/forma_solar.h"
#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_edit.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;

bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }

Mesh Build(const std::vector<std::vector<double>>& v, const std::vector<std::vector<int>>& faces) {
  Mesh m;
  for (const auto& p : v) m.raw().m_V.Append(ON_3fPoint(static_cast<float>(p[0]), static_cast<float>(p[1]), static_cast<float>(p[2])));
  for (const auto& f : faces) {
    ON_MeshFace face;
    face.vi[0] = f[0]; face.vi[1] = f[1]; face.vi[2] = f[2]; face.vi[3] = f.size() == 4 ? f[3] : f[2];
    m.raw().m_F.Append(face);
  }
  return m;
}

// Area of the faces by the cross product of the edge vectors of each triangle (a quad as two triangles), written here.
double Area(const Mesh& m) {
  const ON_Mesh& r = m.raw();
  double a = 0;
  auto tri = [&](int i, int j, int k) {
    const ON_3fPoint &p = r.m_V[i], &q = r.m_V[j], &s = r.m_V[k];
    const double ux = q.x - p.x, uy = q.y - p.y, uz = q.z - p.z, vx = s.x - p.x, vy = s.y - p.y, vz = s.z - p.z;
    const double cx = uy * vz - uz * vy, cy = uz * vx - ux * vz, cz = ux * vy - uy * vx;
    a += 0.5 * std::sqrt(cx * cx + cy * cy + cz * cz);
  };
  for (int f = 0; f < r.FaceCount(); ++f) {
    const ON_MeshFace& face = r.m_F[f];
    tri(face.vi[0], face.vi[1], face.vi[2]);
    if (face.IsQuad()) tri(face.vi[0], face.vi[2], face.vi[3]);
  }
  return a;
}

int Triangles(const Mesh& m) {
  int n = 0;
  for (int f = 0; f < m.raw().FaceCount(); ++f) n += m.raw().m_F[f].IsQuad() ? 0 : 1;
  return n;
}
}  // namespace

// D8-BLENDER-MESH-0023 (Degenerate Dissolve: zero-length edges and the Threshold). Two quads side by side, bottom vertices (0,0) (1,0) (2,0), top (0,1) (1,e) (2,1)
// with e = 1/16384 (exactly representable): the edge between vertex 1 and vertex 4 has length e. Faces q0 = (0,1,4,3), q1 = (1,2,5,4).
//  threshold 1e-4 (above e): vertices 1 and 4 merge at (1, e/2): V = 5, two triangles (0,m,3) and (m,2,5), areas 1/2 + 1/2 = 1.
//  threshold e exactly (an edge of length AT the threshold goes): the same;  threshold 6e-5 (below e): nothing changes, V = 6, two quads.
//  e = 0 (vertex 4 at the position of vertex 1) with threshold 0: the zero-length edge goes, V = 5, two triangles; e = 1/16384 with threshold 0: nothing changes.
// A chain: bottom row x = 0, 1, 1+d, 1+2d, 2 and the same on top (y = 1), d = 1/16384, quads between neighbouring columns; threshold d: the three columns at x = 1, 1+d,
// 1+2d merge into one column at x = 1 + d (the mean), the two quads between them vanish, V = 6, two quads of widths 1 + d and 1 - d, total area 2.
// A negative or non-finite threshold is refused.
D8_EXTRA_TEST(Sq6SplMeshDissolveDegenerateEdgesThreshold) {
  const double e = 1.0 / 16384.0;
  auto two = [&](double e4) {
    return Build({{0, 0, 0}, {1, 0, 0}, {2, 0, 0}, {0, 1, 0}, {1, e4, 0}, {2, 1, 0}}, {{0, 1, 4, 3}, {1, 2, 5, 4}});
  };
  Mesh m = DissolveDegenerateEdges(two(e), 1e-4);
  d8test::Check(m.raw().VertexCount() == 5 && m.raw().FaceCount() == 2 && Triangles(m) == 2 && Near(Area(m), 1.0, 1e-6), "threshold 1e-4: the short edge collapses, 5 vertices, two triangles of total area 1");
  bool found = false;
  for (int i = 0; i < m.raw().VertexCount(); ++i) found = found || (Near(m.raw().m_V[i].x, 1.0, 1e-9) && Near(m.raw().m_V[i].y, e / 2, 1e-9));
  d8test::Check(found, "the merged vertex sits at the mean (1, e/2)");
  m = DissolveDegenerateEdges(two(e), e);
  d8test::Check(m.raw().VertexCount() == 5 && Triangles(m) == 2, "an edge of length exactly the threshold is collapsed");
  m = DissolveDegenerateEdges(two(e), 6e-5);
  d8test::Check(m.raw().VertexCount() == 6 && m.raw().FaceCount() == 2 && Triangles(m) == 0 && Near(Area(m), Area(two(e)), 1e-9), "threshold 6e-5, below the edge length: nothing changes (negative control)");
  m = DissolveDegenerateEdges(two(0.0), 0.0);
  d8test::Check(m.raw().VertexCount() == 5 && Triangles(m) == 2 && Near(Area(m), 1.0, 1e-9), "threshold 0 collapses an edge whose two vertices coincide");
  m = DissolveDegenerateEdges(two(e), 0.0);
  d8test::Check(m.raw().VertexCount() == 6 && Triangles(m) == 0, "threshold 0 leaves an edge of length e alone");
  const double d = e;
  const std::vector<double> xs = {0, 1, 1 + d, 1 + 2 * d, 2};
  std::vector<std::vector<double>> v;
  for (double x : xs) v.push_back({x, 0, 0});
  for (double x : xs) v.push_back({x, 1, 0});
  std::vector<std::vector<int>> faces;
  for (int i = 0; i < 4; ++i) faces.push_back({i, i + 1, 5 + i + 1, 5 + i});
  const Mesh strip = Build(v, faces);
  d8test::Check(Near(Area(strip), 2.0, 1e-6) && strip.raw().VertexCount() == 10, "the strip of four quads has area 2");
  m = DissolveDegenerateEdges(strip, d);
  double lo = 1e9, hi = -1e9;
  for (int i = 0; i < m.raw().VertexCount(); ++i) { lo = std::min<double>(lo, m.raw().m_V[i].x); hi = std::max<double>(hi, m.raw().m_V[i].x); }
  bool column = false;
  for (int i = 0; i < m.raw().VertexCount(); ++i) column = column || Near(m.raw().m_V[i].x, 1.0 + d, 1e-9);
  d8test::Check(m.raw().VertexCount() == 6 && m.raw().FaceCount() == 2 && Triangles(m) == 0 && Near(Area(m), 2.0, 1e-6) && column && Near(lo, 0.0, 1e-9) && Near(hi, 2.0, 1e-9),
                "a chain of short edges collapses into one column at x = 1 + d: 6 vertices, two quads, area 2");
  bool neg = false, nan = false;
  try { DissolveDegenerateEdges(two(e), -1.0); } catch (const std::invalid_argument&) { neg = true; }
  try { DissolveDegenerateEdges(two(e), std::nan("")); } catch (const std::invalid_argument&) { nan = true; }
  d8test::Check(neg && nan, "a negative or non-finite threshold is refused");
}

// D8-ARCHICAD-TOOLBOX-0141 (applying the pitch to a roof plane). Eave from (0,0) to (10,0) at elevation 3, rising to the left (+y):
//  30 degrees: rise per run tan 30 = 0.5773502691896257; at (4,5): 3 + 5 x 0.5773502691896257 = 5.886751345948129; at (7,0) on the eave 3; at (4,-2) below the eave
//  3 - 2 x 0.5773502691896257 = 1.8452994616207486. Rising to the right instead: (4,-5) is at 5.886751345948129 and (4,5) at 0.11324865405187.
//  -45 degrees (a plane falling away): at (2,4) 3 - 4 = -1. Typed elevation 4.5 at distance 3 from the eave: rise per run 0.5, at distance 3 the plane is at 4.5.
//  Slanted eave (0,0)-(3,4), left unit normal (-0.8, 0.6), pitch rise 0.5: the point (-1.6, 1.2) is 2 from the eave: 3 + 1 = 4; a point along the eave (1.5, 2) stays at 3.
//  Normal of the 45 degree plane rising to +y: (0, -1, 1)/sqrt 2, perpendicular to the eave direction (1,0,0) and to the rise direction (0,1,1).
//  Coincident eave points and a vertical pitch give no plane.
D8_EXTRA_TEST(Sq6SplArchRoofPlaneFromPitch) {
  using namespace dino8::kernel;
  const ArchPt2 a{0, 0}, b{10, 0};
  const RoofPlane p30 = RoofPlaneFromPitch(a, b, 3.0, PitchFromDegrees(30.0));
  d8test::Check(p30.valid && Near(RoofPlaneElevationAt(p30, 4, 5), 5.886751345948129, 1e-12) && Near(RoofPlaneElevationAt(p30, 7, 0), 3.0, 1e-12) &&
                    Near(RoofPlaneElevationAt(p30, 4, -2), 1.8452994616207486, 1e-12),
                "30 degrees rising to the left: 5.88675 at (4,5), 3 on the eave, 1.84540 below it");
  const RoofPlane right = RoofPlaneFromPitch(a, b, 3.0, PitchFromDegrees(30.0), false);
  d8test::Check(right.valid && Near(RoofPlaneElevationAt(right, 4, -5), 5.886751345948129, 1e-12) && Near(RoofPlaneElevationAt(right, 4, 5), 0.11324865405187, 1e-12),
                "rising to the right turns the slope round");
  const RoofPlane down = RoofPlaneFromPitch(a, b, 3.0, PitchFromDegrees(-45.0));
  d8test::Check(down.valid && Near(RoofPlaneElevationAt(down, 2, 4), -1.0, 1e-12), "a negative pitch (-45 degrees) falls away from the eave: -1 at distance 4");
  const RoofPlane typed = RoofPlaneFromPitch(a, b, 3.0, PitchFromElevation(3.0, 4.5, 3.0));
  d8test::Check(typed.valid && Near(RoofPlaneElevationAt(typed, 2, 3), 4.5, 1e-12), "a typed elevation 4.5 at distance 3 puts the plane at 4.5 there");
  const RoofPlane slanted = RoofPlaneFromPitch({0, 0}, {3, 4}, 3.0, PitchFromRiseRun(1.0, 2.0));
  d8test::Check(slanted.valid && Near(RoofPlaneElevationAt(slanted, -1.6, 1.2), 4.0, 1e-12) && Near(RoofPlaneElevationAt(slanted, 1.5, 2.0), 3.0, 1e-12),
                "a slanted eave: 4 at the point 2 to its left, 3 along it");
  const RoofPlane s45 = RoofPlaneFromPitch(a, b, 0.0, PitchFromDegrees(45.0));
  double n[3];
  RoofPlaneNormal(s45, n);
  d8test::Check(Near(n[0], 0.0, 1e-12) && Near(n[1], -std::sqrt(0.5), 1e-12) && Near(n[2], std::sqrt(0.5), 1e-12) && Near(n[0] * 1 + n[1] * 0 + n[2] * 0, 0.0, 1e-12) && Near(n[1] * 1 + n[2] * 1, 0.0, 1e-12),
                "the 45 degree plane's normal is (0, -1, 1)/sqrt 2, perpendicular to the eave and to the rise direction");
  d8test::Check(!RoofPlaneFromPitch({1, 1}, {1, 1}, 3.0, PitchFromDegrees(30.0)).valid && !RoofPlaneFromPitch(a, b, 3.0, PitchFromDegrees(90.0)).valid, "coincident eave points or a vertical pitch give no plane");
  d8test::Check(!Near(RoofPlaneElevationAt(p30, 4, 5), RoofPlaneElevationAt(down, 4, 5), 1e-3), "negative control: a 30 degree plane and a -45 degree plane differ at (4,5)");
}

// D8-REVIT-STRUCT-0045 (beam section justification and rotation). Section width 0.3 (local y, right), depth 0.5 (local z, up); the justification point lies on the
// reference line, so the centroid is at minus that point: Center/Top (0, -0.25); Left/Bottom (0.15, 0.25); Right/Middle (-0.15, 0).
//  Turned 90 degrees (from y towards z): the centroid (0, -0.25) goes to (0.25, 0) and the extents swap: 0.5 wide, 0.3 high.
//  Turned 30 degrees, Center/Middle: the extents are 0.3 cos 30 + 0.5 sin 30 = 0.5098076211353316 and 0.3 sin 30 + 0.5 cos 30 = 0.5830127018922193.
//  Turned 30 degrees, Left/Top: the centroid before turning (0.15, -0.25) goes to (0.15 cos 30 + 0.25 sin 30, 0.15 sin 30 - 0.25 cos 30) = (0.2549038105676658, -0.14150635094610965).
//  The opposite justification (Right/Bottom) puts the centroid at the opposite offset (negative control).
D8_EXTRA_TEST(Sq6SplBeamSectionJustificationRotation) {
  using namespace dino8::kernel::bim4;
  BeamSectionPlacement p = PlaceBeamSection(0.3, 0.5, BeamJustY::Center, BeamJustZ::Top, 0.0);
  d8test::Check(Near(p.centroid_y, 0.0) && Near(p.centroid_z, -0.25) && Near(p.extent_y, 0.3) && Near(p.extent_z, 0.5), "Center/Top: the centroid is 0.25 below the reference line");
  p = PlaceBeamSection(0.3, 0.5, BeamJustY::Left, BeamJustZ::Bottom, 0.0);
  d8test::Check(Near(p.centroid_y, 0.15) && Near(p.centroid_z, 0.25), "Left/Bottom: the centroid is 0.15 right of and 0.25 above the reference line");
  p = PlaceBeamSection(0.3, 0.5, BeamJustY::Right, BeamJustZ::Middle, 0.0);
  d8test::Check(Near(p.centroid_y, -0.15) && Near(p.centroid_z, 0.0), "Right/Middle: the centroid is 0.15 left of the reference line");
  p = PlaceBeamSection(0.3, 0.5, BeamJustY::Center, BeamJustZ::Top, 90.0);
  d8test::Check(Near(p.centroid_y, 0.25, 1e-12) && Near(p.centroid_z, 0.0, 1e-12) && Near(p.extent_y, 0.5, 1e-12) && Near(p.extent_z, 0.3, 1e-12), "turned 90 degrees: centroid (0.25, 0), extents swapped");
  p = PlaceBeamSection(0.3, 0.5, BeamJustY::Center, BeamJustZ::Middle, 30.0);
  d8test::Check(Near(p.extent_y, 0.5098076211353316, 1e-12) && Near(p.extent_z, 0.5830127018922193, 1e-12) && Near(p.centroid_y, 0.0) && Near(p.centroid_z, 0.0), "turned 30 degrees about its centre: extents 0.50981 and 0.58301");
  p = PlaceBeamSection(0.3, 0.5, BeamJustY::Left, BeamJustZ::Top, 30.0);
  d8test::Check(Near(p.centroid_y, 0.2549038105676658, 1e-12) && Near(p.centroid_z, -0.14150635094610965, 1e-12), "Left/Top turned 30 degrees: centroid (0.25490, -0.14151)");
  const BeamSectionPlacement opp = PlaceBeamSection(0.3, 0.5, BeamJustY::Right, BeamJustZ::Bottom, 30.0);
  d8test::Check(Near(opp.centroid_y, -p.centroid_y, 1e-12) && Near(opp.centroid_z, -p.centroid_z, 1e-12), "negative control: Right/Bottom gives the opposite offset of Left/Top");
}

// D8-ARCHICAD-MEP-0012 (insulation on fittings). Elbow of a pipe of outer diameter D = 0.1 with insulation t = 0.02, centre-line radius R = 0.3: a part of a torus
// shell, the full torus volume 2 pi^2 R ((r + t)^2 - r^2) with r = 0.05 is 2 pi^2 x 0.3 x (0.0049 - 0.0025) = 2 pi^2 x 0.3 x 0.0024 = 0.014212230337568; a 90 degree elbow is
// one quarter: 0.003553057584392, a 45 degree elbow one eighth: 0.001776528792196. Reducer from D1 = 0.2 to D2 = 0.1 over L = 0.5 with t = 0.02: the volume of the outer
// frustum (radii 0.12, 0.07) minus the inner one (0.10, 0.05) = (pi L / 3) ((0.0144 + 0.0084 + 0.0049) - (0.01 + 0.005 + 0.0025)) = (pi 0.5/3) 0.0102 = 0.005340707511103;
// with equal diameters it is the straight piece pi t (D + t) L. A radius that makes the insulation overlap itself (R <= D/2 + t) or a non-positive thickness or angle gives
// no volume (negative).
D8_EXTRA_TEST(Sq6SplMepInsulationOnElbowsAndReducers) {
  using namespace dino8::kernel::bim4;
  d8test::Check(Near(InsulationVolumeElbow(0.1, 0.02, 0.3, 90.0), 0.003553057584392, 1e-12) && Near(InsulationVolumeElbow(0.1, 0.02, 0.3, 45.0), 0.001776528792196, 1e-12),
                "elbow of D 0.1, t 0.02, R 0.3: 0.0035531 m3 for 90 degrees, half that for 45");
  d8test::Check(Near(InsulationVolumeElbow(0.1, 0.02, 0.3, 360.0), 0.014212230337568, 1e-12), "a full turn is the whole torus shell, 0.0142122 m3");
  d8test::Check(Near(InsulationVolumeReducer(0.2, 0.1, 0.02, 0.5), 0.005340707511103, 1e-12), "reducer 0.2 -> 0.1 over 0.5 with t 0.02: 0.0053407 m3");
  d8test::Check(Near(InsulationVolumeReducer(0.1, 0.1, 0.02, 2.0), InsulationVolumeRound(0.1, 0.02, 2.0), 1e-15), "a reducer with equal diameters is the straight insulated piece");
  d8test::Check(InsulationVolumeElbow(0.1, 0.02, 0.07, 90.0) < 0 && InsulationVolumeElbow(0.1, 0.0, 0.3, 90.0) < 0 && InsulationVolumeElbow(0.1, 0.02, 0.3, 0.0) < 0 &&
                    InsulationVolumeReducer(0.2, 0.1, 0.0, 0.5) < 0 && InsulationVolumeReducer(0.2, 0.1, 0.02, 0.0) < 0,
                "self-overlapping radius, zero thickness, zero angle and zero length give no volume");
  d8test::Check(InsulationVolumeElbow(0.1, 0.03, 0.3, 90.0) > InsulationVolumeElbow(0.1, 0.02, 0.3, 90.0) && InsulationVolumeElbow(0.1, 0.02, 0.6, 90.0) > InsulationVolumeElbow(0.1, 0.02, 0.3, 90.0),
                "negative control: more thickness or a longer arc gives more insulation");
}

// D8-FORMA-ANALYSIS-0008 (the second BRE criterion, a reduction ratio against the existing value). Six facade points (proposed VSC, existing VSC) in percent:
//  0 (30, 40), 1 (22, 26), 2 (20, 30), 3 (26.9, 27.0), 4 (10, 20), 5 (0, 0). Level 27: only point 0 reaches the level.
//  Ratio 0.8: point 1 keeps 22 >= 0.8 x 26 = 20.8 (pass), point 2 needs 24 (20: fail), point 3 needs 21.6 (pass), point 4 needs 16 (fail), point 5 loses nothing (pass):
//  pass 0 1 3 5, failing 2 4, share 2/3.  Ratio 0.5: point 2 needs 15 (pass), point 4 needs exactly 10 (a tie passes): nothing fails.
//  Ratio 0.95: point 1 needs 24.7 (fail), point 3 needs 25.65 (pass): failing 1 2 4.  Level-only checking (GuidanceCheck) would fail 1 2 3 4 5.
//  Different list sizes and a ratio of 1.5 are refused.
D8_EXTRA_TEST(Sq6SplFormaDaylightReductionRatio) {
  using namespace dino8::kernel::forma;
  const std::vector<double> proposed = {30, 22, 20, 26.9, 10, 0}, existing = {40, 26, 30, 27.0, 20, 0};
  GuidanceReport r = GuidanceCheckWithReduction(proposed, existing, 27.0, 0.8);
  d8test::Check(r.pass == 4 && r.fail == 2 && r.failing == std::vector<int>({2, 4}) && Near(r.passShare, 2.0 / 3.0, 1e-12), "ratio 0.8: points 0 1 3 5 pass, 2 and 4 fail, share 2/3");
  r = GuidanceCheckWithReduction(proposed, existing, 27.0, 0.5);
  d8test::Check(r.fail == 0 && r.pass == 6, "ratio 0.5: a value exactly at half the former value passes, nothing fails");
  r = GuidanceCheckWithReduction(proposed, existing, 27.0, 0.95);
  d8test::Check(r.failing == std::vector<int>({1, 2, 4}), "ratio 0.95: points 1, 2 and 4 fail");
  const GuidanceReport level_only = GuidanceCheck(proposed, 27.0);
  d8test::Check(level_only.failing == std::vector<int>({1, 2, 3, 4, 5}), "negative control: the level alone fails points 1 2 3 4 5, so the reduction test is what lets 1, 3 and 5 pass");
  bool size = false, ratio = false;
  try { GuidanceCheckWithReduction({1.0}, {1.0, 2.0}, 27.0, 0.8); } catch (const std::invalid_argument&) { size = true; }
  try { GuidanceCheckWithReduction(proposed, existing, 27.0, 1.5); } catch (const std::invalid_argument&) { ratio = true; }
  d8test::Check(size && ratio, "a list of the wrong size and a ratio outside [0, 1] are refused");
}

// D8-ARCHICAD-MEP-0030 (new branches inherit the slope). A route of three plan points (0,0), (4,0), (8,0) with the slope 0.02 applied from the first node (elevation 1): elevations
// 1, 1.08, 1.16. A new branch from the middle node to (4,3), plan length 3, inherits the slope: its end is at 1.08 + 0.02 x 3 = 1.14; a branch of plan length 5
// to (4,-5) ends at 1.08 + 0.1 = 1.18. With the slope -0.01 applied from the same node the middle node is at 0.96 and the same branch (length 3) ends at 0.93. Applying the slope from
// the reference to the extended network gives the same elevations (a second derivation). A junction index out of range gives no result.
D8_EXTRA_TEST(Sq6SplMepNewBranchInheritsTheSlope) {
  using namespace dino8::kernel::bim4;
  using dino8::kernel::bim3::P2;
  const std::vector<P2> pts = {{0, 0}, {4, 0}, {8, 0}};
  const std::vector<std::pair<int, int>> edges = {{0, 1}, {1, 2}};
  const std::vector<double> z = ApplySlopeFromReference(pts, {1.0, 1.0, 1.0}, edges, 0, 0.02);
  d8test::Check(Near(z[1], 1.08, 1e-12) && Near(z[2], 1.16, 1e-12), "the route rises 0.02 per metre from the reference: 1, 1.08, 1.16");
  const std::vector<double> ext = AddBranchInheritingSlope(pts, z, 1, {4, 3}, 0.02);
  d8test::Check(ext.size() == 4 && Near(ext[3], 1.14, 1e-12) && Near(ext[0], 1.0, 1e-15) && Near(ext[2], 1.16, 1e-15), "a branch of 3 m from the middle node ends at 1.08 + 0.06 = 1.14, the other elevations are kept");
  const std::vector<double> ext2 = AddBranchInheritingSlope(pts, z, 1, {4, -5}, 0.02);
  d8test::Check(ext2.size() == 4 && Near(ext2[3], 1.18, 1e-12), "a branch of 5 m ends at 1.18");
  std::vector<P2> pts3 = pts;
  pts3.push_back({4, 3});
  std::vector<std::pair<int, int>> edges3 = edges;
  edges3.push_back({1, 3});
  const std::vector<double> again = ApplySlopeFromReference(pts3, {1.0, 1.0, 1.0, 1.0}, edges3, 0, 0.02);
  d8test::Check(Near(again[3], ext[3], 1e-12), "applying the slope from the reference to the network with the branch gives the same elevation");
  const std::vector<double> zn = ApplySlopeFromReference(pts, {1.0, 1.0, 1.0}, edges, 0, -0.01);
  const std::vector<double> extn = AddBranchInheritingSlope(pts, zn, 1, {4, 3}, -0.01);
  d8test::Check(Near(zn[1], 0.96, 1e-12) && Near(extn[3], 0.93, 1e-12), "a falling route (-0.01): the middle node at 0.96, the 3 m branch ends at 0.93");
  d8test::Check(AddBranchInheritingSlope(pts, z, 7, {4, 3}, 0.02).empty() && AddBranchInheritingSlope(pts, z, -1, {4, 3}, 0.02).empty(), "a junction index out of range gives no result");
  d8test::Check(!Near(ext[3], z[1], 1e-3), "negative control: the branch end is not at the junction elevation");
}
