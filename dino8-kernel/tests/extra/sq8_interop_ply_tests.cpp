// SQ8 interop squad: Stanford PLY export, import and round trip of the kernel mesh (Mesh::SavePly, Mesh::LoadPly).
//
// Rows: D8-BLENDER-CENSUS-0212 (PLY export)   -> Sq8InteropPlyExportAllThreeEncodings, Sq8InteropPlyExportOptionalPropertiesAndRefusals
//       D8-BLENDER-CENSUS-0210 (PLY import)   -> Sq8InteropPlyImportAsciiAndBinaryForms, Sq8InteropPlyImportRefusals
//       D8-RHINO-CENSUS-0348   (PLY format)   -> Sq8InteropPlyRoundTripAllEncodings
//
// ORACLE. The format is the public Stanford PLY description: a header (`ply`, `format <ascii|binary_little_endian|binary_big_endian> 1.0`,
// `element <name> <count>` with `property <type> <name>` or `property list <count type> <item type> <name>` lines, `end_header`) and
// then the elements' rows in header order, text or packed binary in the declared byte order. The writer's bytes are decoded by
// sq8i::ScanPly (header-driven, no kernel code). The reader is fed headers and payloads assembled in this file, with the type widths
// of the PLY description (char 1, short 2, int 4, float 4, double 8 bytes). Expected numbers are worked out in the comments.
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>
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
using sq8i::TempPath;

bool NearF(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

std::vector<int> Corners(const Mesh& m, int fi) {
  const ON_MeshFace& f = m.raw().m_F[fi];
  std::vector<int> c = {f.vi[0], f.vi[1], f.vi[2]};
  if (f.IsQuad()) c.push_back(f.vi[3]);
  return c;
}

bool VertexIs(const Mesh& m, int vi, double x, double y, double z) {
  if (vi < 0 || vi >= m.VertexCount()) return false;
  const ON_3fPoint& p = m.raw().m_V[vi];
  return p.x == static_cast<float>(x) && p.y == static_cast<float>(y) && p.z == static_cast<float>(z);
}

// Mesh W: p0 (0,0,0) p1 (4,0,0) p2 (4,2,0) p3 (0,2,0) p4 (0,0,3); quad [0,1,2,3] and triangle [0,3,4], with colours, alpha and uvs.
// Vertex normals (area-weighted sums of un-normalised face cross products, unit length), worked by hand:
//   quad as triangles (p0,p1,p2) -> (0,0,8) and (p0,p2,p3) -> (0,0,8); triangle (p0,p3,p4) -> (6,0,0)
//   v0 (6,0,16)/sqrt(292) = (0.3511234, 0, 0.9363292)   v1 (0,0,1)   v2 (0,0,1)   v3 (6,0,8)/10 = (0.6,0,0.8)   v4 (1,0,0)
Mesh MeshW(bool colours, bool uvs, bool alpha) {
  Mesh m = MakeMesh({{0, 0, 0}, {4, 0, 0}, {4, 2, 0}, {0, 2, 0}, {0, 0, 3}}, {{0, 1, 2, 3}, {0, 3, 4}});
  if (colours) m.SetVertexColors({Color{255, 0, 0}, Color{0, 255, 0}, Color{0, 0, 255}, Color{10, 20, 30}, Color{200, 100, 50}});
  if (alpha) m.SetVertexAlpha({255, 128, 64, 32, 0});
  if (uvs) m.SetTextureCoordinates({Point2d(0.0, 0.0), Point2d(1.0, 0.0), Point2d(1.0, 0.5), Point2d(0.25, 0.75), Point2d(0.5, 0.125)});
  return m;
}
const double kWNormals[5][3] = {{6 / std::sqrt(292.0), 0, 16 / std::sqrt(292.0)}, {0, 0, 1}, {0, 0, 1}, {0.6, 0, 0.8}, {1, 0, 0}};
const double kWPts[5][3] = {{0, 0, 0}, {4, 0, 0}, {4, 2, 0}, {0, 2, 0}, {0, 0, 3}};
const int kWCol[5][3] = {{255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {10, 20, 30}, {200, 100, 50}};
const int kWAlpha[5] = {255, 128, 64, 32, 0};
const double kWUv[5][2] = {{0, 0}, {1, 0}, {1, 0.5}, {0.25, 0.75}, {0.5, 0.125}};

std::vector<std::string> HeaderWithoutComments(const sq8i::PlyScan& s) {
  std::vector<std::string> out;
  for (const std::string& l : s.header_lines)
    if (l.compare(0, 7, "comment") != 0) out.push_back(l);
  return out;
}

void CheckExportOf(bool binary, bool big, const std::string& fmt) {
  const std::string tag = "PLY " + fmt;
  const std::string path = TempPath("export_" + fmt + ".ply");
  d8test::Check(MeshW(true, true, true).SavePly(path, binary, big) == Result::Ok, (tag + ": SavePly succeeds").c_str());
  const sq8i::PlyScan s = sq8i::ScanPly(sq8i::ReadFileBytes(path));
  std::remove(path.c_str());
  d8test::Check(s.ok, (tag + ": header is well formed and the payload is exactly the rows the header declares").c_str());
  d8test::Check(s.format == fmt, (tag + ": the format line names " + fmt).c_str());
  const std::vector<std::string> want = {"ply",
                                         "format " + fmt + " 1.0",
                                         "element vertex 5",
                                         "property float x",
                                         "property float y",
                                         "property float z",
                                         "property float nx",
                                         "property float ny",
                                         "property float nz",
                                         "property float u",
                                         "property float v",
                                         "property uchar red",
                                         "property uchar green",
                                         "property uchar blue",
                                         "property uchar alpha",
                                         "element face 2",
                                         "property list uchar int vertex_indices",
                                         "end_header"};
  d8test::Check(HeaderWithoutComments(s) == want, (tag + ": header lines are ply / format / element vertex 5 / x y z nx ny nz u v red green blue alpha / element face 2 / list").c_str());
  if (!s.ok || s.vertex.size() != 5 || s.face.size() != 2) {
    d8test::Check(false, (tag + ": 5 vertex rows and 2 face rows decoded").c_str());
    return;
  }
  bool pos = true, nrm = true, uv = true, col = true, alp = true;
  for (size_t i = 0; i < 5; ++i) {
    const auto& r = s.vertex[i];
    pos = pos && r.at("x") == static_cast<float>(kWPts[i][0]) && r.at("y") == static_cast<float>(kWPts[i][1]) && r.at("z") == static_cast<float>(kWPts[i][2]);
    nrm = nrm && NearF(r.at("nx"), kWNormals[i][0], 1e-6) && NearF(r.at("ny"), kWNormals[i][1], 1e-6) && NearF(r.at("nz"), kWNormals[i][2], 1e-6);
    uv = uv && NearF(r.at("u"), kWUv[i][0], 1e-7) && NearF(r.at("v"), kWUv[i][1], 1e-7);
    col = col && r.at("red") == kWCol[i][0] && r.at("green") == kWCol[i][1] && r.at("blue") == kWCol[i][2];
    alp = alp && r.at("alpha") == kWAlpha[i];
  }
  d8test::Check(pos, (tag + ": x y z of every vertex are the stored floats").c_str());
  d8test::Check(nrm, (tag + ": nx ny nz are the hand-derived unit area-weighted vertex normals (within 1e-6)").c_str());
  d8test::Check(uv, (tag + ": u v are the stored texture coordinates (u first)").c_str());
  d8test::Check(col, (tag + ": red green blue are the stored vertex colour bytes").c_str());
  d8test::Check(alp, (tag + ": alpha is the stored alpha byte").c_str());
  d8test::Check(s.face[0] == std::vector<int>({0, 1, 2, 3}) && s.face[1] == std::vector<int>({0, 3, 4}),
                (tag + ": the quad stays one 4-index face and the triangle one 3-index face, 0-based").c_str());
}

D8_EXTRA_TEST(Sq8InteropPlyExportAllThreeEncodings) {
  CheckExportOf(false, false, "ascii");
  CheckExportOf(true, false, "binary_little_endian");
  CheckExportOf(true, true, "binary_big_endian");
}

D8_EXTRA_TEST(Sq8InteropPlyExportOptionalPropertiesAndRefusals) {
  // negative control: a plain mesh has no colour, alpha or uv property in the header
  {
    const std::string path = TempPath("export_plain.ply");
    d8test::Check(MeshW(false, false, false).SavePly(path) == Result::Ok, "SavePly of a mesh with no colours and no uvs succeeds");
    const sq8i::PlyScan s = sq8i::ScanPly(sq8i::ReadFileBytes(path));
    std::remove(path.c_str());
    bool only = s.ok && s.elements.size() == 2 && s.elements[0].props.size() == 6;
    const char* names[6] = {"x", "y", "z", "nx", "ny", "nz"};
    for (size_t i = 0; only && i < 6; ++i) only = s.elements[0].props[i].name == names[i];
    d8test::Check(only, "without colours and uvs the vertex element has exactly x y z nx ny nz");
  }
  // colours without alpha: red green blue only
  {
    const std::string path = TempPath("export_rgb.ply");
    d8test::Check(MeshW(true, false, false).SavePly(path) == Result::Ok, "SavePly with colours only succeeds");
    const sq8i::PlyScan s = sq8i::ScanPly(sq8i::ReadFileBytes(path));
    std::remove(path.c_str());
    bool ok = s.ok && s.elements.size() == 2 && s.elements[0].props.size() == 9;
    const char* names[9] = {"x", "y", "z", "nx", "ny", "nz", "red", "green", "blue"};
    for (size_t i = 0; ok && i < 9; ++i) ok = s.elements[0].props[i].name == names[i];
    d8test::Check(ok, "colours without alpha give red green blue and no alpha property");
  }
  // precision: ASCII and binary both carry the stored float exactly
  {
    const double lit[3][3] = {{12345.678, -0.00012345, 7.123456}, {98765.4321, 1e-5, -3.14159265}, {1, 2, 3}};
    const Mesh big = MakeMesh({{lit[0][0], lit[0][1], lit[0][2]}, {lit[1][0], lit[1][1], lit[1][2]}, {lit[2][0], lit[2][1], lit[2][2]}}, {{0, 1, 2}});
    for (int enc = 0; enc < 2; ++enc) {
      const std::string path = TempPath("export_big.ply");
      d8test::Check(big.SavePly(path, enc == 1) == Result::Ok, "SavePly of the large-coordinate triangle succeeds");
      const sq8i::PlyScan s = sq8i::ScanPly(sq8i::ReadFileBytes(path));
      std::remove(path.c_str());
      bool exact = s.ok && s.vertex.size() == 3;
      const char* ax[3] = {"x", "y", "z"};
      for (size_t i = 0; exact && i < 3; ++i)
        for (size_t c = 0; c < 3; ++c) exact = exact && static_cast<float>(s.vertex[i].at(ax[c])) == static_cast<float>(lit[i][c]);  // the text, read as a float, is the stored float
      d8test::Check(exact, enc == 0 ? "ASCII PLY: every coordinate reads back as exactly the stored float" : "binary PLY: every coordinate is the stored float");
    }
  }
  // winding: a clockwise triangle lists its indices clockwise and its normal points -z (negative control to the ccw one)
  {
    const Mesh ccw = MakeMesh({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}, {{0, 1, 2}});
    const Mesh cw = MakeMesh({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}, {{0, 2, 1}});
    const std::string a = TempPath("export_ccw.ply"), b = TempPath("export_cw.ply");
    d8test::Check(ccw.SavePly(a) == Result::Ok && cw.SavePly(b) == Result::Ok, "SavePly of both windings succeeds");
    const sq8i::PlyScan sa = sq8i::ScanPly(sq8i::ReadFileBytes(a)), sb = sq8i::ScanPly(sq8i::ReadFileBytes(b));
    std::remove(a.c_str());
    std::remove(b.c_str());
    d8test::Check(sa.ok && sb.ok && sa.face[0] == std::vector<int>({0, 1, 2}) && sb.face[0] == std::vector<int>({0, 2, 1}), "face index order follows the winding");
    d8test::Check(sa.ok && sb.ok && NearF(sa.vertex[0].at("nz"), 1, 1e-6) && NearF(sb.vertex[0].at("nz"), -1, 1e-6), "the vertex normal sign follows the winding (+z, then -z)");
  }
  // empty mesh and refusals
  {
    const std::string pe = TempPath("export_empty.ply");
    d8test::Check(Mesh().SavePly(pe) == Result::Ok, "an empty mesh writes");
    const sq8i::PlyScan e = sq8i::ScanPly(sq8i::ReadFileBytes(pe));
    std::remove(pe.c_str());
    d8test::Check(e.ok && e.vertex.empty() && e.face.empty() && e.elements.size() == 2 && e.elements[0].count == 0 && e.elements[1].count == 0,
                  "an empty mesh is a valid header with `element vertex 0` and `element face 0`");
    const std::string bad = (std::filesystem::temp_directory_path() / "d8_sq8i_no_such_dir_xyz" / "x.ply").string();
    d8test::Check(MeshW(false, false, false).SavePly(bad) == Result::Failed, "an unwritable path fails");
    Mesh nanm = MeshW(false, false, false);
    nanm.raw().m_V[3].y = std::nanf("");
    const std::string pn = TempPath("export_nan.ply");
    std::remove(pn.c_str());
    d8test::Check(nanm.SavePly(pn) == Result::Failed && !std::filesystem::exists(pn), "an ASCII export with a NaN coordinate fails and leaves no file");
    d8test::Check(nanm.SavePly(pn, true, false) == Result::Failed && !std::filesystem::exists(pn), "a binary export with a NaN coordinate fails and leaves no file");
    Mesh infm = MeshW(false, false, false);
    infm.raw().m_V[0].x = INFINITY;
    d8test::Check(infm.SavePly(pn) == Result::Failed && !std::filesystem::exists(pn), "an infinite coordinate fails");
  }
}

// ===========================================================================================================================
// IMPORT

D8_EXTRA_TEST(Sq8InteropPlyImportAsciiAndBinaryForms) {
  // F1: ASCII; comment and obj_info lines; vertex properties in the order y, x, z (names, not positions, decide); an extra uchar
  // `flags` and float `nx ny nz` columns; colours with alpha; a triangle and a quad (kept as one 4-index face) and a per-face
  // `quality` float after the list; an unknown `edge` element between the vertices and the faces is skipped (the faces after it must still be found).
  {
    const std::string t =
        "ply\nformat ascii 1.0\ncomment made by the test\nobj_info anything\n"
        "element vertex 4\nproperty float y\nproperty float x\nproperty float z\nproperty uchar flags\nproperty float nx\nproperty float ny\nproperty float nz\n"
        "property uchar red\nproperty uchar green\nproperty uchar blue\nproperty uchar alpha\n"
        "element edge 1\nproperty int vertex1\nproperty int vertex2\n"
        "element face 2\nproperty list uchar int vertex_indices\nproperty float quality\nend_header\n"
        "2 1 0 7 0 0 1 255 0 0 255\n"
        "2 5 0 7 0 0 1 0 255 0 128\n"
        "7 5 1 7 0 0 1 0 0 255 64\n"
        "7 1 1 7 0 0 1 9 8 7 0\n"
        "0 1\n"
        "3 0 1 2 0.5\n"
        "4 0 1 2 3 0.25\n";
    const std::string path = TempPath("imp_ascii.ply");
    sq8i::WriteFileBytes(path, t);
    Mesh m;
    d8test::Check(Mesh::LoadPly(path, m) == Result::Ok, "an ASCII PLY with reordered properties, extra columns and an edge element loads");
    std::remove(path.c_str());
    d8test::Check(m.VertexCount() == 4 && m.FaceCount() == 2, "4 vertices and 2 faces (a triangle and a native quad)");
    if (m.VertexCount() == 4 && m.FaceCount() == 2) {
      // columns are y x z: the first row is y=2 x=1 z=0 -> position (1,2,0); then (5,2,0) (5,7,1) (1,7,1)
      d8test::Check(VertexIs(m, 0, 1, 2, 0) && VertexIs(m, 1, 5, 2, 0) && VertexIs(m, 2, 5, 7, 1) && VertexIs(m, 3, 1, 7, 1),
                    "positions are read by property name: (1,2,0) (5,2,0) (5,7,1) (1,7,1)");
      d8test::Check(Corners(m, 0) == std::vector<int>({0, 1, 2}) && Corners(m, 1) == std::vector<int>({0, 1, 2, 3}), "faces [0,1,2] and the quad [0,1,2,3]");
      d8test::Check(m.HasVertexColors() && m.VertexColorAt(0).r == 255 && m.VertexColorAt(1).g == 255 && m.VertexColorAt(2).b == 255 &&
                        m.VertexColorAt(3).r == 9 && m.VertexColorAt(3).g == 8 && m.VertexColorAt(3).b == 7,
                    "red green blue are the vertex colours");
      d8test::Check(m.HasVertexAlpha() && m.VertexAlphaAt(0) == 255 && m.VertexAlphaAt(1) == 128 && m.VertexAlphaAt(2) == 64 && m.VertexAlphaAt(3) == 0,
                    "alpha is the vertex alpha");
    }
  }
  // F1b: binary_little_endian with an unknown `edge` element (a short list and a float per row) between the vertices and the faces, an extra uchar
  // `flags` vertex property and a float `quality` after the face list: the reader must skip the edge rows at their own widths to find the face.
  {
    std::string t =
        "ply\nformat binary_little_endian 1.0\nelement vertex 3\nproperty float x\nproperty float y\nproperty float z\nproperty uchar flags\n"
        "element edge 2\nproperty list uchar short adj\nproperty float weight\n"
        "element face 1\nproperty list uchar int vertex_indices\nproperty float quality\nend_header\n";
    const float pts[3][3] = {{1, 2, 3}, {4, 5, 6}, {7, 8, 10}};
    for (const auto& p : pts) {
      for (float c : p) sq8i::PutF32(t, c, false);
      sq8i::PutUInt(t, 77, 1, false);
    }
    sq8i::PutUInt(t, 2, 1, false);   // edge row 1: two shorts 7, 8 and the weight 0.5
    sq8i::PutUInt(t, 7, 2, false);
    sq8i::PutUInt(t, 8, 2, false);
    sq8i::PutF32(t, 0.5f, false);
    sq8i::PutUInt(t, 1, 1, false);   // edge row 2: one short 9 and the weight 0.25
    sq8i::PutUInt(t, 9, 2, false);
    sq8i::PutF32(t, 0.25f, false);
    sq8i::PutUInt(t, 3, 1, false);   // the face: 3 ints 0 1 2 and the quality 1.5
    for (int i : {0, 1, 2}) sq8i::PutUInt(t, static_cast<uint64_t>(i), 4, false);
    sq8i::PutF32(t, 1.5f, false);
    const std::string path = TempPath("imp_bin_skip.ply");
    sq8i::WriteFileBytes(path, t);
    Mesh m;
    d8test::Check(Mesh::LoadPly(path, m) == Result::Ok, "a binary PLY with an unknown edge element (short lists, floats) before the faces loads");
    std::remove(path.c_str());
    d8test::Check(m.VertexCount() == 3 && m.FaceCount() == 1 && Corners(m, 0) == std::vector<int>({0, 1, 2}) && VertexIs(m, 2, 7, 8, 10), "3 vertices, the face [0,1,2] found after skipping the edge rows at their declared widths");
  }
  // F2: a convex pentagon face (0,0) (4,0) (5,3) (2,5) (-1,3): shoelace = (0 + 12 + 19 + 11 + 0) / 2 = 21 -> three triangles covering area 21.
  {
    const std::string t =
        "ply\nformat ascii 1.0\nelement vertex 5\nproperty float x\nproperty float y\nproperty float z\nelement face 1\nproperty list uchar int vertex_index\nend_header\n"
        "0 0 0\n4 0 0\n5 3 0\n2 5 0\n-1 3 0\n5 0 1 2 3 4\n";
    const std::string path = TempPath("imp_pentagon.ply");
    sq8i::WriteFileBytes(path, t);
    Mesh m;
    d8test::Check(Mesh::LoadPly(path, m) == Result::Ok, "a pentagon face loads (list property named vertex_index)");
    std::remove(path.c_str());
    d8test::Check(m.FaceCount() == 3, "the pentagon becomes n-2 = 3 triangles");
    d8test::Check(NearF(m.Area(), 21.0, 1e-5), "the triangles cover the pentagon's shoelace area 21 exactly once");
    bool ccw = m.FaceCount() == 3;
    for (int f = 0; f < m.FaceCount() && ccw; ++f) {
      const std::vector<int> c = Corners(m, f);
      const ON_3fPoint &a = m.raw().m_V[c[0]], &b = m.raw().m_V[c[1]], &d = m.raw().m_V[c[2]];
      ccw = c.size() == 3 && (static_cast<double>(b.x) - a.x) * (static_cast<double>(d.y) - a.y) - (static_cast<double>(b.y) - a.y) * (static_cast<double>(d.x) - a.x) > 0;
    }
    d8test::Check(ccw, "every triangle keeps the polygon's counter-clockwise orientation");
  }
  // F2b: the concave pentagon (0,0) (4,0) (4,4) (2,1) (0,4) (area 10 by the shoelace sum 0 + 16 - 4 + 8 + 0 = 20, halved): three counter-clockwise
  // triangles; a fan from corner 0 would contain a clockwise one (cross (4,4)x(2,1) = -4) and absolute areas 8 + 2 + 4 = 14.
  {
    const std::string t =
        "ply\nformat ascii 1.0\nelement vertex 5\nproperty float x\nproperty float y\nproperty float z\nelement face 1\nproperty list uchar int vertex_indices\nend_header\n"
        "0 0 0\n4 0 0\n4 4 0\n2 1 0\n0 4 0\n5 0 1 2 3 4\n";
    const std::string path = TempPath("imp_concave.ply");
    sq8i::WriteFileBytes(path, t);
    Mesh m;
    d8test::Check(Mesh::LoadPly(path, m) == Result::Ok, "a concave pentagon face loads");
    std::remove(path.c_str());
    bool ccw = m.FaceCount() == 3;
    for (int f = 0; f < m.FaceCount() && ccw; ++f) {
      const std::vector<int> c = Corners(m, f);
      const ON_3fPoint &a = m.raw().m_V[c[0]], &b = m.raw().m_V[c[1]], &d = m.raw().m_V[c[2]];
      ccw = c.size() == 3 && (static_cast<double>(b.x) - a.x) * (static_cast<double>(d.y) - a.y) - (static_cast<double>(b.y) - a.y) * (static_cast<double>(d.x) - a.x) > 0;
    }
    d8test::Check(ccw && NearF(m.Area(), 10.0, 1e-5), "the concave pentagon becomes 3 counter-clockwise triangles of total area 10 (not the fan's 14)");
  }
  // F3 / F4: binary, both byte orders, other scalar widths: double x y z, float u v, uchar-count / ushort-index list
  for (int big = 0; big < 2; ++big) {
    const bool b = big == 1;
    std::string t = std::string("ply\nformat ") + (b ? "binary_big_endian" : "binary_little_endian") + " 1.0\n" +
                    "element vertex 3\nproperty double x\nproperty double y\nproperty double z\nproperty float u\nproperty float v\n"
                    "element face 1\nproperty list uchar ushort vertex_indices\nend_header\n";
    const double pts[3][3] = {{1.5, -2.25, 3.0}, {100.0, 0.5, -7.0}, {0.0, 0.0, 0.125}};
    const float uvs[3][2] = {{0.0f, 1.0f}, {0.5f, 0.25f}, {1.0f, 0.0f}};
    for (int i = 0; i < 3; ++i) {
      for (double c : pts[i]) sq8i::PutF64(t, c, b);
      for (float c : uvs[i]) sq8i::PutF32(t, c, b);
    }
    sq8i::PutUInt(t, 3, 1, b);
    for (int idx : {2, 0, 1}) sq8i::PutUInt(t, static_cast<uint64_t>(idx), 2, b);
    const std::string path = TempPath("imp_bin.ply");
    sq8i::WriteFileBytes(path, t);
    Mesh m;
    const std::string tag = b ? "big-endian binary PLY" : "little-endian binary PLY";
    d8test::Check(Mesh::LoadPly(path, m) == Result::Ok, (tag + " with double positions and a ushort index list loads").c_str());
    std::remove(path.c_str());
    d8test::Check(m.VertexCount() == 3 && m.FaceCount() == 1, (tag + ": 3 vertices and 1 face").c_str());
    if (m.VertexCount() == 3 && m.FaceCount() == 1) {
      bool ok = true;
      for (int i = 0; i < 3; ++i) ok = ok && VertexIs(m, i, pts[i][0], pts[i][1], pts[i][2]);
      d8test::Check(ok, (tag + ": the double positions are read at their 8-byte width").c_str());
      d8test::Check(Corners(m, 0) == std::vector<int>({2, 0, 1}), (tag + ": the face indices are [2,0,1] (read as ushort, order kept)").c_str());
      d8test::Check(m.HasTextureCoordinates() && m.TextureCoordinateAt(1).x == 0.5 && m.TextureCoordinateAt(1).y == 0.25 && m.TextureCoordinateAt(2).x == 1.0,
                    (tag + ": float u v are the texture coordinates").c_str());
    }
  }
}

D8_EXTRA_TEST(Sq8InteropPlyImportRefusals) {
  const std::string good_header = "ply\nformat ascii 1.0\nelement vertex 3\nproperty float x\nproperty float y\nproperty float z\nelement face 1\nproperty list uchar int vertex_indices\nend_header\n";
  const std::string good_body = "0 0 0\n1 0 0\n0 1 0\n3 0 1 2\n";
  const char* bad[][2] = {
      {"no_magic", "format ascii 1.0\nelement vertex 3\nproperty float x\nproperty float y\nproperty float z\nend_header\n0 0 0\n1 0 0\n0 1 0\n"},
      {"bad_format", "ply\nformat ebcdic 1.0\nelement vertex 3\nproperty float x\nproperty float y\nproperty float z\nelement face 1\nproperty list uchar int vertex_indices\nend_header\n0 0 0\n1 0 0\n0 1 0\n3 0 1 2\n"},
      {"no_z", "ply\nformat ascii 1.0\nelement vertex 3\nproperty float x\nproperty float y\nelement face 1\nproperty list uchar int vertex_indices\nend_header\n0 0\n1 0\n0 1\n3 0 1 2\n"},
      {"index_high", "ply\nformat ascii 1.0\nelement vertex 3\nproperty float x\nproperty float y\nproperty float z\nelement face 1\nproperty list uchar int vertex_indices\nend_header\n0 0 0\n1 0 0\n0 1 0\n3 0 1 3\n"},
      {"two_indices", "ply\nformat ascii 1.0\nelement vertex 3\nproperty float x\nproperty float y\nproperty float z\nelement face 1\nproperty list uchar int vertex_indices\nend_header\n0 0 0\n1 0 0\n0 1 0\n2 0 1\n"},
      {"short_row", "ply\nformat ascii 1.0\nelement vertex 3\nproperty float x\nproperty float y\nproperty float z\nelement face 1\nproperty list uchar int vertex_indices\nend_header\n0 0 0\n1 0\n0 1 0\n3 0 1 2\n"},
      {"no_face_list", "ply\nformat ascii 1.0\nelement vertex 3\nproperty float x\nproperty float y\nproperty float z\nelement face 1\nproperty int a\nend_header\n0 0 0\n1 0 0\n0 1 0\n7\n"},
  };
  for (const auto& b : bad) {
    const std::string p = TempPath(std::string(b[0]) + ".ply");
    sq8i::WriteFileBytes(p, b[1]);
    Mesh x;
    d8test::Check(Mesh::LoadPly(p, x) == Result::Failed, (std::string("refused: ") + b[0]).c_str());
    std::remove(p.c_str());
  }
  // truncated binary: header says 3 vertices of 3 floats and one face, the file stops inside the vertex block
  {
    std::string t = "ply\nformat binary_little_endian 1.0\nelement vertex 3\nproperty float x\nproperty float y\nproperty float z\nelement face 1\nproperty list uchar int vertex_indices\nend_header\n";
    for (int i = 0; i < 7; ++i) sq8i::PutF32(t, static_cast<float>(i), false);  // 28 of the 36 vertex bytes
    const std::string p = TempPath("trunc.ply");
    sq8i::WriteFileBytes(p, t);
    Mesh x;
    d8test::Check(Mesh::LoadPly(p, x) == Result::Failed, "refused: a binary file that ends inside the vertex block");
    std::remove(p.c_str());
  }
  // a binary property of a type whose width this reader does not know (int64) cannot be skipped or read: refused
  {
    std::string t = "ply\nformat binary_little_endian 1.0\nelement vertex 1\nproperty int64 x\nproperty float y\nproperty float z\nelement face 0\nproperty list uchar int vertex_indices\nend_header\n";
    sq8i::PutUInt(t, 0, 8, false);
    sq8i::PutF32(t, 1, false);
    sq8i::PutF32(t, 2, false);
    const std::string p = TempPath("int64.ply");
    sq8i::WriteFileBytes(p, t);
    Mesh x;
    d8test::Check(Mesh::LoadPly(p, x) == Result::Failed, "refused: a binary property of the unsupported type int64");
    std::remove(p.c_str());
  }
  // negative control: the undamaged twin loads, and a missing file fails
  const std::string ok = TempPath("ok.ply");
  sq8i::WriteFileBytes(ok, good_header + good_body);
  Mesh m;
  d8test::Check(Mesh::LoadPly(ok, m) == Result::Ok && m.VertexCount() == 3 && m.FaceCount() == 1, "the undamaged twin of the refused files loads");
  std::remove(ok.c_str());
  d8test::Check(Mesh::LoadPly(TempPath("no_such_file.ply"), m) == Result::Failed, "a missing file fails");
}

// ===========================================================================================================================
// FORMAT SUPPORT, BOTH DIRECTIONS

D8_EXTRA_TEST(Sq8InteropPlyRoundTripAllEncodings) {
  const char* names[3] = {"ascii", "binary_little_endian", "binary_big_endian"};
  for (int enc = 0; enc < 3; ++enc) {
    const Mesh src = MeshW(true, true, true);
    const std::string tag = std::string("PLY ") + names[enc];
    const std::string path = TempPath("rt.ply");
    d8test::Check(src.SavePly(path, enc > 0, enc == 2) == Result::Ok, (tag + ": save").c_str());
    Mesh back;
    d8test::Check(Mesh::LoadPly(path, back) == Result::Ok, (tag + ": load of the saved file").c_str());
    d8test::Check(back.VertexCount() == 5 && back.FaceCount() == 2, (tag + ": 5 vertices and 2 faces come back").c_str());
    if (back.VertexCount() == 5 && back.FaceCount() == 2) {
      bool pos = true, col = true, alp = true, uv = true;
      for (int i = 0; i < 5; ++i) {
        pos = pos && VertexIs(back, i, kWPts[i][0], kWPts[i][1], kWPts[i][2]);
        col = col && back.VertexColorAt(i).r == kWCol[i][0] && back.VertexColorAt(i).g == kWCol[i][1] && back.VertexColorAt(i).b == kWCol[i][2];
        alp = alp && back.VertexAlphaAt(i) == kWAlpha[i];
        uv = uv && NearF(back.TextureCoordinateAt(i).x, kWUv[i][0], 1e-7) && NearF(back.TextureCoordinateAt(i).y, kWUv[i][1], 1e-7);
      }
      d8test::Check(pos && back.HasVertexColors() && col && back.HasVertexAlpha() && alp && back.HasTextureCoordinates() && uv,
                    (tag + ": positions, colours, alpha and uvs are the original values").c_str());
      d8test::Check(Corners(back, 0) == std::vector<int>({0, 1, 2, 3}) && Corners(back, 1) == std::vector<int>({0, 3, 4}), (tag + ": the quad and the triangle come back as faces").c_str());
    }
    // the same file read by the independent scanner has the same vertex count: file and reader agree
    const sq8i::PlyScan s = sq8i::ScanPly(sq8i::ReadFileBytes(path));
    d8test::Check(s.ok && s.vertex.size() == 5 && s.face.size() == 2, (tag + ": the independent scanner reads the same 5 + 2 rows").c_str());
    std::remove(path.c_str());
  }
  // coordinates that need more than six significant digits survive save and load in every encoding
  {
    const double lit[4][3] = {{12345.678, -0.00012345, 7.123456}, {98765.4321, 1e-5, -3.14159265}, {1, 2, 3}, {-4096.0625, 0.1, 33333.333}};
    const Mesh big = MakeMesh({{lit[0][0], lit[0][1], lit[0][2]}, {lit[1][0], lit[1][1], lit[1][2]}, {lit[2][0], lit[2][1], lit[2][2]}, {lit[3][0], lit[3][1], lit[3][2]}},
                              {{0, 1, 2}, {0, 2, 3}});
    for (int enc = 0; enc < 3; ++enc) {
      const std::string p = TempPath("rt_big.ply");
      Mesh back;
      d8test::Check(big.SavePly(p, enc > 0, enc == 2) == Result::Ok && Mesh::LoadPly(p, back) == Result::Ok, (std::string("PLY ") + names[enc] + ": large-coordinate mesh saved and loaded").c_str());
      std::remove(p.c_str());
      bool exact = back.VertexCount() == 4;
      for (int i = 0; exact && i < 4; ++i)
        for (int c = 0; c < 3; ++c) exact = exact && back.raw().m_V[i][c] == static_cast<float>(lit[i][c]);
      d8test::Check(exact, (std::string("PLY ") + names[enc] + ": every coordinate is the same float after save then load").c_str());
    }
  }
  // a file that another tool wrote (hand-assembled here) saves again and still loads equal: load -> save -> load is stable
  {
    const std::string t = "ply\nformat ascii 1.0\nelement vertex 4\nproperty float x\nproperty float y\nproperty float z\nelement face 1\nproperty list uchar int vertex_indices\nend_header\n"
                          "0.1 0.2 0.3\n1234.5 -9876.25 0.0625\n3 3 3\n-1 -2 -3\n4 0 1 2 3\n";
    const std::string p1 = TempPath("foreign.ply"), p2 = TempPath("foreign2.ply");
    sq8i::WriteFileBytes(p1, t);
    Mesh a, b;
    d8test::Check(Mesh::LoadPly(p1, a) == Result::Ok && a.SavePly(p2) == Result::Ok && Mesh::LoadPly(p2, b) == Result::Ok, "foreign file: load, save, load");
    bool same = a.VertexCount() == 4 && b.VertexCount() == 4 && a.FaceCount() == 1 && b.FaceCount() == 1;
    for (int i = 0; same && i < 4; ++i) same = a.raw().m_V[i] == b.raw().m_V[i];
    d8test::Check(same && a.VertexCount() == 4 && a.raw().m_V[1].x == 1234.5f && a.raw().m_V[1].y == -9876.25f, "foreign file: the second load equals the first, vertex for vertex (1234.5 and -9876.25 survive)");
    std::remove(p1.c_str());
    std::remove(p2.c_str());
  }
}

}  // namespace
