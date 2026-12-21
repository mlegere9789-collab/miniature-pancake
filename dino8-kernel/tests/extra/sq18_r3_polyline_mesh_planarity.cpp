// SQ18 r3 test repair: MeshFromClosedPolyline (geom_ops.cpp), the planarity tolerance and the choice of the in-plane frame. The polyline's corners must lie within the
// tolerance of their best plane; a polygon that lies exactly in a coordinate plane is accepted even with tolerance 0 (the distance 0 is not above 0), a polygon with one
// corner lifted by 0.01 is refused at tolerance 0.001 and accepted at 0.02. The triangulation works in a frame of the plane for every plane orientation, including planes
// whose normal is along x (where the first trial axis x would be parallel to the normal).
//
// Oracle: the polygon is an L shape (a 4 x 1 bar plus a 1 x 2 post: shoelace area 4 + 2 = 6) with n - 2 = 4 triangles, put in the planes z = 0, x = 5 and y = -2 by
// permuting the coordinates; every triangle faces along the right-hand normal of the corner order (the cross product of consecutive in-plane axes).
#include <cmath>
#include <stdexcept>
#include <string>
#include <vector>

#include "dino8/kernel/geom_ops.h"
#include "dino8/kernel/mesh.h"
#include "test_registry.h"

namespace {
using dino8::kernel::Mesh;
using dino8::kernel::Point3d;
using dino8::kernel::Vector3d;

// L outline (a, b) counter-clockwise: (0,0) (4,0) (4,1) (1,1) (1,3) (0,3): shoelace area = 4*1 + 1*2 = 6 (a 4 x 1 bar plus a 1 x 2 post).
const double kL[6][2] = {{0, 0}, {4, 0}, {4, 1}, {1, 1}, {1, 3}, {0, 3}};

double TriArea(const Mesh& m, int f) {
  const ON_MeshFace& fc = m.raw().m_F[f];
  const ON_3fPoint &a = m.raw().m_V[fc.vi[0]], &b = m.raw().m_V[fc.vi[1]], &c = m.raw().m_V[fc.vi[2]];
  const Vector3d u(b.x - a.x, b.y - a.y, b.z - a.z), v(c.x - a.x, c.y - a.y, c.z - a.z);
  return 0.5 * ON_CrossProduct(u, v).Length();
}
Vector3d TriNormal(const Mesh& m, int f) {
  const ON_MeshFace& fc = m.raw().m_F[f];
  const ON_3fPoint &a = m.raw().m_V[fc.vi[0]], &b = m.raw().m_V[fc.vi[1]], &c = m.raw().m_V[fc.vi[2]];
  Vector3d n = ON_CrossProduct(Vector3d(b.x - a.x, b.y - a.y, b.z - a.z), Vector3d(c.x - a.x, c.y - a.y, c.z - a.z));
  n.Unitize();
  return n;
}
}  // namespace

// Planes: z = 0 (corner (a, b, 0), normal +z), x = 5 (corner (5, a, b), normal +x: a x b = e_y x e_z = +x), y = -2 (corner (b, -2, a), normal: e_z x e_x = +y). Each with
// the six corners as the vertices, four triangles of total area 6, every triangle facing the expected normal; the same at planarity tolerance 0 (exactly planar).
D8_EXTRA_TEST(Sq18R3PolylineMeshInCoordinatePlanesAndAtToleranceZero) {
  struct Plane { const char* name; Vector3d normal; };
  const Plane planes[3] = {{"z = 0", Vector3d(0, 0, 1)}, {"x = 5", Vector3d(1, 0, 0)}, {"y = -2", Vector3d(0, 1, 0)}};
  for (int which = 0; which < 3; ++which) {
    std::vector<Point3d> c;
    for (const auto& q : kL) {
      if (which == 0) c.push_back(Point3d(q[0], q[1], 0));
      else if (which == 1) c.push_back(Point3d(5, q[0], q[1]));
      else c.push_back(Point3d(q[1], -2, q[0]));
    }
    for (double tol : {1e-6, 0.0}) {
      const Mesh m = dino8::kernel::MeshFromClosedPolyline(c, tol);
      double area = 0.0;
      bool faces_ok = m.raw().m_F.Count() == 4 && m.raw().m_V.Count() == 6;
      for (int f = 0; f < m.raw().m_F.Count(); ++f) {
        area += TriArea(m, f);
        faces_ok = faces_ok && TriNormal(m, f) * planes[which].normal > 1.0 - 1e-6;
      }
      d8test::Check(faces_ok && std::fabs(area - 6.0) < 1e-5, (std::string("L outline in the plane ") + planes[which].name + ", planarity tolerance " + (tol == 0.0 ? "0" : "1e-6") + ": 4 triangles, area 6, facing the right-hand normal").c_str());
    }
  }
}

// Planarity: the same L in z = 0 with the corner (1, 3) lifted to z = 0.01. The distance of that corner from the best plane is about 0.01 x 5/6 (the plane through the
// centroid, normal near +z), well above 0.001 and well below 0.02: tolerance 0.001 refuses with std::invalid_argument, tolerance 0.02 accepts (4 triangles).
D8_EXTRA_TEST(Sq18R3PolylineMeshPlanarityToleranceDecidesAcceptance) {
  std::vector<Point3d> c;
  for (const auto& q : kL) c.push_back(Point3d(q[0], q[1], 0));
  c[4] = Point3d(1, 3, 0.01);
  bool refused = false;
  try {
    dino8::kernel::MeshFromClosedPolyline(c, 0.001);
  } catch (const std::invalid_argument&) {
    refused = true;
  }
  d8test::Check(refused, "a corner 0.01 off the plane is refused at planarity tolerance 0.001");
  const Mesh m = dino8::kernel::MeshFromClosedPolyline(c, 0.02);
  d8test::Check(m.raw().m_F.Count() == 4 && m.raw().m_V.Count() == 6, "the same polygon is accepted at planarity tolerance 0.02: 6 vertices, 4 triangles");
}
