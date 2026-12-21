// SQ20 r3 test repair for two Vector / Surface components of the flow engine: Align Plane (row D8-GH-VECTOR-0058) and Center Box (row D8-GH-SURFACE-0048).
//
// Gaps the mutation gate found: the old tests used planes whose axes are unit length and lie in a coordinate plane (so a normalisation of the normal or of the axes,
// or a sign in the projection, changes nothing) and never gave a direction or a size that is not a number (so the stand-in values were never read).
//
// Align Plane. The rotated orthonormal frame u = (2,1,-2)/3, v = (-2,2,-1)/3, n = (1,2,2)/3 (u.v = (-4+2+2)/9 = 0, u.n = (2+2-4)/9 = 0, v.n = (-2+4-2)/9 = 0, u x v = n) with
//   the plane axes made 2 u and 3 v (not unit, perpendicular, normal direction n, no zero component anywhere) and the direction d = (1,1,1):
//   d.n = 5/3, projection d - (5/3) n = (1 - 5/9, 1 - 10/9, 1 - 10/9) = (4,-1,-1)/9, length sqrt 18 / 9, new X = (4,-1,-1)/sqrt 18;
//   new Y = n x X: (1,2,2) x (4,-1,-1) = (2(-1) - 2(-1), 2*4 - 1(-1), 1(-1) - 2*4) = (0, 9, -9), divided by 3 sqrt 18: Y = (0, 1, -1)/sqrt 2.
//   Angle from the old X u to the new X about n: cos = u.X = (8 - 1 + 2)/(3 sqrt 18) = 1/sqrt 2; sin = (u x X).n with (2,1,-2) x (4,-1,-1) = (-3,-6,-6): (-3 - 12 - 12)/(9 sqrt 18)
//   = -1/sqrt 2; so the angle is -pi/4. The origin stays.
//   A direction that is not a vector means the direction (1,0,0): on the plane X = (0,1,0), Y = (-1,0,0) (normal +z) the new X is (1,0,0), the new Y is n x X = (0,1,0) and the angle
//   from (0,1,0) to (1,0,0) about +z is -pi/2; on the plane X = (0,1,0), Y = (0,0,1) (normal +x) the direction (1,0,0) is along the normal, so the component is flagged.
//
// Center Box. The same frame with the plane axes 2 u and 0.5 v at the origin (1,-2,3), sizes 3, 4, 5 (half sizes 1.5, 2, 2.5): volume 60, area 2 (12 + 15 + 20) = 94 (the axes are
//   directions, the sizes are lengths) and the extent about the centre along world axis k is hx |u_k| + hy |v_k| + hz |n_k|: x: 1.5 (2/3) + 2 (2/3) + 2.5 (1/3) = 19/6, y: 1.5 (1/3) +
//   2 (2/3) + 2.5 (2/3) = 7/2, z: 1.5 (2/3) + 2 (1/3) + 2.5 (2/3) = 1 + 2/3 + 5/3 = 10/3, so the bounding box is [1 - 19/6, 1 + 19/6] x [-2 - 7/2, -2 + 7/2]
//   x [3 - 10/3, 3 + 10/3].
//   Sizes left alone are 10 each: the world XY plane gives a cube of side 10 about the origin: volume 1000, area 600, every half extent 5. Sizes below 1 are sizes like any other:
//   0.5 x 0.25 x 0.75 has volume 0.09375, area 2 (0.125 + 0.375 + 0.1875) = 1.375, half extents 0.25, 0.125, 0.375.
//   A skewed plane (X (1,0,0), Y (1,1,0): 45 degrees between the axes) gives a parallelepiped with edges along the unit axes and the unit normal (0,0,1): sizes 2, 2, 4 have the base
//   2 x 2 x sin 45 = 2 sqrt 2 and the volume 8 sqrt 2 = 11.3137085; its half extents are x: 1 + 1/sqrt 2 = 1.7071068, y: 1/sqrt 2 = 0.7071068, z: 2.
//   A size that is not a number is read as 10: at the origin in the XY plane, sizes (text, 4, 5) give the box x +-5, y +-2, z +-2.5, (3, text, 5) give x +-1.5, y +-5, z +-2.5,
//   (3, 4, text) give x +-1.5, y +-2, z +-5; the volume is 10 * 4 * 5 = 200, 3 * 10 * 5 = 150 and 3 * 4 * 10 = 120.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <string>
#include <vector>

#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;

bool Close(const dino8::flow::Vector3d& a, double x, double y, double z, double tol = 1e-12) { return Near(a.x, x, tol) && Near(a.y, y, tol) && Near(a.z, z, tol); }

}  // namespace

D8_EXTRA_TEST(Sq20R3AlignPlaneOnAScaledTurnedFrameAndFallbackDirection) {
  using namespace sq6n;
  const double pi = 3.14159265358979323846;
  const double r18 = std::sqrt(18.0), r2 = std::sqrt(2.0);
  Plane pl;
  pl.origin = dino8::flow::Point3d(1, 2, 3);
  pl.x = dino8::flow::Vector3d(4.0 / 3, 2.0 / 3, -4.0 / 3);   // 2 u
  pl.y = dino8::flow::Vector3d(-2.0, 2.0, -1.0);              // 3 v
  {
    Rig r("Align Plane");
    r.Set(0, Value::PlaneV(pl));
    r.Set(1, V(1, 1, 1));
    BothWays(r, "Align Plane on a scaled turned frame", [&](Rig& x, const std::string& w) {
      const Value item = x.Item(0);
      Chk(item.kind == Kind::Plane, w + ": a plane comes out");
      if (item.kind != Kind::Plane) return;
      Chk(Close(item.plane.origin, 1, 2, 3), w + ": the origin stays");
      Chk(Close(item.plane.x, 4 / r18, -1 / r18, -1 / r18), w + ": X is (4,-1,-1)/sqrt 18");
      Chk(Close(item.plane.y, 0, 1 / r2, -1 / r2), w + ": Y is (0,1,-1)/sqrt 2");
      Chk(Near(x.Num(1), -pi / 4, 1e-12), w + ": the angle is -pi/4 (got " + std::to_string(x.Num(1)) + ")");
    });
  }
  {
    Plane rot;
    rot.x = dino8::flow::Vector3d(0, 1, 0);
    rot.y = dino8::flow::Vector3d(-1, 0, 0);
    Rig r("Align Plane");
    r.Set(0, Value::PlaneV(rot));
    r.Set(1, T("towards the sun"));
    r.Solve();
    const Value item = r.Item(0);
    Chk(r.node->error.empty() && item.kind == Kind::Plane && Close(item.plane.x, 1, 0, 0) && Close(item.plane.y, 0, 1, 0) && Near(r.Num(1), -pi / 2, 1e-12),
        "a direction that is not a vector means (1,0,0): X (1,0,0), Y (0,1,0), angle -pi/2 (error '" + r.node->error + "')");
  }
  {
    Plane facing;
    facing.x = dino8::flow::Vector3d(0, 1, 0);
    facing.y = dino8::flow::Vector3d(0, 0, 1);
    Rig r("Align Plane");
    r.Set(0, Value::PlaneV(facing));
    r.Set(1, T("towards the sun"));
    r.Solve();
    Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, "on a plane whose normal is +x the stand-in direction (1,0,0) is along the normal: flagged, no plane");
  }
  {
    // A plane whose two axes lie on one line has no normal: flagged as a degenerate plane (not as a direction problem).
    Plane flat;
    flat.x = dino8::flow::Vector3d(1, 0, 0);
    flat.y = dino8::flow::Vector3d(2, 0, 0);
    Rig r("Align Plane");
    r.Set(0, Value::PlaneV(flat));
    r.Set(1, V(0, 1, 0));
    r.Solve();
    Chk(r.node->error.find("plane is degenerate") != std::string::npos && r.Out(0).ItemCount() == 0, "a plane with parallel axes is flagged as degenerate: " + r.node->error);
  }
}

D8_EXTRA_TEST(Sq20R3CenterBoxOnATurnedPlaneAndSizesThatAreNotNumbers) {
  using namespace sq6n;
  {
    Plane pl;
    pl.origin = dino8::flow::Point3d(1, -2, 3);
    pl.x = dino8::flow::Vector3d(4.0 / 3, 2.0 / 3, -4.0 / 3);   // 2 u
    pl.y = dino8::flow::Vector3d(-1.0 / 3, 1.0 / 3, -1.0 / 6);  // 0.5 v
    Rig r("Center Box");
    r.Set(0, Value::PlaneV(pl));
    r.Set(1, N(3));
    r.Set(2, N(4));
    r.Set(3, N(5));
    BothWays(r, "Center Box on a turned plane with long and short axes", [&](Rig& x, const std::string& w) {
      const std::vector<Value> b = x.Items(0);
      Chk(b.size() == 1 && b[0].kind == Kind::Brep && b[0].brep && b[0].brep->raw().IsSolid(), w + ": a closed solid comes out");
      if (b.size() != 1 || !b[0].brep) return;
      Chk(Near(b[0].brep->Volume(), 60.0, 1e-8) && Near(b[0].brep->Area(), 94.0, 1e-8), w + ": volume 60 and area 94");
      const dino8::kernel::BoundingBox bb = b[0].brep->GetTightBoundingBox();
      const double ex = 19.0 / 6, ey = 7.0 / 2, ez = 10.0 / 3;
      Chk(Near(bb.min.x, 1 - ex, 1e-8) && Near(bb.max.x, 1 + ex, 1e-8) && Near(bb.min.y, -2 - ey, 1e-8) && Near(bb.max.y, -2 + ey, 1e-8) && Near(bb.min.z, 3 - ez, 1e-8) &&
              Near(bb.max.z, 3 + ez, 1e-8),
          w + ": bounding box [1 +- 19/6] x [-2 +- 7/2] x [3 +- 10/3] (got " + std::to_string(bb.min.x) + " " + std::to_string(bb.max.x) + ", " + std::to_string(bb.min.y) + " " + std::to_string(bb.max.y) + ", " +
              std::to_string(bb.min.z) + " " + std::to_string(bb.max.z) + ")");
    });
  }
  {
    Rig r("Center Box");
    r.Solve();
    const std::vector<Value> b = r.Items(0);
    Chk(r.node->error.empty() && b.size() == 1 && b[0].brep && Near(b[0].brep->Volume(), 1000.0, 1e-8) && Near(b[0].brep->Area(), 600.0, 1e-8), "Center Box with every input left alone is a cube of side 10: volume 1000, area 600");
    if (b.size() == 1 && b[0].brep) {
      const dino8::kernel::BoundingBox bb = b[0].brep->GetTightBoundingBox();
      Chk(Near(bb.min.x, -5, 1e-8) && Near(bb.max.x, 5, 1e-8) && Near(bb.min.y, -5, 1e-8) && Near(bb.max.y, 5, 1e-8) && Near(bb.min.z, -5, 1e-8) && Near(bb.max.z, 5, 1e-8), "the default cube is centred on the origin");
    }
  }
  {
    Rig r("Center Box");
    r.Set(1, N(0.5));
    r.Set(2, N(0.25));
    r.Set(3, N(0.75));
    r.Solve();
    const std::vector<Value> b = r.Items(0);
    Chk(r.node->error.empty() && b.size() == 1 && b[0].brep && Near(b[0].brep->Volume(), 0.09375, 1e-9) && Near(b[0].brep->Area(), 1.375, 1e-9), "Center Box with sizes below 1: 0.5 x 0.25 x 0.75 has volume 0.09375 and area 1.375");
    if (b.size() == 1 && b[0].brep) {
      const dino8::kernel::BoundingBox bb = b[0].brep->GetTightBoundingBox();
      Chk(Near(bb.max.x, 0.25, 1e-9) && Near(bb.max.y, 0.125, 1e-9) && Near(bb.max.z, 0.375, 1e-9) && Near(bb.min.x, -0.25, 1e-9) && Near(bb.min.y, -0.125, 1e-9) && Near(bb.min.z, -0.375, 1e-9), "the small box has half extents 0.25, 0.125, 0.375");
    }
  }
  {
    Plane skew;
    skew.x = dino8::flow::Vector3d(1, 0, 0);
    skew.y = dino8::flow::Vector3d(1, 1, 0);
    Rig r("Center Box");
    r.Set(0, Value::PlaneV(skew));
    r.Set(1, N(2));
    r.Set(2, N(2));
    r.Set(3, N(4));
    r.Solve();
    const std::vector<Value> b = r.Items(0);
    Chk(r.node->error.empty() && b.size() == 1 && b[0].brep && Near(b[0].brep->Volume(), 8 * std::sqrt(2.0), 1e-8), "Center Box on a skewed plane: the volume is 2 x 2 x 4 x sin 45 = 11.3137085");
    if (b.size() == 1 && b[0].brep) {
      const dino8::kernel::BoundingBox bb = b[0].brep->GetTightBoundingBox();
      Chk(Near(bb.max.x, 1 + std::sqrt(0.5), 1e-8) && Near(bb.min.x, -1 - std::sqrt(0.5), 1e-8) && Near(bb.max.y, std::sqrt(0.5), 1e-8) && Near(bb.min.y, -std::sqrt(0.5), 1e-8) && Near(bb.max.z, 2, 1e-8) && Near(bb.min.z, -2, 1e-8),
          "the skewed box has half extents 1.7071068, 0.7071068 and 2");
    }
  }
  struct Case {
    int bad;
    double vol, hx, hy, hz;
  };
  const Case cases[] = {{1, 200, 5, 2, 2.5}, {2, 150, 1.5, 5, 2.5}, {3, 120, 1.5, 2, 5}};
  for (const Case& cs : cases) {
    Rig r("Center Box");
    r.Set(1, cs.bad == 1 ? T("wide") : N(3));
    r.Set(2, cs.bad == 2 ? T("deep") : N(4));
    r.Set(3, cs.bad == 3 ? T("tall") : N(5));
    r.Solve();
    const std::vector<Value> b = r.Items(0);
    Chk(r.node->error.empty() && b.size() == 1 && b[0].brep, "Center Box with a text for size " + std::to_string(cs.bad) + " builds a box");
    if (b.size() != 1 || !b[0].brep) continue;
    const dino8::kernel::BoundingBox bb = b[0].brep->GetTightBoundingBox();
    Chk(Near(b[0].brep->Volume(), cs.vol, 1e-8) && Near(bb.max.x, cs.hx, 1e-8) && Near(bb.min.x, -cs.hx, 1e-8) && Near(bb.max.y, cs.hy, 1e-8) && Near(bb.min.y, -cs.hy, 1e-8) &&
            Near(bb.max.z, cs.hz, 1e-8) && Near(bb.min.z, -cs.hz, 1e-8),
        "a size that is not a number is 10: size " + std::to_string(cs.bad) + " gives volume " + std::to_string(cs.vol) + " and half extents as worked by hand");
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
