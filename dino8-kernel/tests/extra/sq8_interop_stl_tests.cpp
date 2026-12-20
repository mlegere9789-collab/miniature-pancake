// SQ8 interop squad: STL export and import of the kernel mesh (Mesh::SaveStl, Mesh::SaveStlBinary, Mesh::LoadStl).
//
// Rows: D8-BLENDER-CENSUS-0213 (STL export)  -> Sq8InteropStlExportAscii, Sq8InteropStlExportBinary
//       D8-BLENDER-CENSUS-0211 (STL import)  -> Sq8InteropStlImportAscii, Sq8InteropStlImportBinaryAndErrors
//
// ORACLE. The format is the public STL description: ASCII `solid` / `facet normal nx ny nz` / `outer loop` / three `vertex x y z` /
// `endloop` / `endfacet` / `endsolid`, the facet normal following the right-hand rule of the vertex order; binary = 80 header bytes,
// a little-endian uint32 triangle count, then 50-byte records (normal and three vertices as 12 little-endian IEEE floats, then a
// uint16 attribute byte count). The writers' output is decoded by the scanners in sq8_interop_helpers.h (no kernel code); the
// readers are fed text and byte strings assembled in this file. Expected numbers are worked out in the comments.
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "sq8_interop_helpers.h"
#include "test_registry.h"

namespace {

using dino8::kernel::Mesh;
using dino8::kernel::Result;
using sq8i::MakeMesh;
using sq8i::StlFacet;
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

// Mesh Q: p0 (0,0,0) p1 (4,0,0) p2 (4,2,0) p3 (0,2,0) p4 (0,0,3); quad [0,1,2,3] and triangle [0,3,4].
// A quad has no STL form: it becomes two facets along the 0-2 diagonal, (p0,p1,p2) and (p0,p2,p3); the triangle is one facet.
// Facet normals by hand (cross product of the first two edges, right-hand rule):
//   (p0,p1,p2): (4,0,0)x(4,2,0) = (0,0,8) -> (0,0,1);  (p0,p2,p3): (4,2,0)x(0,2,0) = (0,0,8) -> (0,0,1);  (p0,p3,p4): (0,2,0)x(0,0,3) = (6,0,0) -> (1,0,0)
Mesh MeshQ() { return MakeMesh({{0, 0, 0}, {4, 0, 0}, {4, 2, 0}, {0, 2, 0}, {0, 0, 3}}, {{0, 1, 2, 3}, {0, 3, 4}}); }

const double kQFacetVerts[3][3][3] = {
    {{0, 0, 0}, {4, 0, 0}, {4, 2, 0}},
    {{0, 0, 0}, {4, 2, 0}, {0, 2, 0}},
    {{0, 0, 0}, {0, 2, 0}, {0, 0, 3}},
};
const double kQFacetNormals[3][3] = {{0, 0, 1}, {0, 0, 1}, {1, 0, 0}};

void CheckFacetsOfQ(const std::vector<StlFacet>& fs, const std::string& tag) {
  d8test::Check(fs.size() == 3, (tag + ": a quad and a triangle make 3 facets (the quad is split in two)").c_str());
  if (fs.size() != 3) return;
  bool vok = true, nok = true, rh = true;
  for (size_t i = 0; i < 3; ++i) {
    for (size_t k = 0; k < 3; ++k)
      for (size_t c = 0; c < 3; ++c) vok = vok && fs[i].v[k][c] == static_cast<float>(kQFacetVerts[i][k][c]);
    for (size_t c = 0; c < 3; ++c) nok = nok && NearF(fs[i].n[c], kQFacetNormals[i][c], 1e-6);
    const auto own = sq8i::FacetNormal(fs[i]);
    rh = rh && NearF(own[0] * fs[i].n[0] + own[1] * fs[i].n[1] + own[2] * fs[i].n[2], 1.0, 1e-6);
  }
  d8test::Check(vok, (tag + ": the facets' vertices are (p0,p1,p2) (p0,p2,p3) (p0,p3,p4) exactly").c_str());
  d8test::Check(nok, (tag + ": the facet normals are the hand-derived (0,0,1) (0,0,1) (1,0,0)").c_str());
  d8test::Check(rh, (tag + ": each facet normal agrees with the right-hand rule of its own vertex order").c_str());
}

D8_EXTRA_TEST(Sq8InteropStlExportAscii) {
  const std::string path = TempPath("export_q.stl");
  d8test::Check(MeshQ().SaveStl(path) == Result::Ok, "SaveStl of the quad+triangle mesh succeeds");
  const std::string text = sq8i::ReadFileBytes(path);
  std::remove(path.c_str());
  const sq8i::StlAsciiScan s = sq8i::ScanStlAscii(text);
  d8test::Check(s.ok, "ASCII STL: solid, then only facet blocks in the exact keyword order, then endsolid");
  CheckFacetsOfQ(s.facets, "ASCII STL");

  // precision: coordinates that need more than six significant digits read back exactly
  const double lit[3][3] = {{12345.678, -0.00012345, 7.123456}, {98765.4321, 1e-5, -3.14159265}, {1, 2, 3}};
  const Mesh big = MakeMesh({{lit[0][0], lit[0][1], lit[0][2]}, {lit[1][0], lit[1][1], lit[1][2]}, {lit[2][0], lit[2][1], lit[2][2]}}, {{0, 1, 2}});
  const std::string p2 = TempPath("export_big.stl");
  d8test::Check(big.SaveStl(p2) == Result::Ok, "SaveStl of the large-coordinate triangle succeeds");
  const sq8i::StlAsciiScan b = sq8i::ScanStlAscii(sq8i::ReadFileBytes(p2));
  std::remove(p2.c_str());
  bool exact = b.ok && b.facets.size() == 1;
  for (size_t k = 0; exact && k < 3; ++k)
    for (size_t c = 0; c < 3; ++c) exact = exact && b.facets[0].v[k][c] == static_cast<float>(lit[k][c]);
  d8test::Check(exact, "ASCII STL: every coordinate reads back as exactly the stored float (12345.678, 98765.4321, ... lose nothing)");

  // negative control: reversed winding reverses the normal
  const Mesh rev = MakeMesh({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}, {{0, 2, 1}});
  const std::string p3 = TempPath("export_rev.stl");
  d8test::Check(rev.SaveStl(p3) == Result::Ok, "SaveStl of a clockwise triangle succeeds");
  const sq8i::StlAsciiScan r = sq8i::ScanStlAscii(sq8i::ReadFileBytes(p3));
  std::remove(p3.c_str());
  d8test::Check(r.ok && r.facets.size() == 1 && NearF(r.facets[0].n[2], -1, 1e-6), "a clockwise triangle has facet normal -z (the normal follows the winding)");

  // refusals
  const std::string bad = (std::filesystem::temp_directory_path() / "d8_sq8i_no_such_dir_xyz" / "x.stl").string();
  d8test::Check(MeshQ().SaveStl(bad) == Result::Failed, "an unwritable path fails");
  Mesh nanm = MeshQ();
  nanm.raw().m_V[1].y = std::nanf("");
  const std::string pn = TempPath("export_nan.stl");
  std::remove(pn.c_str());
  d8test::Check(nanm.SaveStl(pn) == Result::Failed && !std::filesystem::exists(pn), "a NaN coordinate fails and leaves no file");
  // an empty mesh is a valid empty solid
  const std::string pe = TempPath("export_empty.stl");
  d8test::Check(Mesh().SaveStl(pe) == Result::Ok, "an empty mesh writes");
  const sq8i::StlAsciiScan e = sq8i::ScanStlAscii(sq8i::ReadFileBytes(pe));
  std::remove(pe.c_str());
  d8test::Check(e.ok && e.facets.empty(), "an empty mesh is `solid` immediately followed by `endsolid`");
}

D8_EXTRA_TEST(Sq8InteropStlExportBinary) {
  const std::string path = TempPath("export_q_bin.stl");
  d8test::Check(MeshQ().SaveStlBinary(path) == Result::Ok, "SaveStlBinary of the quad+triangle mesh succeeds");
  const std::string bytes = sq8i::ReadFileBytes(path);
  std::remove(path.c_str());
  const sq8i::StlBinaryScan s = sq8i::ScanStlBinary(bytes);
  d8test::Check(s.ok, "binary STL: file size is exactly 80 + 4 + 50 * triangle count");
  d8test::Check(s.count == 3, "the 4-byte little-endian count is 3 (quad = 2 triangles, plus 1)");
  d8test::Check(s.header.compare(0, 5, "solid") != 0, "the 80-byte header does not start with `solid` (readers would mistake the file for ASCII)");
  CheckFacetsOfQ(s.facets, "binary STL");
  bool attr0 = s.attr.size() == 3;
  for (uint16_t a : s.attr) attr0 = attr0 && a == 0;
  d8test::Check(attr0, "every record's attribute byte count is 0");
  // the byte order is little endian: the count bytes of 3 are 03 00 00 00
  d8test::Check(bytes.size() >= 84 && bytes[80] == 3 && bytes[81] == 0 && bytes[82] == 0 && bytes[83] == 0, "the count is stored little endian (03 00 00 00)");

  // precision: floats are stored bit for bit
  const double lit[3][3] = {{12345.678, -0.00012345, 7.123456}, {98765.4321, 1e-5, -3.14159265}, {1, 2, 3}};
  const Mesh big = MakeMesh({{lit[0][0], lit[0][1], lit[0][2]}, {lit[1][0], lit[1][1], lit[1][2]}, {lit[2][0], lit[2][1], lit[2][2]}}, {{0, 1, 2}});
  const std::string p2 = TempPath("export_big_bin.stl");
  d8test::Check(big.SaveStlBinary(p2) == Result::Ok, "SaveStlBinary of the large-coordinate triangle succeeds");
  const sq8i::StlBinaryScan b = sq8i::ScanStlBinary(sq8i::ReadFileBytes(p2));
  std::remove(p2.c_str());
  bool exact = b.ok && b.facets.size() == 1;
  for (size_t k = 0; exact && k < 3; ++k)
    for (size_t c = 0; c < 3; ++c) exact = exact && b.facets[0].v[k][c] == static_cast<float>(lit[k][c]);
  d8test::Check(exact, "binary STL: coordinates are the stored floats bit for bit");

  // winding -> normal; empty mesh; refusals
  const Mesh rev = MakeMesh({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}, {{0, 2, 1}});
  const std::string p3 = TempPath("export_rev_bin.stl");
  d8test::Check(rev.SaveStlBinary(p3) == Result::Ok, "SaveStlBinary of a clockwise triangle succeeds");
  const sq8i::StlBinaryScan r = sq8i::ScanStlBinary(sq8i::ReadFileBytes(p3));
  std::remove(p3.c_str());
  d8test::Check(r.ok && r.facets.size() == 1 && NearF(r.facets[0].n[2], -1, 1e-6), "a clockwise triangle has facet normal -z in the binary file too");
  const std::string pe = TempPath("export_empty_bin.stl");
  d8test::Check(Mesh().SaveStlBinary(pe) == Result::Ok, "an empty mesh writes");
  const sq8i::StlBinaryScan e = sq8i::ScanStlBinary(sq8i::ReadFileBytes(pe));
  std::remove(pe.c_str());
  d8test::Check(e.ok && e.count == 0, "an empty mesh is the 84-byte file with count 0");
  const std::string bad = (std::filesystem::temp_directory_path() / "d8_sq8i_no_such_dir_xyz" / "x.stl").string();
  d8test::Check(MeshQ().SaveStlBinary(bad) == Result::Failed, "an unwritable path fails");
  Mesh infm = MeshQ();
  infm.raw().m_V[4].z = INFINITY;
  const std::string pn = TempPath("export_inf_bin.stl");
  std::remove(pn.c_str());
  d8test::Check(infm.SaveStlBinary(pn) == Result::Failed && !std::filesystem::exists(pn), "an infinite coordinate fails and leaves no file");
}

// ===========================================================================================================================
// IMPORT

// The 12 triangles of a unit cube, as (a,b,c) point lists from its 6 outward counter-clockwise quads split along the 0-2 diagonal.
std::vector<StlFacet> CubeFacets() {
  const float c[8][3] = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}, {0, 0, 1}, {1, 0, 1}, {1, 1, 1}, {0, 1, 1}};
  const int q[6][4] = {{0, 3, 2, 1}, {4, 5, 6, 7}, {0, 1, 5, 4}, {1, 2, 6, 5}, {2, 3, 7, 6}, {3, 0, 4, 7}};
  std::vector<StlFacet> out;
  for (const auto& f : q) {
    const int t[2][3] = {{f[0], f[1], f[2]}, {f[0], f[2], f[3]}};
    for (const auto& tri : t) {
      StlFacet s;
      for (size_t k = 0; k < 3; ++k)
        for (size_t d = 0; d < 3; ++d) s.v[k][d] = c[tri[k]][d];
      const auto n = sq8i::FacetNormal(s);
      for (size_t d = 0; d < 3; ++d) s.n[d] = static_cast<float>(n[d]);
      out.push_back(s);
    }
  }
  return out;
}

std::string BinaryStl(const std::vector<StlFacet>& fs, const std::string& header, uint16_t attr = 0) {
  std::string s = header;
  s.resize(80, ' ');
  sq8i::PutUInt(s, fs.size(), 4, false);
  for (const StlFacet& f : fs) {
    for (float x : f.n) sq8i::PutF32(s, x, false);
    for (const auto& v : f.v)
      for (float x : v) sq8i::PutF32(s, x, false);
    sq8i::PutUInt(s, attr, 2, false);
  }
  return s;
}

double SignedVolume(const Mesh& m) {
  double vol = 0;
  for (int fi = 0; fi < m.FaceCount(); ++fi) {
    const std::vector<int> c = Corners(m, fi);
    for (size_t k = 1; k + 1 < c.size(); ++k) {
      const ON_3fPoint &a = m.raw().m_V[c[0]], &b = m.raw().m_V[c[k]], &d = m.raw().m_V[c[k + 1]];
      vol += (a.x * (b.y * d.z - b.z * d.y) - a.y * (b.x * d.z - b.z * d.x) + a.z * (b.x * d.y - b.y * d.x)) / 6.0;
    }
  }
  return vol;
}

D8_EXTRA_TEST(Sq8InteropStlImportAscii) {
  // Two facets, indented, with exponent numbers, a wrong (zero) facet normal that must not matter, a solid name with spaces.
  //   facet 1: (0,0,0) (1,0,0) (0,2.5,0): area 1/2 * 1 * 2.5 = 1.25
  //   facet 2: (1,0,0) (1,1,0) (0,2.5,0): edges (0,1,0) and (-1,2.5,0), cross z = 0*2.5 - 1*(-1) = 1 -> area 0.5
  // 6 vertices (STL has no shared vertex list: nothing is welded), faces [0,1,2] and [3,4,5], total area 1.75.
  const std::string text =
      "solid test part\n"
      "  facet normal 0 0 0\n    outer loop\n      vertex 0 0 0\n      vertex 1e0 0 0\n      vertex 0 2.5 0\n    endloop\n  endfacet\n"
      "  facet normal 0 0 1\n    outer loop\n      vertex 1 0 0\n      vertex 1 1 0\n      vertex 0 2.5E+0 0\n    endloop\n  endfacet\n"
      "endsolid test part\n";
  const std::string path = TempPath("imp_ascii.stl");
  sq8i::WriteFileBytes(path, text);
  Mesh m;
  d8test::Check(Mesh::LoadStl(path, m) == Result::Ok, "an indented ASCII STL with exponents loads");
  std::remove(path.c_str());
  d8test::Check(m.VertexCount() == 6 && m.FaceCount() == 2, "6 vertices (3 per facet, not welded) and 2 faces");
  if (m.VertexCount() == 6 && m.FaceCount() == 2) {
    d8test::Check(Corners(m, 0) == std::vector<int>({0, 1, 2}) && Corners(m, 1) == std::vector<int>({3, 4, 5}), "faces are [0,1,2] and [3,4,5]");
    const double want[6][3] = {{0, 0, 0}, {1, 0, 0}, {0, 2.5, 0}, {1, 0, 0}, {1, 1, 0}, {0, 2.5, 0}};
    bool ok = true;
    for (int i = 0; i < 6; ++i) ok = ok && VertexIs(m, i, want[i][0], want[i][1], want[i][2]);
    d8test::Check(ok, "the six vertices are the file's, in file order");
    d8test::Check(NearF(m.Area(), 1.75, 1e-6), "total area 1.75 (the zero facet normal does not matter, geometry comes from the vertices)");
  }
  // the 12 triangles of a cube written by this test: signed volume +1 and area 6 (divergence formula and cross products, not kernel code)
  {
    std::string t = "solid cube\n";
    char buf[256];
    for (const StlFacet& f : CubeFacets()) {
      std::snprintf(buf, sizeof(buf), "facet normal %g %g %g\nouter loop\n", f.n[0], f.n[1], f.n[2]);
      t += buf;
      for (const auto& v : f.v) {
        std::snprintf(buf, sizeof(buf), "vertex %g %g %g\n", v[0], v[1], v[2]);
        t += buf;
      }
      t += "endloop\nendfacet\n";
    }
    t += "endsolid cube\n";
    const std::string p = TempPath("imp_cube.stl");
    sq8i::WriteFileBytes(p, t);
    Mesh c;
    d8test::Check(Mesh::LoadStl(p, c) == Result::Ok && c.FaceCount() == 12 && c.VertexCount() == 36, "the cube loads as 12 facets and 36 unwelded vertices");
    std::remove(p.c_str());
    d8test::Check(NearF(SignedVolume(c), 1.0, 1e-6), "its signed volume is +1 (outward winding kept)");
    d8test::Check(NearF(c.Area(), 6.0, 1e-6), "its area is 6");
  }
  // errors: each is refused; and the well-formed twin loads
  const char* bad[][2] = {
      {"bad_two_vertices", "solid a\nfacet normal 0 0 1\nouter loop\nvertex 0 0 0\nvertex 1 0 0\nendloop\nendfacet\nendsolid a\n"},
      {"bad_vertex_short", "solid a\nfacet normal 0 0 1\nouter loop\nvertex 0 0\nvertex 1 0 0\nvertex 0 1 0\nendloop\nendfacet\nendsolid a\n"},
      {"bad_vertex_text", "solid a\nfacet normal 0 0 1\nouter loop\nvertex 0 0 x\nvertex 1 0 0\nvertex 0 1 0\nendloop\nendfacet\nendsolid a\n"},
      {"bad_vertex_nan", "solid a\nfacet normal 0 0 1\nouter loop\nvertex nan 0 0\nvertex 1 0 0\nvertex 0 1 0\nendloop\nendfacet\nendsolid a\n"},
      {"bad_no_solid", "facet normal 0 0 1\nouter loop\nvertex 0 0 0\nvertex 1 0 0\nvertex 0 1 0\nendloop\nendfacet\nendsolid a\n"},
      {"bad_no_endsolid", "solid a\nfacet normal 0 0 1\nouter loop\nvertex 0 0 0\nvertex 1 0 0\nvertex 0 1 0\nendloop\nendfacet\n"},
      {"bad_not_stl_text", "hello world\nthis is not a mesh file\n"},
      {"bad_four_vertices", "solid a\nfacet normal 0 0 1\nouter loop\nvertex 0 0 0\nvertex 1 0 0\nvertex 0 1 0\nvertex 1 1 0\nendloop\nendfacet\nendsolid a\n"},
  };
  for (const auto& b : bad) {
    const std::string p = TempPath(std::string(b[0]) + ".stl");
    sq8i::WriteFileBytes(p, b[1]);
    Mesh x;
    d8test::Check(Mesh::LoadStl(p, x) == Result::Failed, (std::string("refused: ") + b[0]).c_str());
    std::remove(p.c_str());
  }
  const std::string ok = TempPath("ok_tri.stl");
  sq8i::WriteFileBytes(ok, "solid a\nfacet normal 0 0 1\nouter loop\nvertex 0 0 0\nvertex 1 0 0\nvertex 0 1 0\nendloop\nendfacet\nendsolid a\n");
  Mesh y;
  d8test::Check(Mesh::LoadStl(ok, y) == Result::Ok && y.FaceCount() == 1, "the well-formed single-facet twin loads (the refusals are about the damage)");
  std::remove(ok.c_str());
  Mesh z;
  d8test::Check(Mesh::LoadStl(TempPath("no_such_file.stl"), z) == Result::Failed, "a missing file fails");
}

D8_EXTRA_TEST(Sq8InteropStlImportBinaryAndErrors) {
  // A binary STL whose 80-byte header STARTS WITH the word `solid` (legal: the header is free text) must be read as binary.
  // The facet normals in the file are garbage (9,9,9) and one record carries a non-zero attribute count 0x1234: both are ignored.
  std::vector<StlFacet> two(2);
  const float pts[2][3][3] = {{{0, 0, 0}, {2, 0, 0}, {0, 3, 0}}, {{2, 0, 0}, {2, 3, 1}, {0, 3, 0.5f}}};
  for (size_t f = 0; f < 2; ++f) {
    two[f].n = {9, 9, 9};
    for (size_t k = 0; k < 3; ++k)
      for (size_t c = 0; c < 3; ++c) two[f].v[k][c] = pts[f][k][c];
  }
  const std::string bytes = BinaryStl(two, "solid exported by a slicer", 0x1234);
  const std::string path = TempPath("imp_bin.stl");
  sq8i::WriteFileBytes(path, bytes);
  Mesh m;
  d8test::Check(Mesh::LoadStl(path, m) == Result::Ok, "a binary STL with a `solid` header loads");
  std::remove(path.c_str());
  d8test::Check(m.VertexCount() == 6 && m.FaceCount() == 2, "6 vertices (3 per record) and 2 faces: read as binary, not as (empty) ASCII");
  if (m.VertexCount() == 6 && m.FaceCount() == 2) {
    bool ok = true;
    for (size_t f = 0; f < 2; ++f)
      for (size_t k = 0; k < 3; ++k) ok = ok && VertexIs(m, static_cast<int>(f * 3 + k), pts[f][k][0], pts[f][k][1], pts[f][k][2]);
    d8test::Check(ok, "the vertices are the records' floats in record order");
    d8test::Check(Corners(m, 0) == std::vector<int>({0, 1, 2}) && Corners(m, 1) == std::vector<int>({3, 4, 5}), "faces are [0,1,2] and [3,4,5]");
    // area 1: base (2,0,0),(0,3,0) cross = (0,0,6) -> 3.  area 2: edges (0,3,1) and (-2,3,0.5): cross = (3*0.5-1*3, 1*(-2)-0*0.5, 0*3-3*(-2)) = (-1.5,-2,6)
    // length sqrt(2.25+4+36) = sqrt(42.25) = 6.5 -> 3.25.  Total 6.25.
    d8test::Check(NearF(m.Area(), 6.25, 1e-5), "total area 3 + 3.25 = 6.25 (the garbage normals and the attribute bytes are ignored)");
  }
  // the unit cube as binary
  {
    const std::string p = TempPath("imp_cube_bin.stl");
    sq8i::WriteFileBytes(p, BinaryStl(CubeFacets(), ""));
    Mesh c;
    d8test::Check(Mesh::LoadStl(p, c) == Result::Ok && c.FaceCount() == 12 && c.VertexCount() == 36, "the binary cube loads as 12 facets");
    std::remove(p.c_str());
    d8test::Check(NearF(SignedVolume(c), 1.0, 1e-6) && NearF(c.Area(), 6.0, 1e-6), "binary cube: signed volume +1, area 6");
  }
  // refusals
  {
    // truncated: the count says 2 records but the last 10 bytes are missing -> neither a valid binary nor valid ASCII
    const std::string cut = bytes.substr(0, bytes.size() - 10);
    const std::string p = TempPath("imp_trunc.stl");
    sq8i::WriteFileBytes(p, cut);
    Mesh x;
    d8test::Check(Mesh::LoadStl(p, x) == Result::Failed, "a truncated binary file is refused");
    std::remove(p.c_str());
    // a NaN coordinate inside an otherwise well-formed binary file
    std::vector<StlFacet> one(1);
    one[0].v = {{{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}};
    one[0].v[1][1] = std::nanf("");
    sq8i::WriteFileBytes(p, BinaryStl(one, "x"));
    d8test::Check(Mesh::LoadStl(p, x) == Result::Failed, "a binary file holding a NaN vertex is refused");
    one[0].v[1][1] = 0;
    one[0].v[2][2] = INFINITY;
    sq8i::WriteFileBytes(p, BinaryStl(one, "x"));
    d8test::Check(Mesh::LoadStl(p, x) == Result::Failed, "a binary file holding an infinite vertex is refused");
    // negative control: the same record without the damage loads
    one[0].v[2][2] = 0;
    sq8i::WriteFileBytes(p, BinaryStl(one, "x"));
    d8test::Check(Mesh::LoadStl(p, x) == Result::Ok && x.FaceCount() == 1, "the undamaged one-triangle binary file loads");
    std::remove(p.c_str());
  }
}

}  // namespace
