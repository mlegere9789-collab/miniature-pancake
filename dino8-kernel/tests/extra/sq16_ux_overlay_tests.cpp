// SQ16 ux squad: the data the mesh overlays draw (ux_overlay.h): edge lengths, face and vertex normals, face angles, sharp edges and face distortion.
//
// Oracles, none taken from the code under test:
//  * a cube of side 2 written out point by point (outward, counter-clockwise faces): edge lengths 2, face centres, normals, 90 degree angles and edges;
//  * triangles with known angles: the 3-4-5 triangle (atan2(3, 4) = 36.87 degrees), a hinge of two triangles at a chosen angle t whose normals are
//    (0, 0, 1) and (0, sin t, cos t) by the cross product written out in a comment;
//  * a warped quad with the fourth point lifted by h: the fan normals are worked out by hand, cos(angle) = 1 / (1 + h^2) from the first point and
//    1 / sqrt(1 + 2 h^2) from the second;
//  * regular hexagon corners of 120 degrees.
#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <vector>

#include "dino8/kernel/ux_overlay.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::ux;
using dino8::kernel::Point3d;

const double kPi = 3.14159265358979323846;
const double kNaN = std::numeric_limits<double>::quiet_NaN();

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
bool NearP(const Point3d& p, double x, double y, double z, double tol = 1e-9) { return Near(p.x, x, tol) && Near(p.y, y, tol) && Near(p.z, z, tol); }

OverlayMesh Cube() {
  OverlayMesh m;
  m.vertices = {Point3d(0, 0, 0), Point3d(2, 0, 0), Point3d(2, 2, 0), Point3d(0, 2, 0), Point3d(0, 0, 2), Point3d(2, 0, 2), Point3d(2, 2, 2), Point3d(0, 2, 2)};
  // bottom (-z), top (+z), front (-y), back (+y), left (-x), right (+x)
  m.faces = {{0, 3, 2, 1}, {4, 5, 6, 7}, {0, 1, 5, 4}, {3, 7, 6, 2}, {0, 4, 7, 3}, {1, 2, 6, 5}};
  return m;
}

// Two triangles hinged on the edge from point 0 to point 1: face 0 = (0, 1, 2) with normal +z, face 1 = (1, 0, 3) with point 3 = (0, -cos t, sin t).
// Cross product of (0 - 1) = (-1, 0, 0) and (3 - 1) = (-1, -cos t, sin t) is (0, sin t, cos t): the angle to +z is t.
OverlayMesh Hinge(double t_degrees, bool second_wound_the_same_way = false) {
  const double t = t_degrees * kPi / 180.0;
  OverlayMesh m;
  m.vertices = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(0, 1, 0), Point3d(0, -std::cos(t), std::sin(t))};
  m.faces = {{0, 1, 2}, second_wound_the_same_way ? std::vector<int>{0, 1, 3} : std::vector<int>{1, 0, 3}};
  return m;
}

const double kInf = std::numeric_limits<double>::infinity();

// What every overlay refuses: a mesh with a coordinate (x, y or z) that is not finite, a face of fewer than 3 points, a negative point index, an index equal to or
// past the number of points (also in a second face). A good triangle and an empty mesh are accepted.
template <class Op>
bool InvalidMeshesRefused(Op op) {
  OverlayMesh good;
  good.vertices = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(0, 1, 0)};
  good.faces = {{0, 1, 2}};
  bool ok = op(good).has_value() && op(OverlayMesh{}).has_value();
  for (int axis = 0; axis < 3; ++axis) {
    for (double bad : {kNaN, kInf, -kInf}) {
      double c[3] = {0, 0, 0};
      c[axis] = bad;
      OverlayMesh m = good;
      m.vertices[2] = Point3d(c[0], c[1], c[2]);
      ok = ok && !op(m);
    }
  }
  const std::vector<std::vector<std::vector<int>>> bad_faces = {{{0, 1}}, {{0}}, {{}}, {{0, 1, 3}}, {{0, 1, -1}}, {{3, 1, 2}}, {{0, 1, 2}, {0, 1, 4}}, {{0, 1, 2}, {1, 2}}};
  for (const auto& faces : bad_faces) {
    OverlayMesh m = good;
    m.faces = faces;
    ok = ok && !op(m);
  }
  return ok;
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-CENSUS-1734: the edge length overlay.
D8_EXTRA_TEST(Sq16UxOverlayEdgeLengths) {
  const auto labels = EdgeLengthLabels(Cube(), 1000.0, 1);
  d8test::Check(labels && labels->size() == 12, "a cube has 12 edges, each once although two faces share it");
  if (labels && labels->size() == 12) {
    // Sorted by (a, b), middles worked out by hand.
    const int ab[12][2] = {{0, 1}, {0, 3}, {0, 4}, {1, 2}, {1, 5}, {2, 3}, {2, 6}, {3, 7}, {4, 5}, {4, 7}, {5, 6}, {6, 7}};
    const double mid[12][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {2, 1, 0}, {2, 0, 1}, {1, 2, 0}, {2, 2, 1}, {0, 2, 1}, {1, 0, 2}, {0, 1, 2}, {2, 1, 2}, {1, 2, 2}};
    bool order = true, middles = true, lengths = true, texts = true;
    for (size_t i = 0; i < 12; ++i) {
      const EdgeLabel& l = (*labels)[i];
      order = order && l.a == ab[i][0] && l.b == ab[i][1];
      middles = middles && NearP(l.at, mid[i][0], mid[i][1], mid[i][2]);
      lengths = lengths && Near(l.length, 2000.0);
      texts = texts && l.text == "2000.0";
    }
    d8test::Check(order, "the edges are sorted by their point indices (0-1, 0-3, 0-4, 1-2, ...)");
    d8test::Check(middles, "each label sits at the middle of its edge");
    d8test::Check(lengths && texts, "every length is 2 times the scale 1000, written with 1 decimal: 2000.0");
  }
  // The 3-4-5 triangle with different scales and decimals.
  OverlayMesh t;
  t.vertices = {Point3d(0, 0, 0), Point3d(3, 0, 0), Point3d(0, 4, 0)};
  t.faces = {{0, 1, 2}};
  auto l3 = EdgeLengthLabels(t, 1.0, 3);
  d8test::Check(l3 && l3->size() == 3 && (*l3)[0].text == "3.000" && (*l3)[1].text == "4.000" && (*l3)[2].text == "5.000" && (*l3)[0].a == 0 && (*l3)[0].b == 1 && (*l3)[1].b == 2 && (*l3)[2].a == 1 && (*l3)[2].b == 2,
                "triangle 3-4-5: edges 0-1, 0-2, 1-2 have lengths 3.000, 4.000, 5.000");
  d8test::Check(l3 && NearP((*l3)[2].at, 1.5, 2, 0), "the hypotenuse label sits at (1.5, 2, 0)");
  l3 = EdgeLengthLabels(t, 0.5, 0);
  d8test::Check(l3 && Near((*l3)[0].length, 1.5) && Near((*l3)[1].length, 2.0) && Near((*l3)[2].length, 2.5) && (*l3)[1].text == "2", "scale 0.5 halves the lengths; 0 decimals writes 2");
  l3 = EdgeLengthLabels(t, 1.0 / 3.0, 4);
  d8test::Check(l3 && (*l3)[0].text == "1.0000" && (*l3)[1].text == "1.3333" && (*l3)[2].text == "1.6667", "scale 1/3 with 4 decimals: 1.0000, 1.3333, 1.6667 (rounded to nearest)");
  OverlayMesh sq;
  sq.vertices = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(1, 1, 0), Point3d(0, 1, 0)};
  sq.faces = {{0, 1, 2}, {0, 2, 3}};
  const auto ls = EdgeLengthLabels(sq, 1.0, 8);
  d8test::Check(ls && ls->size() == 5 && (*ls)[1].a == 0 && (*ls)[1].b == 2 && (*ls)[1].text == "1.41421356", "a square cut into two triangles has 5 edges; the diagonal 0-2 is 1.41421356 long");
  // An edge used by two faces in opposite directions is one edge; a repeated edge in the same direction too.
  OverlayMesh opp;
  opp.vertices = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(0, 1, 0), Point3d(0, -1, 0)};
  opp.faces = {{0, 1, 2}, {1, 0, 3}};
  const auto lo = EdgeLengthLabels(opp, 1.0, 2);
  d8test::Check(lo && lo->size() == 5, "two triangles sharing the edge 0-1 (written 0-1 and 1-0) have 5 edges");
  d8test::Check(EdgeLengthLabels(OverlayMesh{}, 1.0, 2) && EdgeLengthLabels(OverlayMesh{}, 1.0, 2)->empty(), "an empty mesh has no labels");

  d8test::Check(!EdgeLengthLabels(t, 0.0, 2) && !EdgeLengthLabels(t, -1.0, 2) && !EdgeLengthLabels(t, kNaN, 2) && !EdgeLengthLabels(t, std::numeric_limits<double>::infinity(), 2), "a scale of 0 or less or not finite is refused");
  d8test::Check(!EdgeLengthLabels(t, 1.0, -1) && !EdgeLengthLabels(t, 1.0, 9) && EdgeLengthLabels(t, 1.0, 0) && EdgeLengthLabels(t, 1.0, 8), "decimals outside 0 to 8 are refused; 0 and 8 are fine");
  OverlayMesh bad = t;
  bad.faces = {{0, 1}};
  OverlayMesh bad2 = t;
  bad2.faces = {{0, 1, 3}};
  OverlayMesh bad3 = t;
  bad3.faces = {{0, -1, 2}};
  OverlayMesh bad4 = t;
  bad4.vertices[1] = Point3d(kNaN, 0, 0);
  OverlayMesh bad5 = t;
  bad5.vertices[1] = Point3d(0, kNaN, 0);
  OverlayMesh bad6 = t;
  bad6.vertices[2] = Point3d(0, 0, std::numeric_limits<double>::infinity());
  d8test::Check(!EdgeLengthLabels(bad5, 1.0, 2) && !EdgeLengthLabels(bad6, 1.0, 2), "a point with y not a number or z infinite is refused as well");
  d8test::Check(!EdgeLengthLabels(bad, 1.0, 2) && !EdgeLengthLabels(bad2, 1.0, 2) && !EdgeLengthLabels(bad3, 1.0, 2) && !EdgeLengthLabels(bad4, 1.0, 2), "a face with 2 points, an index past the points, a negative index or a point that is not finite is refused");
}

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-CENSUS-1729: the normals overlay.
D8_EXTRA_TEST(Sq16UxOverlayNormals) {
  const OverlayMesh c = Cube();
  const auto f = NormalLines(c, NormalKind::Face, 0.5);
  d8test::Check(f && f->size() == 6, "a cube gives 6 face normal lines");
  if (f && f->size() == 6) {
    // face: from (average of its points) to (that + normal x 0.5)
    const double fr[6][3] = {{1, 1, 0}, {1, 1, 2}, {1, 0, 1}, {1, 2, 1}, {0, 1, 1}, {2, 1, 1}};
    const double dir[6][3] = {{0, 0, -1}, {0, 0, 1}, {0, -1, 0}, {0, 1, 0}, {-1, 0, 0}, {1, 0, 0}};
    bool ok = true;
    for (int i = 0; i < 6; ++i) {
      const NormalLine& l = (*f)[static_cast<size_t>(i)];
      ok = ok && l.source == i && NearP(l.from, fr[i][0], fr[i][1], fr[i][2]) && NearP(l.to, fr[i][0] + 0.5 * dir[i][0], fr[i][1] + 0.5 * dir[i][1], fr[i][2] + 0.5 * dir[i][2]);
    }
    d8test::Check(ok, "each face line starts at the face centre and runs 0.5 along the outward normal (bottom -z, top +z, front -y, back +y, left -x, right +x)");
  }
  // A clockwise face points the other way; the length is the length asked for.
  OverlayMesh tri;
  tri.vertices = {Point3d(0, 0, 0), Point3d(6, 0, 0), Point3d(0, 3, 0)};
  tri.faces = {{0, 1, 2}};
  auto a = NormalLines(tri, NormalKind::Face, 2.0);
  d8test::Check(a && a->size() == 1 && NearP((*a)[0].from, 2, 1, 0) && NearP((*a)[0].to, 2, 1, 2), "a counter-clockwise triangle: from its centre (2, 1, 0) up to (2, 1, 2)");
  tri.faces = {{0, 2, 1}};
  a = NormalLines(tri, NormalKind::Face, 2.0);
  d8test::Check(a && a->size() == 1 && NearP((*a)[0].to, 2, 1, -2), "the same triangle written clockwise points down: (2, 1, -2)");
  a = NormalLines(tri, NormalKind::Face, 0.25);
  d8test::Check(a && NearP((*a)[0].to, 2, 1, -0.25), "the length is the one asked for, not the face size");
  // A face with no area (collinear points) gets no line.
  OverlayMesh line;
  line.vertices = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(2, 0, 0), Point3d(0, 1, 0)};
  line.faces = {{0, 1, 2}, {0, 2, 3}};
  a = NormalLines(line, NormalKind::Face, 1.0);
  d8test::Check(a && a->size() == 1 && (*a)[0].source == 1, "the face of collinear points gets no line; the other (index 1) does");

  // Vertex normals of the cube: the corner at the origin touches bottom, front and left, so it points along (-1, -1, -1) / sqrt 3.
  const auto v = NormalLines(c, NormalKind::Vertex, 1.0);
  d8test::Check(v && v->size() == 8, "a cube gives 8 vertex normal lines");
  if (v && v->size() == 8) {
    const double s = 1.0 / std::sqrt(3.0);
    const double sx[8][3] = {{-1, -1, -1}, {1, -1, -1}, {1, 1, -1}, {-1, 1, -1}, {-1, -1, 1}, {1, -1, 1}, {1, 1, 1}, {-1, 1, 1}};
    bool ok = true;
    for (int i = 0; i < 8; ++i) {
      const NormalLine& l = (*v)[static_cast<size_t>(i)];
      const Point3d& p = c.vertices[static_cast<size_t>(i)];
      ok = ok && l.source == i && NearP(l.from, p.x, p.y, p.z) && NearP(l.to, p.x + s * sx[i][0], p.y + s * sx[i][1], p.z + s * sx[i][2]);
    }
    d8test::Check(ok, "every corner points diagonally outward: its point plus (+-1, +-1, +-1) / sqrt 3");
  }
  // Area weighting: at the origin a face of area 4 with normal +z and a face of area 1 with normal +x meet; the sum of Newell vectors is (2, 0, 8).
  OverlayMesh w;
  w.vertices = {Point3d(0, 0, 0), Point3d(4, 0, 0), Point3d(0, 2, 0), Point3d(0, 0, 1)};
  w.faces = {{0, 1, 2}, {0, 2, 3}};
  const auto wv = NormalLines(w, NormalKind::Vertex, 1.0);
  const double n68 = std::sqrt(68.0);
  d8test::Check(wv && !wv->empty() && (*wv)[0].source == 0 && NearP((*wv)[0].to, 2 / n68, 0, 8 / n68), "at the shared point the normal weighs the faces by area: (2, 0, 8) / sqrt 68");
  // Back to back faces cancel at every point: no vertex lines, but two face lines.
  OverlayMesh bb;
  bb.vertices = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(0, 1, 0), Point3d(5, 5, 5)};
  bb.faces = {{0, 1, 2}, {0, 2, 1}};
  const auto bv = NormalLines(bb, NormalKind::Vertex, 1.0);
  const auto bf = NormalLines(bb, NormalKind::Face, 1.0);
  d8test::Check(bv && bv->empty() && bf && bf->size() == 2, "two faces back to back cancel at their points (no vertex line, the unused point 3 neither) but have a line each");
  // The same triangle alone: three vertex lines along +z; an unused point gets none.
  bb.faces = {{0, 1, 2}};
  const auto one = NormalLines(bb, NormalKind::Vertex, 3.0);
  d8test::Check(one && one->size() == 3 && NearP((*one)[1].from, 1, 0, 0) && NearP((*one)[1].to, 1, 0, 3) && (*one)[2].source == 2, "a single triangle: 3 vertex lines up by 3; the unused point 3 has none");

  d8test::Check(!NormalLines(c, NormalKind::Face, 0.0) && !NormalLines(c, NormalKind::Vertex, -1.0) && !NormalLines(c, NormalKind::Face, kNaN) && !NormalLines(c, NormalKind::Vertex, std::numeric_limits<double>::infinity()), "a length of 0 or less or not finite is refused");
  OverlayMesh bad = c;
  bad.faces[0] = {0, 1};
  d8test::Check(!NormalLines(bad, NormalKind::Face, 1.0) && !NormalLines(bad, NormalKind::Vertex, 1.0), "an invalid mesh is refused for both kinds");
  d8test::Check(InvalidMeshesRefused([](const OverlayMesh& m) { return NormalLines(m, NormalKind::Face, 1.0); }) && InvalidMeshesRefused([](const OverlayMesh& m) { return NormalLines(m, NormalKind::Vertex, 1.0); }),
                "a point that is not finite in x, y or z, a face of fewer than 3 points and an index below 0 or at the number of points are refused for both kinds; a good triangle and an empty mesh are not");
  // A point no face uses gets no line, and the points after it still do: point 0 is unused, the triangle is on points 1, 2, 3.
  OverlayMesh unused;
  unused.vertices = {Point3d(9, 9, 9), Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(0, 1, 0)};
  unused.faces = {{1, 2, 3}};
  const auto un = NormalLines(unused, NormalKind::Vertex, 2.0);
  d8test::Check(un && un->size() == 3 && (*un)[0].source == 1 && (*un)[1].source == 2 && (*un)[2].source == 3 && NearP((*un)[2].to, 0, 1, 2), "an unused first point has no line; points 1, 2 and 3 each have one along +z of length 2");
}

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-CENSUS-1737: the face angle overlay.
D8_EXTRA_TEST(Sq16UxOverlayFaceAngles) {
  OverlayMesh t;
  t.vertices = {Point3d(0, 0, 0), Point3d(4, 0, 0), Point3d(0, 3, 0)};
  t.faces = {{0, 1, 2}};
  auto a = FaceAngles(t);
  const double atan34 = std::atan2(3.0, 4.0) * 180.0 / kPi, atan43 = std::atan2(4.0, 3.0) * 180.0 / kPi;
  d8test::Check(a && a->size() == 1 && (*a)[0].size() == 3 && Near((*a)[0][0], 90.0) && Near((*a)[0][1], atan34) && Near((*a)[0][2], atan43), "triangle 3-4-5: corners 90, 36.87 (at the end of the long leg) and 53.13 degrees, in the order of the points");
  d8test::Check(a && Near((*a)[0][0] + (*a)[0][1] + (*a)[0][2], 180.0), "the three angles add up to 180");
  // Written clockwise: the same angles (angles do not depend on the winding), in the order of the face.
  t.faces = {{0, 2, 1}};
  a = FaceAngles(t);
  d8test::Check(a && Near((*a)[0][0], 90.0) && Near((*a)[0][1], atan43) && Near((*a)[0][2], atan34), "written the other way round the corners come in that order: 90, 53.13, 36.87");
  // Start the face at another point: the list rotates.
  t.faces = {{1, 2, 0}};
  a = FaceAngles(t);
  d8test::Check(a && Near((*a)[0][0], atan34) && Near((*a)[0][1], atan43) && Near((*a)[0][2], 90.0), "starting at the second point the list starts with its angle");
  // The cube: every corner of every face is 90 degrees.
  const auto c = FaceAngles(Cube());
  bool all90 = c && c->size() == 6;
  if (all90) for (const auto& f : *c) { all90 = all90 && f.size() == 4; for (double d : f) all90 = all90 && Near(d, 90.0); }
  d8test::Check(all90, "a cube has 24 corners of 90 degrees (6 faces of 4)");
  // A regular hexagon: 120 degrees. Points at 60 degree steps on a circle of radius 3.
  OverlayMesh h;
  for (int k = 0; k < 6; ++k) h.vertices.push_back(Point3d(3 * std::cos(k * kPi / 3), 3 * std::sin(k * kPi / 3), 1.0));
  h.faces = {{0, 1, 2, 3, 4, 5}};
  const auto ha = FaceAngles(h);
  bool all120 = ha && (*ha)[0].size() == 6;
  if (all120) for (double d : (*ha)[0]) all120 = all120 && Near(d, 120.0);
  d8test::Check(all120, "a regular hexagon has six corners of 120 degrees");
  // A rhombus: 60 and 120 degrees alternating: (0,0),(2,0),(3,sqrt3),(1,sqrt3).
  OverlayMesh r;
  r.vertices = {Point3d(0, 0, 0), Point3d(2, 0, 0), Point3d(3, std::sqrt(3.0), 0), Point3d(1, std::sqrt(3.0), 0)};
  r.faces = {{0, 1, 2, 3}};
  const auto ra = FaceAngles(r);
  d8test::Check(ra && Near((*ra)[0][0], 60.0) && Near((*ra)[0][1], 120.0) && Near((*ra)[0][2], 60.0) && Near((*ra)[0][3], 120.0), "a rhombus with a 60 degree corner: 60, 120, 60, 120");
  // An L-shaped face: the inner corner is a reflex corner of 270 degrees; the angle between its two edges is 90.
  OverlayMesh l;
  l.vertices = {Point3d(0, 0, 0), Point3d(2, 0, 0), Point3d(2, 1, 0), Point3d(1, 1, 0), Point3d(1, 2, 0), Point3d(0, 2, 0)};
  l.faces = {{0, 1, 2, 3, 4, 5}};
  const auto la = FaceAngles(l);
  bool l90 = la && (*la)[0].size() == 6;
  if (l90) for (double d : (*la)[0]) l90 = l90 && Near(d, 90.0);
  d8test::Check(l90, "an L-shaped face reports 90 at its reflex corner as well (the angle between the two edges, 0 to 180)");
  // A face in a tilted plane: a square of side sqrt 2 in the plane x + z = 0... corners (0,0,0), (1,0,-1), (1,1,-1), (0,1,0): edges (1,0,-1) and (0,1,0) are at right angles.
  OverlayMesh tilted;
  tilted.vertices = {Point3d(0, 0, 0), Point3d(1, 0, -1), Point3d(1, 1, -1), Point3d(0, 1, 0)};
  tilted.faces = {{0, 1, 2, 3}};
  const auto ta = FaceAngles(tilted);
  d8test::Check(ta && Near((*ta)[0][0], 90.0) && Near((*ta)[0][1], 90.0) && Near((*ta)[0][2], 90.0) && Near((*ta)[0][3], 90.0), "a tilted rectangle in space has four 90 degree corners");
  // A zero-length edge: the face (A, B, B, C).
  OverlayMesh z;
  z.vertices = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(0, 1, 0)};
  z.faces = {{0, 1, 1, 2}};
  const auto za = FaceAngles(z);
  d8test::Check(za && (*za)[0].size() == 4 && Near((*za)[0][0], 90.0) && (*za)[0][1] == 0.0 && (*za)[0][2] == 0.0 && Near((*za)[0][3], 45.0), "a repeated point: the two corners at it are 0, the others 90 and 45");
  // A face of three collinear points with irregular numbers: the corner in the middle is straight (180), the other two fold back (0); the dot product of the unit
  // directions rounds to just beyond 1 or -1 here and must still give a number.
  OverlayMesh line;
  line.vertices = {Point3d(2.5, 1.9, -1.5), Point3d(1.3, 2.9, 0.30000000000000004), Point3d(-0.5, 4.4, 3.0)};
  line.faces = {{0, 1, 2}};
  const auto lia = FaceAngles(line);
  d8test::Check(lia && Near((*lia)[0][0], 0.0, 1e-6) && Near((*lia)[0][1], 180.0, 1e-6) && Near((*lia)[0][2], 0.0, 1e-6), "three collinear points: 0, 180 and 0 degrees, not a number that is not a number");
  d8test::Check(FaceAngles(OverlayMesh{}) && FaceAngles(OverlayMesh{})->empty(), "an empty mesh has no angles");
  OverlayMesh bad = t;
  bad.faces = {{0, 1, 5}};
  OverlayMesh bad2 = t;
  bad2.faces = {{0, 1}};
  d8test::Check(!FaceAngles(bad) && !FaceAngles(bad2), "an index past the points, or a face of 2 points: refused");
  d8test::Check(InvalidMeshesRefused([](const OverlayMesh& m) { return FaceAngles(m); }), "a point that is not finite in x, y or z, a face of fewer than 3 points and an index below 0 or at the number of points are refused; a good triangle and an empty mesh are not");
}

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-CENSUS-1742: the sharp edge analysis.
D8_EXTRA_TEST(Sq16UxOverlaySharpEdges) {
  const OverlayMesh c = Cube();
  auto s = SharpEdges(c, 30.0);
  d8test::Check(s && s->size() == 12, "all 12 edges of a cube are sharp at a 30 degree threshold");
  bool right_angle = s.has_value();
  if (s) for (const SharpEdge& e : *s) right_angle = right_angle && Near(e.angle, 90.0) && e.a < e.b;
  d8test::Check(right_angle, "each cube edge reports 90 degrees, with a < b");
  d8test::Check(SharpEdges(c, 89.9999) && SharpEdges(c, 89.9999)->size() == 12 && SharpEdges(c, 90.0001) && SharpEdges(c, 90.0001)->empty(), "the threshold is strict: 89.9999 degrees finds the 90 degree edges, 90.0001 does not");
  d8test::Check(SharpEdges(c, 0.0) && SharpEdges(c, 0.0)->size() == 12 && SharpEdges(c, 180.0) && SharpEdges(c, 180.0)->empty(), "thresholds 0 and 180 are allowed");
  // The hinge at 40 degrees.
  for (bool same : {false, true}) {
    const OverlayMesh h = Hinge(40.0, same);
    const auto e = SharpEdges(h, 39.9);
    d8test::Check(e && e->size() == 1 && (*e)[0].a == 0 && (*e)[0].b == 1 && Near((*e)[0].angle, 40.0, 1e-9), same ? "faces wound the same way: the edge 0-1 is found at 40 degrees (one normal turned over)" : "the hinge at 40 degrees is found as edge 0-1 at 39.9 degrees threshold");
    const auto n = SharpEdges(h, 40.1);
    d8test::Check(n && n->empty(), same ? "wound the same way, a 40.1 degree threshold finds nothing" : "a 40.1 degree threshold finds nothing: the other 4 edges belong to one face only");
  }
  // The same hinge with the points of each face started at another place: the shared edge may then be the one that closes the face.
  bool rotated_ok = true;
  for (int r0 = 0; r0 < 3; ++r0) for (int r1 = 0; r1 < 3; ++r1) for (bool same : {false, true}) {
    OverlayMesh h = Hinge(40.0, same);
    std::rotate(h.faces[0].begin(), h.faces[0].begin() + r0, h.faces[0].end());
    std::rotate(h.faces[1].begin(), h.faces[1].begin() + r1, h.faces[1].end());
    const auto e = SharpEdges(h, 39.9);
    rotated_ok = rotated_ok && e && e->size() == 1 && (*e)[0].a == 0 && (*e)[0].b == 1 && Near((*e)[0].angle, 40.0, 1e-9);
    const auto n = SharpEdges(h, 40.1);
    rotated_ok = rotated_ok && n && n->empty();
  }
  d8test::Check(rotated_ok, "the 40 degree hinge is found whichever point each face starts at (18 combinations with both windings)");
  // Faces back to back on all three edges: the normals are opposite, 180 degrees apart (also for irregular numbers whose normalised dot product rounds below -1).
  OverlayMesh bb;
  bb.vertices = {Point3d(2.2, -1.7, -1.7), Point3d(2.9, 2.2, -1.3), Point3d(2.8, 0.2, 1.1)};
  bb.faces = {{0, 1, 2}, {0, 2, 1}};
  const auto eb = SharpEdges(bb, 179.99);
  d8test::Check(eb && eb->size() == 3 && Near((*eb)[0].angle, 180.0, 1e-6) && Near((*eb)[1].angle, 180.0, 1e-6) && Near((*eb)[2].angle, 180.0, 1e-6), "two faces back to back are 180 degrees apart on each of the 3 edges");
  for (double t : {10.0, 90.0, 135.0, 170.0}) {
    const auto e = SharpEdges(Hinge(t), 1.0);
    d8test::Check(e && e->size() == 1 && Near((*e)[0].angle, t, 1e-9), ("a hinge of " + std::to_string(static_cast<int>(t)) + " degrees reports that angle").c_str());
  }
  // Flat: two faces in one plane are never sharp, even at threshold 0 (strictly above).
  d8test::Check(SharpEdges(Hinge(0.0), 0.0) && SharpEdges(Hinge(0.0), 0.0)->empty(), "two faces in one plane: angle 0, not above a threshold of 0");
  // Three faces on one edge: not an edge between two faces.
  OverlayMesh three = Hinge(40.0);
  three.vertices.push_back(Point3d(0.5, 0.5, 5));
  three.faces.push_back({0, 1, 4});
  const auto e3 = SharpEdges(three, 1.0);
  d8test::Check(e3 && e3->empty(), "an edge used by three faces is not reported");
  // A face with no area next to a good one: never sharp.
  OverlayMesh deg;
  deg.vertices = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(0, 1, 0), Point3d(2, 0, 0)};
  deg.faces = {{0, 1, 2}, {1, 0, 3}};   // the second face is the line 0-1-3 (collinear)
  const auto ed = SharpEdges(deg, 0.0);
  d8test::Check(ed && ed->empty(), "a face of collinear points makes no sharp edge");
  // A single face: only boundary edges.
  OverlayMesh one;
  one.vertices = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(0, 1, 0)};
  one.faces = {{0, 1, 2}};
  d8test::Check(SharpEdges(one, 0.0) && SharpEdges(one, 0.0)->empty(), "a single face has no edge between two faces");
  // Results come sorted by (a, b): the cube list.
  bool sorted = s.has_value();
  if (s) for (size_t i = 1; i < s->size(); ++i) sorted = sorted && ((*s)[i - 1].a < (*s)[i].a || ((*s)[i - 1].a == (*s)[i].a && (*s)[i - 1].b < (*s)[i].b));
  d8test::Check(sorted, "the edges come sorted by (a, b)");
  d8test::Check(!SharpEdges(c, -0.1) && !SharpEdges(c, 180.1) && !SharpEdges(c, kNaN), "a threshold below 0, above 180 or not a number is refused");
  OverlayMesh bad = c;
  bad.faces[2] = {0, 1, 9};
  d8test::Check(!SharpEdges(bad, 30.0), "an invalid mesh is refused");
  d8test::Check(InvalidMeshesRefused([](const OverlayMesh& m) { return SharpEdges(m, 30.0); }), "a point that is not finite in x, y or z, a face of fewer than 3 points and an index below 0 or at the number of points are refused; a good triangle and an empty mesh are not");
  // Faces of different size: the angle does not depend on the area. Point 3 of the hinge at 40 and 135 degrees pushed out to three times the distance from the hinge edge.
  for (double deg : {40.0, 135.0}) {
    OverlayMesh big = Hinge(deg);
    big.vertices[3] = Point3d(0, 3.0 * big.vertices[3].y, 3.0 * big.vertices[3].z);
    const auto eb = SharpEdges(big, deg - 0.5);
    d8test::Check(eb && eb->size() == 1 && Near((*eb)[0].angle, deg, 1e-9), "a second face three times as large gives the same angle");
  }
  // A point repeated in a face's list is skipped and the other edges of that face still count: face 0 written 0, 0, 1, 2.
  OverlayMesh rep = Hinge(40.0);
  rep.faces[0] = {0, 0, 1, 2};
  const auto er = SharpEdges(rep, 39.9);
  d8test::Check(er && er->size() == 1 && (*er)[0].a == 0 && (*er)[0].b == 1 && Near((*er)[0].angle, 40.0, 1e-9), "a repeated point in a face is skipped; edge 0-1 is still found at 40 degrees");
}

// ---------------------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-CENSUS-1741: the distortion analysis.
D8_EXTRA_TEST(Sq16UxOverlayFaceDistortion) {
  // The quad (0,0,0), (1,0,0), (1,1,h), (0,1,0): fan from the first point has the triangles (0,1,2) and (0,2,3) with normals (0,-h,1) and (-h,0,1):
  // cos = 1 / (1 + h^2). h = 1: 60 degrees. h = 0.5: cos = 0.8, the 3-4-5 angle 36.87 degrees.
  auto Warped = [](double h, int start) {
    OverlayMesh m;
    m.vertices = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(1, 1, h), Point3d(0, 1, 0)};
    std::vector<int> f = {0, 1, 2, 3};
    std::rotate(f.begin(), f.begin() + start, f.end());
    m.faces = {f};
    return m;
  };
  auto r = FaceDistortion(Warped(1.0, 0), 5.0);
  d8test::Check(r && r->size() == 1 && (*r)[0].face == 0 && Near((*r)[0].degrees, 60.0) && (*r)[0].distorted, "a quad with one corner lifted by 1: 60 degrees, distorted at a 5 degree threshold");
  r = FaceDistortion(Warped(0.5, 0), 5.0);
  d8test::Check(r && Near((*r)[0].degrees, std::atan2(3.0, 4.0) * 180.0 / kPi) && (*r)[0].distorted, "lifted by 0.5: cos = 0.8, 36.87 degrees");
  r = FaceDistortion(Warped(0.0, 0), 5.0);
  d8test::Check(r && (*r)[0].degrees == 0.0 && !(*r)[0].distorted, "a flat quad: 0 degrees, not distorted");
  // The fan starts at the first point of the face: the same quad written from its second point has the normals (-h,-h,1) and (0,0,1): cos = 1 / sqrt(1 + 2 h^2).
  r = FaceDistortion(Warped(1.0, 1), 5.0);
  d8test::Check(r && Near((*r)[0].degrees, std::acos(1.0 / std::sqrt(3.0)) * 180.0 / kPi), "written from the second point the fan gives 54.74 degrees (cos = 1 / sqrt 3), not 60");
  r = FaceDistortion(Warped(1.0, 2), 5.0);
  d8test::Check(r && Near((*r)[0].degrees, 60.0), "written from the third point the fan is the same as from the first: 60 degrees");
  // The threshold is strict.
  r = FaceDistortion(Warped(1.0, 0), 59.9999);
  d8test::Check(r && (*r)[0].distorted, "a threshold of 59.9999 marks the 60 degree face");
  r = FaceDistortion(Warped(1.0, 0), 60.0001);
  d8test::Check(r && !(*r)[0].distorted && Near((*r)[0].degrees, 60.0), "a threshold of 60.0001 does not");
  r = FaceDistortion(Warped(0.1, 0), 5.0);
  d8test::Check(r && Near((*r)[0].degrees, std::acos(1.0 / 1.01) * 180.0 / kPi) && (*r)[0].degrees > 8.0 && (*r)[0].degrees < 8.1 && (*r)[0].distorted, "lifted by 0.1: 8.07 degrees, above 5");
  r = FaceDistortion(Warped(0.1, 0), 10.0);
  d8test::Check(r && !(*r)[0].distorted, "and not above a threshold of 10");
  // Flat faces are not above a threshold of 0 (the comparison is strict).
  r = FaceDistortion(Warped(0.0, 0), 0.0);
  d8test::Check(r && (*r)[0].degrees == 0.0 && !(*r)[0].distorted, "a flat quad is not above a threshold of 0");
  // A fan of three triangles from the origin: p1 = (1,0,0), p2 = (1,1,0), p3 = (0,1,0.5), p4 = (-1,0,1). Normals p1 x p2 = (0,0,1), p2 x p3 = (0.5,-0.5,1),
  // p3 x p4 = (1,-0.5,1) (length 1.5). The angles are 35.26 (first, second), 48.19 = acos(2/3) (first, third) and 17.8 (second, third): the largest is the pair of the first and last.
  OverlayMesh three;
  three.vertices = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(1, 1, 0), Point3d(0, 1, 0.5), Point3d(-1, 0, 1)};
  three.faces = {{0, 1, 2, 3, 4}};
  r = FaceDistortion(three, 5.0);
  d8test::Check(r && Near((*r)[0].degrees, std::acos(2.0 / 3.0) * 180.0 / kPi) && (*r)[0].distorted, "three fan triangles: the largest angle is between the first and the last, 48.19 degrees");
  // A triangle is not above a threshold of 0 either.
  const auto tri0 = FaceDistortion(Hinge(40.0), 0.0);
  d8test::Check(tri0 && !(*tri0)[0].distorted && !(*tri0)[1].distorted, "a triangle is not above a threshold of 0");
  // A triangle and a cube: always 0.
  const auto cu = FaceDistortion(Cube(), 1.0);
  bool flat = cu && cu->size() == 6;
  if (flat) for (size_t i = 0; i < 6; ++i) flat = flat && (*cu)[i].face == static_cast<int>(i) && Near((*cu)[i].degrees, 0.0, 1e-6) && !(*cu)[i].distorted;
  d8test::Check(flat, "the 6 flat quads of a cube have no distortion, one entry per face in order");
  const auto hn = FaceDistortion(Hinge(40.0), 1.0);
  d8test::Check(hn && hn->size() == 2 && (*hn)[0].degrees == 0.0 && (*hn)[1].degrees == 0.0 && !(*hn)[0].distorted, "triangles have a distortion of 0");
  // A pentagon with its last point lifted: fan triangles (p0,p1,p2) and (p0,p2,p3) are flat with normal +z and (p0,p3,p4) has the normal (1.5h, -0.5h, 0.5).
  OverlayMesh pent;
  const double h = 1.0;
  pent.vertices = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(1, 1, 0), Point3d(0.5, 1.5, 0), Point3d(0, 1, h)};
  pent.faces = {{0, 1, 2, 3, 4}};
  r = FaceDistortion(pent, 5.0);
  d8test::Check(r && Near((*r)[0].degrees, std::acos(0.5 / std::sqrt(2.5 * h * h + 0.25)) * 180.0 / kPi) && (*r)[0].degrees > 72.4 && (*r)[0].degrees < 72.5, "the pentagon is distorted by the largest angle between its fan triangles: 72.45 degrees");
  // The same pentagon flat: 0.
  pent.vertices[4] = Point3d(0, 1, 0);
  r = FaceDistortion(pent, 5.0);
  d8test::Check(r && Near((*r)[0].degrees, 0.0, 1e-6) && !(*r)[0].distorted, "flat, the pentagon has no distortion");
  // A collinear triangle of the fan is left out: (0,0,0), (1,0,0), (2,0,0), (2,1,0) is a flat face whose first fan triangle has no area.
  OverlayMesh col;
  col.vertices = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(2, 0, 0), Point3d(2, 1, 0)};
  col.faces = {{0, 1, 2, 3}};
  r = FaceDistortion(col, 1.0);
  d8test::Check(r && (*r)[0].degrees == 0.0 && !(*r)[0].distorted, "a fan triangle without area is left out, so this flat face has 0");
  d8test::Check(FaceDistortion(OverlayMesh{}, 5.0) && FaceDistortion(OverlayMesh{}, 5.0)->empty() && FaceDistortion(pent, 0.0) && FaceDistortion(pent, 180.0), "an empty mesh has no entries; thresholds 0 and 180 are allowed");
  d8test::Check(!FaceDistortion(pent, -0.1) && !FaceDistortion(pent, 180.1) && !FaceDistortion(pent, kNaN), "a threshold below 0, above 180 or not a number is refused");
  OverlayMesh bad = pent;
  bad.faces = {{0, 1, 7}};
  d8test::Check(!FaceDistortion(bad, 5.0), "an invalid mesh is refused");
  d8test::Check(InvalidMeshesRefused([](const OverlayMesh& m) { return FaceDistortion(m, 5.0); }), "a point that is not finite in x, y or z, a face of fewer than 3 points and an index below 0 or at the number of points are refused; a good triangle and an empty mesh are not");
}
