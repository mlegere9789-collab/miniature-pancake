// SQ20 r3 test repair for row D8-GH-CURVE-0076 (Offset Curve Loose: offset a curve by moving the control points of its control polygon).
//
// Gaps the mutation gate found: the old test used one flat polyline in the XY plane, so a plane whose normal has y or z parts, a stand-in distance, a repeated control point,
// a nearly closed polygon, a nearly vertical edge and the "doubles back" refusal were never exercised. Oracle (worked from the definition): the left normal of an edge e is
// n x e (n the unit plane normal); a control point with one edge moves by d times that unit normal, a point between two edges moves by d (l0 + l1)/(1 + l0.l1) (the mitre);
// a closed polygon uses its last and its first edge at the shared end point.
//  * Plane x = (3,0,0), y = (0,2,0) (normal +z, the axes need not be unit): polyline (0,0,0) (2,0,0) (2,2,0), d = 0.5: l0 = (0,1,0), l1 = z x y = (-1,0,0): the points move to
//    (0,0.5,0), (2,0,0) + 0.5 (-1,1,0) = (1.5,0.5,0) and (2,2,0) + 0.5 (-1,0,0) = (1.5,2,0). A negative distance mirrors the shifts: d = -0.5 gives (0,-0.5,0), (2.5,-0.5,0), (2.5,2,0).
//  * Tilted plane x = (1,0,0), y = (0,1,1): normal (0,-1,1)/sqrt 2; polyline (0,0,0) (2,0,0) (2,1,1): l0 = n x (1,0,0) = (0,s,s) with s = 1/sqrt 2, e1 = (0,s,s), l1 = n x e1 = (-1,0,0);
//    l0.l1 = 0, so the points move to (0, d s, d s), (2,0,0) + d (-1, s, s) and (2,1,1) + d (-1,0,0).
//  * Distance given as text acts as 1: the line (0,0,0) (2,0,0) becomes (0,1,0) (2,1,0).
//  * Closed square (0,0) (2,0) (2,2) (0,2) (0,0), d = 0.5: every corner moves 0.5 inwards along both axes: (0.5,0.5) (1.5,0.5) (1.5,1.5) (0.5,1.5) (0.5,0.5). The same square whose
//    last point is 1e-10 above the first is not closed: the first point moves by its own edge only (0,0.5) and the last by its own edge only: edge (0,2) -> (0,1e-10) points down, its
//    left normal is (1,0,0): (0.5, 1e-10).
//  * A repeated control point: (0,0,0) (1,0,0) (1,0,0) (1,1,0), d = 0.5: the zero-length edge is skipped and both copies take the mitre of the two real edges: (0.5,0.5) twice; the ends
//    move (0,0.5) and (0.5,1). A repeated first point (0,0,0) (0,0,0) (2,0,0): both copies move to (0,0.5,0), the end to (2,0.5,0).
//  * An edge a hair off the normal still works: (0,0,0) (1e-7,0,1) (the angle to the normal is 1e-7 radian): the left normal is (0,1,0)... for e = (1e-7,0,1)/|e| the vector n x e is
//    (0, 1e-7, 0)/|e| so the shift is (0,d,0): the start moves to (0,0.5,0). An edge exactly along the normal is flagged ("parallel to the plane normal").
//  * A polygon that doubles back, (0,0,0) (2,0,0) (0.5,0,0): at control point 1 the two left normals are opposite (1 + l0.l1 = 0): flagged, naming control point 1. A polygon with no
//    length, (1,1,1) (1,1,1), is flagged.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <string>
#include <vector>

#include "flow/FlowBlenderCommon.h"
#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;
namespace bl = dino8::flow::bl;
using dino8::kernel::Point3d;

struct Result {
  bool solved;
  std::string error;
  std::vector<Point3d> cv;
};

Result Offset(const std::vector<Point3d>& pts, const Value& dist, const Plane& plane) {
  Rig r("Offset Curve Loose");
  r.Feed(0, L({Value::Curve(bl::PolyCurve(pts, false))}));
  r.Set(1, dist);
  r.Set(2, Value::PlaneV(plane));
  r.Solve();
  Result res;
  res.error = r.node->error;
  const Value v = r.Item(0);
  res.solved = res.error.empty() && v.kind == Kind::Curve && v.curve;
  if (res.solved)
    for (int i = 0; i < v.curve->raw().CVCount(); ++i) {
      ON_3dPoint p;
      v.curve->raw().GetCV(i, p);
      res.cv.push_back(Point3d(p.x, p.y, p.z));
    }
  return res;
}

bool Matches(const Result& r, const std::vector<Point3d>& want, double tol = 1e-9) {
  if (!r.solved || r.cv.size() != want.size()) return false;
  for (size_t i = 0; i < want.size(); ++i)
    if (!(Near(r.cv[i].x, want[i].x, tol) && Near(r.cv[i].y, want[i].y, tol) && Near(r.cv[i].z, want[i].z, tol))) return false;
  return true;
}

std::string Show(const Result& r) {
  std::string s = r.solved ? "" : "error '" + r.error + "' ";
  for (const Point3d& p : r.cv) s += "(" + std::to_string(p.x) + "," + std::to_string(p.y) + "," + std::to_string(p.z) + ") ";
  return s;
}

}  // namespace

D8_EXTRA_TEST(Sq20R3OffsetCurveLooseOnTiltedAndScaledPlanesRepeatedPointsAndRefusals) {
  const double s = std::sqrt(0.5);
  Plane scaled;
  scaled.x = dino8::flow::Vector3d(3, 0, 0);
  scaled.y = dino8::flow::Vector3d(0, 2, 0);
  Plane world;
  const std::vector<Point3d> bend = {Point3d(0, 0, 0), Point3d(2, 0, 0), Point3d(2, 2, 0)};
  Result a = Offset(bend, N(0.5), scaled);
  Chk(Matches(a, {Point3d(0, 0.5, 0), Point3d(1.5, 0.5, 0), Point3d(1.5, 2, 0)}), "offset 0.5 of a left bend on a plane with long axes: (0,0.5) (1.5,0.5) (1.5,2) (got " + Show(a) + ")");
  Result b = Offset(bend, N(-0.5), scaled);
  Chk(Matches(b, {Point3d(0, -0.5, 0), Point3d(2.5, -0.5, 0), Point3d(2.5, 2, 0)}), "offset -0.5 goes to the right: (0,-0.5) (2.5,-0.5) (2.5,2) (got " + Show(b) + ")");
  Plane tilt;
  tilt.x = dino8::flow::Vector3d(1, 0, 0);
  tilt.y = dino8::flow::Vector3d(0, 1, 1);
  const double d = 0.5;
  Result t = Offset({Point3d(0, 0, 0), Point3d(2, 0, 0), Point3d(2, 1, 1)}, N(d), tilt);
  Chk(Matches(t, {Point3d(0, d * s, d * s), Point3d(2 - d, d * s, d * s), Point3d(2 - d, 1, 1)}), "offset 0.5 on a tilted plane: (0,ds,ds) (2-d,ds,ds) (2-d,1,1) (got " + Show(t) + ")");
  Result dt = Offset({Point3d(0, 0, 0), Point3d(2, 0, 0)}, T("far"), world);
  Chk(Matches(dt, {Point3d(0, 1, 0), Point3d(2, 1, 0)}), "a distance that is not a number acts as 1: (0,1) (2,1) (got " + Show(dt) + ")");
  const std::vector<Point3d> square = {Point3d(0, 0, 0), Point3d(2, 0, 0), Point3d(2, 2, 0), Point3d(0, 2, 0), Point3d(0, 0, 0)};
  Result c = Offset(square, N(0.5), world);
  Chk(Matches(c, {Point3d(0.5, 0.5, 0), Point3d(1.5, 0.5, 0), Point3d(1.5, 1.5, 0), Point3d(0.5, 1.5, 0), Point3d(0.5, 0.5, 0)}), "a closed square moves every corner 0.5 inwards (got " + Show(c) + ")");
  std::vector<Point3d> ajar = square;
  ajar.back() = Point3d(0, 1e-10, 0);
  Result o = Offset(ajar, N(0.5), world);
  Chk(Matches(o, {Point3d(0, 0.5, 0), Point3d(1.5, 0.5, 0), Point3d(1.5, 1.5, 0), Point3d(0.5, 1.5, 0), Point3d(0.5, 1e-10, 0)}),
      "a polygon whose end is 1e-10 from its start is not closed: the ends take their own edge only (got " + Show(o) + ")");
  Result rp = Offset({Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(1, 0, 0), Point3d(1, 1, 0)}, N(0.5), world);
  Chk(Matches(rp, {Point3d(0, 0.5, 0), Point3d(0.5, 0.5, 0), Point3d(0.5, 0.5, 0), Point3d(0.5, 1, 0)}), "a repeated control point: both copies take the mitre of the two real edges (got " + Show(rp) + ")");
  Result lead = Offset({Point3d(0, 0, 0), Point3d(0, 0, 0), Point3d(2, 0, 0)}, N(0.5), world);
  Chk(Matches(lead, {Point3d(0, 0.5, 0), Point3d(0, 0.5, 0), Point3d(2, 0.5, 0)}), "a repeated first control point: both copies move to (0,0.5), the end to (2,0.5) (got " + Show(lead) + ")");
  Result near = Offset({Point3d(0, 0, 0), Point3d(1e-7, 0, 1)}, N(0.5), world);
  Chk(near.solved && Near(near.cv[0].x, 0, 1e-9) && Near(near.cv[0].y, 0.5, 1e-9) && Near(near.cv[0].z, 0, 1e-9), "an edge 1e-7 radian off the plane normal still offsets: the start moves to (0,0.5,0) (got " + Show(near) + ")");
  Result up = Offset({Point3d(0, 0, 0), Point3d(0, 0, 1)}, N(0.5), world);
  Chk(!up.solved && up.error.find("parallel to the plane normal") != std::string::npos, "an edge along the plane normal is flagged: " + up.error);
  Result back = Offset({Point3d(0, 0, 0), Point3d(2, 0, 0), Point3d(0.5, 0, 0)}, N(0.5), world);
  Chk(!back.solved && back.error.find("doubles back") != std::string::npos && back.error.find("control point 1") != std::string::npos, "a polygon that doubles back is flagged naming control point 1: " + back.error);
  Result none = Offset({Point3d(1, 1, 1), Point3d(1, 1, 1)}, N(0.5), world);
  Chk(!none.solved && none.error.find("no length") != std::string::npos, "a control polygon with no length is flagged: " + none.error);
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
