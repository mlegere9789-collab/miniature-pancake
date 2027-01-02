// SQ26 mesh squad: Delete Loose (DeleteLooseGeometry of dino8/kernel/mesh_sq26.h). The expected vertex and face numbers are worked out by hand from the fixture below.
#include <stdexcept>
#include <string>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_sq26.h"
#include "sq10_mesh_support.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;
using sq10::AddQuad;
using sq10::AddTri;

bool Same(const std::vector<int>& a, std::initializer_list<int> b) { return a == std::vector<int>(b); }

bool Face4(const Mesh& m, int f, int a, int b, int c, int d) {
  const ON_MeshFace& q = m.raw().m_F[f];
  return q.IsQuad() && q.vi[0] == a && q.vi[1] == b && q.vi[2] == c && q.vi[3] == d;
}
bool Face3(const Mesh& m, int f, int a, int b, int c) {
  const ON_MeshFace& q = m.raw().m_F[f];
  return !q.IsQuad() && q.vi[0] == a && q.vi[1] == b && q.vi[2] == c;
}

// Fixture (14 vertices, 5 faces). Positions are exact in float. Vertex 2 and vertex 13 belong to no face. Faces: 0 = quad A (0,1,3,4); 1 = quad B (1,5,6,3), which shares
// the edge 1-3 with A; 2 = triangle D (6,10,11), which touches B only at the corner 6, so it is loose; 3 = triangle C (7,8,9) on its own, loose; 4 = triangle E (0,4,12),
// which shares the edge 0-4 with A, so it is not loose. The corners of D and C that no other face uses are 10, 11, 7, 8, 9.
// Per-vertex data of vertex i: colour (10 i, 255 - 10 i, i), alpha 200 - i, texture coordinate (i/16, 1 - i/16); per-face data of face f: group "g<f>", material "m<f>",
// material colour (20 f, 1, 2).
Mesh Fixture(bool with_data) {
  Mesh m;
  const float p[14][3] = {{0, 0, 0}, {1, 0, 0}, {9, 9, 9}, {1, 1, 0}, {0, 1, 0}, {2, 0, 0}, {2, 1, 0}, {5, 0, 0}, {6, 0, 0}, {5, 1, 0}, {3, 2, 0}, {2, 2, 0}, {-1, 0.5f, 0}, {-3, 0, 0}};
  for (const auto& q : p) m.raw().m_V.Append(ON_3fPoint(q[0], q[1], q[2]));
  AddQuad(m, 0, 1, 3, 4);
  AddQuad(m, 1, 5, 6, 3);
  AddTri(m, 6, 10, 11);
  AddTri(m, 7, 8, 9);
  AddTri(m, 0, 4, 12);
  if (with_data) {
    std::vector<Color> colors;
    std::vector<unsigned char> alpha;
    std::vector<Point2d> uv;
    for (int i = 0; i < 14; ++i) {
      colors.push_back(Color{static_cast<unsigned char>(10 * i), static_cast<unsigned char>(255 - 10 * i), static_cast<unsigned char>(i)});
      alpha.push_back(static_cast<unsigned char>(200 - i));
      uv.push_back(Point2d(i / 16.0, 1.0 - i / 16.0));
    }
    m.SetVertexColors(colors);
    m.SetVertexAlpha(alpha);
    m.SetTextureCoordinates(uv);
    std::vector<std::string> g, mat;
    std::vector<Color> mc;
    for (int f = 0; f < 5; ++f) {
      g.push_back("g" + std::to_string(f));
      mat.push_back("m" + std::to_string(f));
      mc.push_back(Color{static_cast<unsigned char>(20 * f), 1, 2});
    }
    m.SetFaceGroupNames(g);
    m.SetFaceMaterialNames(mat);
    m.SetFaceMaterialColors(mc);
  }
  return m;
}

bool VertexDataOf(const Mesh& out, const std::vector<int>& old_ids) {
  if (!out.HasVertexColors() || !out.HasTextureCoordinates() || !out.HasVertexAlpha()) return false;
  for (size_t j = 0; j < old_ids.size(); ++j) {
    const int i = old_ids[j];
    const Color c = out.VertexColorAt(static_cast<int>(j));
    if (c.r != 10 * i || c.g != 255 - 10 * i || c.b != i) return false;
    if (out.VertexAlphaAt(static_cast<int>(j)) != 200 - i) return false;
    const Point2d uv = out.TextureCoordinateAt(static_cast<int>(j));
    if (uv.x != i / 16.0 || uv.y != 1.0 - i / 16.0) return false;
  }
  return true;
}

bool FaceDataOf(const Mesh& out, const std::vector<int>& old_ids) {
  if (!out.HasFaceGroupNames() || !out.HasFaceMaterialNames() || !out.HasFaceMaterialColors()) return false;
  for (size_t j = 0; j < old_ids.size(); ++j) {
    const int f = old_ids[j];
    if (out.FaceGroupNameAt(static_cast<int>(j)) != "g" + std::to_string(f)) return false;
    if (out.FaceMaterialNameAt(static_cast<int>(j)) != "m" + std::to_string(f)) return false;
    const Color c = out.FaceMaterialColorAt(static_cast<int>(j));
    if (c.r != 20 * f || c.g != 1 || c.b != 2) return false;
  }
  return true;
}

bool PositionsOf(const Mesh& out, const Mesh& in, const std::vector<int>& old_ids) {
  if (out.raw().m_V.Count() != static_cast<int>(old_ids.size())) return false;
  for (size_t j = 0; j < old_ids.size(); ++j) {
    const ON_3fPoint& a = out.raw().m_V[static_cast<int>(j)];
    const ON_3fPoint& b = in.raw().m_V[old_ids[j]];
    if (a.x != b.x || a.y != b.y || a.z != b.z) return false;
  }
  return true;
}
}  // namespace

// Clause list for Delete Loose: (1) the loose faces are removed (D and C; A, B, E share an edge, so they stay, and D touching B at one corner does not save it); (2) the
// vertices no remaining face uses are removed, which includes vertices 2 and 13 that no face used and the corners 7..11 of the removed faces; (3) the vertices and faces that
// stay keep their order and their exact positions; (4) every face is renumbered to the closed-up vertex ids with its corner order kept, triangles stay triangles; (5) the
// report maps old to new ids (-1 for removed) and counts; (6) per-vertex colour, alpha and texture coordinate and per-face group, material name and material colour follow
// the elements that stay; (7) with only `vertices` on, exactly the vertices that no face used are removed and all faces stay; (8) with only `faces` on, the faces D and C go
// and every vertex stays with its id; (9) with both off, or on a mesh with nothing loose, the mesh is unchanged; (10) a mesh without per-element data stays without it; (11)
// the input is not changed; (12) a face that refers to a vertex that does not exist is refused.
D8_EXTRA_TEST(Sq26MeshDeleteLooseRemovesLooseFacesAndVerticesAndKeepsEverythingElse) {
  const Mesh m = Fixture(true);
  d8test::Check(m.raw().m_V.Count() == 14 && m.raw().m_F.Count() == 5, "fixture has 14 vertices and 5 faces");
  {
    DeleteLooseReport r;
    const Mesh out = DeleteLooseGeometry(m, {}, &r);
    d8test::Check(out.raw().m_V.Count() == 7 && out.raw().m_F.Count() == 3, "default: 7 vertices (0 1 3 4 5 6 12) and 3 faces (A, B, E) are left");
    d8test::Check(r.vertices_removed == 7 && r.faces_removed == 2, "report: 7 vertices and 2 faces removed");
    d8test::Check(Same(r.vertex_map, {0, 1, -1, 2, 3, 4, 5, -1, -1, -1, -1, -1, 6, -1}), "report: vertex map closes up the ids (0 1 . 2 3 4 5 . . . . . 6 .)");
    d8test::Check(Same(r.face_map, {0, 1, -1, -1, 2}), "report: face map keeps A, B and E in order as 0, 1, 2");
    d8test::Check(Face4(out, 0, 0, 1, 2, 3) && Face4(out, 1, 1, 4, 5, 2) && Face3(out, 2, 0, 3, 6), "faces renumbered with their corner order: A (0,1,2,3), B (1,4,5,2), E (0,3,6)");
    d8test::Check(PositionsOf(out, m, {0, 1, 3, 4, 5, 6, 12}), "the surviving vertices keep their positions and order");
    d8test::Check(VertexDataOf(out, {0, 1, 3, 4, 5, 6, 12}), "colour, alpha and texture coordinate follow the surviving vertices");
    d8test::Check(FaceDataOf(out, {0, 1, 4}), "group, material name and material colour follow the surviving faces (0, 1, 4)");
    bool in_range = true;
    for (int f = 0; f < out.raw().m_F.Count(); ++f)
      for (int k = 0; k < 4; ++k) in_range = in_range && out.raw().m_F[f].vi[k] >= 0 && out.raw().m_F[f].vi[k] < out.raw().m_V.Count();
    d8test::Check(in_range, "every face index refers to an existing vertex");
  }
  {
    DeleteLooseReport r;
    const Mesh out = DeleteLooseGeometry(m, DeleteLooseOptions{true, false}, &r);
    d8test::Check(out.raw().m_V.Count() == 12 && out.raw().m_F.Count() == 5 && r.vertices_removed == 2 && r.faces_removed == 0, "vertices only: the unused vertices 2 and 13 go, all 5 faces stay");
    d8test::Check(Same(r.vertex_map, {0, 1, -1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, -1}) && Same(r.face_map, {0, 1, 2, 3, 4}), "vertices only: vertex map 0 1 . 2 3 4 5 6 7 8 9 10 11 ., identity face map");
    d8test::Check(Face4(out, 0, 0, 1, 2, 3) && Face4(out, 1, 1, 4, 5, 2) && Face3(out, 2, 5, 9, 10) && Face3(out, 3, 6, 7, 8) && Face3(out, 4, 0, 3, 11), "vertices only: faces renumbered (D = 5,9,10; C = 6,7,8; E = 0,3,11)");
    d8test::Check(PositionsOf(out, m, {0, 1, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12}) && VertexDataOf(out, {0, 1, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12}) && FaceDataOf(out, {0, 1, 2, 3, 4}), "vertices only: positions and data of what stays are intact");
  }
  {
    DeleteLooseReport r;
    const Mesh out = DeleteLooseGeometry(m, DeleteLooseOptions{false, true}, &r);
    d8test::Check(out.raw().m_V.Count() == 14 && out.raw().m_F.Count() == 3 && r.vertices_removed == 0 && r.faces_removed == 2, "faces only: D and C go, all 14 vertices stay (7..11 become unused)");
    d8test::Check(Face4(out, 0, 0, 1, 3, 4) && Face4(out, 1, 1, 5, 6, 3) && Face3(out, 2, 0, 4, 12) && Same(r.face_map, {0, 1, -1, -1, 2}), "faces only: the other faces keep their vertex ids");
    d8test::Check(PositionsOf(out, m, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13}) && VertexDataOf(out, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13}) && FaceDataOf(out, {0, 1, 4}), "faces only: all vertices with their data, faces 0, 1, 4 with theirs");
  }
  {
    const Mesh out = DeleteLooseGeometry(m, DeleteLooseOptions{false, false});
    d8test::Check(out.raw().m_V.Count() == 14 && out.raw().m_F.Count() == 5 && Face3(out, 3, 7, 8, 9) && VertexDataOf(out, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13}), "both options off: nothing is removed");
  }
  {
    // mesh without data: stays without data; the input mesh is untouched
    const Mesh bare = Fixture(false);
    const Mesh out = DeleteLooseGeometry(bare);
    d8test::Check(!out.HasVertexColors() && !out.HasTextureCoordinates() && !out.HasVertexAlpha() && !out.HasFaceGroupNames() && !out.HasFaceMaterialNames() && !out.HasFaceMaterialColors(), "a mesh without per-element data gives a result without it");
    d8test::Check(bare.raw().m_V.Count() == 14 && bare.raw().m_F.Count() == 5 && m.raw().m_V.Count() == 14 && m.raw().m_F.Count() == 5 && VertexDataOf(m, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13}), "the input meshes are not changed");
    // a colour mesh without alpha-set stays without alpha
    Mesh colours = Fixture(false);
    std::vector<Color> c(14, Color{1, 2, 3});
    colours.SetVertexColors(c);
    const Mesh co = DeleteLooseGeometry(colours);
    d8test::Check(co.HasVertexColors() && co.raw().m_V.Count() == 7, "colours alone are carried (7 vertices)");
  }
  {
    // a closed cube has nothing loose and is returned as it was
    const Mesh cube = sq10::QuadBox(0, 0, 0, 1, 1, 1);
    DeleteLooseReport r;
    const Mesh out = DeleteLooseGeometry(cube, {}, &r);
    bool same = out.raw().m_V.Count() == 8 && out.raw().m_F.Count() == 6 && r.vertices_removed == 0 && r.faces_removed == 0;
    for (int f = 0; f < 6 && same; ++f)
      for (int k = 0; k < 4; ++k) same = same && out.raw().m_F[f].vi[k] == cube.raw().m_F[f].vi[k];
    d8test::Check(same, "a closed cube has nothing loose: counts and faces are unchanged");
    const Mesh empty;
    d8test::Check(DeleteLooseGeometry(empty).raw().m_V.Count() == 0 && DeleteLooseGeometry(empty).raw().m_F.Count() == 0, "an empty mesh stays empty");
  }
  {
    Mesh bad = Fixture(false);
    bad.raw().m_F[1].vi[2] = 14;  // one past the last vertex
    bool threw = false;
    try {
      DeleteLooseGeometry(bad);
    } catch (const std::invalid_argument&) {
      threw = true;
    }
    Mesh neg = Fixture(false);
    neg.raw().m_F[0].vi[0] = -1;
    bool threw_neg = false;
    try {
      DeleteLooseGeometry(neg);
    } catch (const std::invalid_argument&) {
      threw_neg = true;
    }
    d8test::Check(threw && threw_neg, "a face that refers to vertex 14 (one past the last) or -1 is refused");
  }
}
