// SQ17 mesh squad: soften edges by angle, snap to mesh vertices, and the slider range and mute of relative shape keys. Expected values are worked out
// by hand in the comments; nothing is taken from the output of the code under test.
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_sq15.h"
#include "dino8/kernel/mesh_sq17.h"
#include "dino8/kernel/ux_snap.h"
#include "sq10_mesh_support.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;
using namespace sq10;

template <typename F>
bool Throws(F&& f) {
  try {
    f();
  } catch (const std::invalid_argument&) {
    return true;
  }
  return false;
}

int AddVertex(Mesh& m, double x, double y, double z) {
  m.raw().m_V.Append(ON_3fPoint(float(x), float(y), float(z)));
  return m.raw().m_V.Count() - 1;
}

// two unit quads folded by `lift`: the second quad rises from z = 0 to z = lift over its width 1, so the angle between the face normals is atan(lift)
Mesh Fold(double lift) {
  Mesh m;
  AddVertex(m, 0, 0, 0);
  AddVertex(m, 1, 0, 0);
  AddVertex(m, 1, 1, 0);
  AddVertex(m, 0, 1, 0);
  AddVertex(m, 2, 0, lift);
  AddVertex(m, 2, 1, lift);
  AddQuad(m, 0, 1, 2, 3);
  AddQuad(m, 1, 4, 5, 2);
  return m;
}

}  // namespace

// Clause list for Soften Edges (angle between normals): (1) an edge between two faces is soft when the angle between the face normals is at most the threshold:
// a flat sheet (0 degrees) is soft at 0; a fold of 45 degrees is hard at 44.99 and soft at 45 and above (inclusive at the threshold); a box (90 degrees at every edge)
// has no soft edge at 89.99 and all 12 at 90; (2) a fold of 135 degrees between normals (a fold-back) is soft only from 135 up to 180, and two faces glued back to
// back (180 degrees) are soft only at 180; (3) edges of one face (open border) are never soft, even at 180; an edge of three faces is never soft; an edge next to a face of
// zero area is never soft; (4) the list is sorted by (smaller, larger vertex index); (5) the mesh is not modified; (6) an angle below 0, above 180 or not a number is
// refused. Hand values: Fold(1) has normals (0,0,1) and (-1,0,1)/sqrt2: 45 degrees; Fold(tan 67.5) etc. are not needed.
D8_EXTRA_TEST(Sq17SoftenEdgesByAngleBetweenNormals) {
  const Mesh flat = FlatSheet(2, 1.0);  // 3 x 3 vertices, 4 quads, 4 interior edges
  {
    const auto s = SoftEdgesByAngle(flat, 0.0);
    d8test::Check(s == std::vector<MeshEdgeKey>({{1, 4}, {3, 4}, {4, 5}, {4, 7}}), "flat 2 x 2 sheet at 0 degrees: the four interior edges 1-4, 3-4, 4-5, 4-7 are soft, the eight border edges stay hard");
  }
  {
    const Mesh fold = Fold(1.0);
    d8test::Check(SoftEdgesByAngle(fold, 44.99).empty(), "a 45 degree fold is hard at 44.99");
    d8test::Check(SoftEdgesByAngle(fold, 45.0) == std::vector<MeshEdgeKey>({{1, 2}}), "a 45 degree fold is soft at exactly 45 (edge 1-2)");
    d8test::Check(SoftEdgesByAngle(fold, 90.0) == std::vector<MeshEdgeKey>({{1, 2}}) && SoftEdgesByAngle(fold, 180.0) == std::vector<MeshEdgeKey>({{1, 2}}), "and soft at 90 and 180; the border edges of the two quads never are");
  }
  {
    const Mesh box = QuadBox(0, 0, 0, 1, 1, 1);
    d8test::Check(SoftEdgesByAngle(box, 89.99).empty(), "a box at 89.99 degrees: no soft edge");
    d8test::Check(SoftEdgesByAngle(box, 90.0).size() == 12 && SoftEdgesByAngle(box, 180.0).size() == 12, "a box at 90 and at 180 degrees: all 12 edges are soft");
    const auto s = SoftEdgesByAngle(box, 90.0);
    d8test::Check(std::is_sorted(s.begin(), s.end()) && s.front() == MeshEdgeKey(0, 1) && s.back() == MeshEdgeKey(6, 7), "the list is sorted: first edge 0-1, last 6-7");
  }
  {
    // 135 degrees between the normals: the second quad folds back over the first: it rises 1 over a run of -1 ... quad (1,4,5,2) with x = 0 at height 1 -> normal (1,0,1)/sqrt2 x ... use the corner points
    Mesh back;
    AddVertex(back, 0, 0, 0);
    AddVertex(back, 1, 0, 0);
    AddVertex(back, 1, 1, 0);
    AddVertex(back, 0, 1, 0);
    AddVertex(back, 0, 0, 1);
    AddVertex(back, 0, 1, 1);
    AddQuad(back, 0, 1, 2, 3);  // normal (0,0,1)
    AddQuad(back, 1, 4, 5, 2);  // (1,0,0), (0,0,1), (0,1,1), (1,1,0): cross of (-1,0,1) and (-1,1,1) = (0*1-1*1, 1*(-1)-(-1)*1, -1*1-0) = (-1, 0, -1): normal (-1,0,-1)/sqrt2
    d8test::Check(SoftEdgesByAngle(back, 134.99).empty() && SoftEdgesByAngle(back, 135.0) == std::vector<MeshEdgeKey>({{1, 2}}), "a fold whose normals are 135 degrees apart: hard at 134.99, soft at 135");
    Mesh flipped = FlatSheet(1, 1.0);
    AddQuad(flipped, 0, 2, 3, 1);  // the same square wound the other way: normals 180 degrees apart; all four edges are shared by the two faces
    d8test::Check(SoftEdgesByAngle(flipped, 179.99).empty() && SoftEdgesByAngle(flipped, 180.0).size() == 4, "two quads back to back (180 degrees): soft only at 180 degrees, all four edges");
  }
  {
    // triangles: A = (0,0,0), (1,0,0), (0,1,0) has normal +z; B = (0,0,0), (0,1,0), (-1,0,1) has normal (1,0,1)/sqrt2: 45 degrees apart across the edge 0-2
    Mesh tri;
    AddVertex(tri, 0, 0, 0);
    AddVertex(tri, 1, 0, 0);
    AddVertex(tri, 0, 1, 0);
    AddVertex(tri, -1, 0, 1);
    AddTri(tri, 0, 1, 2);
    AddTri(tri, 0, 2, 3);
    d8test::Check(SoftEdgesByAngle(tri, 44.99).empty() && SoftEdgesByAngle(tri, 45.0) == std::vector<MeshEdgeKey>({{0, 2}}) && SoftEdgesByAngle(tri, 60.0) == std::vector<MeshEdgeKey>({{0, 2}}), "two triangles folded by 45 degrees: the shared edge 0-2 is hard at 44.99 and soft from 45");
    // two coplanar triangles with exactly the same normal (-41, 7, 29): the unit normals may have a dot product a rounding step above 1, which must still read as 0 degrees
    Mesh co;
    AddVertex(co, -3, 6, -3);
    AddVertex(co, -4, -4, -2);
    AddVertex(co, -1, -3, 2);
    AddVertex(co, -6, 5, -7);
    AddTri(co, 0, 1, 2);
    AddTri(co, 1, 0, 3);
    d8test::Check(SoftEdgesByAngle(co, 0.0) == std::vector<MeshEdgeKey>({{0, 1}}), "two coplanar triangles of one parallelogram are 0 degrees apart: soft at threshold 0, whatever the rounding of the dot product");
  }
  {
    // a zero area triangle (edge 1-2 of the first quad) must not hide later edges: vertices 5 to 10 are two coplanar quads sharing the edge 6-7
    Mesh two;
    AddVertex(two, 0, 0, 0);
    AddVertex(two, 1, 0, 0);
    AddVertex(two, 1, 1, 0);
    AddVertex(two, 0, 1, 0);
    AddVertex(two, 1, 2, 0);
    AddVertex(two, 5, 0, 0);
    AddVertex(two, 6, 0, 0);
    AddVertex(two, 6, 1, 0);
    AddVertex(two, 5, 1, 0);
    AddVertex(two, 7, 0, 0);
    AddVertex(two, 7, 1, 0);
    AddQuad(two, 0, 1, 2, 3);
    AddTri(two, 1, 2, 4);
    AddQuad(two, 5, 6, 7, 8);
    AddQuad(two, 6, 9, 10, 7);
    d8test::Check(SoftEdgesByAngle(two, 180.0) == std::vector<MeshEdgeKey>({{6, 7}}), "a zero area triangle makes its own edge hard and does not stop the later flat pair: only edge 6-7 is soft");
  }
  {
    Mesh fin;  // three triangles around the edge 0-1
    AddVertex(fin, 0, 0, 0);
    AddVertex(fin, 1, 0, 0);
    AddVertex(fin, 0, 1, 0);
    AddVertex(fin, 0, -1, 0);
    AddVertex(fin, 0, 0, 1);
    AddTri(fin, 0, 1, 2);
    AddTri(fin, 0, 1, 3);
    AddTri(fin, 0, 1, 4);
    d8test::Check(SoftEdgesByAngle(fin, 180.0).empty(), "an edge of three faces is never soft");
    Mesh zero;  // a quad and a collinear (zero area) triangle on its edge 1-2
    AddVertex(zero, 0, 0, 0);
    AddVertex(zero, 1, 0, 0);
    AddVertex(zero, 1, 1, 0);
    AddVertex(zero, 0, 1, 0);
    AddVertex(zero, 1, 2, 0);
    AddQuad(zero, 0, 1, 2, 3);
    AddTri(zero, 1, 2, 4);
    d8test::Check(SoftEdgesByAngle(zero, 180.0).empty(), "an edge next to a face of zero area is never soft");
    Mesh one = FlatSheet(1, 1.0);
    d8test::Check(SoftEdgesByAngle(one, 180.0).empty() && SoftEdgesByAngle(Mesh(), 10.0).empty(), "a single quad and an empty mesh have no soft edge");
  }
  {
    const Mesh box = QuadBox(0, 0, 0, 1, 1, 1);
    const ON_Mesh before = box.raw();
    SoftEdgesByAngle(box, 90.0);
    bool same = before.m_V.Count() == box.raw().m_V.Count() && before.m_F.Count() == box.raw().m_F.Count();
    for (int i = 0; same && i < before.m_V.Count(); ++i) same = before.m_V[i] == box.raw().m_V[i];
    d8test::Check(same, "the mesh is not modified");
  }
  d8test::Check(Throws([&] { SoftEdgesByAngle(flat, -0.1); }) && Throws([&] { SoftEdgesByAngle(flat, 180.1); }) && Throws([&] { SoftEdgesByAngle(flat, std::nan("")); }) && !Throws([&] { SoftEdgesByAngle(flat, 0.0); }) && !Throws([&] { SoftEdgesByAngle(flat, 180.0); }),
                "angles of -0.1, 180.1 and NaN are refused; 0 and 180 are accepted");
}

// Clause list for Snap to Vertex on a mesh: (1) every vertex of the mesh is a candidate, a vertex that no face uses included; (2) the nearest within the radius is
// hit with its index (detail), kind Vertex, the 3D distance and the vertex position; (3) a vertex exactly at the radius is a hit, just beyond it is not; (4) a
// tie goes to the lower vertex index; (5) a negative or NaN radius hits nothing, radius 0 hits a cursor exactly on a vertex; (6) an empty mesh gives no hit.
// Hand values on the vertices (0,0,0), (3,0,0), (3,4,0), (0,4,0) and the unused (10,10,10).
D8_EXTRA_TEST(Sq17SnapToMeshVerticesPicksTheNearestWithinRadius) {
  Mesh m;
  AddVertex(m, 0, 0, 0);
  AddVertex(m, 3, 0, 0);
  AddVertex(m, 3, 4, 0);
  AddVertex(m, 0, 4, 0);
  AddVertex(m, 10, 10, 10);
  AddQuad(m, 0, 1, 2, 3);
  {
    const auto h = ux::SnapToMeshVertices(m, Point3d(2.7, 0.4, 0), 0.6);
    d8test::Check(h && h->kind == ux::SnapKind::Vertex && h->detail == 1 && h->source == 0 && std::abs(h->point.x - 3) <= 1e-9 && std::abs(h->point.y) <= 1e-9 && std::abs(h->point.z) <= 1e-9 && std::abs(h->distance - 0.5) < 1e-9, "cursor (2.7, 0.4): vertex 1 at (3,0,0), distance 0.5");
    d8test::Check(!ux::SnapToMeshVertices(m, Point3d(2.7, 0.4, 0), 0.4), "radius 0.4 is below 0.5: no hit");
    const auto z = ux::SnapToMeshVertices(m, Point3d(3, 4, 0.5), 0.5);
    d8test::Check(z && z->detail == 2 && std::abs(z->distance - 0.5) < 1e-12, "a vertex exactly at the radius is a hit: cursor (3, 4, 0.5), radius 0.5, vertex 2");
    d8test::Check(!ux::SnapToMeshVertices(m, Point3d(3, 4, 0.5), 0.4999), "radius 0.4999: no hit");
    const auto far = ux::SnapToMeshVertices(m, Point3d(9, 9, 9.5), 2.0);
    d8test::Check(far && far->detail == 4 && std::abs(far->point.x - 10) <= 1e-9 && std::abs(far->point.y - 10) <= 1e-9 && std::abs(far->point.z - 10) <= 1e-9, "the vertex no face uses (index 4) is snapped to as well");
    const auto tie = ux::SnapToMeshVertices(m, Point3d(1.5, 2, 0), 5.0);
    d8test::Check(tie && tie->detail == 0 && std::abs(tie->distance - 2.5) < 1e-9, "(1.5, 2) is 2.5 from all four corners: the lowest index 0 wins");
    const auto near = ux::SnapToMeshVertices(m, Point3d(1.0, 3.0, 0), 5.0);
    d8test::Check(near && near->detail == 3 && std::abs(near->distance - std::sqrt(2.0)) < 1e-9, "(1, 3): vertex 3 at (0,4,0), distance sqrt 2 (vertex 2 is sqrt 5)");
  }
  d8test::Check(ux::SnapToMeshVertices(m, Point3d(0, 0, 0), 0.0) && ux::SnapToMeshVertices(m, Point3d(0, 0, 0), 0.0)->distance == 0.0, "radius 0 hits a cursor exactly on a vertex");
  d8test::Check(!ux::SnapToMeshVertices(m, Point3d(0, 0, 0), -1.0) && !ux::SnapToMeshVertices(m, Point3d(0, 0, 0), std::nan("")), "a negative or NaN radius hits nothing");
  d8test::Check(!ux::SnapToMeshVertices(Mesh(), Point3d(0, 0, 0), 100.0), "an empty mesh gives no hit");
}

// Clause list for the slider range of a relative shape key: (1) the value used is clamp(value, slider_min, slider_max): with the default range 0..1 a value of
// 1.5 acts as 1 and -0.5 as 0; (2) a wider range lets the value go further: range -1..2 with value 0.5 gives 0.5, with 5 gives 2 and with -3 gives -1, so the key
// can be applied backwards; (3) a value exactly at a limit is used as it is; (4) equal limits pin the value; (5) the range is per key and does not change another
// key; (6) the clamp is applied before the vertex weight (weight 0.5, value 3, range 0..2: 2 * 0.5); (7) the clamp also applies to a key measured from another key;
// (8) an empty range (min above max) is refused, an equal one is accepted; the input keys are not changed.
// Hand values: basis (0,0,0), key (10,0,0): x = 10 * clamp(value).
D8_EXTRA_TEST(Sq17ShapeKeyValueIsClampedToTheSliderRange) {
  const std::vector<Point3d> basis = {Point3d(0, 0, 0), Point3d(0, 5, 0)};
  const auto key = [](double value, double lo, double hi) {
    RelativeShapeKey k;
    k.points = {Point3d(10, 0, 0), Point3d(0, 5, 8)};
    k.value = value;
    k.slider_min = lo;
    k.slider_max = hi;
    return k;
  };
  const auto x0 = [&](const std::vector<RelativeShapeKey>& keys) { return EvaluateRelativeShapeKeys(basis, keys)[0].x; };
  const auto near = [](double a, double b) { return std::abs(a - b) < 1e-9; };
  const auto z1 = [&](const std::vector<RelativeShapeKey>& keys) { return EvaluateRelativeShapeKeys(basis, keys)[1].z; };
  d8test::Check(near(x0({key(0.5, 0, 1)}), 5.0) && near(z1({key(0.5, 0, 1)}), 4.0), "range 0..1, value 0.5: x = 5 and the second vertex rises 4");
  d8test::Check(near(z1({key(1.5, 0, 1)}), 8.0) && near(z1({key(5, -1, 2)}), 16.0) && near(z1({key(-3, -1, 2)}), -8.0) && near(z1({key(9, 0.25, 0.25)}), 2.0), "the last vertex follows the same clamp: 1.5 -> 8, range -1..2 gives 16 and -8, pinned 0.25 gives 2");
  d8test::Check(near(x0({key(1.5, 0, 1)}), 10.0) && near(x0({key(-0.5, 0, 1)}), 0.0), "range 0..1: value 1.5 acts as 1 (x = 10) and -0.5 as 0 (x = 0)");
  d8test::Check(near(x0({key(1.0, 0, 1)}), 10.0) && near(x0({key(0.0, 0, 1)}), 0.0), "values at the limits are used as they are");
  d8test::Check(near(x0({key(0.5, -1, 2)}), 5.0) && near(x0({key(5, -1, 2)}), 20.0) && near(x0({key(-3, -1, 2)}), -10.0), "range -1..2: 0.5 -> 5, 5 acts as 2 (20), -3 acts as -1 (-10)");
  d8test::Check(near(x0({key(2, -1, 2)}), 20.0) && near(x0({key(-1, -1, 2)}), -10.0) && near(x0({key(1.9, -1, 2)}), 19.0), "range -1..2: exactly 2 -> 20, exactly -1 -> -10, 1.9 -> 19");
  d8test::Check(near(x0({key(9, 0.25, 0.25)}), 2.5) && near(x0({key(-9, 0.25, 0.25)}), 2.5), "equal limits 0.25..0.25 pin the value: x = 2.5 for any value");
  d8test::Check(near(x0({key(5, 0, 2), key(0.5, 0, 1)}), 25.0), "the range is per key: the first key clamps to 2 (x = 20), the second keeps 0.5 (x = +5)");
  {
    RelativeShapeKey w = key(3, 0, 2);
    w.vertex_weights = {0.5, 1.0};
    d8test::Check(near(x0({w}), 10.0), "weight 0.5 and value 3 in range 0..2: 2 * 0.5 * 10 = 10 (clamp first, then weight)");
    RelativeShapeKey rel = key(4, 0, 0.5);
    rel.relative_to = 0;  // measured from key 0 (the points (10,0,0)): the key's own points are the same, so no offset at all
    d8test::Check(near(x0({key(0, 0, 1), rel}), 0.0), "a key measured from a key with the same points has nothing to add, whatever the range");
    RelativeShapeKey from = key(0, 0, 1);
    from.points = {Point3d(2, 0, 0), Point3d(0, 5, 0)};
    RelativeShapeKey to = key(4, 0, 0.5);
    to.relative_to = 0;
    to.points = {Point3d(10, 0, 0), Point3d(0, 5, 0)};
    d8test::Check(near(x0({from, to}), 4.0), "measured from the key at x = 2: offset 8 * clamp(4, 0, 0.5) = 4");
  }
  {
    d8test::Check(Throws([&] { EvaluateRelativeShapeKeys(basis, {key(0.5, 1, 0)}); }) && !Throws([&] { EvaluateRelativeShapeKeys(basis, {key(0.5, 1, 1)}); }), "an empty range (min 1, max 0) is refused, an equal one is accepted");
  }
}

// Clause list for the mute of a relative shape key: (1) a muted key contributes nothing, whatever its value (value 1 muted = the basis exactly); (2) an unmuted key
// contributes value * (key - reference); the default is not muted; (3) with two keys, muting one leaves only the other's contribution and muting both gives the
// basis; (4) the mute does not touch the weights of the other key; (5) a muted key can still be the reference (relative_to) of another key: its points stay the
// reference; (6) un-muting gives the same result as a key that was never muted.
// Hand values: basis (0,0,0), (0,5,0); key A moves vertex 0 by (10,0,0) and vertex 1 by (0,2,0) (points (10,0,0), (0,7,0)); key B moves vertex 0 by (0,0,4) (points (0,0,4), (0,5,0)).
D8_EXTRA_TEST(Sq17MutedShapeKeyContributesNothing) {
  const std::vector<Point3d> basis = {Point3d(0, 0, 0), Point3d(0, 5, 0)};
  RelativeShapeKey a, b;
  a.points = {Point3d(10, 0, 0), Point3d(0, 7, 0)};
  a.value = 0.5;
  b.points = {Point3d(0, 0, 4), Point3d(0, 5, 0)};
  b.value = 1.0;
  const auto is = [](const std::vector<Point3d>& r, double x0, double y0, double z0, double x1, double y1, double z1) {
    const auto close = [](const Point3d& p, double x, double y, double z) { return std::abs(p.x - x) <= 1e-9 && std::abs(p.y - y) <= 1e-9 && std::abs(p.z - z) <= 1e-9; };
    return r.size() == 2 && close(r[0], x0, y0, z0) && close(r[1], x1, y1, z1);
  };
  d8test::Check(!a.mute && !b.mute, "a key is not muted by default");
  d8test::Check(is(EvaluateRelativeShapeKeys(basis, {a}), 5, 0, 0, 0, 6, 0), "key A at 0.5 moves vertex 0 by (5,0,0) and vertex 1 by (0,1,0)");
  d8test::Check(is(EvaluateRelativeShapeKeys(basis, {a, b}), 5, 0, 4, 0, 6, 0), "A at 0.5 and B at 1 together: (5,0,4) and (0,6,0)");
  a.mute = true;
  d8test::Check(is(EvaluateRelativeShapeKeys(basis, {a}), 0, 0, 0, 0, 5, 0), "A muted alone: the basis");
  d8test::Check(is(EvaluateRelativeShapeKeys(basis, {a, b}), 0, 0, 4, 0, 5, 0), "A muted, B at 1: only B's (0,0,4)");
  a.value = 1.0;
  d8test::Check(is(EvaluateRelativeShapeKeys(basis, {a}), 0, 0, 0, 0, 5, 0), "A muted at value 1: still the basis");
  a.mute = false;
  b.mute = true;
  d8test::Check(is(EvaluateRelativeShapeKeys(basis, {a, b}), 10, 0, 0, 0, 7, 0), "B muted, A at 1: only A's (10,0,0) and (0,2,0)");
  a.mute = true;
  d8test::Check(is(EvaluateRelativeShapeKeys(basis, {a, b}), 0, 0, 0, 0, 5, 0), "both muted: the basis");
  {
    // B measured from A while A is muted: A's points stay the reference: B's offset is (0,0,4) - (10,0,0) = (-10,0,4) at value 0.5 -> (-5,0,2); A itself adds nothing
    RelativeShapeKey r = b;
    r.relative_to = 0;
    r.mute = false;
    r.value = 0.5;
    d8test::Check(is(EvaluateRelativeShapeKeys(basis, {a, r}), -5, 0, 2, 0, 4, 0), "A muted but still the reference of B: B adds 0.5 * (B - A) = (-5,0,2) at vertex 0 and (0,-1,0) at vertex 1");
    a.mute = false;
    a.value = 0.0;
    d8test::Check(is(EvaluateRelativeShapeKeys(basis, {a, r}), -5, 0, 2, 0, 4, 0), "the same result with A unmuted at value 0: the mute only removes A's own contribution");
  }
  {
    RelativeShapeKey w = a;
    w.mute = false;
    w.value = 1.0;
    w.vertex_weights = {1.0, 0.0};
    b.mute = false;
    d8test::Check(is(EvaluateRelativeShapeKeys(basis, {w, b}), 10, 0, 4, 0, 5, 0), "weights 1, 0 on A: vertex 1 stays; B unmuted adds (0,0,4)");
    b.mute = true;
    d8test::Check(is(EvaluateRelativeShapeKeys(basis, {w, b}), 10, 0, 0, 0, 5, 0), "with B muted the weights of A are untouched: (10,0,0) and (0,5,0)");
    b.mute = false;
    d8test::Check(is(EvaluateRelativeShapeKeys(basis, {w, b}), 10, 0, 4, 0, 5, 0), "un-muting B restores (10,0,4)");
  }
}
