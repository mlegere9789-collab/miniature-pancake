// SQ12 interop squad: the geometry of the exported elements, an extruded rectangle profile, checked in world coordinates.
//
// Row D8-ARCHICAD-CENSUS-0264 (IFC export: geometry as extrusion) -> Sq12InteropIfcExtrudedGeometry
//
// ORACLE. IFC4 / IFC2x3 geometry (ISO 16739): IfcExtrudedAreaSolid(SweptArea, Position, ExtrudedDirection, Depth) sweeps the profile SweptArea, lying in the XY
// plane of the placement Position (an IfcAxis2Placement3D), by Depth along ExtrudedDirection given in that placement's frame. IfcRectangleProfileDef(
// ProfileType, ProfileName, Position, XDim, YDim) is the rectangle |x| <= XDim/2, |y| <= YDim/2 in the plane of its IfcAxis2Placement2D. IfcAxis2Placement3D
// (Location, Axis, RefDirection) has the frame z = Axis, x = RefDirection made orthogonal to z, y = z cross x (right handed); $ for both directions means the
// global axes. IfcLocalPlacement(PlacementRelTo, RelativePlacement) composes: world = parent world * relative. The elements here are placed relative to their
// storey, which is placed at its elevation relative to the building, which sits at the world origin. So the eight corners of the body in the world are
//   origin + x_hat * (+-x_dim/2) + y_hat * (+-y_dim/2) + z_hat * (0 or depth)
// with the frame (x_hat, y_hat, z_hat) built from the element's axis_z and ref_x by Gram-Schmidt, y_hat = z_hat cross x_hat, worked out below with the test's own
// vector arithmetic. The file is read by the STEP scanner in sq8_interop_step.h and the placement chain is composed by the code in this file; the writer is not
// consulted for any expectation.
//
// Clauses:
//  e1 each wall, slab, column and beam of the model has exactly one IfcExtrudedAreaSolid over one IfcRectangleProfileDef (profile type .AREA.) with XDim, YDim
//     and Depth equal to x_dim, y_dim, depth; the file has no IfcTriangulatedFaceSet, IfcFacetedBrep or IfcPolygonalFaceSet (nothing is written as a mesh);
//  e2 the extrusion direction is (0,0,1) in the solid's frame and the solid's own placement and the profile placement are the identity, so the body stands on the
//     element's local XY plane and rises along the local z axis;
//  e3 the world positions of the eight corners of every body are the closed-form corners above (1e-9), for: a wall rotated 30 degrees about z, a column at
//     z 7.5 in the storey at elevation 3.0, a beam along world x (axis_z = x) with the section up, a slab extruded downward (axis_z = -z), and a beam along an
//     oblique axis (1, 2, 2) given with a non-unit length and a ref_x that is not perpendicular to it; a column whose ref_x is parallel to its axis (no x
//     direction defined) is still the 0.5 x 0.5 square body over z 0..3;
//  e4 swapping x_dim and y_dim moves the corners (negative control: the oracle sees the difference), and the solid volume x_dim y_dim depth is the product
//     (the volume of the box spanned by the decoded corners equals it within 1e-9);
//  e5 the local frames in the file are orthonormal and right handed (x cross y = z) for every element, including one whose ref_x is parallel to its axis_z.
// ============================================================================================================================================
#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

#include "sq12_interop_ifc_support.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;
using namespace sq12i;
using sq8i::SplitArgs;

using V3 = std::array<double, 3>;

V3 Sub(V3 a, V3 b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
V3 Add(V3 a, V3 b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
V3 Mul(V3 a, double s) { return {a[0] * s, a[1] * s, a[2] * s}; }
double Dot(V3 a, V3 b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V3 Cross(V3 a, V3 b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
double Len(V3 a) { return std::sqrt(Dot(a, a)); }
V3 Unit(V3 a) { return Mul(a, 1.0 / Len(a)); }

struct Frame {
  V3 o{0, 0, 0}, x{1, 0, 0}, y{0, 1, 0}, z{0, 0, 1};
  V3 Apply(V3 p) const { return Add(o, Add(Mul(x, p[0]), Add(Mul(y, p[1]), Mul(z, p[2])))); }
};
Frame Compose(const Frame& parent, const Frame& rel) {
  Frame f;
  f.o = parent.Apply(rel.o);
  f.x = Sub(parent.Apply(rel.x), parent.o);
  f.y = Sub(parent.Apply(rel.y), parent.o);
  f.z = Sub(parent.Apply(rel.z), parent.o);
  return f;
}

V3 Point(const Ents& e, int id) {
  const std::string& a = e.at(id).args[0];
  const std::vector<std::string> p = SplitArgs(a.substr(1, a.size() - 2));
  return {Real(p[0]), Real(p[1]), p.size() > 2 ? Real(p[2]) : 0.0};
}

// An IfcAxis2Placement3D as a frame; "$" directions are the global axes.
bool Axis3(const Ents& e, int id, Frame& f) {
  const auto it = e.find(id);
  if (it == e.end() || it->second.name != "IFCAXIS2PLACEMENT3D" || it->second.args.size() != 3) return false;
  f.o = Point(e, RefId(it->second.args[0]));
  V3 z{0, 0, 1}, x{1, 0, 0};
  if (it->second.args[1] != "$") z = Point(e, RefId(it->second.args[1]));
  if (it->second.args[2] != "$") x = Point(e, RefId(it->second.args[2]));
  z = Unit(z);
  x = Unit(Sub(x, Mul(z, Dot(x, z))));
  f.z = z;
  f.x = x;
  f.y = Cross(z, x);
  return true;
}

bool PlacementWorld(const Ents& e, int id, Frame& f, int depth = 0) {
  const auto it = e.find(id);
  if (depth > 10 || it == e.end() || it->second.name != "IFCLOCALPLACEMENT" || it->second.args.size() != 2) return false;
  Frame rel;
  if (!Axis3(e, RefId(it->second.args[1]), rel)) return false;
  if (it->second.args[0] == "$") {
    f = rel;
    return true;
  }
  Frame parent;
  if (!PlacementWorld(e, RefId(it->second.args[0]), parent, depth + 1)) return false;
  f = Compose(parent, rel);
  return true;
}

struct Body {
  bool ok = false;
  double xdim = 0, ydim = 0, depth = 0;
  V3 dir{0, 0, 0};
  bool solid_identity = false, profile_identity = false;
  std::string ptype;
  std::vector<V3> corners;  // world
  Frame world;
};

Body Decode(const File& f, int el) {
  Body b;
  const auto it = f.ents.find(el);
  if (it == f.ents.end() || it->second.args.size() < 7) return b;
  if (!PlacementWorld(f.ents, RefId(it->second.args[5]), b.world)) return b;
  const auto shape = f.ents.find(RefId(it->second.args[6]));
  if (shape == f.ents.end() || shape->second.args.size() != 3) return b;
  const std::vector<int> reps = RefList(shape->second.args[2]);
  if (reps.size() != 1) return b;
  const sq8i::Entity& rep = f.ents.at(reps[0]);
  const std::vector<int> items = RefList(rep.args[3]);
  if (items.size() != 1) return b;
  const sq8i::Entity& sol = f.ents.at(items[0]);
  if (sol.name != "IFCEXTRUDEDAREASOLID" || sol.args.size() != 4) return b;
  const sq8i::Entity& prof = f.ents.at(RefId(sol.args[0]));
  if (prof.name != "IFCRECTANGLEPROFILEDEF" || prof.args.size() != 5) return b;
  b.ptype = prof.args[0];
  b.xdim = Real(prof.args[3]);
  b.ydim = Real(prof.args[4]);
  b.depth = Real(sol.args[3]);
  b.dir = Point(f.ents, RefId(sol.args[2]));
  Frame solid, pf;
  if (!Axis3(f.ents, RefId(sol.args[1]), solid)) return b;
  const sq8i::Entity& pax = f.ents.at(RefId(prof.args[2]));
  b.solid_identity = Near(Len(solid.o), 0, 1e-12) && Near(Dot(solid.z, V3{0, 0, 1}), 1, 1e-12) && Near(Dot(solid.x, V3{1, 0, 0}), 1, 1e-12);
  const V3 p2 = Point(f.ents, RefId(pax.args[0]));
  b.profile_identity = pax.name == "IFCAXIS2PLACEMENT2D" && Near(Len(p2), 0, 1e-12) && pax.args[1] != "$" && Near(Point(f.ents, RefId(pax.args[1]))[0], 1, 1e-12);
  b.ok = true;
  const Frame sw = Compose(b.world, solid);
  for (double lz : {0.0, 1.0})
    for (double sx : {-0.5, 0.5})
      for (double sy : {-0.5, 0.5}) b.corners.push_back(sw.Apply({sx * b.xdim, sy * b.ydim, lz * b.depth * b.dir[2]}));
  return b;
}

// The closed-form corners from the element spec by the header's formula.
std::vector<V3> Expected(const IfcElementSpec& e, double storey_dummy = 0) {
  (void)storey_dummy;
  V3 z = Unit({e.axis_z.x, e.axis_z.y, e.axis_z.z});
  V3 r{e.ref_x.x, e.ref_x.y, e.ref_x.z};
  V3 x = Unit(Sub(r, Mul(z, Dot(r, z))));
  const V3 y = Cross(z, x);
  const V3 o{e.origin.x, e.origin.y, e.origin.z};
  std::vector<V3> c;
  for (double lz : {0.0, 1.0})
    for (double sx : {-0.5, 0.5})
      for (double sy : {-0.5, 0.5}) c.push_back(Add(o, Add(Mul(x, sx * e.x_dim), Add(Mul(y, sy * e.y_dim), Mul(z, lz * e.depth)))));
  return c;
}

bool SameSet(const std::vector<V3>& a, const std::vector<V3>& b, double tol) {
  if (a.size() != b.size()) return false;
  std::vector<bool> used(b.size(), false);
  for (const V3& p : a) {
    bool found = false;
    for (size_t i = 0; i < b.size() && !found; ++i)
      if (!used[i] && Len(Sub(p, b[i])) < tol) {
        used[i] = true;
        found = true;
      }
    if (!found) return false;
  }
  return true;
}

}  // namespace

D8_EXTRA_TEST(Sq12InteropIfcExtrudedGeometry) {
  const double c30 = std::cos(3.14159265358979323846 / 6), s30 = std::sin(3.14159265358979323846 / 6);
  IfcModelSpec m;
  IfcStoreySpec s0, s1;
  s0.name = "L0";
  s0.elevation = 0;
  s1.name = "L1";
  s1.elevation = 3.0;
  IfcElementSpec wall = Elem(IfcElementKind::Wall, "Wall30", 5.0, 0.25, 2.8);
  wall.origin = {10.0, 20.0, 0.0};
  wall.ref_x = {c30, s30, 0};
  IfcElementSpec col = Elem(IfcElementKind::Column, "Col", 0.4, 0.3, 2.5);
  col.origin = {-1.5, 2.25, 7.5};  // world z 7.5 in the storey at 3.0: local z 4.5
  IfcElementSpec beam = Elem(IfcElementKind::Beam, "BeamX", 0.2, 0.4, 6.0);
  beam.origin = {1.0, 2.0, 5.5};
  beam.axis_z = {1, 0, 0};
  beam.ref_x = {0, 0, 1};
  IfcElementSpec slab = Elem(IfcElementKind::Slab, "SlabDown", 6.0, 4.0, 0.3);
  slab.origin = {0.0, 0.0, 6.0};
  slab.axis_z = {0, 0, -1};
  IfcElementSpec obl = Elem(IfcElementKind::Beam, "Oblique", 0.3, 0.2, 4.0);
  obl.origin = {3.0, -2.0, 4.0};
  obl.axis_z = {2.0, 4.0, 4.0};   // not a unit vector, direction (1,2,2)/3
  obl.ref_x = {1.0, 0.0, 0.0};    // not perpendicular to the axis
  IfcElementSpec par = Elem(IfcElementKind::Column, "Parallel", 0.5, 0.5, 3.0);
  par.origin = {0, 5, 0};
  par.axis_z = {0, 0, 2};
  par.ref_x = {0, 0, 1};          // parallel to the axis
  s0.elements = {wall, par};
  s1.elements = {col, beam, slab, obl};
  m.storeys = {s0, s1};
  const File f = Parse(WriteIfc4(m));
  d8test::Check(f.ok && RefsResolve(f), "extrusion: the file is well formed and every reference resolves");
  d8test::Check(IdsOf(f.ents, "IFCTRIANGULATEDFACESET").empty() && IdsOf(f.ents, "IFCFACETEDBREP").empty() && IdsOf(f.ents, "IFCPOLYGONALFACESET").empty() &&
                    IdsOf(f.ents, "IFCEXTRUDEDAREASOLID").size() == 6 && IdsOf(f.ents, "IFCRECTANGLEPROFILEDEF").size() == 6,
                "extrusion e1: six elements are six extruded solids over six rectangle profiles and nothing is written as a mesh");
  size_t good_dims = 0, good_frames = 0, good_corners = 0, good_dir = 0, good_ident = 0;
  for (const IfcStoreySpec& st : m.storeys)
    for (const IfcElementSpec& e : st.elements) {
      const int id = ElementId(f.ents, e.name);
      const Body b = Decode(f, id);
      if (!b.ok) {
        std::fprintf(stderr, "extrusion: element %s could not be decoded\n", e.name.c_str());
        continue;
      }
      if (b.ptype == ".AREA." && Near(b.xdim, e.x_dim, 1e-12) && Near(b.ydim, e.y_dim, 1e-12) && Near(b.depth, e.depth, 1e-12)) ++good_dims;
      else std::fprintf(stderr, "extrusion: dims of %s: %s %g %g %g\n", e.name.c_str(), b.ptype.c_str(), b.xdim, b.ydim, b.depth);
      if (Near(Len(Sub(b.dir, V3{0, 0, 1})), 0, 1e-12)) ++good_dir;
      if (b.solid_identity && b.profile_identity) ++good_ident;
      const bool ortho = Near(Dot(b.world.x, b.world.y), 0, 1e-9) && Near(Dot(b.world.y, b.world.z), 0, 1e-9) && Near(Dot(b.world.x, b.world.z), 0, 1e-9) &&
                         Near(Len(b.world.x), 1, 1e-9) && Near(Len(b.world.y), 1, 1e-9) && Near(Len(b.world.z), 1, 1e-9) &&
                         Near(Len(Sub(Cross(b.world.x, b.world.y), b.world.z)), 0, 1e-9);
      if (ortho) ++good_frames;
      if (e.name == "Parallel") {
        // ref_x parallel to the axis has no defined x direction: the body must still be the 0.5 x 0.5 square (corners at distance 0.35355 from the axis)
        // over z in {0, 3}, whatever way the frame is turned about the axis.
        bool fine = b.corners.size() == 8;
        for (const V3& c : b.corners) fine = fine && Near(std::hypot(c[0] - 0.0, c[1] - 5.0), std::sqrt(0.125), 1e-9) && (Near(c[2], 0.0, 1e-9) || Near(c[2], 3.0, 1e-9));
        if (fine) ++good_corners;
        else std::fprintf(stderr, "extrusion: the parallel-ref_x column is not the square body\n");
      } else if (SameSet(b.corners, Expected(e), 1e-9)) {
        ++good_corners;
      } else {
        std::fprintf(stderr, "extrusion: corners of %s differ from the closed form\n", e.name.c_str());
      }
      // e4: the volume of the decoded box.
      if (b.corners.size() == 8) {
        // corners are ordered (lz, sx, sy): index = lz*4 + sx*2 + sy
        const V3 ex = Sub(b.corners[2], b.corners[0]), ey = Sub(b.corners[1], b.corners[0]), ez = Sub(b.corners[4], b.corners[0]);
        d8test::Check(Near(std::fabs(Dot(ex, Cross(ey, ez))), e.x_dim * e.y_dim * e.depth, 1e-9), ("extrusion e4: the decoded box of " + e.name + " has the volume x_dim y_dim depth").c_str());
      }
    }
  d8test::Check(good_dims == 6, "extrusion e1: every element has profile type .AREA. and XDim, YDim, Depth equal to x_dim, y_dim, depth");
  d8test::Check(good_dir == 6 && good_ident == 6, "extrusion e2: the extrusion direction is (0,0,1) and the solid and profile placements are the identity for every element");
  d8test::Check(good_corners == 6, "extrusion e3: the eight world corners of every body are the closed-form corners (wall 30 degrees, column at z 7.5, beam along x, slab downward, oblique beam; the column with ref_x parallel to its axis is the square body over z 0..3)");
  d8test::Check(good_frames == 6, "extrusion e5: every element frame is orthonormal and right handed, including the one with ref_x parallel to its axis");

  // The frame of the parallel case keeps its axis: z_hat = +z (the corners check above already pins the column to z in [0,3]).
  const Body pb = Decode(f, ElementId(f.ents, "Parallel"));
  d8test::Check(pb.ok && Near(Len(Sub(pb.world.z, V3{0, 0, 1})), 0, 1e-9), "extrusion e5: the element with a non-unit axis (0,0,2) has the unit axis (0,0,1)");
  // The oblique axis is normalised to (1,2,2)/3.
  const Body ob = Decode(f, ElementId(f.ents, "Oblique"));
  d8test::Check(ob.ok && Near(Len(Sub(ob.world.z, V3{1.0 / 3, 2.0 / 3, 2.0 / 3})), 0, 1e-9), "extrusion e5: the oblique axis (2,4,4) is the unit axis (1,2,2)/3");
  // x_hat is ref_x minus its component along z: (1,0,0) - (1/3)(1,2,2)/3 = (8/9, -2/9, -2/9), normalised.
  const V3 xr = Unit({8.0 / 9, -2.0 / 9, -2.0 / 9});
  d8test::Check(ob.ok && Near(Len(Sub(ob.world.x, xr)), 0, 1e-9), "extrusion e5: the oblique ref_x (1,0,0) is made perpendicular to the axis by Gram-Schmidt");

  // e4 negative control: x_dim and y_dim swapped give other corners.
  IfcElementSpec a = wall;
  IfcElementSpec b2 = wall;
  std::swap(b2.x_dim, b2.y_dim);
  d8test::Check(!SameSet(Expected(a), Expected(b2), 1e-9), "extrusion e4: swapping x_dim and y_dim changes the closed-form corners (the oracle can tell)");
  IfcModelSpec sw;
  IfcStoreySpec ss;
  ss.name = "S";
  ss.elements = {b2};
  sw.storeys = {ss};
  const Body swb = Decode(Parse(WriteIfc4(sw)), ElementId(Parse(WriteIfc4(sw)).ents, "Wall30"));
  d8test::Check(swb.ok && SameSet(swb.corners, Expected(b2), 1e-9) && !SameSet(swb.corners, Expected(a), 1e-9), "extrusion e4: the file of the swapped wall has the swapped corners, not the original ones");
}
