// SQ20 r3 test repair: Solid Union (row D8-GH-XSECT-0024) and Line SDL (row D8-REVIT-CENSUS-1555).
//
// Solid Union takes solids from a list; an item that is not a solid (text, a number) has no mesh and takes no part. Oracle: boxes with closed-form volumes.
//   A = [0,2]^3 (volume 8), B = [1,3] x [0.5,2.5] x [0.5,2.5]: the overlap is [1,2] x [0.5,2] x [0.5,2] = 1 x 1.5 x 1.5 = 2.25, so the union is 8 + 8 - 2.25 = 13.75.
//   Text first, a number in the middle: the list ["x", A, 5, B] is the union of A and B: 13.75. A list of text and numbers alone has no solid: no output, no error.
//
// Merge Faces (row D8-GH-SURFACE-0055) with a Tolerance that is not a number uses the default 1e-6, not a looser one. A = [0,2] x [0,2] x [0,2] and B = [2,4] x [0,2] x [0,2.0001]
// are united. Faces that agree in their plane exactly and share a whole edge are joined whatever the tolerance: the two bottoms (z = 0) become one. The union then has these faces:
// left end, right end, bottom, front A, front B, back A, back B (their edges at x = 2 differ in length by 1e-4, so they are not joined at the default tolerance), top A (z = 2),
// top B (z = 2.0001) and the step between the tops: 10. A tolerance of 1e-3 is looser than the 1e-4 offsets, so faces that were kept apart by them are joined too: fewer faces,
// more joins. A text typed into the tolerance port, and a port left alone, act as the default 1e-6: 10 faces.
//
// Box Rectangle (row D8-GH-SURFACE-0051) on a rectangle that is tilted about every axis and does not touch the origin. Basis: n = (1,2,2)/3, u = (2,1,-2)/3 and
// v = n x u = (-2,2,-1)/3 are unit and mutually perpendicular (u.n = (2+2-4)/9 = 0; n x u = ((2)(-2)-(2)(1), (2)(2)-(1)(-2), (1)(1)-(2)(2))/9 = (-6,6,-3)/9), and u x v = n, so the
// corners O, O + 3u, O + 3u + 2v, O + 2v with O = (1,-2,3) run counter-clockwise seen from n. The box is that rectangle (3 x 2 = 6) pushed by h along n: volume 6 |h|, surface
// area 2 x 6 + 10 |h|, and its bounding box is the box of the eight corners (four base corners and the same moved by h n). With h = 1.5 the volume is 9 and the area 27.
// A height that is not a number (text) acts as the port default 10: volume 60, and so does a port left alone.
//
// Line SDL with a Direction that is not a vector (a text typed into the port) falls back to the default direction X: from (1,2,3) with length 3 it ends at (4,2,3).
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <vector>

#include "dino8/kernel/boolean_general.h"
#include "flow/FlowBlenderCommon.h"
#include "sq6_nodes_support.h"

namespace {
using dino8::kernel::Brep;
}

D8_EXTRA_TEST(Sq20R3SolidUnionIgnoresItemsThatAreNotSolids) {
  using namespace sq6n;
  auto box = [](double x0, double y0, double z0, double x1, double y1, double z1) { return Value::BrepV(Brep::Box(x0, y0, z0, x1, y1, z1)); };
  const Value a = box(0, 0, 0, 2, 2, 2), b = box(1, 0.5, 0.5, 3, 2.5, 2.5);
  Rig r("Solid Union");
  r.Feed(0, L({T("x"), a, N(5), b}));
  BothWays(r, "Solid Union with a text and a number among the solids", [&](Rig& x, const std::string& w) {
    const std::vector<Value> m = x.Items(0);
    Chk(x.node->error.empty() && m.size() == 1 && m[0].mesh && Near(m[0].mesh->Volume(), 13.75, 1e-9), w + ": the union of A and B, volume 13.75" + (m.size() == 1 && m[0].mesh ? " (got " + std::to_string(m[0].mesh->Volume()) + ")" : " (no mesh)"));
  });
  Rig lead("Solid Union");
  lead.Feed(0, L({T("x"), a}));
  lead.Solve();
  const std::vector<Value> m1 = lead.Items(0);
  Chk(lead.node->error.empty() && m1.size() == 1 && m1[0].mesh && Near(m1[0].mesh->Volume(), 8.0, 1e-9), "a text first, then one box: that box, volume 8");
  Rig none("Solid Union");
  none.Feed(0, L({T("x"), N(5)}));
  none.Solve();
  Chk(none.node->error.empty() && none.Out(0).ItemCount() == 0, "text and a number alone hold no solid: no output and no error");
}

D8_EXTRA_TEST(Sq20R3MergeFacesFallsBackToTheDefaultToleranceForANonNumber) {
  using namespace sq6n;
  using dino8::kernel::BooleanOp;
  const Brep u = dino8::kernel::BooleanCombineGeneral(Brep::Box(0, 0, 0, 2, 2, 2), Brep::Box(2, 0, 0, 4, 2, 2.0001), BooleanOp::Union);
  auto faces_with = [&](bool has_tol, const Value& tol, double* merged) {
    Rig r("Merge Faces");
    r.Feed(0, L({Value::BrepV(u)}));
    if (has_tol) r.Set(1, tol);
    r.Solve();
    const std::vector<Value> b = r.Items(0);
    if (merged) *merged = r.Num(1);
    return b.size() == 1 && b[0].brep ? b[0].brep->LiveFaceCount() : -1;
  };
  double j6 = 0, j3 = 0, jt = 0, jd = 0;
  const int f6 = faces_with(true, N(1e-6), &j6), f3 = faces_with(true, N(1e-3), &j3), ft = faces_with(true, T("loose"), &jt), fd = faces_with(false, Value::Null(), &jd);
  Chk(f6 == 10, "tolerance 1e-6: the united boxes keep 10 faces (got " + std::to_string(f6) + ")");
  Chk(f3 > 0 && f3 < f6 && j3 > j6, "tolerance 1e-3 joins faces that 1e-6 keeps apart: fewer faces (" + std::to_string(f3) + ") and more joins (" + std::to_string(j3) + " against " + std::to_string(j6) + ")");
  Chk(ft == f6 && jt == j6 && fd == f6 && jd == j6, "a text for the tolerance and an untouched tolerance port act as 1e-6: the same faces and joins as an explicit 1e-6");
  // a tolerance that is not a finite number above 0 is flagged and gives no Brep: negative, infinite, not-a-number
  const double bad_tol[3] = {-1e-6, std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN()};
  int flagged = 0;
  for (double bt : bad_tol) {
    Rig r("Merge Faces");
    r.Feed(0, L({Value::BrepV(u)}));
    r.Set(1, N(bt));
    r.Solve();
    if (!r.node->error.empty() && r.Out(0).ItemCount() == 0 && r.Out(1).ItemCount() == 0) ++flagged;
  }
  Chk(flagged == 3, "a tolerance of -1e-6, infinity or NaN is flagged with no Brep and no count (" + std::to_string(flagged) + " of 3)");
}

D8_EXTRA_TEST(Sq20R3BoxRectangleOnATiltedRectangleAwayFromTheOrigin) {
  using namespace sq6n;
  namespace bl = dino8::flow::bl;
  const double n[3] = {1.0 / 3, 2.0 / 3, 2.0 / 3}, u[3] = {2.0 / 3, 1.0 / 3, -2.0 / 3}, v[3] = {-2.0 / 3, 2.0 / 3, -1.0 / 3}, o[3] = {1, -2, 3};
  auto corner = [&](double a, double b, double h, int k) { return o[k] + a * u[k] + b * v[k] + h * n[k]; };
  const double ab[4][2] = {{0, 0}, {3, 0}, {3, 2}, {0, 2}};
  std::vector<dino8::kernel::Point3d> pts;
  for (const auto& q : ab) pts.push_back(dino8::kernel::Point3d(corner(q[0], q[1], 0, 0), corner(q[0], q[1], 0, 1), corner(q[0], q[1], 0, 2)));
  auto run = [&](bool set, const Value& h, double height, const std::string& what) {
    Rig r("Box Rectangle");
    r.Feed(0, L({Value::Curve(bl::PolyCurve(pts, true))}));
    if (set) r.Set(1, h);
    BothWays(r, what, [&](Rig& x, const std::string& w) {
      const std::vector<Value> b = x.Items(0);
      Chk(x.node->error.empty() && b.size() == 1 && b[0].brep && b[0].brep->raw().IsSolid(), w + ": a closed solid comes out");
      if (b.size() != 1 || !b[0].brep) return;
      Chk(Near(std::fabs(b[0].brep->Volume()), 6.0 * std::fabs(height), 1e-8) && Near(b[0].brep->Area(), 12.0 + 10.0 * std::fabs(height), 1e-8), w + ": volume 6 |h| and area 12 + 10 |h|");
      double lo[3] = {1e300, 1e300, 1e300}, hi[3] = {-1e300, -1e300, -1e300};
      for (const auto& q : ab)
        for (double t : {0.0, height})
          for (int k = 0; k < 3; ++k) {
            lo[k] = std::min(lo[k], corner(q[0], q[1], t, k));
            hi[k] = std::max(hi[k], corner(q[0], q[1], t, k));
          }
      const dino8::kernel::BoundingBox bb = b[0].brep->GetTightBoundingBox();
      Chk(Near(bb.min.x, lo[0], 1e-8) && Near(bb.min.y, lo[1], 1e-8) && Near(bb.min.z, lo[2], 1e-8) && Near(bb.max.x, hi[0], 1e-8) && Near(bb.max.y, hi[1], 1e-8) && Near(bb.max.z, hi[2], 1e-8),
          w + ": bounding box of the eight corners");
    });
  };
  run(true, N(1.5), 1.5, "Box Rectangle tilted about every axis, height 1.5");
  run(true, N(-1.5), -1.5, "Box Rectangle tilted about every axis, height -1.5");
  run(true, T("tall"), 10.0, "Box Rectangle with a text for the height");
  run(false, Value::Null(), 10.0, "Box Rectangle with the height port left alone");
}

D8_EXTRA_TEST(Sq20R3LineSdlWithANonVectorDirectionRunsAlongX) {
  using namespace sq6n;
  Rig r("Line SDL");
  r.Set(0, P(1, 2, 3));
  r.Set(1, T("up"));
  r.Set(2, N(3));
  r.Solve();
  const Value v = r.Item(0);
  Chk(r.node->error.empty() && v.kind == Kind::Curve && v.curve, "a text for the direction still gives a line");
  if (v.kind != Kind::Curve || !v.curve) return;
  const dino8::kernel::Point3d e = v.curve->PointAt(v.curve->Domain().max);
  Chk(Near(e.x, 4, 1e-12) && Near(e.y, 2, 1e-12) && Near(e.z, 3, 1e-12), "the line runs along the default direction X: from (1,2,3) to (4,2,3)");
  // A length that is not a number (a text) is the default 1: from (1,2,3) along (0,3,4) (unit (0,0.6,0.8)) it ends at (1,2.6,3.8).
  Rig t("Line SDL");
  t.Set(0, P(1, 2, 3));
  t.Set(1, V(0, 3, 4));
  t.Set(2, T("long"));
  t.Solve();
  const Value tv = t.Item(0);
  Chk(t.node->error.empty() && tv.kind == Kind::Curve && tv.curve, "a text for the length still gives a line");
  if (tv.kind == Kind::Curve && tv.curve) {
    const dino8::kernel::Point3d te = tv.curve->PointAt(tv.curve->Domain().max);
    Chk(Near(te.x, 1, 1e-12) && Near(te.y, 2.6, 1e-12) && Near(te.z, 3.8, 1e-12), "the line runs the default length 1: from (1,2,3) along (0,3,4) to (1,2.6,3.8)");
  }
  const NodeDef* def = Palette("Line SDL");
  Chk(def && def->description.find("start + unit(direction) * length") != std::string::npos && def->description.find("negative length runs against the direction") != std::string::npos,
      "the description of Line SDL states the end point rule and the negative length");
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
