// Squad "flow", wave 21, file D: Plane Origin Normal X (the plane from an origin, a normal and an X axis).
// Each test builds a real Flow graph around the component, solves it headlessly, saves it to .dflow text, reloads and solves again. Every expected value is a hand-worked example or
// a closed form written next to it; nothing is read back from the component under test.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;

bool Flagged(Rig& r) { return !r.node->error.empty() && r.Out(0).ItemCount() == 0; }
bool Close3(const Vector3d& p, double x, double y, double z, double tol) { return Near(p.x, x, tol) && Near(p.y, y, tol) && Near(p.z, z, tol); }
}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// D8-REVIT-CENSUS-1684 Plane.ByOriginNormalXAxis: a plane from an origin, a normal and an X axis.
// Clauses: (1) ports: Origin (point), Normal (vector), X Axis (vector) in; Plane out; palette Vector > Plane; defaults origin (0,0,0), normal Z, X axis X (the XY plane); (2) the plane's origin is Origin, its normal is the unit vector of Normal whatever its length, its X axis is the unit vector of X Axis
// with the part along the normal taken away, and its Y axis is the normal crossed with X (so X crossed with Y is the normal): origin (1,2,3), normal (0,0,5), X (3,0,0) -> X (1,0,0), Y (0,1,0), normal (0,0,1); normal (1,0,0), X (0,1,0) -> Y (0,0,1); normal (0,0,1), slanted X (1,0,1) -> X (1,0,0), Y (0,1,0);
// normal (1,1,0), X (0,0,1) -> X (0,0,1), Y (1,-1,0)/sqrt 2, normal (1,1,0)/sqrt 2; normal (0,0,-1), X (1,0,0) -> Y (0,-1,0), normal (0,0,-1); normal (2,2,1), X (1,-1,5) -> X (-1,-19,40)/sqrt 1962, Y (33,-27,-12)/sqrt 1962 (worked by taking away (X . n) n);
// (3) the three axes are unit length and at right angles, also for vectors of length 1e-6 and 1e6; (4) a zero Normal, a zero X Axis, an X Axis along the normal in the same or the opposite direction, and one whose component across the normal is 1e-12 of its length, exactly 1e-9 of its length (X = (1e-9,0,1) over Z) or 1e-12 of a long axis (1e-6, 0, 1e6) are flagged with no plane, while one whose component across
// it is 1e-6 of its length, or 1e-8 of a long axis ((1e-2,0,1e6) over Z), gives the plane with X across the normal; an X axis or a normal of length 1e-10 still gives its plane (X (1,0,0), Y (0,1,0)); an origin or normal that is text is flagged; (5) lists pair item by item; (6) the same after .dflow save and load; within 1e-12.
D8_EXTRA_TEST(Sq21FlowPlaneOriginNormalXMakesTheRightHandedPlane) {
  Chk(InPalette("Plane Origin Normal X", "Vector", "Plane"), "Plane Origin Normal X is in the palette under Vector > Plane");
  Chk(Palette("Plane Origin Normal X") && PortSignature(Palette("Plane Origin Normal X")->inputs) == "Origin:Point:item, Normal:Vector:item, X Axis:Vector:item" && PortSignature(Palette("Plane Origin Normal X")->outputs) == "Plane:Plane:item", "Plane Origin Normal X: the ports, in order, with their kinds");
  const double r2 = std::sqrt(2.0), r1962 = std::sqrt(1962.0);
  struct Row { const char* name; double o[3], n[3], x[3]; double px[3], py[3], pn[3]; };
  const Row rows[] = {
      {"flat", {1, 2, 3}, {0, 0, 5}, {3, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}},
      {"normal X", {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 1, 0}, {0, 0, 1}, {1, 0, 0}},
      {"slanted X", {0, 0, 0}, {0, 0, 1}, {1, 0, 1}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}},
      {"diagonal normal", {0, 0, 0}, {1, 1, 0}, {0, 0, 1}, {0, 0, 1}, {1 / r2, -1 / r2, 0}, {1 / r2, 1 / r2, 0}},
      {"downward normal", {-4, 5, 6}, {0, 0, -1}, {1, 0, 0}, {1, 0, 0}, {0, -1, 0}, {0, 0, -1}},
      {"skew", {0, 0, 0}, {2, 2, 1}, {1, -1, 5}, {-1 / r1962, -19 / r1962, 40 / r1962}, {33 / r1962, -27 / r1962, -12 / r1962}, {2.0 / 3, 2.0 / 3, 1.0 / 3}},
      {"tiny vectors", {0, 0, 0}, {0, 0, 1e-6}, {1e-6, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}},
      {"huge vectors", {0, 0, 0}, {0, 0, 1e6}, {1e6, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}},
      {"across 1e-6", {0, 0, 0}, {0, 0, 1}, {1e-6, 0, 1}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}},
      {"X axis of length 1e-10", {0, 0, 0}, {0, 0, 1}, {1e-10, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}},
      {"normal of length 1e-10", {0, 0, 0}, {0, 0, 1e-10}, {1, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}},
  };
  for (const Row& w : rows) {
    Rig r("Plane Origin Normal X");
    if (!r.node) { Chk(false, "Plane Origin Normal X can be added to a graph"); return; }
    r.Set(0, P(w.o[0], w.o[1], w.o[2])); r.Set(1, V(w.n[0], w.n[1], w.n[2])); r.Set(2, V(w.x[0], w.x[1], w.x[2]));
    BothWays(r, std::string("Plane Origin Normal X ") + w.name, [&](Rig& x, const std::string& what) {
      const Value v = x.Item(0);
      Chk(x.node->error.empty() && v.kind == Kind::Plane, what + ": a plane comes out");
      if (v.kind != Kind::Plane) return;
      Chk(Close3(Vector3d(v.plane.origin.x, v.plane.origin.y, v.plane.origin.z), w.o[0], w.o[1], w.o[2], 1e-12), what + ": the origin");
      Chk(Close3(v.plane.x, w.px[0], w.px[1], w.px[2], 1e-12), what + ": X axis");
      Chk(Close3(v.plane.y, w.py[0], w.py[1], w.py[2], 1e-12), what + ": Y axis");
      Chk(Close3(v.plane.Normal(), w.pn[0], w.pn[1], w.pn[2], 1e-12), what + ": the normal is X cross Y, the unit vector of Normal");
      Chk(Near(v.plane.x.Length(), 1, 1e-12) && Near(v.plane.y.Length(), 1, 1e-12) && Near(ON_DotProduct(v.plane.x, v.plane.y), 0, 1e-12), what + ": unit axes at right angles");
    });
  }
  {
    Rig d("Plane Origin Normal X");
    d.Solve();
    const Value v = d.Item(0);
    Chk(d.node->error.empty() && v.kind == Kind::Plane && Close3(v.plane.x, 1, 0, 0, 1e-12) && Close3(v.plane.y, 0, 1, 0, 1e-12) && Near(v.plane.origin.x, 0, 0) && Near(v.plane.origin.z, 0, 0), "the defaults: the XY plane at the origin");
  }
  struct Bad { const char* name; double n[3], x[3]; };
  const Bad bads[] = {
      {"zero normal", {0, 0, 0}, {1, 0, 0}},
      {"zero X axis", {0, 0, 1}, {0, 0, 0}},
      {"X along the normal", {0, 0, 1}, {0, 0, 5}},
      {"X against the normal", {0, 0, 1}, {0, 0, -5}},
      {"X across 1e-12", {0, 0, 1}, {1e-12, 0, 1}},
      {"normal of length 1e-12", {0, 0, 1e-12}, {1, 0, 0}},
      {"X axis of length 1e-12", {0, 0, 1}, {1e-12, 0, 0}},
      {"X across exactly 1e-9", {0, 0, 1}, {1e-9, 0, 1}},
      {"X across 1e-12 of a long axis", {0, 0, 1}, {1e-6, 0, 1e6}},
  };
  for (const Bad& w : bads) {
    Rig r("Plane Origin Normal X");
    r.Set(1, V(w.n[0], w.n[1], w.n[2])); r.Set(2, V(w.x[0], w.x[1], w.x[2]));
    r.Solve();
    Chk(Flagged(r), std::string("Plane Origin Normal X ") + w.name + ": flagged, no plane");
  }
  {
    // across the normal by 1e-8 of a long axis (above the 1e-9 limit): a plane with X = (1,0,0)
    Rig r("Plane Origin Normal X");
    r.Set(1, V(0, 0, 1)); r.Set(2, V(1e-2, 0, 1e6));
    r.Solve();
    Chk(r.node->error.empty() && r.Item(0).kind == Kind::Plane && Close3(r.Item(0).plane.x, 1, 0, 0, 1e-12), "an X axis (1e-2, 0, 1e6) over the normal Z is across it by 1e-8 and gives X = (1,0,0)");
    Rig t("Plane Origin Normal X");
    t.Set(0, T("not a point"));
    t.Solve();
    Chk(Flagged(t), "an origin that is text is flagged, no plane");
    Rig u("Plane Origin Normal X");
    u.Set(1, T("up"));
    u.Solve();
    Chk(Flagged(u), "a normal that is text is flagged, no plane");
  }
  {
    Rig r("Plane Origin Normal X");
    r.FeedList(0, {P(0, 0, 0), P(5, 5, 5)});
    r.FeedList(1, {V(0, 0, 1), V(1, 0, 0)});
    r.FeedList(2, {V(1, 0, 0), V(0, 0, 1)});
    r.Solve();
    const std::vector<Value> pl = r.Items(0);
    // second: normal (1,0,0), X (0,0,1) -> Y = (1,0,0) x (0,0,1) = (0*1 - 0*0, 0*0 - 1*1, 0) = (0,-1,0)
    Chk(pl.size() == 2 && pl[0].kind == Kind::Plane && Close3(pl[0].plane.y, 0, 1, 0, 1e-12) && pl[1].kind == Kind::Plane && Close3(pl[1].plane.x, 0, 0, 1, 1e-12) && Close3(pl[1].plane.y, 0, -1, 0, 1e-12) && Near(pl[1].plane.origin.x, 5, 1e-12), "two items pair up: the XY plane and the plane with normal X, X axis Z, Y axis -Y at (5,5,5)");
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
