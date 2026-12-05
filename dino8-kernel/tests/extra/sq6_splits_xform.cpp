// Register rows of the SPLIT remainder for the transform and selection operators of Blender: Bend by a typed angle, Move with axis constraints and numeric input,
// Vertex Slide's choice of the neighbour edge, Edge Slide of a loop with clamping, Select Linked Flat Faces measured against the seed or the neighbour, and Shade Smooth
// by Angle's sharp-edge marking.
//
// Oracle: closed forms written out in the comment of each test: the arc of radius L / angle for a bar that keeps its length, the columns of a rotation about Z by hand,
// cosines between written-out direction vectors, linear rail interpolation, a strip whose faces tilt by 10 degrees each (so every angle to the seed is a multiple of 10),
// the twelve edges of a cube. Blender conventions that could not be read from the manual here are flagged in the rows as recalled, needs owner check.
#include <algorithm>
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
  // H7 hardening. Beyond the end the continuation follows the END TANGENT of the bent spine, for every angle and either sign. The tangent at the end of the arc
  // (R sin phi, R (1 - cos phi)) is its derivative (cos theta, sin theta) (towards the bend side); a positive angle pi/4: end + 2 (cos 45, sin 45, 0).
  const double R4 = 40.0 / kPi, c45 = std::cos(kPi / 4), s45 = std::sin(kPi / 4);
  d8test::Check(NearP(half(P(12, 0, 0)), P(R4 * s45 + 2.0 * c45, R4 * (1 - c45) + 2.0 * s45, 0)), "beyond the end at pi/4 the bar continues along the tangent (cos 45, sin 45)");
  // negative angle: the mirror image in the xz plane of the positive bend: (12,0,0) -> (R, -(R + 2), 0), and (10, 0.7, 0.1) mirrors (10, -0.7, 0.1)
  d8test::Check(NearP(neg(P(12, 0, 0)), P(R, -(R + 2.0), 0)), "beyond the end of a negative bend the bar continues towards -y: (R, -R - 2, 0)");
  // a point at s = 5, h = 0.4 on the side the bend turns AWAY from (so its radius is R + 0.4), negative angle: mirror of the positive result for y = -0.4
  const double Rn = R + 0.4;
  d8test::Check(NearP(neg(P(5, 0.4, 0.3)), P(Rn * s45, -(R - Rn * c45), 0.3)), "negative angle, a point on the outer side: radius R + 0.4 about the centre (0, -R), z kept");
  const PointMap negq = MakeBendByAngle(P(0, 0, 0), P(L, 0, 0), P(5, 1, 0), -kPi / 4);
  d8test::Check(NearP(negq(P(12, 0, 0)), P(R4 * s45 + 2.0 * c45, -(R4 * (1 - c45) + 2.0 * s45), 0)) && NearP(negq(P(L, 0, 0)), P(R4 * s45, -R4 * (1 - c45), 0)), "-pi/4: the end and the continuation are the mirror image of +pi/4");
  // a spine anywhere in space, along (0.6, 0.8, 0) from (1, -2, 0.5), length 5, bent towards (-0.8, 0.6, 0) by pi/2: R = 5/(pi/2) = 10/pi; the end is a + R u + R n
  const double Rs = 10.0 / kPi;
  const PointMap obl = MakeBendByAngle(P(1, -2, 0.5), P(4, 2, 0.5), P(1 - 0.8, -2 + 0.6, 0.5), kPi / 2);
  d8test::Check(NearP(obl(P(4, 2, 0.5)), P(1 + Rs * (0.6 - 0.8), -2 + Rs * (0.8 + 0.6), 0.5)), "an oblique spine away from the origin: the end lands on a + R u + R n with R = 5 / (pi/2)");
  d8test::Check(NearP(obl(P(1 - 0.5, -2 - 0.1, 0.5)), P(0.5, -2.1, 0.5)) && NearP(obl(P(1, -2, 0.5)), P(1, -2, 0.5)), "behind the start and the start itself do not move for an oblique spine");
  d8test::Check(NearP(obl(P(1 + 0.6 * 6.0, -2 + 0.8 * 6.0, 0.5)), P(1 + Rs * (0.6 - 0.8) + (-0.8) * 1.0, -2 + Rs * (0.8 + 0.6) + 0.6 * 1.0, 0.5)), "beyond the end of an oblique spine: along the end tangent n for pi/2");
  // bending towards +z: spine along x, side point (5, 0, 1): the end lands on (R, 0, R), a point (5, 0.2, 0) keeps its y
  const PointMap up = MakeBendByAngle(P(0, 0, 0), P(L, 0, 0), P(5, 0, 1), theta);
  d8test::Check(NearP(up(P(L, 0, 0)), P(R, 0, R)) && NearP(up(P(5, 0.2, 0)), P((R)*std::sin(phi), 0.2, R - R * std::cos(phi))), "a side point above the spine bends towards +z, y kept");
  // the largest accepted angle is just below a full turn; the spine end is where it should be: a full turn minus 0.01 gives R = 10 / (2 pi - 0.01)
  d8test::Check(!Throws([] { MakeBendByAngle(P(0, 0, 0), P(10, 0, 0), P(5, 1, 0), 2.0 * kPi - 0.01); }) && !Throws([] { MakeBendByAngle(P(0, 0, 0), P(10, 0, 0), P(5, 1, 0), -(2.0 * kPi - 0.01)); }) &&
                    Throws([] { MakeBendByAngle(P(0, 0, 0), P(10, 0, 0), P(5, 1, 0), -2.0 * kPi); }) && Throws([] { MakeBendByAngle(P(0, 0, 0), P(10, 0, 0), P(5, 1, 0), INFINITY); }),
                "angles just below a full turn of either sign are accepted, minus a full turn and infinity are refused");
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
  // H7 hardening. The local plane XZ locks local Y (local X = global Y, local Z = global Z): the components 2 along (0,1,0) and 3 along (0,0,1) stay: (0,2,3).
  d8test::Check(NearV(ConstrainMove(d, MoveAxes::XZ, local), Vector3d(0, 2, 3)), "local plane XZ keeps local X and Z: (0, 2, 3)");
  // A second orientation: the axes turned 90 degrees about X: local X = (1,0,0), local Y = (0,0,1), local Z = (0,-1,0) (rotation of Y into Z, Z into -Y). Move (1,2,3):
  //   local Y: the component 3 along (0,0,1) -> (0,0,3); local Z: the component 2*(-1) = -2 along (0,-1,0) -> (0,2,0); local X -> (1,0,0);
  //   local plane YZ locks local X -> (0,2,3); local XY locks local Z -> (1,0,3); local XZ locks local Y -> (1,2,0).
  //   typed distances: 2 along local Y = (0,0,2); 2 along local Z = (0,-2,0); -1 along local X = (-1,0,0).
  ON_Xform tilt;
  tilt.Rotation(kPi / 2, ON_3dVector(1, 0, 0), ON_3dPoint(0, 0, 0));
  d8test::Check(NearV(ConstrainMove(d, MoveAxes::X, tilt), Vector3d(1, 0, 0)) && NearV(ConstrainMove(d, MoveAxes::Y, tilt), Vector3d(0, 0, 3)) && NearV(ConstrainMove(d, MoveAxes::Z, tilt), Vector3d(0, 2, 0)),
                "orientation turned about X: local X (1,0,0), local Y (0,0,3), local Z (0,2,0)");
  d8test::Check(NearV(ConstrainMove(d, MoveAxes::YZ, tilt), Vector3d(0, 2, 3)) && NearV(ConstrainMove(d, MoveAxes::XY, tilt), Vector3d(1, 0, 3)) && NearV(ConstrainMove(d, MoveAxes::XZ, tilt), Vector3d(1, 2, 0)),
                "orientation turned about X: local planes YZ (0,2,3), XY (1,0,3), XZ (1,2,0)");
  d8test::Check(NearV(NumericMove(2.0, MoveAxes::Y, tilt), Vector3d(0, 0, 2)) && NearV(NumericMove(2.0, MoveAxes::Z, tilt), Vector3d(0, -2, 0)) && NearV(NumericMove(-1.0, MoveAxes::X, tilt), Vector3d(-1, 0, 0)),
                "typed distances along the axes of the orientation turned about X");
  d8test::Check(NearV(NumericMove(0.0, MoveAxes::X, local), Vector3d(0, 0, 0)) && Throws([&] { NumericMove(1.0, MoveAxes::XZ, local); }) && Throws([&] { NumericMove(1.0, MoveAxes::YZ, tilt); }),
                "a typed distance of 0 does not move; planes refuse a typed distance in every orientation");
  // An orientation that is not a quarter turn tells the axes (columns of the rotation) from its rows: turned 30 degrees about Z, local X = (cos 30, sin 30, 0), local Y = (-sin 30, cos 30, 0),
  // local Z = (0,0,1). Move (1,2,3): along local X the component is cos 30 + 2 sin 30 = 1.8660254037844386, the move that component times (cos 30, sin 30, 0) = (1.6160254037844386, 0.9330127018922193, 0);
  // along local Y the component is -sin 30 + 2 cos 30 = 1.2320508075688772 times (-0.5, 0.8660254037844386, 0) = (-0.6160254037844386, 1.0669872981077807, 0); the local plane XY is their sum
  // (1, 2, 0) (the vector without its z); typed 3 along local X is (2.598076211353316, 1.5, 0), typed -2 along local Y is (1, -1.7320508075688772, 0).
  ON_Xform r30;
  r30.Rotation(kPi / 6, ON_3dVector(0, 0, 1), ON_3dPoint(0, 0, 0));
  d8test::Check(NearV(ConstrainMove(d, MoveAxes::X, r30), Vector3d(1.6160254037844386, 0.9330127018922193, 0)) && NearV(ConstrainMove(d, MoveAxes::Y, r30), Vector3d(-0.6160254037844386, 1.0669872981077807, 0)) &&
                    NearV(ConstrainMove(d, MoveAxes::XY, r30), Vector3d(1, 2, 0)) && NearV(ConstrainMove(d, MoveAxes::Z, r30), Vector3d(0, 0, 3)),
                "an orientation turned 30 degrees about Z: the local axes are the columns of the rotation");
  d8test::Check(NearV(NumericMove(3.0, MoveAxes::X, r30), Vector3d(2.598076211353316, 1.5, 0)) && NearV(NumericMove(-2.0, MoveAxes::Y, r30), Vector3d(1, -1.7320508075688772, 0)),
                "typed distances along the axes of the 30 degree orientation");
  d8test::Check(NearV(ConstrainMove(Vector3d(0, 0, 0), MoveAxes::XY, local), Vector3d(0, 0, 0)) && NearV(ConstrainMove(Vector3d(-4, 5, -6), MoveAxes::YZ, global), Vector3d(0, 5, -6)),
                "a zero move stays zero; negative components are kept by a plane constraint");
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
  // H7 hardening. The edge with the smallest angle wins even when every edge points away from the mouse: the only neighbour (1,1,0)+(-1,0,0) with the mouse towards +x has cosine -1.
  d8test::Check(ChooseSlideNeighbour(p, {P(0, 1, 0)}, Vector3d(1, 0, 0)) == 0 && ChooseSlideNeighbour(p, {P(0, 1, 0), P(1, 1, 3)}, Vector3d(1, 0, 0)) == 1,
                "an edge exactly opposite the mouse is still chosen when it is the only one, and loses to an edge at a right angle (cosine 0 > -1)");
  // Three dimensions: neighbours (1,1,3) up, (1,1,-2) down, (1,3,1) on +y. Mouse (0,0.2,1) -> up (cosine ~0.98); mouse (0,0.1,-1) -> down; mouse (0, 1, 0.1) -> the +y edge.
  const std::vector<Point3d> n3 = {P(1, 1, 3), P(1, 1, -2), P(1, 3, 1)};
  d8test::Check(ChooseSlideNeighbour(p, n3, Vector3d(0, 0.2, 1)) == 0 && ChooseSlideNeighbour(p, n3, Vector3d(0, 0.1, -1)) == 1 && ChooseSlideNeighbour(p, n3, Vector3d(0, 1, 0.1)) == 2,
                "the z component of the mouse and of the edges counts: up, down and +y edges chosen by their cosines");
  // The mouse direction is a direction, not a position: scaling it changes nothing; a tie in the middle of the list goes to the lower of the two tied indexes
  d8test::Check(ChooseSlideNeighbour(p, n, Vector3d(30, 90, 0)) == 1 && ChooseSlideNeighbour(p, n, Vector3d(0.003, 0.009, 0)) == 1, "the length of the mouse direction does not matter");
  d8test::Check(ChooseSlideNeighbour(p, {P(0, 1, 0), P(1, 0, 0), P(1, 2, 0), P(1, 3, 0)}, Vector3d(1, 1, 0)) == 2, "a tie between indexes 2 and 3 (the same direction (0,1,0)) after two worse edges: the lower tied index 2");
  // A tie that rounding hides: the edges (4,5,6) and (5,4,6) make exactly the same angle with the mouse (1,1,1) (the mouse is symmetric in x and y), though the two computed cosines differ
  // in the last digit (0.9869275424396533 and 0.98692754243965353, the second the larger): the lowest index still wins; with the mouse (1,1,2) the same.
  d8test::Check(ChooseSlideNeighbour(p, {P(5, 6, 6), P(6, 5, 6)}, Vector3d(1, 1, 1)) == 0 && ChooseSlideNeighbour(p, {P(5, 6, 6), P(6, 5, 6)}, Vector3d(1, 1, 2)) == 0 &&
                    ChooseSlideNeighbour(p, {P(6, 5, 6), P(5, 6, 6)}, Vector3d(1, 1, 1)) == 0,
                "two edges at exactly the same angle whose computed cosines differ in the last digit: the lower index wins");
  // SlideAlongEdge in three dimensions: p (1,2,3) towards (5,-2,11) (edge vector (4,-4,8)): fraction 0.25 -> (2,1,5); -0.5 -> (-1,4,-1); 1 -> the neighbour; 0 -> p.
  const Point3d q = P(1, 2, 3), r = P(5, -2, 11);
  d8test::Check(NearP(SlideAlongEdge(q, r, 0.25), P(2, 1, 5)) && NearP(SlideAlongEdge(q, r, -0.5), P(-1, 4, -1)) && NearP(SlideAlongEdge(q, r, 1.0), r) && NearP(SlideAlongEdge(q, r, 0.0), q),
                "the slide along an edge in three dimensions: fractions 0.25, -0.5, 1 and 0");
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
  // H7 hardening. Factors exactly at +-1 reach the rail ends with and without clamping; clamping leaves factors inside [-1, 1] alone; the factor is not clamped to a
  // narrower range (0.75 -> three quarters of each rail: (0,1.5,0), (1,3,0); -0.75 -> (0,-0.75,0), (1,-2.25,0)); a very large factor clamps to the rail end.
  d8test::Check(eq(SlideEdgeLoop(v, pos, neg, 1.0, true), pos) && eq(SlideEdgeLoop(v, pos, neg, 1.0, false), pos) && eq(SlideEdgeLoop(v, pos, neg, -1.0, true), neg) && eq(SlideEdgeLoop(v, pos, neg, -1.0, false), neg),
                "a factor of exactly +1 or -1 stops on the rail ends, clamped or not");
  d8test::Check(eq(SlideEdgeLoop(v, pos, neg, 0.75, true), {P(0, 1.5, 0), P(1, 3, 0)}) && eq(SlideEdgeLoop(v, pos, neg, -0.75, true), {P(0, -0.75, 0), P(1, -2.25, 0)}) &&
                    eq(SlideEdgeLoop(v, pos, neg, 0.75, false), {P(0, 1.5, 0), P(1, 3, 0)}),
                "factors inside [-1, 1] are the same clamped or not");
  d8test::Check(eq(SlideEdgeLoop(v, pos, neg, 100.0, true), pos) && eq(SlideEdgeLoop(v, pos, neg, -100.0, true), neg) && eq(SlideEdgeLoop(v, pos, neg, 3.0, false), {P(0, 6, 0), P(1, 12, 0)}) &&
                    eq(SlideEdgeLoop(v, pos, neg, -3.0, false), {P(0, -3, 0), P(1, -9, 0)}),
                "a huge factor clamps to the rail end; unclamped, 3 and -3 run three rails from the vertex");
  // a loop of three vertices keeps the order and slides each by its own rail; an empty loop gives an empty result; the other list sizes and an infinite factor are refused
  const std::vector<Point3d> v3 = {P(0, 0, 0), P(1, 0, 0), P(2, 0, 0)}, p3 = {P(0, 1, 0), P(1, 2, 0), P(2, 4, 0)}, n3 = {P(0, -2, 0), P(1, -4, 0), P(2, -8, 0)};
  d8test::Check(eq(SlideEdgeLoop(v3, p3, n3, 0.5, true), {P(0, 0.5, 0), P(1, 1, 0), P(2, 2, 0)}) && eq(SlideEdgeLoop(v3, p3, n3, -0.5, true), {P(0, -1, 0), P(1, -2, 0), P(2, -4, 0)}),
                "a loop of three vertices: every vertex uses its own rail, the last one too");
  d8test::Check(SlideEdgeLoop({}, {}, {}, 0.5, true).empty() && Throws([&] { SlideEdgeLoop(v, {P(0, 2, 0)}, neg, 0.5, true); }) && Throws([&] { SlideEdgeLoop(v, pos, neg, INFINITY, true); }) &&
                    Throws([&] { SlideEdgeLoop(v, pos, neg, -INFINITY, false); }),
                "an empty loop slides to an empty loop; a short positive rail list and an infinite factor are refused");
  // the rails need not be along y: v (1,1,1), positive rail end (3,5,-1), negative rail end (0,1,2): factor 0.5 -> (2,3,0); factor -0.5 -> (0.5,1,1.5)
  d8test::Check(eq(SlideEdgeLoop({P(1, 1, 1)}, {P(3, 5, -1)}, {P(0, 1, 2)}, 0.5, true), {P(2, 3, 0)}) && eq(SlideEdgeLoop({P(1, 1, 1)}, {P(3, 5, -1)}, {P(0, 1, 2)}, -0.5, true), {P(0.5, 1, 1.5)}),
                "rails in three dimensions: each coordinate follows its own rail");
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
  // H7 hardening. The rest of the corpus grid: seed measure at 5 degrees is the seed alone (from either end), neighbour measure at 25 and 35 follows every step.
  d8test::Check(FlatLinkedFacesFrom(strip, 0, 5, F::Seed) == std::vector<int>({0}) && FlatLinkedFacesFrom(strip, 2, 5, F::Seed) == std::vector<int>({2}) && FlatLinkedFacesFrom(strip, 3, 5, F::Seed) == std::vector<int>({3}),
                "seed measure at 5 degrees: the seed alone");
  d8test::Check(FlatLinkedFacesFrom(strip, 0, 25, F::Neighbour) == all && FlatLinkedFacesFrom(strip, 0, 35, F::Neighbour) == all && FlatLinkedFacesFrom(strip, 2, 5, F::Neighbour) == std::vector<int>({2}),
                "neighbour measure at 25 and 35 degrees: every face; at 5 degrees from face 2 only that face");
  d8test::Check(FlatLinkedFacesFrom(strip, 2, 25, F::Seed) == all && FlatLinkedFacesFrom(strip, 2, 35, F::Seed) == all && FlatLinkedFacesFrom(strip, 3, 25, F::Seed) == std::vector<int>({1, 2, 3}) &&
                    FlatLinkedFacesFrom(strip, 3, 15, F::Seed) == std::vector<int>({2, 3}) && FlatLinkedFacesFrom(strip, 3, 35, F::Seed) == all,
                "seed measure from face 2 at 25 and 35 degrees (all), from the end face 3: 15 -> 2 3, 25 -> 1 2 3, 35 -> all (the angle to the seed grows by 10 per face)");
  // a strip that turns and turns back: tilts 0, 10, 20, 10, 0 from the profile steps 0, 10, 10, -10, -10 degrees. Neighbour measure 15: every step is 10, all five faces.
  // Seed measure 15 from face 0: faces 0 and 1 (face 2 is 20 away and blocks the way to the faces behind it); seed measure 25 from face 0: all five (the largest angle is 20).
  {
    std::vector<std::vector<double>> w;
    double wx = 0, wz = 0;
    std::vector<std::pair<double, double>> pr = {{0, 0}};
    for (int a : {0, 10, 20, 10, 0}) {
      wx += std::cos(a * kPi / 180.0);
      wz += std::sin(a * kPi / 180.0);
      pr.push_back({wx, wz});
    }
    for (const auto& q : pr) w.push_back({q.first, 0, q.second});
    for (const auto& q : pr) w.push_back({q.first, 1, q.second});
    std::vector<std::vector<int>> wf;
    for (int i = 0; i < 5; ++i) wf.push_back({i, i + 1, 6 + i + 1, 6 + i});
    const Mesh bump = Build(w, wf);
    const std::vector<int> five = {0, 1, 2, 3, 4};
    d8test::Check(FlatLinkedFacesFrom(bump, 0, 15, F::Neighbour) == five && FlatLinkedFacesFrom(bump, 0, 15, F::Seed) == std::vector<int>({0, 1}) && FlatLinkedFacesFrom(bump, 0, 25, F::Seed) == five &&
                      FlatLinkedFacesFrom(bump, 4, 15, F::Seed) == std::vector<int>({3, 4}),
                  "a strip that turns back: the neighbour measure follows it, the seed measure stops at the face 20 degrees from the seed, and reaches the far faces again at 25");
  }
  // The limit itself is inside (the angle must EXCEED the limit to be left out). Coplanar faces are exactly 0 degrees apart: a flat sheet of three quads with angle 0 is all three
  // faces. The unit cube has faces exactly 90 degrees apart: seed measure at 90 reaches the four neighbours of the seed (not the opposite face at 180), at 89.9 the seed alone;
  // neighbour measure at 90 reaches all six, at 89.9 the seed alone.
  {
    const Mesh sheet3 = Build({{0, 0, 0}, {1, 0, 0}, {2, 0, 0}, {3, 0, 0}, {0, 1, 0}, {1, 1, 0}, {2, 1, 0}, {3, 1, 0}}, {{0, 1, 5, 4}, {1, 2, 6, 5}, {2, 3, 7, 6}});
    d8test::Check(FlatLinkedFacesFrom(sheet3, 0, 0.0, F::Seed) == std::vector<int>({0, 1, 2}) && FlatLinkedFacesFrom(sheet3, 1, 0.0, F::Seed) == std::vector<int>({0, 1, 2}) &&
                      FlatLinkedFacesFrom(sheet3, 0, 0.0, F::Neighbour) == std::vector<int>({0, 1, 2}),
                  "angle 0 selects the coplanar faces (an angle equal to the limit is not left out)");
    std::vector<std::vector<double>> cv;
    for (int z = 0; z < 2; ++z)
      for (int y = 0; y < 2; ++y)
        for (int x = 0; x < 2; ++x) cv.push_back({static_cast<double>(x), static_cast<double>(y), static_cast<double>(z)});
    const Mesh cube = Build(cv, {{0, 2, 3, 1}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}, {4, 5, 7, 6}});
    d8test::Check(FlatLinkedFacesFrom(cube, 0, 90.0, F::Seed) == std::vector<int>({0, 1, 2, 3, 4}) && FlatLinkedFacesFrom(cube, 0, 89.9, F::Seed) == std::vector<int>({0}) &&
                      FlatLinkedFacesFrom(cube, 0, 90.0, F::Neighbour) == std::vector<int>({0, 1, 2, 3, 4, 5}) && FlatLinkedFacesFrom(cube, 0, 89.9, F::Neighbour) == std::vector<int>({0}) &&
                      FlatLinkedFacesFrom(cube, 0, 180.0, F::Seed) == std::vector<int>({0, 1, 2, 3, 4, 5}),
                  "the cube: faces exactly 90 degrees apart are inside the limit 90, outside 89.9; the opposite face (180) needs the limit 180");
  }
  d8test::Check(Throws([&] { FlatLinkedFacesFrom(strip, -1, 15, F::Seed); }) && Throws([&] { FlatLinkedFacesFrom(strip, 4, 15, F::Seed); }) && Throws([&] { FlatLinkedFacesFrom(strip, 0, std::nan(""), F::Seed); }) &&
                    Throws([&] { FlatLinkedFacesFrom(strip, 0, INFINITY, F::Seed); }) && !Throws([&] { FlatLinkedFacesFrom(strip, 3, 0.0, F::Seed); }),
                "seed -1 and seed 4 (the face count) are out of range, a NaN or infinite angle is refused, angle 0 and the last face are fine");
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
  // H7 hardening. (1) Marks given in either vertex order are the same edge: {1,0} is the cube edge (0,1) and {7,6} the edge (6,7); they stay with keep sharp and are
  // reported once, as (0,1) and (6,7); a mark given twice in both orders is one edge.
  r = ShadeSmoothByAngle(cube, 90.0, true, {{1, 0}, {7, 6}, {7, 0}});
  d8test::Check(r.smooth && r.sharp_edges == std::vector<MeshEdgeKey>({{0, 1}, {6, 7}}), "keep sharp edges: marks given as (1,0) and (7,6) are the edges (0,1) and (6,7); (7,0) is not an edge");
  r = ShadeSmoothByAngle(cube, 90.0, true, {{0, 1}, {1, 0}});
  d8test::Check(r.sharp_edges == std::vector<MeshEdgeKey>({{0, 1}}), "the same edge marked in both orders is reported once");
  r = ShadeSmoothByAngle(cube, 90.0, true, {});
  d8test::Check(r.sharp_edges.empty() && r.smooth, "keep sharp edges with no earlier marks adds nothing");
  // (2) A tent of two quads that share the edge x = 1 and whose normals differ by exactly 60 degrees (the second quad leaves the shared edge at 60 degrees from the first
  // one's plane: direction (cos 60, 0, sin 60)): the dihedral measure is the angle between the face normals, 60 degrees, not its supplement 120. Vertices 0 (0,0,0) 1 (1,0,0)
  // 2 (1,1,0) 3 (0,1,0); 4 (1+cos 60, 0, sin 60) 5 (1+cos 60, 1, sin 60). The only inner edge is (1,2). Angle 59: sharp; 61: not sharp; 119 and 121 as well (not sharp).
  const double c60 = 0.5, s60 = std::sqrt(3.0) / 2.0;
  const Mesh tent = Build({{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}, {1 + c60, 0, s60}, {1 + c60, 1, s60}}, {{0, 1, 2, 3}, {2, 1, 4, 5}});
  d8test::Check(ShadeSmoothByAngle(tent, 59.0, false, {}).sharp_edges == std::vector<MeshEdgeKey>({{1, 2}}) && ShadeSmoothByAngle(tent, 61.0, false, {}).sharp_edges.empty() &&
                    ShadeSmoothByAngle(tent, 119.0, false, {}).sharp_edges.empty() && ShadeSmoothByAngle(tent, 121.0, false, {}).sharp_edges.empty(),
                "a tent with a 60 degree normal angle: sharp at 59, not sharp at 61, 119 and 121 (the measure is the normal angle, not its supplement)");
  r = ShadeSmoothByAngle(tent, 61.0, true, {{2, 1}, {0, 1}});
  d8test::Check(r.sharp_edges == std::vector<MeshEdgeKey>({{1, 2}, {0, 1}}) || r.sharp_edges == std::vector<MeshEdgeKey>({{0, 1}, {1, 2}}), "keep sharp on the tent: the old marks on mesh edges (2,1) and (0,1) are kept");
  d8test::Check(r.sharp_edges == std::vector<MeshEdgeKey>({{0, 1}, {1, 2}}), "the result is listed in ascending edge order");
  // (3) a tent opened the other way (valley): the second quad leaves the shared edge downwards at 60 degrees: the normals still differ by 60 degrees
  const Mesh valley = Build({{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}, {1 + c60, 0, -s60}, {1 + c60, 1, -s60}}, {{0, 1, 2, 3}, {2, 1, 4, 5}});
  d8test::Check(ShadeSmoothByAngle(valley, 59.0, false, {}).sharp_edges == std::vector<MeshEdgeKey>({{1, 2}}) && ShadeSmoothByAngle(valley, 61.0, false, {}).sharp_edges.empty(),
                "a valley fold of 60 degrees is measured the same: sharp at 59, not at 61");
  // (4) angle 180 and more marks nothing (no pair of normals is more than 180 apart); a huge angle is fine
  d8test::Check(ShadeSmoothByAngle(cube, 180.0, false, {}).sharp_edges.empty() && ShadeSmoothByAngle(cube, 1e6, false, {}).sharp_edges.empty() && !ShadeSmoothByAngle(cube, 0.0, false, {}).sharp_edges.empty(),
                "angle 180 and a huge angle mark nothing; angle 0 marks the cube's edges");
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
  // H7 hardening. (1) Paths run in either direction: from the far corner back to the origin (19 -> 0), and between the other corners, are the mirror of the forward paths.
  const std::vector<int> back_path = ShortestVertexPathAcrossFaces(grid, 19, 0);
  d8test::Check(back_path.size() == 5 && back_path.front() == 19 && back_path.back() == 0 && Near(length_of(back_path), 3.0 * std::sqrt(2.0) + 1.0, 1e-9) &&
                    ShortestVertexPathAcrossFaces(grid, 19, 0, true).size() == 5,
                "the way back from 19 to 0 is also 4 steps of total length 3 sqrt 2 + 1");
  const std::vector<int> other = ShortestVertexPathAcrossFaces(grid, 4, 15);  // corner (4,0) to corner (0,3): the same lattice distances mirrored
  d8test::Check(other.size() == 5 && other.front() == 4 && other.back() == 15 && Near(length_of(other), 3.0 * std::sqrt(2.0) + 1.0, 1e-9) && ShortestVertexPathAcrossFaces(grid, 15, 4).size() == 5,
                "the other diagonal of the lattice, in both directions, is also 4 steps");
  // (2) every step of a path joins two vertices of one face (a quad's corners, diagonal included), also for the way back and for the hop-count mode
  auto shares_face = [&](int a, int b) {
    for (const auto& f : faces)
      if (std::find(f.begin(), f.end(), a) != f.end() && std::find(f.begin(), f.end(), b) != f.end()) return true;
    return false;
  };
  bool all_in_faces = true;
  for (const auto& path : {face_path, back_path, other, ShortestVertexPathAcrossFaces(grid, 0, 19, true), ShortestVertexPathAcrossFaces(grid, 3, 16)})
    for (size_t i = 0; i + 1 < path.size(); ++i) all_in_faces = all_in_faces && shares_face(path[i], path[i + 1]);
  d8test::Check(all_in_faces, "every step of a face-stepping path lies in one face");
  // (3) a corner to the corner two quads away along one row: (0,0) -> (2,0) is two axis steps of length 2 by length, and the same two steps by hop count
  d8test::Check(ShortestVertexPathAcrossFaces(grid, 0, 2) == std::vector<int>({0, 1, 2}) && ShortestVertexPathAcrossFaces(grid, 0, 2, true).size() == 3 && ShortestVertexPathAcrossFaces(grid, 2, 0) == std::vector<int>({2, 1, 0}),
                "along one row of the lattice the path is the row itself, in both directions");
  // (4) the cost of a step is the distance, not its square: the wide quad A(0,0) B(4,0) C(4,1) D(0,1) with a notch point M (2, 0.2) in two triangles with A and B. Direct A -> B costs
  // 4; through M the cost is 2 sqrt(2^2 + 0.2^2) = 4.0199 > 4 (triangle inequality), so the direct step wins; with squared costs the way through M (8.08) would beat the direct one (16).
  const Mesh notch = Build({{0, 0, 0}, {4, 0, 0}, {4, 1, 0}, {0, 1, 0}, {2, 0.2, 0}, {1, -3, 0}, {3, -3, 0}}, {{0, 1, 2, 3}, {0, 4, 5}, {4, 1, 6}});
  d8test::Check(ShortestVertexPathAcrossFaces(notch, 0, 1) == std::vector<int>({0, 1}) && ShortestVertexPathAcrossFaces(notch, 1, 0) == std::vector<int>({1, 0}), "the step cost is the distance: the direct step across the wide quad beats the detour through the notch point");
  // (5) by hop count the fewest steps win even when the way is longer: A(0,0) and B(9,0) share no face. Two steps through C (4.5,3): length 2 sqrt(4.5^2 + 3^2) = 10.8167. Three steps A -> D(3,0.1)
  // -> E(6,0.1) -> B: length 3.0017 + 3 + 3.0017 = 9.0033. By length the three steps win, by hop count the two. The triangles hold the steps: (A,C,Y1) (C,B,Y2) (A,D,Y3) (D,E,Y4) (E,B,Y5), the Y points far
  // away on the other side so that no step through them is shorter.
  const Mesh hop = Build({{0, 0, 0}, {9, 0, 0}, {4.5, 3, 0}, {3, 0.1, 0}, {6, 0.1, 0}, {2, 30, 0}, {7, 30, 0}, {1.5, -30, 0}, {4.5, -30, 0}, {7.5, -30, 0}},
                         {{0, 2, 5}, {2, 1, 6}, {0, 3, 7}, {3, 4, 8}, {4, 1, 9}});
  const std::vector<int> by_len = ShortestVertexPathAcrossFaces(hop, 0, 1), by_hop = ShortestVertexPathAcrossFaces(hop, 0, 1, true);
  d8test::Check(by_len == std::vector<int>({0, 3, 4, 1}), "by length the three short steps through D and E win (9.0033 against 10.8167)");
  d8test::Check(by_hop == std::vector<int>({0, 2, 1}), "by hop count the two steps through C win although the way is longer");
  d8test::Check(ShortestEdgePath(hop, 0, 1) == std::vector<int>({0, 3, 4, 1}) && ShortestEdgePath(hop, 0, 1, true) == std::vector<int>({0, 2, 1}), "the edge path of the same mesh follows the same two modes");
  // (6) vertex index limits: -1 and the vertex count (20) are out of range for both ends
  d8test::Check(Throws([&] { ShortestVertexPathAcrossFaces(grid, -1, 3); }) && Throws([&] { ShortestVertexPathAcrossFaces(grid, 20, 3); }) && Throws([&] { ShortestVertexPathAcrossFaces(grid, 3, -1); }) &&
                    Throws([&] { ShortestVertexPathAcrossFaces(grid, 3, 20); }) && ShortestVertexPathAcrossFaces(grid, 19, 19) == std::vector<int>({19}),
                "vertex -1 and vertex 20 (the count) are refused at either end, the last vertex is fine");
}
