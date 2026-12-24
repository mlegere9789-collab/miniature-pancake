// SQ8 interop squad: Wavefront OBJ export and import of the kernel mesh (Mesh::SaveObj / Mesh::LoadObj).
//
// Rows (statements are quoted in parity/register/*/CENSUS.jsonl and were narrowed to what these tests pin):
//   D8-BLENDER-CENSUS-0208  OBJ export                  -> Sq8InteropObjExportLines, Sq8InteropObjExportTexturesNamesAndRefusals
//   D8-BLENDER-CENSUS-0206  OBJ import                  -> Sq8InteropObjImportIndicesPolygonsAndSyntax, Sq8InteropObjImportSeamsMaterialsAndErrors
//   D8-RHINO-CENSUS-0346    OBJ format, both directions -> Sq8InteropObjCubeNetRoundTrip
//
// ORACLE. The format is the public Wavefront OBJ description: `v x y z`, `vt u v`, `vn x y z`, `f` with 1-based (or negative,
// relative) `v`, `v/vt`, `v//vn` or `v/vt/vn` corners, `g`, `o`, `usemtl`, `mtllib`, and the MTL `newmtl` / `Kd r g b` lines.
// WRITE side: the bytes SaveObj wrote are scanned by ScanObj() in sq8_interop_helpers.h (a plain token scanner, no kernel code) and
// compared to numbers worked out by hand below. READ side: the fixtures are text written in this file, the expected meshes are the
// hand-derived index lists / shoelace areas / vertex pair counts written next to each fixture. Nothing is taken from the
// implementation's own output.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "sq8_interop_helpers.h"
#include "test_registry.h"

namespace {

using dino8::kernel::Color;
using dino8::kernel::Mesh;
using dino8::kernel::Point2d;
using dino8::kernel::Result;
using sq8i::MakeMesh;
using sq8i::ScanObj;
using sq8i::TempPath;

std::vector<int> Corners(const Mesh& m, int fi) {
  const ON_MeshFace& f = m.raw().m_F[fi];
  std::vector<int> c = {f.vi[0], f.vi[1], f.vi[2]};
  if (f.IsQuad()) c.push_back(f.vi[3]);
  return c;
}

bool NearF(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

bool VertexIs(const Mesh& m, int vi, double x, double y, double z, double tol = 1e-6) {
  if (vi < 0 || vi >= m.VertexCount()) return false;
  const ON_3fPoint& p = m.raw().m_V[vi];
  return NearF(p.x, x, tol) && NearF(p.y, y, tol) && NearF(p.z, z, tol);
}

std::string WriteText(const std::string& leaf, const std::string& text) {
  const std::string path = TempPath(leaf);
  sq8i::WriteFileBytes(path, text);
  return path;
}

// z component of (p1-p0) x (p2-p0) of triangle face `fi` (a face lying in a z = const plane): > 0 means counter-clockwise seen from +z.
double ZCross(const Mesh& m, int fi) {
  const std::vector<int> c = Corners(m, fi);
  const ON_3fPoint &p = m.raw().m_V[c[0]], &q = m.raw().m_V[c[1]], &r = m.raw().m_V[c[2]];
  return (static_cast<double>(q.x) - p.x) * (static_cast<double>(r.y) - p.y) - (static_cast<double>(q.y) - p.y) * (static_cast<double>(r.x) - p.x);
}

// Area of a triangle list by the cross-product formula, written here (not Mesh::Area).
double TriangleSoupArea(const Mesh& m) {
  double a = 0;
  for (int fi = 0; fi < m.FaceCount(); ++fi) {
    const std::vector<int> c = Corners(m, fi);
    for (size_t k = 1; k + 1 < c.size(); ++k) {
      const ON_3fPoint &p = m.raw().m_V[c[0]], &q = m.raw().m_V[c[k]], &r = m.raw().m_V[c[k + 1]];
      const double ux = q.x - p.x, uy = q.y - p.y, uz = q.z - p.z, wx = r.x - p.x, wy = r.y - p.y, wz = r.z - p.z;
      const double cx = uy * wz - uz * wy, cy = uz * wx - ux * wz, cz = ux * wy - uy * wx;
      a += 0.5 * std::sqrt(cx * cx + cy * cy + cz * cz);
    }
  }
  return a;
}

// ===========================================================================================================================
// EXPORT
//
// Mesh Q: 5 vertices p0 (0,0,0) p1 (4,0,0) p2 (4,2,0) p3 (0,2,0) p4 (0,0,3); faces: quad [0,1,2,3] and triangle [0,3,4].
// Vertex normals by hand, as the area-weighted sum of the faces' (un-normalised) cross products around each vertex, then unit length:
//   quad as triangles (0,1,2): (4,0,0)x(4,2,0) = (0,0,8) and (0,2,3): (4,2,0)x(0,2,0) = (0,0,8); triangle (0,3,4): (0,2,0)x(0,0,3) = (6,0,0)
//   v0 is in all three: (6,0,16) / sqrt(292) = (0.3511234, 0, 0.9363292);  v1: (0,0,8)  -> (0,0,1);  v2: (0,0,16) -> (0,0,1)
//   v3: (0,0,8) + (6,0,0) = (6,0,8) / 10 = (0.6, 0, 0.8);  v4: (6,0,0) -> (1,0,0).
Mesh MeshQ() {
  return MakeMesh({{0, 0, 0}, {4, 0, 0}, {4, 2, 0}, {0, 2, 0}, {0, 0, 3}}, {{0, 1, 2, 3}, {0, 3, 4}});
}

D8_EXTRA_TEST(Sq8InteropObjExportLines) {
  const std::string path = TempPath("export_q.obj");
  std::remove(path.c_str());
  const Mesh m = MeshQ();
  d8test::Check(m.SaveObj(path) == Result::Ok, "SaveObj of the quad+triangle mesh succeeds");
  const sq8i::ObjScan s = ScanObj(sq8i::ReadFileBytes(path));
  std::remove(path.c_str());
  d8test::Check(!s.malformed && s.unknown.empty(), "every line of the file is a v / vn / f line (nothing stray, nothing malformed)");
  // clause: one v line per vertex, in vertex order, exact coordinates
  d8test::Check(s.v.size() == 5, "5 vertices give 5 'v' lines");
  const float want[5][3] = {{0, 0, 0}, {4, 0, 0}, {4, 2, 0}, {0, 2, 0}, {0, 0, 3}};
  bool vok = s.v.size() == 5;
  for (size_t i = 0; vok && i < 5; ++i) vok = s.v[i][0] == want[i][0] && s.v[i][1] == want[i][1] && s.v[i][2] == want[i][2];
  d8test::Check(vok, "'v' lines are the vertices in order with exact coordinates");
  // clause: one f line per face; 1-based indices in the face's own winding order; the quad is ONE 4-corner line
  d8test::Check(s.f.size() == 2, "2 faces give 2 'f' lines (the quad is not split)");
  if (s.f.size() == 2) {
    d8test::Check(s.f[0].size() == 4 && s.f[0][0].v == 1 && s.f[0][1].v == 2 && s.f[0][2].v == 3 && s.f[0][3].v == 4,
                  "quad face is the 4-corner line 1 2 3 4 (1-based, winding order kept)");
    d8test::Check(s.f[1].size() == 3 && s.f[1][0].v == 1 && s.f[1][1].v == 4 && s.f[1][2].v == 5,
                  "triangle face is the 3-corner line 1 4 5");
    // without texture coordinates the corner form is v//vn: the vt slot is empty, vn is the same vertex
    bool form = true;
    for (const auto& face : s.f)
      for (const auto& c : face) form = form && c.has_slash && c.vt == 0 && c.vn == c.v;
    d8test::Check(form, "no texture coordinates: corners are written v//vn with vn index = vertex index");
  }
  d8test::Check(s.vt.empty(), "no texture coordinates: no 'vt' lines");
  // clause: one vn line per vertex = unit area-weighted vertex normal
  d8test::Check(s.vn.size() == 5, "5 vertices give 5 'vn' lines");
  const double wn[5][3] = {{6 / std::sqrt(292.0), 0, 16 / std::sqrt(292.0)}, {0, 0, 1}, {0, 0, 1}, {0.6, 0, 0.8}, {1, 0, 0}};
  bool nok = s.vn.size() == 5;
  for (size_t i = 0; nok && i < 5; ++i)
    nok = NearF(s.vn[i][0], wn[i][0], 1e-6) && NearF(s.vn[i][1], wn[i][1], 1e-6) && NearF(s.vn[i][2], wn[i][2], 1e-6);
  d8test::Check(nok, "'vn' lines are the hand-derived unit area-weighted vertex normals (within 1e-6)");

  // negative control: the same triangle written with reversed winding has the opposite normal and reversed indices
  const Mesh tri = MakeMesh({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}, {{0, 1, 2}});
  const Mesh rev = MakeMesh({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}, {{0, 2, 1}});
  const std::string p1 = TempPath("export_tri.obj"), p2 = TempPath("export_rev.obj");
  d8test::Check(tri.SaveObj(p1) == Result::Ok && rev.SaveObj(p2) == Result::Ok, "SaveObj of a CCW and a CW triangle succeeds");
  const sq8i::ObjScan a = ScanObj(sq8i::ReadFileBytes(p1)), b = ScanObj(sq8i::ReadFileBytes(p2));
  std::remove(p1.c_str());
  std::remove(p2.c_str());
  d8test::Check(a.vn.size() == 3 && b.vn.size() == 3 && a.f.size() == 1 && b.f.size() == 1, "both triangles write 3 normals and 1 face");
  if (a.vn.size() == 3 && b.vn.size() == 3 && a.f.size() == 1 && b.f.size() == 1) {
    d8test::Check(NearF(a.vn[0][2], 1, 1e-6) && NearF(b.vn[0][2], -1, 1e-6),
                  "counter-clockwise triangle has vn = +z, the reversed one vn = -z (winding decides the normal sign)");
    d8test::Check(b.f[0][1].v == 3 && b.f[0][2].v == 2, "reversed winding is written reversed: f 1 3 2");
  }

  // clause: an empty mesh is a valid, empty file
  const std::string pe = TempPath("export_empty.obj");
  d8test::Check(Mesh().SaveObj(pe) == Result::Ok, "an empty mesh writes");
  const sq8i::ObjScan e = ScanObj(sq8i::ReadFileBytes(pe));
  std::remove(pe.c_str());
  d8test::Check(e.v.empty() && e.f.empty() && e.vn.empty() && e.unknown.empty(), "an empty mesh writes an empty OBJ (no v, vn, f lines)");
}

D8_EXTRA_TEST(Sq8InteropObjExportTexturesNamesAndRefusals) {
  // --- precision: a vertex is written with enough digits to read back as exactly the stored single-precision value.
  // The decimal literals below are what a user typed; the stored value is their nearest float. A 6-significant-digit writer turns
  // 12345.678 into 12345.7 (error 0.022), 98765.4321 into 98765.4 (0.03) and -0.00012345 stays but 7.123456 loses its last digit.
  {
    const double lit[3][3] = {{12345.678, -0.00012345, 7.123456}, {98765.4321, 1e-5, -3.14159265}, {1, 2, 3}};
    const Mesh m = MakeMesh({{lit[0][0], lit[0][1], lit[0][2]}, {lit[1][0], lit[1][1], lit[1][2]}, {lit[2][0], lit[2][1], lit[2][2]}}, {{0, 1, 2}});
    const std::string path = TempPath("export_precision.obj");
    d8test::Check(m.SaveObj(path) == Result::Ok, "SaveObj of the large-coordinate triangle succeeds");
    const sq8i::ObjScan s = ScanObj(sq8i::ReadFileBytes(path));
    std::remove(path.c_str());
    bool exact = s.v.size() == 3, near = s.v.size() == 3;
    for (size_t i = 0; exact && i < 3; ++i)
      for (size_t k = 0; k < 3; ++k) {
        exact = exact && s.v[i][k] == static_cast<float>(lit[i][k]);
        // single precision carries 24 bits: the nearest float is within 2^-24 relative of the literal
        near = near && std::fabs(static_cast<double>(s.v[i][k]) - lit[i][k]) <= std::fabs(lit[i][k]) * 6.0e-8 + 1e-30;
      }
    d8test::Check(exact, "every coordinate reads back as exactly the stored float (12345.678, 98765.4321, 1e-5, ... lose nothing)");
    d8test::Check(near, "every coordinate is within one float rounding (6e-8 relative) of the number that was typed");
  }
  // --- texture coordinates: a vt line per vertex, corners v/vt/vn naming the same index
  {
    Mesh m = MeshQ();
    const std::vector<Point2d> uvs = {Point2d(0.0, 0.0), Point2d(1.0, 0.0), Point2d(1.0, 0.5), Point2d(0.25, 0.75), Point2d(0.5, 0.125)};
    d8test::Check(m.SetTextureCoordinates(uvs) == Result::Ok, "SetTextureCoordinates accepts one uv per vertex");
    const std::string path = TempPath("export_uv.obj");
    d8test::Check(m.SaveObj(path) == Result::Ok, "SaveObj with texture coordinates succeeds");
    const sq8i::ObjScan s = ScanObj(sq8i::ReadFileBytes(path));
    std::remove(path.c_str());
    d8test::Check(s.vt.size() == 5, "5 vertices with uvs give 5 'vt' lines");
    bool uok = s.vt.size() == 5;
    for (size_t i = 0; uok && i < 5; ++i) uok = NearF(s.vt[i][0], uvs[i].x, 1e-7) && NearF(s.vt[i][1], uvs[i].y, 1e-7);
    d8test::Check(uok, "'vt' lines are the stored uv pairs in vertex order (u first, then v)");
    bool form = s.f.size() == 2;
    for (const auto& face : s.f)
      for (const auto& c : face) form = form && c.v >= 1 && c.vt == c.v && c.vn == c.v;
    d8test::Check(form, "corners are written v/vt/vn with the three indices equal (one uv and one normal per vertex)");
  }
  // --- group and material names: a g / usemtl line where the name changes, none repeated
  {
    Mesh m = MakeMesh({{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}, {2, 0, 0}, {2, 1, 0}},
                      {{0, 1, 2}, {0, 2, 3}, {1, 4, 5, 2}});
    d8test::Check(m.SetFaceGroupNames({"floor", "floor", "wall"}) == Result::Ok, "SetFaceGroupNames accepts one name per face");
    d8test::Check(m.SetFaceMaterialNames({"red", "blue", "blue"}) == Result::Ok, "SetFaceMaterialNames accepts one name per face");
    const std::string path = TempPath("export_names.obj");
    d8test::Check(m.SaveObj(path) == Result::Ok, "SaveObj with group and material names succeeds");
    const sq8i::ObjScan s = ScanObj(sq8i::ReadFileBytes(path));
    std::remove(path.c_str());
    d8test::Check(s.f.size() == 3 && s.f_group == std::vector<std::string>({"floor", "floor", "wall"}),
                  "the g line in force at each face is floor, floor, wall");
    d8test::Check(s.f_mtl == std::vector<std::string>({"red", "blue", "blue"}), "the usemtl line in force at each face is red, blue, blue");
    d8test::Check(s.g_lines == 2 && s.usemtl_lines == 2, "a g / usemtl line is written only where the name changes (2 and 2, not one per face)");
  }
  // --- a change TO the empty name is written as a bare g / usemtl line (so a face keeps "no group" and "no material")
  {
    Mesh m = MakeMesh({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {1, 1, 0}}, {{0, 1, 2}, {1, 3, 2}, {0, 1, 3}});
    d8test::Check(m.SetFaceGroupNames({"a", "", "b"}) == Result::Ok && m.SetFaceMaterialNames({"m", "", "n"}) == Result::Ok, "names with an empty one in the middle are accepted");
    const std::string path = TempPath("export_empty_names.obj");
    d8test::Check(m.SaveObj(path) == Result::Ok, "SaveObj with an empty group and material name in the middle succeeds");
    const sq8i::ObjScan s = ScanObj(sq8i::ReadFileBytes(path));
    std::remove(path.c_str());
    d8test::Check(s.f_group == std::vector<std::string>({"a", "", "b"}) && s.f_mtl == std::vector<std::string>({"m", "", "n"}), "the group in force at each face is a, none, b and the material m, none, n");
    d8test::Check(s.g_lines == 3 && s.usemtl_lines == 3, "three g lines and three usemtl lines (the change to the empty name is a bare g / usemtl)");
  }
  // --- refusals: nothing is promised on disk when the export cannot be done
  {
    const std::string bad = (std::filesystem::temp_directory_path() / "d8_sq8i_no_such_dir_xyz" / "x.obj").string();
    d8test::Check(MeshQ().SaveObj(bad) == Result::Failed, "an unwritable path fails");
    Mesh nanm = MeshQ();
    nanm.raw().m_V[2].x = std::nanf("");
    const std::string pn = TempPath("export_nan.obj");
    std::remove(pn.c_str());
    d8test::Check(nanm.SaveObj(pn) == Result::Failed, "a NaN coordinate fails");
    d8test::Check(!std::filesystem::exists(pn), "no file is left behind for a refused export");
    Mesh inf = MeshQ();
    inf.raw().m_V[0].z = INFINITY;
    d8test::Check(inf.SaveObj(pn) == Result::Failed, "an infinite coordinate fails");
    std::remove(pn.c_str());
  }
}

// ===========================================================================================================================
// IMPORT

D8_EXTRA_TEST(Sq8InteropObjImportIndicesPolygonsAndSyntax) {
  // Fixture 1 (hand-written): comments, blank lines, CRLF, tabs, exponent numbers, a trailing comment after data, a `\` continuation,
  // lines the importer has no use for (s, vn, l) -> 5 vertices, a quad [0,1,2,3] and a triangle [0,3,4].
  {
    const std::string t =
        "# a comment\r\n\r\nv 0 0 0\r\nv\t1.5e0 0 0   # trailing comment\r\nv 1 1 0\r\nv 0 1 0\r\nv 0 0 2.5E-0\r\n"
        "s off\r\nvn 0 0 1\r\nf 1 2 \\\r\n 3 4\r\nf 1 4 5\r\n";
    const std::string path = WriteText("imp_syntax.obj", t);
    Mesh m;
    d8test::Check(Mesh::LoadObj(path, m) == Result::Ok, "a CRLF file with comments, tabs, exponents, a continuation line and unused tags loads");
    std::remove(path.c_str());
    d8test::Check(m.VertexCount() == 5 && m.FaceCount() == 2, "5 vertices and 2 faces");
    d8test::Check(VertexIs(m, 1, 1.5, 0, 0) && VertexIs(m, 4, 0, 0, 2.5), "coordinates in tab / exponent form are read (1.5e0, 2.5E-0)");
    if (m.FaceCount() == 2) {
      d8test::Check(Corners(m, 0) == std::vector<int>({0, 1, 2, 3}), "the continued line is one quad face [0,1,2,3]");
      d8test::Check(Corners(m, 1) == std::vector<int>({0, 3, 4}), "the second face is the triangle [0,3,4]");
    }
  }
  // Fixture 2: negative indices count back from the vertices defined SO FAR at that line.
  //   3 vertices, `f -3 -2 -1` -> 1-based 1,2,3 -> [0,1,2];  then a 4th vertex, `f -3 -1 -2` -> count 4: 4+1-3=2, 4+1-1=4, 4+1-2=3
  //   -> 1-based 2,4,3 -> [1,3,2].
  {
    const std::string t = "v 0 0 0\nv 1 0 0\nv 0 1 0\nf -3 -2 -1\nv 1 1 0\nf -3 -1 -2\n";
    const std::string path = WriteText("imp_neg.obj", t);
    Mesh m;
    d8test::Check(Mesh::LoadObj(path, m) == Result::Ok, "negative (relative) indices load");
    std::remove(path.c_str());
    d8test::Check(m.VertexCount() == 4 && m.FaceCount() == 2, "4 vertices, 2 faces");
    if (m.FaceCount() == 2) {
      d8test::Check(Corners(m, 0) == std::vector<int>({0, 1, 2}), "f -3 -2 -1 after 3 vertices is [0,1,2]");
      d8test::Check(Corners(m, 1) == std::vector<int>({1, 3, 2}), "f -3 -1 -2 after 4 vertices is [1,3,2] (relative to the count at that line)");
    }
  }
  // Fixture 3: a convex pentagon (0,0) (4,0) (5,3) (2,5) (-1,3) in the z=0 plane as ONE f line. Shoelace (written here):
  //   sum x_i*y_{i+1} - x_{i+1}*y_i = (0*0-4*0) + (4*3-5*0) + (5*5-2*3) + (2*3-(-1)*5) + (-1*0-0*3) = 0 + 12 + 19 + 11 + 0 = 42 -> area 21.
  // Any triangulation of a convex pentagon has n-2 = 3 triangles, uses only its 5 corners, keeps the pentagon's counter-clockwise
  // orientation (every triangle's z cross product > 0) and covers area 21 exactly once.
  {
    const std::string t = "v 0 0 0\nv 4 0 0\nv 5 3 0\nv 2 5 0\nv -1 3 0\nf 1 2 3 4 5\n";
    const std::string path = WriteText("imp_ngon.obj", t);
    Mesh m;
    d8test::Check(Mesh::LoadObj(path, m) == Result::Ok, "a pentagon face loads");
    std::remove(path.c_str());
    d8test::Check(m.FaceCount() == 3 && m.VertexCount() == 5, "the pentagon becomes n-2 = 3 triangles on its 5 vertices");
    bool tri_ok = m.FaceCount() == 3, ccw = m.FaceCount() == 3;
    for (int f = 0; f < m.FaceCount() && tri_ok; ++f) {
      const std::vector<int> c = Corners(m, f);
      tri_ok = c.size() == 3 && *std::min_element(c.begin(), c.end()) >= 0 && *std::max_element(c.begin(), c.end()) <= 4;
      ccw = ccw && ZCross(m, f) > 0;
    }
    d8test::Check(tri_ok, "every face is a triangle of the pentagon's own corners");
    d8test::Check(ccw, "every triangle is counter-clockwise like the polygon");
    d8test::Check(NearF(TriangleSoupArea(m), 21.0, 1e-5), "the triangles cover exactly the pentagon's shoelace area 21");
  }
  // Fixture 3b: a CONCAVE pentagon (0,0) (4,0) (4,4) (2,1) (0,4), the notch at (2,1). Shoelace:
  //   (0*0-4*0) + (4*4-4*0) + (4*1-2*4) + (2*4-0*1) + (0*0-0*4) = 0 + 16 - 4 + 8 + 0 = 20 -> area 10.
  // A fan from the first corner would give triangle (0,0) (4,4) (2,1) with NEGATIVE orientation (cross (4,4)x(2,1) = 4-8 = -4) and the
  // absolute areas 8 + 2 + 4 = 14 != 10; a correct triangulation has 3 counter-clockwise triangles whose areas add to 10.
  {
    const std::string t = "v 0 0 0\nv 4 0 0\nv 4 4 0\nv 2 1 0\nv 0 4 0\nf 1 2 3 4 5\n";
    const std::string path = WriteText("imp_concave.obj", t);
    Mesh m;
    d8test::Check(Mesh::LoadObj(path, m) == Result::Ok, "a concave pentagon face loads");
    std::remove(path.c_str());
    bool ccw = m.FaceCount() == 3;
    for (int f = 0; f < m.FaceCount(); ++f) ccw = ccw && ZCross(m, f) > 0;
    d8test::Check(m.FaceCount() == 3 && ccw, "the concave pentagon becomes 3 counter-clockwise triangles (a fan from corner 0 would flip one)");
    d8test::Check(NearF(TriangleSoupArea(m), 10.0, 1e-5), "their areas add to the concave polygon's area 10, not the fan's 14");
  }
  // Fixture 3c: negative vt indices count back from the vt entries defined so far, like negative v indices.
  {
    const std::string t = "v 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0 0\nvt 1 0\nvt 0 1\nf -3/-3 -2/-2 -1/-1\n";
    const std::string path = WriteText("imp_negvt.obj", t);
    Mesh m;
    d8test::Check(Mesh::LoadObj(path, m) == Result::Ok, "negative vt indices load");
    std::remove(path.c_str());
    d8test::Check(m.VertexCount() == 3 && m.FaceCount() == 1 && m.HasTextureCoordinates(), "3 vertices, 1 face, texture coordinates present");
    if (m.VertexCount() == 3 && m.HasTextureCoordinates()) {
      d8test::Check(NearF(m.TextureCoordinateAt(0).x, 0, 1e-9) && NearF(m.TextureCoordinateAt(0).y, 0, 1e-9) && NearF(m.TextureCoordinateAt(1).x, 1, 1e-9) &&
                        NearF(m.TextureCoordinateAt(1).y, 0, 1e-9) && NearF(m.TextureCoordinateAt(2).x, 0, 1e-9) && NearF(m.TextureCoordinateAt(2).y, 1, 1e-9),
                    "-3/-2/-1 name the first, second and third vt: (0,0) (1,0) (0,1)");
    }
  }
  // Fixture 4: corners in every legal form: v, v/vt, v//vn, v/vt/vn read the same vertex; vt with one component defaults v to 0.
  {
    const std::string t =
        "v 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0.25\nvt 0.5 0.75\nvt 1 1\nvn 0 0 1\n"
        "f 1/1/1 2/2/1 3/3/1\nf 1//1 2//1 3//1\nf 1/1 2/2 3/3\nf 1 2 3\n";
    const std::string path = WriteText("imp_forms.obj", t);
    Mesh m;
    d8test::Check(Mesh::LoadObj(path, m) == Result::Ok, "all four corner forms load");
    std::remove(path.c_str());
    d8test::Check(m.VertexCount() == 3 && m.FaceCount() == 4, "the four forms share 3 vertices and give 4 faces");
    bool same = m.FaceCount() == 4;
    for (int i = 0; same && i < 4; ++i) same = Corners(m, i) == std::vector<int>({0, 1, 2});
    d8test::Check(same, "every corner form names vertices 0,1,2");
    d8test::Check(m.HasTextureCoordinates() && m.TextureCoordinateAt(0).x == 0.25 && m.TextureCoordinateAt(0).y == 0.0 &&
                      m.TextureCoordinateAt(1).x == 0.5 && m.TextureCoordinateAt(1).y == 0.75 && m.TextureCoordinateAt(2).y == 1.0,
                  "vt values are stored per vertex; a one-component vt has v = 0");
  }
}

D8_EXTRA_TEST(Sq8InteropObjImportSeamsMaterialsAndErrors) {
  // Seams. Two triangles share the edge 2-3 of a square but the file gives the shared corners different uv:
  //   triangle A corners (v,vt) = (1,1) (2,2) (3,3);  triangle B corners (v,vt) = (1,1) (3,4) (4,5)
  // distinct (v,vt) pairs: (1,1) (2,2) (3,3) (3,4) (4,5) = 5 -> the loaded mesh has 5 vertices, two of them at the position of v3
  // with uv (1,1)... The uvs are chosen so that the pair list is unambiguous: vt1=(0,0) vt2=(1,0) vt3=(1,1) vt4=(0.9,0.9) vt5=(0,1).
  {
    const std::string t =
        "v 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\nvt 0 0\nvt 1 0\nvt 1 1\nvt 0.9 0.9\nvt 0 1\n"
        "f 1/1 2/2 3/3\nf 1/1 3/4 4/5\n";
    const std::string path = WriteText("imp_seam.obj", t);
    Mesh m;
    d8test::Check(Mesh::LoadObj(path, m) == Result::Ok, "a file with a uv seam loads");
    std::remove(path.c_str());
    // independent count of distinct (v,vt) pairs among the face corners of the fixture above
    const std::set<std::pair<int, int>> pairs = {{1, 1}, {2, 2}, {3, 3}, {1, 1}, {3, 4}, {4, 5}};
    d8test::Check(m.VertexCount() == static_cast<int>(pairs.size()), "one vertex per distinct (position, uv) pair: 5 vertices");
    d8test::Check(m.FaceCount() == 2 && m.HasTextureCoordinates(), "2 faces, texture coordinates kept");
    if (m.FaceCount() == 2 && m.VertexCount() == 5 && m.HasTextureCoordinates()) {
      // each face corner still sits at the position its v index named and carries the uv its vt index named
      const double pos[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
      const double uvs[5][2] = {{0, 0}, {1, 0}, {1, 1}, {0.9, 0.9}, {0, 1}};
      const int vi[2][3] = {{0, 1, 2}, {0, 2, 3}};   // 0-based v index of each corner
      const int ti[2][3] = {{0, 1, 2}, {0, 3, 4}};   // 0-based vt index of each corner
      bool ok = true;
      for (int f = 0; f < 2; ++f) {
        const std::vector<int> c = Corners(m, f);
        ok = ok && c.size() == 3;
        for (size_t k = 0; ok && k < 3; ++k) {
          ok = ok && VertexIs(m, c[k], pos[vi[f][k]][0], pos[vi[f][k]][1], 0) &&
               NearF(m.TextureCoordinateAt(c[k]).x, uvs[ti[f][k]][0], 1e-6) && NearF(m.TextureCoordinateAt(c[k]).y, uvs[ti[f][k]][1], 1e-6);
        }
      }
      d8test::Check(ok, "every corner has the position of its v index and the uv of its vt index (the seam vertex is split, not overwritten)");
    }
    // negative control: the same square with the SAME uv on both triangles needs no split
    const std::string t2 =
        "v 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\nvt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\n"
        "f 1/1 2/2 3/3\nf 1/1 3/3 4/4\n";
    const std::string p2 = WriteText("imp_noseam.obj", t2);
    Mesh n;
    d8test::Check(Mesh::LoadObj(p2, n) == Result::Ok && n.VertexCount() == 4, "no seam: consistent uvs keep the 4 file vertices");
    std::remove(p2.c_str());
  }
  // Groups, materials and the .mtl file next to the OBJ.
  //   faces: 0 -> group a, mtl red; 1 -> group a, mtl green; 2 -> group b, mtl green; 3 -> group "" (g with no name), mtl "" (usemtl alone)
  //   o lines are groups too.
  //   .mtl: red Kd 1 0 0 -> (255,0,0); green Kd 0.2 0.8 0.0 -> (51,204,0) (+/-0.5 of a level); blue Kd 1.5 -0.3 0.4 -> clamped (255,0,102)
  {
    const std::string dir = (std::filesystem::temp_directory_path() / "d8_sq8i_mtl").string();
    std::filesystem::create_directories(dir);
    sq8i::WriteFileBytes(dir + "/m.mtl",
                         "# materials\nnewmtl red\nKd 1 0 0\nnewmtl green\nKa 0 0 0\nKd 0.2 0.8 0.0\nnewmtl blue\nKd 1.5 -0.3 0.4\n");
    sq8i::WriteFileBytes(dir + "/m.obj",
                         "mtllib m.mtl\nv 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\n"
                         "g a\nusemtl red\nf 1 2 3\nusemtl green\nf 1 3 4\no b\nf 1 2 4\ng\nusemtl\nf 2 3 4\n");
    Mesh m;
    d8test::Check(Mesh::LoadObj(dir + "/m.obj", m) == Result::Ok, "an OBJ with mtllib, g, o and usemtl lines loads");
    d8test::Check(m.FaceCount() == 4 && m.HasFaceGroupNames() && m.HasFaceMaterialNames(), "4 faces carrying group and material names");
    if (m.FaceCount() == 4 && m.HasFaceGroupNames() && m.HasFaceMaterialNames()) {
      d8test::Check(m.FaceGroupNameAt(0) == "a" && m.FaceGroupNameAt(1) == "a" && m.FaceGroupNameAt(2) == "b" && m.FaceGroupNameAt(3) == "",
                    "group names a, a, b, '' (an o line starts a group, a bare g clears it)");
      d8test::Check(m.FaceMaterialNameAt(0) == "red" && m.FaceMaterialNameAt(1) == "green" && m.FaceMaterialNameAt(2) == "green" &&
                        m.FaceMaterialNameAt(3) == "",
                    "material names red, green, green, '' (a usemtl stays in force until the next one)");
    }
    d8test::Check(m.HasFaceMaterialColors(), "the .mtl next to the OBJ supplies face colours");
    if (m.FaceCount() == 4 && m.HasFaceMaterialColors()) {
      const Color c0 = m.FaceMaterialColorAt(0), c1 = m.FaceMaterialColorAt(1);
      d8test::Check(c0.r == 255 && c0.g == 0 && c0.b == 0, "red Kd (1,0,0) is (255,0,0)");
      d8test::Check(std::abs(c1.r - 51) <= 1 && std::abs(c1.g - 204) <= 1 && c1.b == 0, "green Kd (0.2,0.8,0) is (51,204,0) within one level");
    }
    // an out-of-range Kd is clamped, not wrapped: the same fixture with the 'blue' material used
    sq8i::WriteFileBytes(dir + "/b.obj", "mtllib m.mtl\nv 0 0 0\nv 1 0 0\nv 1 1 0\nusemtl blue\nf 1 2 3\n");
    Mesh b;
    d8test::Check(Mesh::LoadObj(dir + "/b.obj", b) == Result::Ok && b.HasFaceMaterialColors(), "an out-of-range Kd loads");
    if (b.FaceCount() == 1 && b.HasFaceMaterialColors()) {
      const Color cb = b.FaceMaterialColorAt(0);
      d8test::Check(cb.r == 255 && cb.g == 0 && std::abs(cb.b - 102) <= 1, "Kd (1.5,-0.3,0.4) is clamped to (255,0,102), not wrapped");
    }
    // a missing .mtl is not an error
    sq8i::WriteFileBytes(dir + "/n.obj", "mtllib missing.mtl\nv 0 0 0\nv 1 0 0\nv 1 1 0\nusemtl red\nf 1 2 3\n");
    Mesh n;
    d8test::Check(Mesh::LoadObj(dir + "/n.obj", n) == Result::Ok && n.FaceCount() == 1, "a missing .mtl file does not fail the load");
    std::filesystem::remove_all(dir);
  }
  // Errors: each of these is refused (Result::Failed), none is accepted silently.
  {
    const char* bad[][2] = {
        {"bad_idx_hi", "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 4\n"},        // vertex 4 does not exist
        {"bad_idx_fwd", "v 0 0 0\nv 1 0 0\nf 1 2 3\nv 0 1 0\n"},       // vertex 3 is defined after the face
        {"bad_two", "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2\n"},             // a face needs 3 corners
        {"bad_v", "v 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n"},               // a vertex with two coordinates
        {"bad_neg", "v 0 0 0\nv 1 0 0\nv 0 1 0\nf -4 -2 -1\n"},        // -4 is before the first vertex
        {"bad_vt", "v 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0 0\nf 1/2 2/1 3/1\n"},  // vt 2 does not exist
    };
    for (const auto& b : bad) {
      const std::string path = WriteText(std::string(b[0]) + ".obj", b[1]);
      Mesh m;
      d8test::Check(Mesh::LoadObj(path, m) == Result::Failed, (std::string("refused: ") + b[0]).c_str());
      std::remove(path.c_str());
    }
    Mesh m;
    d8test::Check(Mesh::LoadObj(TempPath("does_not_exist.obj"), m) == Result::Failed, "a missing file fails");
    // negative control: the same file with the face index fixed loads
    const std::string ok = WriteText("ok_idx.obj", "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n");
    d8test::Check(Mesh::LoadObj(ok, m) == Result::Ok && m.FaceCount() == 1, "the corrected file loads (the refusals above are about the index, not the syntax)");
    std::remove(ok.c_str());
  }
}

// ===========================================================================================================================
// FORMAT SUPPORT, BOTH DIRECTIONS (the cube net)
//
// A unit cube with 8 corner positions p1..p8 and 14 distinct vt entries; every face corner is a (v,vt) pair. The vt labels below are a
// fixture (they need not form a flat net): what the test pins is the number of DISTINCT (v,vt) pairs the table contains, counted by
// the test itself with a std::set, so a loader that keeps one vertex per distinct pair has that many vertices (14 here), one that
// welds on position alone would have 8 and one that keeps one vertex per corner 24.
//   corners: p1 (0,0,0) p2 (1,0,0) p3 (1,1,0) p4 (0,1,0) p5 (0,0,1) p6 (1,0,1) p7 (1,1,1) p8 (0,1,1)
// All six faces are outward counter-clockwise (checked by hand with the cross product of two edges: -z (0,0,-1), +z (0,0,1),
// -y (0,-1,0), +x (1,0,0), +y (0,1,0), -x (-1,0,0)), so the signed volume is +1.
struct NetFace { int v[4]; int vt[4]; };
const NetFace kNet[6] = {
    {{1, 4, 3, 2}, {1, 2, 3, 4}},      // -z
    {{5, 6, 7, 8}, {5, 6, 7, 8}},      // +z
    {{1, 2, 6, 5}, {9, 10, 11, 12}},   // -y
    {{2, 3, 7, 6}, {10, 13, 14, 11}},  // +x
    {{3, 4, 8, 7}, {13, 2, 8, 14}},    // +y
    {{4, 1, 5, 8}, {2, 9, 12, 8}},     // -x
};

D8_EXTRA_TEST(Sq8InteropObjCubeNetRoundTrip) {
  // fixture text from the table above (vt i has coordinates (i/16, 1-i/16) so every vt is distinct and checkable)
  std::string t;
  const int cube[8][3] = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}, {0, 0, 1}, {1, 0, 1}, {1, 1, 1}, {0, 1, 1}};
  for (const auto& c : cube) t += "v " + std::to_string(c[0]) + " " + std::to_string(c[1]) + " " + std::to_string(c[2]) + "\n";
  for (int i = 1; i <= 14; ++i) t += "vt " + std::to_string(i / 16.0) + " " + std::to_string(1 - i / 16.0) + "\n";
  std::set<std::pair<int, int>> pairs;
  for (const NetFace& f : kNet) {
    t += "f";
    for (int k = 0; k < 4; ++k) {
      t += " " + std::to_string(f.v[k]) + "/" + std::to_string(f.vt[k]);
      pairs.insert({f.v[k], f.vt[k]});
    }
    t += "\n";
  }
  const std::string path = WriteText("net.obj", t);
  Mesh m;
  d8test::Check(Mesh::LoadObj(path, m) == Result::Ok, "the cube-net OBJ loads");
  std::remove(path.c_str());
  d8test::Check(m.FaceCount() == 6, "6 quad faces stay 6 faces");
  d8test::Check(m.VertexCount() == static_cast<int>(pairs.size()), "one vertex per distinct (position, uv) pair of the file");
  // geometry of the closed unit cube: area 6 (six unit squares), bounding box [0,1]^3
  d8test::Check(NearF(TriangleSoupArea(m), 6.0, 1e-5), "total area is 6 (six unit squares)");
  bool inside = true;
  for (int i = 0; i < m.VertexCount(); ++i) {
    const ON_3fPoint& p = m.raw().m_V[i];
    inside = inside && p.x >= 0 && p.x <= 1 && p.y >= 0 && p.y <= 1 && p.z >= 0 && p.z <= 1;
  }
  d8test::Check(inside, "every vertex lies on a cube corner");
  // signed volume by the divergence formula, written here: sum over triangles of (a . (b x c)) / 6 for outward CCW faces = 1
  double vol = 0;
  for (int fi = 0; fi < m.FaceCount(); ++fi) {
    const std::vector<int> c = Corners(m, fi);
    for (size_t k = 1; k + 1 < c.size(); ++k) {
      const ON_3fPoint &a = m.raw().m_V[c[0]], &b = m.raw().m_V[c[k]], &d = m.raw().m_V[c[k + 1]];
      vol += (a.x * (b.y * d.z - b.z * d.y) - a.y * (b.x * d.z - b.z * d.x) + a.z * (b.x * d.y - b.y * d.x)) / 6.0;
    }
  }
  d8test::Check(NearF(vol, 1.0, 1e-5), "signed volume is +1 (outward winding of the file is kept)");

  // write it back and read the bytes with the independent scanner
  const std::string out = TempPath("net_out.obj");
  d8test::Check(m.SaveObj(out) == Result::Ok, "the loaded mesh is written back");
  const sq8i::ObjScan s = ScanObj(sq8i::ReadFileBytes(out));
  std::remove(out.c_str());
  d8test::Check(static_cast<int>(s.v.size()) == m.VertexCount() && s.f.size() == 6 && s.vt.size() == s.v.size(),
                "the written file has one v and one vt per vertex and 6 faces");
  // the (position, uv) pairs of the written corners are exactly the net's pairs again: compare as coordinates
  std::set<std::string> in_pairs, out_pairs;
  for (const auto& pr : pairs) {
    char buf[96];
    std::snprintf(buf, sizeof(buf), "%d,%d,%d|%.5f,%.5f", cube[pr.first - 1][0], cube[pr.first - 1][1], cube[pr.first - 1][2], pr.second / 16.0,
                  1 - pr.second / 16.0);
    in_pairs.insert(buf);
  }
  bool shape_ok = s.f.size() == 6;
  for (const auto& face : s.f) {
    shape_ok = shape_ok && face.size() == 4;
    for (const auto& c : face) {
      if (c.v < 1 || c.v > static_cast<int>(s.v.size()) || c.vt < 1 || c.vt > static_cast<int>(s.vt.size())) { shape_ok = false; continue; }
      char buf[96];
      const auto& p = s.v[c.v - 1];
      const auto& u = s.vt[c.vt - 1];
      std::snprintf(buf, sizeof(buf), "%d,%d,%d|%.5f,%.5f", static_cast<int>(std::lround(p[0])), static_cast<int>(std::lround(p[1])),
                    static_cast<int>(std::lround(p[2])), u[0], u[1]);
      out_pairs.insert(buf);
    }
  }
  d8test::Check(shape_ok && in_pairs == out_pairs, "the written corners carry exactly the file's (position, uv) pairs: the net survives load then save");
  // and reading the written file again gives the same mesh (vertex count, face count, corner lists)
  Mesh again;
  const std::string out2 = TempPath("net_out2.obj");
  d8test::Check(m.SaveObj(out2) == Result::Ok && Mesh::LoadObj(out2, again) == Result::Ok, "the written file loads again");
  std::remove(out2.c_str());
  bool same = again.VertexCount() == m.VertexCount() && again.FaceCount() == m.FaceCount();
  for (int f = 0; same && f < m.FaceCount(); ++f) same = Corners(again, f) == Corners(m, f);
  for (int v = 0; same && v < m.VertexCount(); ++v) {
    same = VertexIs(again, v, m.raw().m_V[v].x, m.raw().m_V[v].y, m.raw().m_V[v].z, 0.0) &&
           NearF(again.TextureCoordinateAt(v).x, m.TextureCoordinateAt(v).x, 1e-6) && NearF(again.TextureCoordinateAt(v).y, m.TextureCoordinateAt(v).y, 1e-6);
  }
  d8test::Check(same, "load, save, load returns the same vertices, uvs and face corner lists");

  // coordinates that need more than six significant digits survive a save and a load unchanged (12345.678 stays 12345.678, not 12345.7)
  {
    const double lit[4][3] = {{12345.678, -0.00012345, 7.123456}, {98765.4321, 1e-5, -3.14159265}, {1, 2, 3}, {-4096.0625, 0.1, 33333.333}};
    const Mesh big = MakeMesh({{lit[0][0], lit[0][1], lit[0][2]}, {lit[1][0], lit[1][1], lit[1][2]}, {lit[2][0], lit[2][1], lit[2][2]}, {lit[3][0], lit[3][1], lit[3][2]}},
                              {{0, 1, 2}, {0, 2, 3}});
    const std::string p = TempPath("net_big.obj");
    Mesh back;
    d8test::Check(big.SaveObj(p) == Result::Ok && Mesh::LoadObj(p, back) == Result::Ok, "a large-coordinate mesh is saved and loaded");
    std::remove(p.c_str());
    bool exact = back.VertexCount() == 4;
    for (int i = 0; exact && i < 4; ++i)
      for (int c = 0; c < 3; ++c) exact = exact && back.raw().m_V[i][c] == static_cast<float>(lit[i][c]);
    d8test::Check(exact, "every coordinate comes back as exactly the same float after save then load (12345.678, 98765.4321, 33333.333, ...)");
  }
}

}  // namespace
