// Squad "flow", wave 26, brep topology and ellipse components: Solid.Faces, Topology.Edges, Edge.AdjacentFaces, Ellipse.ByPlaneRadii and Ellipse.ByOriginRadii.
// Each test builds a real Flow graph around the component, solves it headlessly, saves it to .dflow text, reloads and solves again. Every expected value is a closed form of a
// box (3 x 4 x 6), a cylinder (radius 1.5, height 4) or an ellipse (equation, area pi a b, perimeter integral summed in the test), or a count worked out by hand.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/brep.h"
#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;
using dino8::kernel::Brep;
using dino8::kernel::Point3d;
using dino8::kernel::Vector3d;

const double kPi = 3.14159265358979323846;
std::string F(double x) { char b[48]; std::snprintf(b, sizeof b, "%.10g", x); return b; }
bool Sorted(std::vector<double> got, std::vector<double> want, double rel) {
  std::sort(got.begin(), got.end());
  std::sort(want.begin(), want.end());
  if (got.size() != want.size()) return false;
  for (size_t i = 0; i < got.size(); ++i) if (!(std::fabs(got[i] - want[i]) <= rel * std::max(1.0, std::fabs(want[i])))) return false;
  return true;
}
ON_BoundingBox BoxOf(const Brep& b) { ON_BoundingBox bb; b.raw().GetTightBoundingBox(bb); return bb; }
// The box of the vertices of a brep (the corners of a box face; the tight box of a face brep also covers its untrimmed surface).
ON_BoundingBox VertexBox(const Brep& b) {
  ON_BoundingBox bb;
  for (int i = 0; i < b.raw().m_V.Count(); ++i) bb.Set(b.raw().m_V[i].point, i > 0);
  return bb;
}
// The flat axis of a one-face planar brep (the coordinate whose extent is 0) and its value; -1 when no axis is flat.
int FlatAxis(const ON_BoundingBox& bb, double& at) {
  for (int a = 0; a < 3; ++a) if (std::fabs(bb.m_max[a] - bb.m_min[a]) < 1e-9) { at = bb.m_min[a]; return a; }
  return -1;
}

// ---------------------------------------------------------------------------------------------------------------------
// Solid.Faces. Clauses: (1) port Solid (brep) in; Faces (breps) and Count (integer) out; (2) a welded box 3 x 4 x 6 from (1,2,3) to (4,6,9) has Count 6; each face is a one-face brep, flat (the product of its two extents is its area: 3x4, 3x6, 4x6 twice, so 12, 12, 18, 18, 24, 24), the six faces are flat on the six planes
// x=1, x=4, y=2, y=6, z=3, z=9, one each, and the faces come in the brep's own face order (face i is flat where the original face i of the box is); (3) a welded cylinder of radius 1.5 and height 4 has Count 3: a flat cap at z = 0, a flat cap at z = 4 (each 3 across) and the wall (3 across, from z = 0 to z = 4);
// (4) the faces of an open one-face brep are that one face; (5) a value that is not a brep and a brep without faces are flagged with no output; (6) the same after .dflow save and load.
D8_EXTRA_TEST(Sq26FlowSolidFacesOfBoxAndCylinder) {
  Chk(InPalette("Solid.Faces", "Surface", "Analysis"), "Solid.Faces is in the palette under Surface > Analysis");
  Chk(Palette("Solid.Faces") && PortSignature(Palette("Solid.Faces")->inputs) == "Solid:Brep:item" && PortSignature(Palette("Solid.Faces")->outputs) == "Faces:Brep:item, Count:Integer:item", "Solid.Faces: ports in order");
  const Brep box = Brep::BoxWelded(1, 2, 3, 4, 6, 9);
  {
    Rig r("Solid.Faces");
    r.FeedList(0, {Value::BrepV(box)});
    BothWays(r, "Solid.Faces of a box", [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty() && x.Out(0).ItemCount() == 6 && x.Item(1).num == 6, what + ": 6 faces, Count 6");
      std::set<std::pair<int, double>> planes;
      std::vector<double> areas;
      bool ok = x.Out(0).ItemCount() == 6;
      for (size_t i = 0; ok && i < 6; ++i) {
        const Value f = x.Item(0, i);
        ok = f.kind == Kind::Brep && f.brep && f.brep->raw().m_F.Count() == 1;
        if (!ok) break;
        double at = 0;
        const ON_BoundingBox fb = BoxOf(*f.brep);
        const int axis = FlatAxis(fb, at);
        ok = axis >= 0;
        if (!ok) break;
        double area = 1;  // the area of a flat box face is the product of the two extents of its corners
        const ON_BoundingBox cb = VertexBox(*f.brep);
        for (int k = 0; k < 3; ++k) if (k != axis) area *= cb.m_max[k] - cb.m_min[k];
        areas.push_back(area);
        planes.insert({axis, at});
        // the order of the brep's own face list: face i of the original is flat on the same plane
        std::unique_ptr<ON_Brep> own(box.raw().DuplicateFace(static_cast<int>(i), true));
        ON_BoundingBox bb;
        own->GetTightBoundingBox(bb);
        double at2 = 0;
        const int axis2 = FlatAxis(bb, at2);
        ok = ok && axis == axis2 && Near(at, at2, 1e-9);
      }
      Chk(ok, what + ": each face is a one-face brep, flat, in the brep's face order");
      Chk(Sorted(areas, {12, 12, 18, 18, 24, 24}, 1e-9), what + ": the face extents give the areas 12, 12, 18, 18, 24, 24 (got " + Join(areas) + ")");
      const std::set<std::pair<int, double>> want = {{0, 1}, {0, 4}, {1, 2}, {1, 6}, {2, 3}, {2, 9}};
      Chk(planes == want, what + ": the faces are flat on x=1, x=4, y=2, y=6, z=3, z=9, one each");
    });
  }
  {
    const Brep cyl = Brep::CylinderWelded(Point3d(0, 0, 0), Vector3d(0, 0, 1), 1.5, 4.0);
    Rig r("Solid.Faces");
    r.FeedList(0, {Value::BrepV(cyl)});
    BothWays(r, "Solid.Faces of a cylinder", [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty() && x.Out(0).ItemCount() == 3 && x.Item(1).num == 3, what + ": 3 faces, Count 3");
      // two flat caps at z = 0 and z = 4 with the extent of the circle (3 x 3), and one wall covering the whole cylinder box (3 x 3 x 4)
      int caps0 = 0, caps4 = 0, walls = 0;
      for (size_t i = 0; i < x.Out(0).ItemCount(); ++i) {
        const Value f = x.Item(0, i);
        if (!f.brep) continue;
        const ON_BoundingBox bb = BoxOf(*f.brep);
        double at = 0;
        const int axis = FlatAxis(bb, at);
        const bool round = Near(bb.m_max.x - bb.m_min.x, 3.0, 1e-6) && Near(bb.m_max.y - bb.m_min.y, 3.0, 1e-6);
        if (axis == 2 && round && Near(at, 0.0, 1e-9)) ++caps0;
        else if (axis == 2 && round && Near(at, 4.0, 1e-9)) ++caps4;
        else if (axis < 0 && round && Near(bb.m_min.z, 0.0, 1e-9) && Near(bb.m_max.z, 4.0, 1e-9)) ++walls;
      }
      Chk(caps0 == 1 && caps4 == 1 && walls == 1, what + ": one flat cap at z = 0, one at z = 4 and one wall of height 4, all 3 across");
    });
  }
  {  // an open one-face brep gives that one face
    std::unique_ptr<ON_Brep> one(box.raw().DuplicateFace(2, true));
    Brep f;
    f.raw() = *one;
    Rig r("Solid.Faces");
    r.FeedList(0, {Value::BrepV(f)});
    r.Solve();
    Chk(r.node->error.empty() && r.Out(0).ItemCount() == 1 && r.Item(1).num == 1 && r.Item(0).brep && r.Item(0).brep->raw().m_F.Count() == 1, "Solid.Faces: a one-face brep has one face");
  }
  {
    Rig a("Solid.Faces");
    a.FeedList(0, {N(3)});
    a.Solve();
    Chk(!a.node->error.empty() && a.Out(0).ItemCount() == 0 && a.Out(1).ItemCount() == 0, "Solid.Faces: a number is not a brep, flagged");
    Rig e("Solid.Faces");
    e.FeedList(0, {Value::BrepV(Brep())});
    e.Solve();
    Chk(!e.node->error.empty() && e.Out(0).ItemCount() == 0 && e.Out(1).ItemCount() == 0, "Solid.Faces: a brep without faces is flagged");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Topology.Edges. Clauses: (1) port Brep in; Edges (curves), Lengths (numbers) and Count (integer) out; (2) a welded box 3 x 4 x 6 has Count 12 (a shared edge once) and Lengths four times each of 3, 4 and 6, adding up to 52; every edge is a straight curve from the edge's start vertex to its end vertex
// (read from the box's own edge list: edge i runs between the box vertices m_vi[0] and m_vi[1]) with the length of its entry; each end point is one of the 8 corners; (3) a welded cylinder has Count 3: the two rim circles of length 2 pi r = 3 pi and the seam of length 4; (4) a one-face brep (a face of the box) has its own 4 edges;
// (5) a value that is not a brep and a brep without edges are flagged with no output; (6) the same after .dflow save and load.
D8_EXTRA_TEST(Sq26FlowTopologyEdgesOfBoxAndCylinder) {
  Chk(InPalette("Topology.Edges", "Surface", "Analysis"), "Topology.Edges is in the palette under Surface > Analysis");
  Chk(Palette("Topology.Edges") && PortSignature(Palette("Topology.Edges")->inputs) == "Brep:Brep:item" && PortSignature(Palette("Topology.Edges")->outputs) == "Edges:Curve:item, Lengths:Number:item, Count:Integer:item", "Topology.Edges: ports in order");
  const Brep box = Brep::BoxWelded(1, 2, 3, 4, 6, 9);
  {
    Rig r("Topology.Edges");
    r.FeedList(0, {Value::BrepV(box)});
    BothWays(r, "Topology.Edges of a box", [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty() && x.Out(0).ItemCount() == 12 && x.Item(2).num == 12, what + ": 12 edges, Count 12");
      Chk(Sorted(x.Numbers(1), {3, 3, 3, 3, 4, 4, 4, 4, 6, 6, 6, 6}, 1e-9), what + ": the lengths are four times each of 3, 4 and 6 (got " + Join(x.Numbers(1)) + ")");
      bool ok = x.Out(0).ItemCount() == 12;
      for (size_t i = 0; ok && i < 12; ++i) {
        const Value e = x.Item(0, i);
        const ON_BrepEdge& own = box.raw().m_E[static_cast<int>(i)];
        const Point3d a = box.raw().m_V[own.m_vi[0]].point, b = box.raw().m_V[own.m_vi[1]].point;
        ok = e.kind == Kind::Curve && e.curve != nullptr;
        if (!ok) break;
        const Point3d s = e.curve->PointAt(e.curve->Domain().min), t = e.curve->PointAt(e.curve->Domain().max);
        ok = s.DistanceTo(a) < 1e-9 && t.DistanceTo(b) < 1e-9 && Near(a.DistanceTo(b), x.Num(1, i), 1e-9);
      }
      Chk(ok, what + ": edge i runs from the start vertex to the end vertex of the box's edge i and has the length of its entry");
    });
  }
  {
    const Brep cyl = Brep::CylinderWelded(Point3d(0, 0, 0), Vector3d(0, 0, 1), 1.5, 4.0);
    Rig r("Topology.Edges");
    r.FeedList(0, {Value::BrepV(cyl)});
    BothWays(r, "Topology.Edges of a cylinder", [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty() && x.Out(0).ItemCount() == 3 && x.Item(2).num == 3, what + ": 3 edges, Count 3");
      Chk(Sorted(x.Numbers(1), {3 * kPi, 3 * kPi, 4.0}, 1e-6), what + ": the lengths are 3 pi twice and 4 (got " + Join(x.Numbers(1)) + ")");
    });
  }
  {
    std::unique_ptr<ON_Brep> one(box.raw().DuplicateFace(4, true));
    Brep f;
    f.raw() = *one;
    Rig r("Topology.Edges");
    r.FeedList(0, {Value::BrepV(f)});
    r.Solve();
    Chk(r.node->error.empty() && r.Out(0).ItemCount() == 4 && r.Item(2).num == 4, "Topology.Edges: a face of the box has its own 4 edges");
  }
  {
    Rig a("Topology.Edges");
    a.FeedList(0, {T("x")});
    a.Solve();
    Chk(!a.node->error.empty() && a.Out(0).ItemCount() == 0 && a.Out(1).ItemCount() == 0 && a.Out(2).ItemCount() == 0, "Topology.Edges: text is not a brep, flagged");
    Rig e("Topology.Edges");
    e.FeedList(0, {Value::BrepV(Brep())});
    e.Solve();
    Chk(!e.node->error.empty() && e.Out(0).ItemCount() == 0 && e.Out(2).ItemCount() == 0, "Topology.Edges: a brep without edges is flagged");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Edge.AdjacentFaces. Clauses: (1) ports Brep and Edge (integer, default 0) in; Indices (integers) and Faces (breps) out; (2) every one of the 12 edges of the welded box 3 x 4 x 6 has exactly two faces, with different indices in 0..5, the faces are flat on different axes (the box's faces
// that meet at an edge are perpendicular), both end points of the edge lie on both faces' planes, and the faces output are the faces of those indices; each face index occurs for exactly 4 edges (6 faces x 4 = 12 edges x 2); (3) on a welded cylinder the seam has the wall only (once, although both its trims are on the wall) and each of the 2 rim circles has the wall and one cap;
// (4) the edges of a one-face brep have that face only; (5) an Edge below 0, at the edge count, fractional, or a value that is not a brep is flagged with no output; (6) the same after .dflow save and load.
D8_EXTRA_TEST(Sq26FlowEdgeAdjacentFacesOfBoxAndCylinder) {
  Chk(InPalette("Edge.AdjacentFaces", "Surface", "Analysis"), "Edge.AdjacentFaces is in the palette under Surface > Analysis");
  Chk(Palette("Edge.AdjacentFaces") && PortSignature(Palette("Edge.AdjacentFaces")->inputs) == "Brep:Brep:item, Edge:Integer:item" && PortSignature(Palette("Edge.AdjacentFaces")->outputs) == "Indices:Integer:item, Faces:Brep:item", "Edge.AdjacentFaces: ports in order");
  const Brep box = Brep::BoxWelded(1, 2, 3, 4, 6, 9);
  {
    std::vector<int> per_face(6, 0);
    bool all_ok = true;
    for (int e = 0; e < 12; ++e) {
      Rig r("Edge.AdjacentFaces");
      r.FeedList(0, {Value::BrepV(box)});
      r.FeedList(1, {I(e)});
      BothWays(r, "Edge.AdjacentFaces box edge " + std::to_string(e), [&](Rig& x, const std::string& what) {
        const std::vector<double> idx = x.Numbers(0);
        bool ok = x.node->error.empty() && idx.size() == 2 && x.Out(1).ItemCount() == 2 && idx[0] != idx[1];
        int axes[2] = {-1, -1};
        double plane[2] = {0, 0};
        for (size_t k = 0; ok && k < 2; ++k) {
          ok = idx[k] >= 0 && idx[k] <= 5 && x.Item(0, k).kind == Kind::Integer;
          const Value f = x.Item(1, k);
          ok = ok && f.kind == Kind::Brep && f.brep && f.brep->raw().m_F.Count() == 1;
          if (!ok) break;
          axes[k] = FlatAxis(BoxOf(*f.brep), plane[k]);
          std::unique_ptr<ON_Brep> own(box.raw().DuplicateFace(static_cast<int>(idx[k]), true));
          ON_BoundingBox bb;
          own->GetTightBoundingBox(bb);
          double at = 0;
          ok = axes[k] >= 0 && axes[k] == FlatAxis(bb, at) && Near(plane[k], at, 1e-9);
        }
        ok = ok && axes[0] != axes[1];
        const ON_BrepEdge& oe = box.raw().m_E[e];
        for (int v = 0; ok && v < 2; ++v) {
          const ON_3dPoint p = box.raw().m_V[oe.m_vi[v]].point;
          for (int k = 0; k < 2; ++k) ok = ok && Near(p[axes[k]], plane[k], 1e-9);
        }
        Chk(ok, what + ": two different faces flat on different axes, containing both ends of the edge, with the right indices");
      });
      Rig q("Edge.AdjacentFaces");
      q.FeedList(0, {Value::BrepV(box)});
      q.FeedList(1, {I(e)});
      q.Solve();
      for (double i : q.Numbers(0)) if (i >= 0 && i <= 5) ++per_face[static_cast<size_t>(i)];
      all_ok = all_ok && q.Numbers(0).size() == 2;
    }
    Chk(all_ok && per_face == std::vector<int>(6, 4), "Edge.AdjacentFaces: each box face occurs for exactly 4 edges");
  }
  {
    const Brep cyl = Brep::CylinderWelded(Point3d(0, 0, 0), Vector3d(0, 0, 1), 1.5, 4.0);
    int seam = 0, rims = 0;
    for (int e = 0; e < cyl.raw().m_E.Count(); ++e) {
      Rig r("Edge.AdjacentFaces");
      r.FeedList(0, {Value::BrepV(cyl)});
      r.FeedList(1, {I(e)});
      r.Solve();
      ON_NurbsCurve enc;
      cyl.raw().m_E[e].NurbsCurve(&enc);
      dino8::kernel::NurbsCurve ek;
      ek.raw() = enc;
      const double len = ek.LengthToTolerance(1e-9);
      if (Near(len, 4.0, 1e-6)) seam += (r.Out(0).ItemCount() == 1 && r.node->error.empty()) ? 1 : 0;
      else rims += (r.Out(0).ItemCount() == 2 && r.node->error.empty() && r.Num(0, 0) != r.Num(0, 1)) ? 1 : 0;
    }
    Chk(cyl.raw().m_E.Count() == 3 && seam == 1 && rims == 2, "Edge.AdjacentFaces: the cylinder seam has the wall once and each rim circle two different faces");
  }
  {
    std::unique_ptr<ON_Brep> one(box.raw().DuplicateFace(1, true));
    Brep f;
    f.raw() = *one;
    bool ok = f.raw().m_E.Count() == 4;
    for (int e = 0; e < 4; ++e) {
      Rig r("Edge.AdjacentFaces");
      r.FeedList(0, {Value::BrepV(f)});
      r.FeedList(1, {I(e)});
      r.Solve();
      ok = ok && r.node->error.empty() && r.Out(0).ItemCount() == 1 && r.Num(0) == 0 && r.Out(1).ItemCount() == 1;
    }
    Chk(ok, "Edge.AdjacentFaces: every edge of a one-face brep has face 0 only");
  }
  {
    Rig d("Edge.AdjacentFaces");
    d.Set(0, Value::BrepV(box));
    d.Solve();
    Rig z("Edge.AdjacentFaces");
    z.FeedList(0, {Value::BrepV(box)});
    z.FeedList(1, {I(0)});
    z.Solve();
    Chk(d.node->error.empty() && d.Numbers(0) == z.Numbers(0) && d.Out(0).ItemCount() == 2, "Edge.AdjacentFaces: the default Edge is 0");
    for (double bad : {-1.0, 12.0, 1.5, std::nan("")}) {
      Rig r("Edge.AdjacentFaces");
      r.FeedList(0, {Value::BrepV(box)});
      r.FeedNums(1, {bad});
      r.Solve();
      Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0 && r.Out(1).ItemCount() == 0, "Edge.AdjacentFaces: the edge " + F(bad) + " is flagged");
    }
    Rig tx("Edge.AdjacentFaces");
    tx.FeedList(0, {Value::BrepV(box)});
    tx.FeedList(1, {T("abc")});
    tx.Solve();
    Chk(!tx.node->error.empty() && tx.Out(0).ItemCount() == 0 && tx.Out(1).ItemCount() == 0, "Edge.AdjacentFaces: text for the edge is flagged");
    Rig n("Edge.AdjacentFaces");
    n.FeedList(0, {N(2)});
    n.FeedList(1, {I(0)});
    n.Solve();
    Chk(!n.node->error.empty() && n.Out(0).ItemCount() == 0, "Edge.AdjacentFaces: a number is not a brep, flagged");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Ellipse.ByPlaneRadii and Ellipse.ByOriginRadii. Clauses: (1) ByPlaneRadii has ports Plane (default world XY), X Radius (default 2), Y Radius (default 1) and Ellipse out, ByOriginRadii has Origin (default 0,0,0), X Radius, Y Radius; (2) the curve is closed and every point of it satisfies (x/a)^2 + (y/b)^2 = 1 in the plane
// coordinates within 1e-12 for 400 sampled parameters, for (a, b) = (2,1), (1,3), (2.5,2.5) in the world plane, a tilted plane with origin (1,2,3), X (0,1,0), Y (0,0,1), and (5,0.5) at an origin (-4,7,2); (3) its bounding box in plane coordinates is +-a by +-b (the extreme points are reached within 1e-9); (4) the enclosed area is pi a b
// (shoelace of 20000 samples, within 1e-6 relative) and the length is the perimeter integral of the ellipse, summed in the test (Simpson, 20000 steps, within 1e-7 relative); (5) the plane of the curve is the given plane: the third coordinate along the normal is 0 everywhere; (6) ByOriginRadii equals ByPlaneRadii on the plane through the origin
// with the world axes; (7) a radius of 0, a negative or NaN or infinite radius is flagged with no curve; (8) the same after .dflow save and load.
D8_EXTRA_TEST(Sq26FlowEllipseByRadii) {
  Chk(InPalette("Ellipse.ByPlaneRadii", "Curve", "Primitive") && InPalette("Ellipse.ByOriginRadii", "Curve", "Primitive"), "both ellipse components are in the palette under Curve > Primitive");
  Chk(Palette("Ellipse.ByPlaneRadii") && PortSignature(Palette("Ellipse.ByPlaneRadii")->inputs) == "Plane:Plane:item, X Radius:Number:item, Y Radius:Number:item" && PortSignature(Palette("Ellipse.ByPlaneRadii")->outputs) == "Ellipse:Curve:item" &&
          Palette("Ellipse.ByOriginRadii") && PortSignature(Palette("Ellipse.ByOriginRadii")->inputs) == "Origin:Point:item, X Radius:Number:item, Y Radius:Number:item" && PortSignature(Palette("Ellipse.ByOriginRadii")->outputs) == "Ellipse:Curve:item",
      "Ellipse components: ports in order");
  struct Case { const char* name; Plane pl; double a, b; };
  Plane world, tilt, far_world;
  tilt.origin = Point3d(1, 2, 3);
  tilt.x = Vector3d(0, 1, 0);
  tilt.y = Vector3d(0, 0, 1);
  far_world.origin = Point3d(-4, 7, 2);
  const Case cases[] = {{"world 2 x 1", world, 2, 1}, {"world 1 x 3", world, 1, 3}, {"circle 2.5", world, 2.5, 2.5}, {"tilted plane 2 x 1", tilt, 2, 1}, {"far origin 5 x 0.5", far_world, 5, 0.5}};
  // the perimeter: the integral of sqrt(a^2 sin^2 t + b^2 cos^2 t) over 0..2 pi by Simpson's rule
  auto perimeter = [](double a, double b) {
    const int n = 20000;
    const double h = 2 * kPi / n;
    auto f = [&](double t) { return std::sqrt(a * a * std::sin(t) * std::sin(t) + b * b * std::cos(t) * std::cos(t)); };
    double s = f(0) + f(2 * kPi);
    for (int i = 1; i < n; ++i) s += f(i * h) * (i % 2 ? 4 : 2);
    return s * h / 3;
  };
  for (const Case& cs : cases) {
    for (int by_origin = 0; by_origin < 2; ++by_origin) {
      if (by_origin && (cs.pl.x.x != 1 || cs.pl.y.y != 1)) continue;  // ByOriginRadii only has the world axes
      std::unique_ptr<Rig> r(new Rig(by_origin ? "Ellipse.ByOriginRadii" : "Ellipse.ByPlaneRadii"));
      if (by_origin) r->FeedList(0, {P(cs.pl.origin.x, cs.pl.origin.y, cs.pl.origin.z)}); else r->FeedList(0, {Value::PlaneV(cs.pl)});
      r->FeedNums(1, {cs.a});
      r->FeedNums(2, {cs.b});
      BothWays(*r, std::string(by_origin ? "Ellipse.ByOriginRadii " : "Ellipse.ByPlaneRadii ") + cs.name, [&](Rig& x, const std::string& what) {
        const Value v = x.Item(0);
        Chk(x.node->error.empty() && v.kind == Kind::Curve && v.curve != nullptr && v.curve->raw().IsClosed(), what + ": a closed curve (" + x.node->error + ")");
        if (!v.curve) return;
        const auto& crv = *v.curve;
        const double t0 = crv.Domain().min, t1 = crv.Domain().max;
        const Vector3d n = ON_CrossProduct(cs.pl.x, cs.pl.y);
        bool on = true;
        double lo[2] = {1e300, 1e300}, hi[2] = {-1e300, -1e300};
        std::vector<Point3d> pts;
        for (int i = 0; i < 20000; ++i) pts.push_back(crv.PointAt(t0 + (t1 - t0) * i / 20000.0));
        for (int i = 0; i < 400; ++i) {
          const Point3d p = crv.PointAt(t0 + (t1 - t0) * i / 400.0);
          const Vector3d d = p - cs.pl.origin;
          const double px = d * cs.pl.x, py = d * cs.pl.y, pn = d * n;
          on = on && std::fabs((px / cs.a) * (px / cs.a) + (py / cs.b) * (py / cs.b) - 1.0) < 1e-12 && std::fabs(pn) < 1e-12;
        }
        for (const Point3d& p : pts) {
          const Vector3d d = p - cs.pl.origin;
          const double c2[2] = {d * cs.pl.x, d * cs.pl.y};
          for (int k = 0; k < 2; ++k) { lo[k] = std::min(lo[k], c2[k]); hi[k] = std::max(hi[k], c2[k]); }
        }
        Chk(on, what + ": every sampled point satisfies (x/a)^2 + (y/b)^2 = 1 in the plane and lies in it");
        Chk(Near(lo[0], -cs.a, 1e-5 * cs.a) && Near(hi[0], cs.a, 1e-5 * cs.a) && Near(lo[1], -cs.b, 1e-5 * cs.b) && Near(hi[1], cs.b, 1e-5 * cs.b), what + ": the extent is +-a by +-b");
        double area2 = 0;
        for (size_t i = 0; i < pts.size(); ++i) {
          const Vector3d p = pts[i] - cs.pl.origin, q = pts[(i + 1) % pts.size()] - cs.pl.origin;
          const double px = p * cs.pl.x, py = p * cs.pl.y, qx = q * cs.pl.x, qy = q * cs.pl.y;
          area2 += px * qy - py * qx;
        }
        Chk(Near(std::fabs(area2) / 2, kPi * cs.a * cs.b, 1e-6 * kPi * cs.a * cs.b), what + ": the area is pi a b (got " + F(std::fabs(area2) / 2) + ")");
        Chk(Near(crv.LengthToTolerance(1e-10), perimeter(cs.a, cs.b), 1e-7 * perimeter(cs.a, cs.b)), what + ": the length is the perimeter integral " + F(perimeter(cs.a, cs.b)) + " (got " + F(crv.LengthToTolerance(1e-10)) + ")");
      });
    }
  }
  {  // defaults
    Rig p("Ellipse.ByPlaneRadii");
    p.Solve();
    Rig o("Ellipse.ByOriginRadii");
    o.Solve();
    bool ok = p.node->error.empty() && o.node->error.empty() && p.Item(0).curve && o.Item(0).curve;
    if (ok) {
      const auto& cp = *p.Item(0).curve;
      const auto& co = *o.Item(0).curve;
      double xmax = -1e300, ymax = -1e300;
      for (int i = 0; i < 1000; ++i) {
        const Point3d a = cp.PointAt(cp.Domain().min + (cp.Domain().max - cp.Domain().min) * i / 1000.0), b = co.PointAt(co.Domain().min + (co.Domain().max - co.Domain().min) * i / 1000.0);
        xmax = std::max(xmax, a.x);
        ymax = std::max(ymax, a.y);
        ok = ok && Near(a.x * a.x / 4 + a.y * a.y, 1.0, 1e-12) && Near(b.x * b.x / 4 + b.y * b.y, 1.0, 1e-12);
      }
      ok = ok && xmax > 1.999 && ymax > 0.999 && Near(cp.PointAt(cp.Domain().min).z, 0.0, 1e-12) && Near(co.PointAt(co.Domain().min).z, 0.0, 1e-12) && Near(co.PointAt(co.Domain().min).x, 2.0, 1e-12) && Near(co.PointAt(co.Domain().min).y, 0.0, 1e-12);
    }
    Chk(ok, "Ellipse components: the defaults are the ellipse x^2/4 + y^2 = 1 at the world origin");
  }
  {  // refused
    const double nan = std::nan(""), inf = 1.0 / 0.0 * 1.0;
    const double bad[][2] = {{0, 1}, {1, 0}, {-1, 1}, {1, -2}, {nan, 1}, {1, nan}, {inf, 1}, {1, inf}};
    for (const auto& b : bad) {
      // the message names the radius at fault (X Radius for the first number, Y Radius for the second)
      const char* word = (b[0] > 0 && std::isfinite(b[0])) ? "Y Radius" : "X Radius";
      Rig r("Ellipse.ByPlaneRadii");
      r.FeedList(0, {Value::PlaneV(Plane{})});
      r.FeedNums(1, {b[0]});
      r.FeedNums(2, {b[1]});
      r.Solve();
      Rig o("Ellipse.ByOriginRadii");
      o.FeedList(0, {P(0, 0, 0)});
      o.FeedNums(1, {b[0]});
      o.FeedNums(2, {b[1]});
      o.Solve();
      Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0 && !o.node->error.empty() && o.Out(0).ItemCount() == 0, "Ellipse components refuse radii " + F(b[0]) + " and " + F(b[1]));
      Chk(r.node->error.find(word) != std::string::npos && o.node->error.find(word) != std::string::npos, "Ellipse components name the radius at fault (" + std::string(word) + ") for " + F(b[0]) + " and " + F(b[1]));
    }
    Plane bad_plane;
    bad_plane.origin = Point3d(nan, 0, 0);
    Rig bp("Ellipse.ByPlaneRadii");
    bp.FeedList(0, {Value::PlaneV(bad_plane)});
    bp.Solve();
    Chk(bp.node->error.find("plane") != std::string::npos && bp.Out(0).ItemCount() == 0, "Ellipse.ByPlaneRadii names a plane that is not finite");
    for (int port : {0, 1, 2}) {
      Rig t("Ellipse.ByPlaneRadii");
      t.FeedList(port, {T("abc")});
      t.Solve();
      Rig u("Ellipse.ByOriginRadii");
      u.FeedList(port, {T("abc")});
      u.Solve();
      Chk(!t.node->error.empty() && t.Out(0).ItemCount() == 0 && !u.node->error.empty() && u.Out(0).ItemCount() == 0, "Ellipse components refuse text on input " + std::to_string(port));
    }
    Rig o("Ellipse.ByOriginRadii");
    o.FeedList(0, {P(std::nan(""), 0, 0)});
    o.Solve();
    Chk(o.node->error.find("origin") != std::string::npos && o.Out(0).ItemCount() == 0, "Ellipse.ByOriginRadii names an origin that is not finite");
  }
}

}  // namespace

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
