// Register rows of the SPLIT remainder for the transform and selection operators of Blender: Bend by a typed angle, Move with axis constraints and numeric input,
// Vertex Slide's choice of the neighbour edge, Edge Slide of a loop with clamping, Select Linked Flat Faces measured against the seed or the neighbour, and Shade Smooth
// by Angle's sharp-edge marking.
//
// Oracle: closed forms written out in the comment of each test: the arc of radius L / angle for a bar that keeps its length, the columns of a rotation about Z by hand,
// cosines between written-out direction vectors, linear rail interpolation, a strip whose faces tilt by 10 degrees each (so every angle to the seed is a multiple of 10),
// the twelve edges of a cube. Blender conventions that could not be read from the manual here are flagged in the rows as recalled, needs owner check.
#include <cmath>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/deform.h"
#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_edit.h"
#include "dino8/kernel/object_transform.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;

const double kPi = 3.14159265358979323846;
bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }
bool NearP(const Point3d& a, const Point3d& b, double tol = 1e-12) { return a.DistanceTo(b) <= tol; }
bool NearV(const Vector3d& a, const Vector3d& b, double tol = 1e-12) { return (a - b).Length() <= tol; }
Point3d P(double x, double y, double z) { return Point3d(x, y, z); }

template <class F>
bool Throws(F f) {
  try {
    f();
  } catch (const std::invalid_argument&) {
    return true;
  }
  return false;
}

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
}  // namespace

// D8-BLENDER-TRANSFOR-0002 (Bend by a typed angle). Spine (0,0,0) -> (10,0,0) bent towards +y through theta = pi/2 keeping its length: radius R = L / theta = 20 / pi =
// 6.366197723675814, centre (0, R, 0); a point (s, h, z) lands at centre + (R - h)(sin phi, -cos phi) with phi = theta s / L: the spine end (10,0,0) lands on (R, R, 0); (5, 0.4, 0.3)
// on centre + (R - 0.4)(sin 45, -cos 45) = (4.2187, 2.1475, 0.3), z kept; a point behind the start does not move; a point beyond the end (12,0,0) continues along the end
// tangent (cos theta, sin theta) = (0, 1) for 2: (R, R + 2, 0). The bar curve keeps its length 10 (arc R theta = L). A negative angle bends to -y (end (R, -R, 0)); asking for the side with
// a point at -y turns a positive angle the same way; angle 0 is the identity. A zero spine, a side point on the spine line, a NaN angle and a full turn are refused.
D8_EXTRA_TEST(Sq6SplXformBendByTypedAngle) {
  const double L = 10.0, theta = kPi / 2, R = 20.0 / kPi;
  const PointMap bend = MakeBendByAngle(P(0, 0, 0), P(L, 0, 0), P(5, 1, 0), theta);
  d8test::Check(NearP(bend(P(L, 0, 0)), P(R, R, 0)), "the spine end lands on (R, R, 0) with R = 20/pi");
  const double phi = theta * 5.0 / L;
  d8test::Check(NearP(bend(P(5, 0.4, 0.3)), P(0 + (R - 0.4) * std::sin(phi), R - (R - 0.4) * std::cos(phi), 0.3)), "a point beside the spine lands on the arc of radius R - h, z kept");
  d8test::Check(NearP(bend(P(-2, 0.5, 0.1)), P(-2, 0.5, 0.1)), "a point behind the start does not move");
  d8test::Check(NearP(bend(P(12, 0, 0)), P(R, R + 2.0, 0)), "beyond the end the bar continues along the end tangent (0, 1)");
  NurbsCurve bar = NurbsCurve::FromControlPoints(std::vector<Point3d>{P(0, 0, 0), P(L, 0, 0)}, 1), bent;
  DeformReport rep;
  d8test::Check(DeformCurve(bar, bend, 1e-4, bent, &rep) == Result::Ok && std::fabs(bent.Length(4000) - L) <= 2e-4 * L, "the bent bar keeps its length 10");
  const PointMap neg = MakeBendByAngle(P(0, 0, 0), P(L, 0, 0), P(5, 1, 0), -theta);
  d8test::Check(NearP(neg(P(L, 0, 0)), P(R, -R, 0)), "a negative angle bends the other way: the end lands on (R, -R, 0)");
  const PointMap below = MakeBendByAngle(P(0, 0, 0), P(L, 0, 0), P(5, -1, 0), theta);
  d8test::Check(NearP(below(P(L, 0, 0)), P(R, -R, 0)), "a side point at -y bends a positive angle towards -y");
  d8test::Check(NearP(MakeBendByAngle(P(0, 0, 0), P(L, 0, 0), P(5, 1, 0), 0.0)(P(3, 4, 5)), P(3, 4, 5)), "angle 0 is the identity");
  const PointMap half = MakeBendByAngle(P(0, 0, 0), P(L, 0, 0), P(5, 1, 0), kPi / 4);
  d8test::Check(!NearP(half(P(L, 0, 0)), bend(P(L, 0, 0)), 1e-3) && NearP(half(P(L, 0, 0)), P(40.0 / kPi * std::sin(kPi / 4), 40.0 / kPi * (1 - std::cos(kPi / 4)), 0)), "negative control: pi/4 gives radius 40/pi and another end point");
  d8test::Check(Throws([] { MakeBendByAngle(P(1, 1, 1), P(1, 1, 1), P(0, 1, 0), 1.0); }) && Throws([] { MakeBendByAngle(P(0, 0, 0), P(10, 0, 0), P(5, 0, 0), 1.0); }) &&
                    Throws([] { MakeBendByAngle(P(0, 0, 0), P(10, 0, 0), P(5, 1, 0), std::nan("")); }) && Throws([] { MakeBendByAngle(P(0, 0, 0), P(10, 0, 0), P(5, 1, 0), 2.0 * kPi); }),
                "a zero spine, a side point on the spine, a NaN angle and a full turn are refused");
}

// D8-BLENDER-TRANSFOR-0023 (Move: axis constraints and numeric input). The orientation turns the axes by 90 degrees about Z: local X = global (0,1,0), local Y = (-1,0,0),
// local Z = (0,0,1). Move delta (1,2,3):
//   global X -> (1,0,0), Y -> (0,2,0), Z -> (0,0,3), plane XY (Z locked) -> (1,2,0), XZ -> (1,0,3), YZ -> (0,2,3), none -> (1,2,3);
//   local X: the component 2 along (0,1,0) -> (0,2,0); local Y: the component (1,2,3).(-1,0,0) = -1 along (-1,0,0) -> (1,0,0); local Z -> (0,0,3);
//   local plane XY (local Z locked) -> (1,2,0), local YZ (local X locked) -> (1,0,3).
// A typed distance 3 along local X is the move (0,3,0); -2 along global Z is (0,0,-2); a plane or no constraint cannot take one number.
D8_EXTRA_TEST(Sq6SplXformMoveAxisConstraintsAndNumericInput) {
  const Vector3d d(1, 2, 3);
  const ON_Xform global = ON_Xform::IdentityTransformation;
  ON_Xform local;
  local.Rotation(kPi / 2, ON_3dVector(0, 0, 1), ON_3dPoint(0, 0, 0));
  d8test::Check(NearV(ConstrainMove(d, MoveAxes::X, global), Vector3d(1, 0, 0)) && NearV(ConstrainMove(d, MoveAxes::Y, global), Vector3d(0, 2, 0)) &&
                    NearV(ConstrainMove(d, MoveAxes::Z, global), Vector3d(0, 0, 3)),
                "global single axes keep one component");
  d8test::Check(NearV(ConstrainMove(d, MoveAxes::XY, global), Vector3d(1, 2, 0)) && NearV(ConstrainMove(d, MoveAxes::XZ, global), Vector3d(1, 0, 3)) &&
                    NearV(ConstrainMove(d, MoveAxes::YZ, global), Vector3d(0, 2, 3)) && NearV(ConstrainMove(d, MoveAxes::None, global), d),
                "global planes lock the missing axis, no constraint leaves the move free");
  d8test::Check(NearV(ConstrainMove(d, MoveAxes::X, local), Vector3d(0, 2, 0)) && NearV(ConstrainMove(d, MoveAxes::Y, local), Vector3d(1, 0, 0)) && NearV(ConstrainMove(d, MoveAxes::Z, local), Vector3d(0, 0, 3)),
                "local single axes: X is global Y, Y is global -X");
  d8test::Check(NearV(ConstrainMove(d, MoveAxes::XY, local), Vector3d(1, 2, 0)) && NearV(ConstrainMove(d, MoveAxes::YZ, local), Vector3d(1, 0, 3)), "local planes lock the missing local axis");
  d8test::Check(NearV(NumericMove(3.0, MoveAxes::X, local), Vector3d(0, 3, 0)) && NearV(NumericMove(-2.0, MoveAxes::Z, global), Vector3d(0, 0, -2)) && NearV(NumericMove(1.5, MoveAxes::Y, local), Vector3d(-1.5, 0, 0)),
                "a typed distance runs along the constrained axis of the orientation");
  d8test::Check(Throws([&] { NumericMove(1.0, MoveAxes::XY, global); }) && Throws([&] { NumericMove(1.0, MoveAxes::None, global); }), "a plane or no constraint refuses a single typed distance");
  d8test::Check(!NearV(ConstrainMove(d, MoveAxes::X, local), ConstrainMove(d, MoveAxes::X, global), 1e-3), "negative control: local and global X constraints give different moves");
}

// D8-BLENDER-TRANSFOR-0025 (Vertex Slide: choosing the neighbour edge). Vertex p = (1,1,0) with neighbours n0 (2,1,0), n1 (1,3,0), n2 (0,1,0), n3 (0,0,0): edge directions (1,0,0),
// (0,1,0), (-1,0,0), (-1,-1,0)/sqrt 2. Mouse (0.3,0.9,0): cosines 0.316, 0.949, -0.316, -0.632: n1. Mouse (-0.2,-0.9,0): cosines -0.217, -0.976, 0.217, 0.844: n3. Mouse (1,1,0)
// ties n0 and n1 (cosine 0.7071 each): the lower index n0. Sliding the chosen edge by 0.5 moves p to the middle of that edge: (1,2,0) for n1. A neighbour at p itself is skipped; a zero
// mouse direction is refused.
D8_EXTRA_TEST(Sq6SplXformVertexSlideChoosesTheNeighbourEdge) {
  const Point3d p = P(1, 1, 0);
  const std::vector<Point3d> n = {P(2, 1, 0), P(1, 3, 0), P(0, 1, 0), P(0, 0, 0)};
  d8test::Check(ChooseSlideNeighbour(p, n, Vector3d(0.3, 0.9, 0)) == 1, "mouse towards +y (0.3, 0.9): the edge to (1,3,0)");
  d8test::Check(ChooseSlideNeighbour(p, n, Vector3d(-0.2, -0.9, 0)) == 3, "mouse towards (-0.2, -0.9): the diagonal edge to (0,0,0)");
  d8test::Check(ChooseSlideNeighbour(p, n, Vector3d(1, 1, 0)) == 0, "a tie between two edges goes to the lower index");
  d8test::Check(ChooseSlideNeighbour(p, n, Vector3d(0.9, -0.3, 0)) == 0, "mouse towards +x: the edge to (2,1,0)");
  d8test::Check(NearP(SlideAlongEdge(p, n[static_cast<size_t>(ChooseSlideNeighbour(p, n, Vector3d(0.3, 0.9, 0)))], 0.5), P(1, 2, 0)), "sliding the chosen edge by 0.5 reaches its middle (1,2,0)");
  d8test::Check(ChooseSlideNeighbour(p, {P(1, 1, 0), P(1, 1, 5)}, Vector3d(0, 0, 1)) == 1 && ChooseSlideNeighbour(p, {P(1, 1, 0)}, Vector3d(0, 0, 1)) == -1, "a neighbour at p itself has no direction and is skipped");
  d8test::Check(Throws([&] { ChooseSlideNeighbour(p, n, Vector3d(0, 0, 0)); }), "a zero mouse direction is refused");
  d8test::Check(ChooseSlideNeighbour(p, n, Vector3d(0.3, 0.9, 0)) != ChooseSlideNeighbour(p, n, Vector3d(-0.2, -0.9, 0)), "negative control: opposite mouse directions pick different edges");
}

// D8-BLENDER-TRANSFOR-0007 (Edge Slide: loops and clamping). A loop of two vertices v0 (0,0,0), v1 (1,0,0) with positive rail ends (0,2,0), (1,4,0) (rails of length 2 and 4) and
// negative rail ends (0,-1,0), (1,-3,0) (lengths 1 and 3). Each vertex moves the factor of its OWN rail:
//   factor 0.5: (0,1,0), (1,2,0);  factor -0.5: (0,-0.5,0), (1,-1.5,0);  factor 0: unchanged;
//   factor 1.5 clamped: the rail ends (0,2,0), (1,4,0); unclamped: past them by half a rail, (0,3,0), (1,6,0);  factor -2 clamped: (0,-1,0), (1,-3,0), unclamped (0,-2,0), (1,-6,0).
// Lists of different length or a non-finite factor are refused. (The Even mode is not part of this test.)
D8_EXTRA_TEST(Sq6SplXformEdgeSlideLoopFactorAndClamp) {
  const std::vector<Point3d> v = {P(0, 0, 0), P(1, 0, 0)}, pos = {P(0, 2, 0), P(1, 4, 0)}, neg = {P(0, -1, 0), P(1, -3, 0)};
  auto eq = [](const std::vector<Point3d>& got, const std::vector<Point3d>& want) {
    if (got.size() != want.size()) return false;
    for (size_t i = 0; i < got.size(); ++i) if (!NearP(got[i], want[i])) return false;
    return true;
  };
  d8test::Check(eq(SlideEdgeLoop(v, pos, neg, 0.5, true), {P(0, 1, 0), P(1, 2, 0)}), "factor 0.5: each vertex moves half of its own rail");
  d8test::Check(eq(SlideEdgeLoop(v, pos, neg, -0.5, true), {P(0, -0.5, 0), P(1, -1.5, 0)}), "factor -0.5: half of the negative rails");
  d8test::Check(eq(SlideEdgeLoop(v, pos, neg, 0.0, true), v), "factor 0 leaves the loop where it is");
  d8test::Check(eq(SlideEdgeLoop(v, pos, neg, 1.5, true), pos) && eq(SlideEdgeLoop(v, pos, neg, -2.0, true), neg), "clamped factors stop on the rail ends");
  d8test::Check(eq(SlideEdgeLoop(v, pos, neg, 1.5, false), {P(0, 3, 0), P(1, 6, 0)}) && eq(SlideEdgeLoop(v, pos, neg, -2.0, false), {P(0, -2, 0), P(1, -6, 0)}), "unclamped factors run past the rail ends by the same fraction");
  d8test::Check(Throws([&] { SlideEdgeLoop(v, pos, {P(0, -1, 0)}, 0.5, true); }) && Throws([&] { SlideEdgeLoop(v, pos, neg, std::nan(""), true); }), "mismatched lists and a NaN factor are refused");
  d8test::Check(!eq(SlideEdgeLoop(v, pos, neg, 1.5, true), SlideEdgeLoop(v, pos, neg, 1.5, false)), "negative control: clamping changes a factor above 1");
}

// D8-BLENDER-MESH-0053 (Select Linked Flat Faces: the reference of the angle). A strip of four quads extruded along y from the profile with unit steps in the directions 0, 10, 20
// and 30 degrees from the x axis (in the xz plane): face k has its normal tilted by 10 k degrees from face 0, neighbouring faces differ by 10 degrees, face k differs from face
// 0 by 10 k. From seed 0: neighbour measure, angle 15: all four (every step is 10); angle 5: only the seed. Seed measure, angle 15: faces 0 1; angle 25: 0 1 2; angle 35: all four.
// From seed 2 (20 degrees): seed measure 15 reaches faces 1 2 3 (10 degrees away) but not face 0 (20 away); neighbour measure 15 reaches all four.
D8_EXTRA_TEST(Sq6SplMeshSelectLinkedFlatSeedOrNeighbour) {
  std::vector<std::vector<double>> v;
  double x = 0, z = 0;
  std::vector<std::pair<double, double>> prof = {{0, 0}};
  for (int a : {0, 10, 20, 30}) {
    x += std::cos(a * kPi / 180.0);
    z += std::sin(a * kPi / 180.0);
    prof.push_back({x, z});
  }
  for (const auto& q : prof) v.push_back({q.first, 0, q.second});
  for (const auto& q : prof) v.push_back({q.first, 1, q.second});
  std::vector<std::vector<int>> faces;
  for (int i = 0; i < 4; ++i) faces.push_back({i, i + 1, 5 + i + 1, 5 + i});
  const Mesh strip = Build(v, faces);
  using F = FlatReference;
  const std::vector<int> all = {0, 1, 2, 3};
  d8test::Check(FlatLinkedFacesFrom(strip, 0, 15, F::Neighbour) == all && FlatLinkedFacesFrom(strip, 0, 5, F::Neighbour) == std::vector<int>({0}), "neighbour measure: 15 degrees follows every 10 degree step, 5 stops at once");
  d8test::Check(FlatLinkedFacesFrom(strip, 0, 15, F::Seed) == std::vector<int>({0, 1}), "seed measure, 15 degrees: faces 0 and 1");
  d8test::Check(FlatLinkedFacesFrom(strip, 0, 25, F::Seed) == std::vector<int>({0, 1, 2}) && FlatLinkedFacesFrom(strip, 0, 35, F::Seed) == all, "seed measure, 25 degrees: faces 0 1 2, 35 degrees: all");
  d8test::Check(FlatLinkedFacesFrom(strip, 2, 15, F::Seed) == std::vector<int>({1, 2, 3}) && FlatLinkedFacesFrom(strip, 2, 15, F::Neighbour) == all, "from face 2: the seed measure reaches 1 2 3, the neighbour measure all four");
  d8test::Check(FlatLinkedFacesFrom(strip, 0, 15, F::Neighbour) == FlatLinkedFaces(strip, 0, 15), "the neighbour measure is the existing Select Linked Flat");
  d8test::Check(Throws([&] { FlatLinkedFacesFrom(strip, 9, 15, F::Seed); }) && Throws([&] { FlatLinkedFacesFrom(strip, 0, -1, F::Seed); }), "a seed out of range and a negative angle are refused");
}

// D8-BLENDER-OBJECT-0179 (Shade Smooth by Angle: the sharp-edge marking). The unit cube has twelve edges, every one between faces at 90 degrees: (0,1) (0,2) (0,4) (1,3) (1,5) (2,3)
// (2,6) (3,7) (4,5) (4,6) (5,7) (6,7). Angle 89: all twelve are marked sharp (above the angle); angle 90, exactly equal: none (an edge at the angle is not sharp: recalled, needs
// owner check); angle 91: none. Every result has the smooth flag. With keep-sharp the edges already marked stay: existing (0,1), (6,7) and (0,7) (not an edge of the cube) at angle 90
// give (0,1) (6,7); without keep-sharp the old marking is replaced by the empty result. A flat sheet of two coplanar quads has no sharp edge at any angle. A negative angle is refused.
D8_EXTRA_TEST(Sq6SplMeshShadeSmoothByAngleSharpMarking) {
  std::vector<std::vector<double>> v;
  for (int z = 0; z < 2; ++z)
    for (int y = 0; y < 2; ++y)
      for (int x = 0; x < 2; ++x) v.push_back({static_cast<double>(x), static_cast<double>(y), static_cast<double>(z)});
  const Mesh cube = Build(v, {{0, 2, 3, 1}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}, {4, 5, 7, 6}});
  const std::vector<MeshEdgeKey> twelve = {{0, 1}, {0, 2}, {0, 4}, {1, 3}, {1, 5}, {2, 3}, {2, 6}, {3, 7}, {4, 5}, {4, 6}, {5, 7}, {6, 7}};
  ShadeSmoothResult r = ShadeSmoothByAngle(cube, 89.0, false, {});
  d8test::Check(r.smooth && r.sharp_edges == twelve, "angle 89: the smooth flag and all twelve cube edges marked sharp");
  r = ShadeSmoothByAngle(cube, 90.0, false, {});
  d8test::Check(r.smooth && r.sharp_edges.empty(), "angle 90, equal to the cube's edge angle: no edge is sharp");
  r = ShadeSmoothByAngle(cube, 91.0, false, {});
  d8test::Check(r.smooth && r.sharp_edges.empty(), "angle 91: no edge is sharp");
  r = ShadeSmoothByAngle(cube, 90.0, true, {{0, 1}, {6, 7}, {0, 7}});
  d8test::Check(r.sharp_edges == std::vector<MeshEdgeKey>({{0, 1}, {6, 7}}), "keep sharp edges: the old marks on mesh edges stay, a mark on a non-edge is dropped");
  r = ShadeSmoothByAngle(cube, 90.0, false, {{0, 1}, {6, 7}});
  d8test::Check(r.sharp_edges.empty(), "without keep: the old marking is replaced by the angle's result");
  r = ShadeSmoothByAngle(cube, 30.0, true, {{0, 1}});
  d8test::Check(r.sharp_edges == twelve, "keep sharp does not add duplicates when the angle already marks the edge");
  const Mesh sheet = Build({{0, 0, 0}, {1, 0, 0}, {2, 0, 0}, {0, 1, 0}, {1, 1, 0}, {2, 1, 0}}, {{0, 1, 4, 3}, {1, 2, 5, 4}});
  d8test::Check(ShadeSmoothByAngle(sheet, 0.0, false, {}).sharp_edges.empty(), "a flat sheet has no sharp edge, even at angle 0");
  d8test::Check(Throws([&] { ShadeSmoothByAngle(cube, -1.0, false, {}); }), "a negative angle is refused");
}

// D8-BLENDER-MESH-0147 (Select Shortest Path with Face Stepping). A lattice of 4 x 3 unit quads (5 x 4 vertices, vertex (i, j) = 5 j + i). Along edges only, the corner (0,0) to
// the corner (4,3) takes 7 steps of total length 7. With face stepping a step may cross a quad to its opposite corner (length sqrt 2): three diagonals advance both coordinates, one
// step along x finishes: 4 steps of total length 3 sqrt 2 + 1 = 5.242640687119285 (no path can do better: each step moves y by at most 1 and the 3 diagonal steps are the cheapest
// way to cover them while x needs one more unit). By hop count the face-stepping path is 4 steps (the larger of 4 and 3), the edge path 7. Vertices of two disjoint squares have no
// path; the path of a vertex to itself is that vertex; a vertex out of range is refused.
D8_EXTRA_TEST(Sq6SplMeshShortestPathFaceStepping) {
  std::vector<std::vector<double>> v;
  for (int j = 0; j <= 3; ++j)
    for (int i = 0; i <= 4; ++i) v.push_back({static_cast<double>(i), static_cast<double>(j), 0.0});
  std::vector<std::vector<int>> faces;
  for (int j = 0; j < 3; ++j)
    for (int i = 0; i < 4; ++i) faces.push_back({j * 5 + i, j * 5 + i + 1, (j + 1) * 5 + i + 1, (j + 1) * 5 + i});
  const Mesh grid = Build(v, faces);
  auto length_of = [&](const std::vector<int>& path) {
    double len = 0;
    for (size_t i = 0; i + 1 < path.size(); ++i) len += P(v[static_cast<size_t>(path[i])][0], v[static_cast<size_t>(path[i])][1], 0).DistanceTo(P(v[static_cast<size_t>(path[i + 1])][0], v[static_cast<size_t>(path[i + 1])][1], 0));
    return len;
  };
  const std::vector<int> edge_path = ShortestEdgePath(grid, 0, 19), face_path = ShortestVertexPathAcrossFaces(grid, 0, 19);
  d8test::Check(edge_path.size() == 8 && Near(length_of(edge_path), 7.0, 1e-9), "edges only: 7 steps, length 7");
  d8test::Check(face_path.size() == 5 && face_path.front() == 0 && face_path.back() == 19 && Near(length_of(face_path), 3.0 * std::sqrt(2.0) + 1.0, 1e-9), "face stepping: 4 steps, length 3 sqrt 2 + 1");
  d8test::Check(ShortestVertexPathAcrossFaces(grid, 0, 19, true).size() == 5 && ShortestEdgePath(grid, 0, 19, true).size() == 8, "by hop count: 4 steps with face stepping, 7 along edges");
  d8test::Check(ShortestVertexPathAcrossFaces(grid, 7, 7) == std::vector<int>({7}), "a vertex to itself is the one-vertex path");
  const Mesh two = Build({{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}, {5, 0, 0}, {6, 0, 0}, {6, 1, 0}, {5, 1, 0}}, {{0, 1, 2, 3}, {4, 5, 6, 7}});
  d8test::Check(ShortestVertexPathAcrossFaces(two, 0, 6).empty() && ShortestVertexPathAcrossFaces(two, 0, 2) == std::vector<int>({0, 2}), "disjoint squares: no path between them; across one square the diagonal is one step");
  d8test::Check(Throws([&] { ShortestVertexPathAcrossFaces(grid, 0, 99); }), "a vertex out of range is refused");
  d8test::Check(ShortestEdgePath(two, 0, 2).size() == 3, "negative control: along edges the same corners take two steps");
}
