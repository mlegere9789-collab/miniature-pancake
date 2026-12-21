// SQ20 r4 test repair, interop rows. Expected values are derived by hand in the comments from the public file-format descriptions and from vector algebra; none comes from an
// output of the code under test.
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <limits>
#include <string>
#include <vector>

#include "dino8/kernel/las.h"
#include "dino8/kernel/mesh.h"
#include "dino8/kernel/point_cloud.h"
#include "sq8_interop_helpers.h"
#include "test_registry.h"

namespace {

using dino8::kernel::Mesh;
using dino8::kernel::Result;
using sq8i::MakeMesh;
using sq8i::StlFacet;
using sq8i::TempPath;

bool NearD(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

}  // namespace

// D8-BLENDER-CENSUS-0213 (STL export), facets away from the origin. The unit normal of a facet is cross(B - A, C - A) / |...| (right-hand rule); the earlier tests put the first corner at
// the origin, where B - A = B and a sign slip in the difference cannot show. Mesh: A (1,2,3), B (3,2,3), C (1,4,4), D (-1,4,4) with the quad A B C D and the triangle (A,C,D)'s own
// facets.  Facet (A,B,C): u = B - A = (2,0,0), v = C - A = (0,2,1), u x v = (0*1 - 0*2, 0*0 - 2*1, 2*2 - 0*0) = (0,-2,4), length sqrt20, normal (0,-1/sqrt5,2/sqrt5) = (0,-0.4472136,0.8944272).
// Facet (A,C,D): u = C - A = (0,2,1), v = D - A = (-2,2,1), u x v = (2*1 - 1*2, 1*(-2) - 0*1, 0*2 - 2*(-2)) = (0,-2,4): the same normal (the quad is planar). The vertices are written as given.
D8_EXTRA_TEST(Sq20R4StlExportNormalsOfFacetsAwayFromTheOrigin) {
  const Mesh q = MakeMesh({{1, 2, 3}, {3, 2, 3}, {1, 4, 4}, {-1, 4, 4}}, {{0, 1, 2, 3}});
  const double nx = 0.0, ny = -1.0 / std::sqrt(5.0), nz = 2.0 / std::sqrt(5.0);
  const std::string pa = TempPath("sq20r4_off_a.stl"), pb = TempPath("sq20r4_off_b.stl");
  d8test::Check(q.SaveStl(pa) == Result::Ok && q.SaveStlBinary(pb) == Result::Ok, "off-origin quad: both STL writers succeed");
  const sq8i::StlAsciiScan a = sq8i::ScanStlAscii(sq8i::ReadFileBytes(pa));
  const sq8i::StlBinaryScan b = sq8i::ScanStlBinary(sq8i::ReadFileBytes(pb));
  std::remove(pa.c_str());
  std::remove(pb.c_str());
  d8test::Check(a.ok && a.facets.size() == 2 && b.ok && b.facets.size() == 2, "off-origin quad: two facets in each file");
  for (int k = 0; k < 2 && a.ok && b.ok && a.facets.size() == 2 && b.facets.size() == 2; ++k) {
    const StlFacet& fa = a.facets[static_cast<size_t>(k)];
    const StlFacet& fb = b.facets[static_cast<size_t>(k)];
    const bool nok_a = NearD(fa.n[0], nx, 1e-6) && NearD(fa.n[1], ny, 1e-6) && NearD(fa.n[2], nz, 1e-6);
    const bool nok_b = NearD(fb.n[0], nx, 1e-6) && NearD(fb.n[1], ny, 1e-6) && NearD(fb.n[2], nz, 1e-6);
    d8test::Check(nok_a, k == 0 ? "ASCII facet (A,B,C): normal (0,-1/sqrt5,2/sqrt5)" : "ASCII facet (A,C,D): normal (0,-1/sqrt5,2/sqrt5)");
    d8test::Check(nok_b, k == 0 ? "binary facet (A,B,C): normal (0,-1/sqrt5,2/sqrt5)" : "binary facet (A,C,D): normal (0,-1/sqrt5,2/sqrt5)");
  }
  // the vertices of the second facet are A, C, D (the quad is cut along its first diagonal)
  if (a.ok && a.facets.size() == 2) {
    const StlFacet& f = a.facets[1];
    d8test::Check(f.v[0][0] == 1 && f.v[0][1] == 2 && f.v[0][2] == 3 && f.v[1][0] == 1 && f.v[1][1] == 4 && f.v[1][2] == 4 && f.v[2][0] == -1 && f.v[2][1] == 4 && f.v[2][2] == 4,
                  "ASCII facet 2 of the quad is (A, C, D)");
  }
}

// D8-BLENDER-CENSUS-0213, the shortest text. A decimal text that reads back as exactly the stored single-precision value and has the fewest digits: the float nearest 0.1 is written
// "0.1", not as nine digits "0.100000001", and 2.5 as "2.5"; by the definition of the decimal literal the shortest string that rounds to the float nearest 0.1 is "0.1".
D8_EXTRA_TEST(Sq20R4StlAsciiWritesTheShortestRoundTripText) {
  const Mesh m = MakeMesh({{0.1, 0.2, 0.3}, {2.5, 0.0, -0.1}, {0.4, 0.7, 1.5}}, {{0, 1, 2}});
  const std::string p = TempPath("sq20r4_text.stl");
  d8test::Check(m.SaveStl(p) == Result::Ok, "short text: SaveStl succeeds");
  const std::string text = sq8i::ReadFileBytes(p);
  std::remove(p.c_str());
  d8test::Check(text.find("vertex 0.1 0.2 0.3\n") != std::string::npos, "short text: the vertex (0.1, 0.2, 0.3) is written with one digit each");
  d8test::Check(text.find("vertex 2.5 0 -0.1\n") != std::string::npos, "short text: the vertex (2.5, 0, -0.1) is written as 2.5 0 -0.1");
  d8test::Check(text.find("vertex 0.4 0.7 1.5\n") != std::string::npos, "short text: the vertex (0.4, 0.7, 1.5) is written with its shortest digits");
}

// D8-BLENDER-CENSUS-0213, a write that cannot complete is reported. /dev/full accepts the open and refuses every write (ENOSPC); a mesh of 300 triangles gives more than 64 KiB of text
// (each facet block is well over 150 bytes) and more than 15 KiB of binary records (50 bytes x 300), so the stream buffer is flushed and fails inside the writer: the result is Failed.
D8_EXTRA_TEST(Sq20R4StlExportReportsAWriteThatCannotComplete) {
  std::error_code ec;
  if (!std::filesystem::exists("/dev/full", ec)) return;  // platform without the full device: nothing to check
  std::vector<std::array<double, 3>> pts;
  std::vector<std::vector<int>> faces;
  for (int i = 0; i < 300; ++i) {
    pts.push_back({double(i), 0.0, 0.0});
    pts.push_back({double(i) + 1.0, 0.0, 0.0});
    pts.push_back({double(i), 1.0, 0.0});
    faces.push_back({3 * i, 3 * i + 1, 3 * i + 2});
  }
  const Mesh m = MakeMesh(pts, faces);
  d8test::Check(m.SaveStl("/dev/full") == Result::Failed, "ASCII STL to a device that refuses writes: Failed");
  d8test::Check(m.SaveStlBinary("/dev/full") == Result::Failed, "binary STL to a device that refuses writes: Failed");
}

namespace {

// A LAS file, format 0, built byte by byte from the public layout: header of `header` bytes (227 for 1.2, 235 for 1.3), records of 20 bytes (three int32 then 8 zero bytes). `declared_header`
// is the header size written into the file (bytes 94..95).
std::string BuildLasFormat0(int minor, size_t header, size_t declared_header, const std::vector<std::array<int32_t, 3>>& pts, const double scale[3], const double offset[3]) {
  const size_t rec = 20;
  std::string s(header + rec * pts.size(), '\0');
  std::memcpy(&s[0], "LASF", 4);
  s[24] = 1;
  s[25] = static_cast<char>(minor);
  auto put = [&](size_t at, uint64_t v, int n) {
    for (int i = 0; i < n; ++i) s[at + static_cast<size_t>(i)] = static_cast<char>((v >> (8 * i)) & 0xFF);
  };
  put(94, declared_header, 2);
  put(96, header, 4);
  s[104] = 0;
  put(105, rec, 2);
  put(107, pts.size(), 4);
  for (int a = 0; a < 3; ++a) {
    uint64_t u;
    std::memcpy(&u, &scale[a], 8);
    put(131 + 8 * static_cast<size_t>(a), u, 8);
    std::memcpy(&u, &offset[a], 8);
    put(155 + 8 * static_cast<size_t>(a), u, 8);
  }
  for (size_t i = 0; i < pts.size(); ++i)
    for (size_t a = 0; a < 3; ++a) put(header + rec * i + 4 * a, static_cast<uint32_t>(pts[i][a]), 4);
  return s;
}

}  // namespace

// D8-RHINO-CENSUS-0344 (LAS). A coordinate is int32 * scale + offset with the scale and offset OF ITS OWN AXIS (the earlier files used equal x and y scales). Scale (0.5, 0.25, 0.125), offset
// (10, 20, 30): the point (4, 8, 16) is (4 * 0.5 + 10, 8 * 0.25 + 20, 16 * 0.125 + 30) = (12, 22, 32) and (-2, 6, 2) is (-1 + 10, 1.5 + 20, 0.25 + 30) = (9, 21.5, 30.25); every product is exact in
// binary. The header of version 1.2 is at least 227 bytes and of 1.3 at least 235: a header size one byte below the minimum is refused, the minimum itself is accepted, and a 1.0 to 1.3 file with
// the right size loads.
D8_EXTRA_TEST(Sq20R4LasPerAxisScalesAndHeaderSizeMinimums) {
  const double scale[3] = {0.5, 0.25, 0.125}, offset[3] = {10, 20, 30};
  const std::vector<std::array<int32_t, 3>> pts = {{4, 8, 16}, {-2, 6, 2}};
  const auto load = [&](const std::string& bytes, dino8::kernel::PointCloud& c) {
    const std::string p = TempPath("sq20r4.las");
    sq8i::WriteFileBytes(p, bytes);
    const Result r = dino8::kernel::LoadLas(p, c);
    std::remove(p.c_str());
    return r;
  };
  dino8::kernel::PointCloud c12;
  d8test::Check(load(BuildLasFormat0(2, 227, 227, pts, scale, offset), c12) == Result::Ok && c12.PointCount() == 2, "LAS 1.2 with header 227 loads two points");
  d8test::Check(c12.PointCount() == 2 && c12.PointAt(0).x == 12.0 && c12.PointAt(0).y == 22.0 && c12.PointAt(0).z == 32.0 && c12.PointAt(1).x == 9.0 && c12.PointAt(1).y == 21.5 && c12.PointAt(1).z == 30.25, "each axis uses its own scale and offset: (12, 22, 32) and (9, 21.5, 30.25)");
  dino8::kernel::PointCloud c13;
  d8test::Check(load(BuildLasFormat0(3, 235, 235, pts, scale, offset), c13) == Result::Ok && c13.PointCount() == 2, "LAS 1.3 with header 235 loads");
  dino8::kernel::PointCloud keep;
  d8test::Check(load(BuildLasFormat0(3, 235, 234, pts, scale, offset), keep) == Result::Failed, "LAS 1.3 declaring a header of 234 bytes is refused");
  d8test::Check(load(BuildLasFormat0(2, 227, 226, pts, scale, offset), keep) == Result::Failed, "LAS 1.2 declaring a header of 226 bytes is refused");
  d8test::Check(load(BuildLasFormat0(2, 235, 227, pts, scale, offset), keep) == Result::Ok && load(BuildLasFormat0(1, 227, 227, pts, scale, offset), keep) == Result::Ok && load(BuildLasFormat0(0, 227, 227, pts, scale, offset), keep) == Result::Ok, "versions 1.0, 1.1 and 1.2 load with the 227 byte minimum (a longer data offset is fine)");
}

// D8-RHINO-CENSUS-0344, the identity fields of the written header. LAS 1.2 reserves 32 bytes at offset 26 for the system identifier and 32 bytes at offset 58 for the generating software, both
// text padded with zero bytes. The writer names itself: the system identifier is "dino8" and the software "dino8-kernel"; each field holds exactly that text and then zeros up to its 32 bytes; the
// version bytes are 1 and 2 and the point format byte (offset 104) is 0 for a cloud without colours.
D8_EXTRA_TEST(Sq20R4LasWrittenHeaderNamesTheWriter) {
  dino8::kernel::PointCloud cloud;
  cloud.AppendPoint(dino8::kernel::Point3d(1, 2, 3));
  cloud.AppendPoint(dino8::kernel::Point3d(4, 5, 6));
  const std::string p = TempPath("sq20r4_hdr.las");
  d8test::Check(dino8::kernel::SaveLas(cloud, p) == Result::Ok, "SaveLas succeeds");
  const std::string b = sq8i::ReadFileBytes(p);
  std::remove(p.c_str());
  d8test::Check(b.size() >= 227 && b.compare(0, 4, "LASF") == 0 && b[24] == 1 && b[25] == 2 && b[104] == 0, "signature, version 1.2, point format 0");
  if (b.size() < 227) return;
  const std::string sys(b.begin() + 26, b.begin() + 58), soft(b.begin() + 58, b.begin() + 90);
  d8test::Check(sys == std::string("dino8") + std::string(27, '\0'), "system identifier: dino8 then zeros to 32 bytes");
  d8test::Check(soft == std::string("dino8-kernel") + std::string(20, '\0'), "generating software: dino8-kernel then zeros to 32 bytes");
}

// D8-RHINO-CENSUS-0362 (XYZ) and D8-RHINO-CENSUS-0350 (PTS), the parts the earlier tests left open. Contract of the per-point lists (documented in point_cloud.h): a list of exactly one entry per point is
// stored; any other length clears the stored list entirely (a cloud of ONE point shows it: one colour set, then an empty list, leaves no colour). 0.1 + 0.2 needs 17 significant digits to read back
// as the same double (0.30000000000000004; at 16 digits it prints 0.3, a different double), so a writer that keeps fewer digits fails the exact comparison. A six column XYZ line is x y z nx ny nz with the
// three DIFFERENT normal components 0.6, 0.8, 0.25 read as written. A write to a device that refuses every byte reports Failed (the buffer must be flushed inside the call).
D8_EXTRA_TEST(Sq20R4PointCloudListsExactDigitsAndFailedWrites) {
  dino8::kernel::PointCloud one;
  one.AppendPoint(dino8::kernel::Point3d(1, 2, 3));
  one.SetColors({ON_Color(1, 2, 3)});
  d8test::Check(one.HasColors() && one.ColorAt(0).Green() == 2, "one point, one colour: stored");
  one.SetColors({});
  d8test::Check(!one.HasColors(), "an empty colour list clears the colour of a one-point cloud");
  one.SetColors({ON_Color(1, 2, 3)});
  one.SetColors({ON_Color(4, 5, 6), ON_Color(7, 8, 9)});
  d8test::Check(!one.HasColors(), "two colours for one point clear the colours");
  one.SetNormals({dino8::kernel::Vector3d(0, 0, 1)});
  d8test::Check(one.HasNormals() && one.NormalAt(0).z == 1, "one point, one normal: stored");
  one.SetNormals({});
  d8test::Check(!one.HasNormals(), "an empty normal list clears the normal of a one-point cloud");
  one.SetNormals({dino8::kernel::Vector3d(0, 0, 1)});
  one.SetNormals({dino8::kernel::Vector3d(1, 0, 0), dino8::kernel::Vector3d(0, 1, 0)});
  d8test::Check(!one.HasNormals(), "two normals for one point clear the normals");

  const double tricky = 0.1 + 0.2, third = 1.0 / 3.0;
  dino8::kernel::PointCloud c;
  c.AppendPoint(dino8::kernel::Point3d(tricky, third, -tricky));
  c.SetColors({ON_Color(9, 8, 7)});
  const std::string px = TempPath("sq20r4_t.xyz"), pp = TempPath("sq20r4_t.pts");
  d8test::Check(c.SaveXyz(px) == Result::Ok && c.SavePts(pp) == Result::Ok, "tricky coordinates: both text writers succeed");
  dino8::kernel::PointCloud bx, bp;
  d8test::Check(dino8::kernel::PointCloud::LoadXyz(px, bx) == Result::Ok && dino8::kernel::PointCloud::LoadPts(pp, bp) == Result::Ok && bx.PointCount() == 1 && bp.PointCount() == 1, "tricky coordinates: both readers succeed");
  std::remove(px.c_str());
  std::remove(pp.c_str());
  if (bx.PointCount() == 1 && bp.PointCount() == 1) {
    d8test::Check(bx.PointAt(0).x == tricky && bx.PointAt(0).y == third && bx.PointAt(0).z == -tricky, "XYZ keeps 0.1 + 0.2 and 1/3 exactly");
    d8test::Check(bp.PointAt(0).x == tricky && bp.PointAt(0).y == third && bp.PointAt(0).z == -tricky && bp.HasColors() && bp.ColorAt(0).Red() == 9 && bp.ColorAt(0).Green() == 8 && bp.ColorAt(0).Blue() == 7, "PTS keeps 0.1 + 0.2 and 1/3 exactly, with the colour 9 8 7");
  }
  const std::string pn = TempPath("sq20r4_n.xyz");
  sq8i::WriteFileBytes(pn, "1 2 3 0.6 0.8 0.25\n4 5 6 -0.5 0.125 0.75\n");
  dino8::kernel::PointCloud nc;
  d8test::Check(dino8::kernel::PointCloud::LoadXyz(pn, nc) == Result::Ok && nc.PointCount() == 2 && nc.HasNormals(), "six columns load with normals");
  std::remove(pn.c_str());
  if (nc.PointCount() == 2 && nc.HasNormals()) {
    d8test::Check(nc.NormalAt(0).x == 0.6 && nc.NormalAt(0).y == 0.8 && nc.NormalAt(0).z == 0.25 && nc.NormalAt(1).x == -0.5 && nc.NormalAt(1).y == 0.125 && nc.NormalAt(1).z == 0.75, "the normals are the last three columns in order");
  }
  std::error_code ec;
  if (!std::filesystem::exists("/dev/full", ec)) return;
  d8test::Check(c.SaveXyz("/dev/full") == Result::Failed && c.SavePts("/dev/full") == Result::Failed, "XYZ and PTS written to a device that refuses writes: Failed");
  dino8::kernel::PointCloud many;
  for (int i = 0; i < 2000; ++i) many.AppendPoint(dino8::kernel::Point3d(i, 2 * i, 3 * i));
  d8test::Check(dino8::kernel::SaveLas(many, "/dev/full") == Result::Failed, "LAS of 2000 points written to a device that refuses writes: Failed");
}

// D8-BLENDER-CENSUS-0211 (STL import), the smallest binary file. A binary STL is 80 header bytes, a 4-byte count and 50 bytes per triangle: with count 0 the file is exactly 84 bytes and is a valid
// EMPTY solid. The header is free text, so it may hold anything: here the line "vertex oops" (which an ASCII reader would reject as a malformed vertex); read as binary the file loads with no
// faces. A binary file of one triangle whose header starts with "solid" is binary too (its size is 84 + 50), and loads as that triangle: (0,0,0) (1,0,0) (0,1,0).
D8_EXTRA_TEST(Sq20R4StlImportReadsAnEmptyBinaryFileWhoseHeaderLooksLikeText) {
  std::string header = "vertex oops\n";
  header.resize(80, ' ');
  std::string bytes = header + std::string(4, '\0');
  const std::string p0 = TempPath("sq20r4_empty_bin.stl");
  sq8i::WriteFileBytes(p0, bytes);
  Mesh m;
  d8test::Check(bytes.size() == 84 && Mesh::LoadStl(p0, m) == Result::Ok && m.raw().m_F.Count() == 0, "an 84 byte binary STL with count 0 loads as an empty mesh");
  std::remove(p0.c_str());
  auto put_f = [&](std::string& s, float f) {
    char b[4];
    std::memcpy(b, &f, 4);
    s.append(b, 4);
  };
  std::string one = std::string("solid pretend binary") + std::string(60, ' ');
  one += std::string("\x01\x00\x00\x00", 4);
  for (float f : {0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 1.f, 0.f}) put_f(one, f);
  one += std::string(2, '\0');
  const std::string p1 = TempPath("sq20r4_one_bin.stl");
  sq8i::WriteFileBytes(p1, one);
  Mesh t;
  const bool ok = one.size() == 134 && Mesh::LoadStl(p1, t) == Result::Ok && t.raw().m_F.Count() == 1 && t.raw().m_V.Count() == 3;
  std::remove(p1.c_str());
  d8test::Check(ok, "a binary STL whose header starts with solid and holds one triangle loads as that triangle");
  if (ok) {
    const ON_3fPoint& b = t.raw().m_V[1];
    const ON_3fPoint& c = t.raw().m_V[2];
    d8test::Check(b.x == 1.f && b.y == 0.f && c.x == 0.f && c.y == 1.f && c.z == 0.f, "its vertices are (0,0,0) (1,0,0) (0,1,0)");
  }
}

// D8-RHINO-CENSUS-0344 (LAS), the written header and wide coordinates. From the public LAS 1.2 layout: the number of point records is the unsigned 32-bit value at byte 107, the number of
// points by return (first return) at 111, the scale factors are doubles at 131, 139, 147, the offsets doubles at 155, 163, 171, and the extents at 179 (max X), 187 (min X), 195 (max Y), 203 (min Y),
// 211 (max Z), 219 (min Z). The writer offsets each axis by its minimum and the integer is round((c - min) / 0.001). Cloud: P0 (20005.001, 3, 7.25) and P1 (5, 0.5, 0.1): min (5, 0.5, 0.1);
// P0 is (20005.001 - 5) / 0.001 = 20000001 = 0x01312D01, (3 - 0.5) / 0.001 = 2500 and (7.25 - 0.1) / 0.001 = 7150; that integer needs all FOUR bytes (a three byte write would read back 0x00312D01 = 3223809) and its low byte 1 differs from the zero bytes around it;
// P1 is the minimum on every axis: (0, 0, 0). The records start at byte 227 and are 20 bytes each. A signature that differs from LASF only in its fourth byte is no LAS file.
D8_EXTRA_TEST(Sq20R4LasWritesWideCoordinatesReturnCountsAndExtents) {
  dino8::kernel::PointCloud cloud;
  cloud.AppendPoint(dino8::kernel::Point3d(20005.001, 3, 7.25));
  cloud.AppendPoint(dino8::kernel::Point3d(5, 0.5, 0.1));
  const std::string p = TempPath("sq20r4_wide.las");
  d8test::Check(dino8::kernel::SaveLas(cloud, p) == Result::Ok, "wide cloud: SaveLas succeeds");
  const std::string b = sq8i::ReadFileBytes(p);
  d8test::Check(b.size() == 227 + 2 * 20, "wide cloud: a 227 byte header and two 20 byte records");
  if (b.size() == 227 + 2 * 20) {
    const auto u32 = [&](size_t at) {
      uint32_t v = 0;
      for (int i = 3; i >= 0; --i) v = (v << 8) | static_cast<unsigned char>(b[at + static_cast<size_t>(i)]);
      return v;
    };
    const auto f64 = [&](size_t at) {
      uint64_t u = 0;
      for (int i = 7; i >= 0; --i) u = (u << 8) | static_cast<unsigned char>(b[at + static_cast<size_t>(i)]);
      double v;
      std::memcpy(&v, &u, 8);
      return v;
    };
    d8test::Check(u32(107) == 2 && u32(111) == 2 && u32(115) == 0 && u32(119) == 0, "number of point records 2; number by first return 2, by the second and third 0");
    d8test::Check(f64(131) == 0.001 && f64(139) == 0.001 && f64(147) == 0.001 && f64(155) == 5.0 && f64(163) == 0.5 && f64(171) == 0.1, "scale 0.001 on each axis; offsets are the minima 5, 0.5, 0.1");
    d8test::Check(u32(227) == 20000001u && u32(231) == 2500u && u32(235) == 7150u && u32(247) == 0u && u32(251) == 0u && u32(255) == 0u, "P0 is (20000001, 2500, 7150) in four full bytes, P1 is (0, 0, 0)");
    d8test::Check(NearD(f64(179), 20005.001, 1e-9) && NearD(f64(187), 5.0, 1e-9) && NearD(f64(195), 3.0, 1e-9) && NearD(f64(203), 0.5, 1e-9) && NearD(f64(211), 7.25, 1e-9) && NearD(f64(219), 0.1, 1e-9),
                  "extents: max X 20005.001, min X 5, max Y 3, min Y 0.5, max Z 7.25, min Z 0.1");
  }
  std::string bytes = b;
  const std::string good = TempPath("sq20r4_sig_ok.las"), bad = TempPath("sq20r4_sig_bad.las");
  sq8i::WriteFileBytes(good, bytes);
  if (bytes.size() > 3) bytes[3] = 'X';
  sq8i::WriteFileBytes(bad, bytes);
  dino8::kernel::PointCloud a, c;
  const bool good_ok = dino8::kernel::LoadLas(good, a) == Result::Ok && a.PointCount() == 2;
  const bool bad_refused = dino8::kernel::LoadLas(bad, c) == Result::Failed && c.PointCount() == 0;
  std::remove(p.c_str());
  std::remove(good.c_str());
  std::remove(bad.c_str());
  d8test::Check(good_ok && bad_refused, "the written file loads; the same bytes with the signature LASX are refused");
}

// D8-BLENDER-CENSUS-0213 (STL export), nine digits and the first vertex. (1) A single-precision float needs up to nine significant digits: the floats near 0.1084 are 2^-27 = 7.45e-9 apart, finer than
// the 1e-8 step of an eight digit decimal in that range, so for such a value only the nine digit decimal reads back as the same float. A decimal-to-float conversion done outside the writer shows
// that 0.108362705, 0.106679775 and 0.110155836 each need all nine digits; the writer must print them in full: "vertex 0.108362705 0.106679775 0.110155836". (2) A non-finite coordinate in the
// FIRST vertex (index 0) is refused like any other: nothing is written.
D8_EXTRA_TEST(Sq20R4StlAsciiKeepsNineDigitsAndRefusesANonFiniteFirstVertex) {
  const Mesh m = MakeMesh({{0.108362705, 0.106679775, 0.110155836}, {1, 0, 0}, {0, 1, 0}}, {{0, 1, 2}});
  const std::string p = TempPath("sq20r4_nine.stl");
  d8test::Check(m.SaveStl(p) == Result::Ok, "nine digit floats: SaveStl succeeds");
  const std::string text = sq8i::ReadFileBytes(p);
  std::remove(p.c_str());
  d8test::Check(text.find("vertex 0.108362705 0.106679775 0.110155836\n") != std::string::npos, "the vertex is written with all nine significant digits");
  const double nan = std::nan("");
  const double inf = std::numeric_limits<double>::infinity();
  const double firsts[3][3] = {{nan, 0, 0}, {0, inf, 0}, {0, 0, -inf}};
  bool refused = true;
  for (const auto& f : firsts) {
    const Mesh bad = MakeMesh({{f[0], f[1], f[2]}, {1, 0, 0}, {0, 1, 0}}, {{0, 1, 2}});
    const std::string pa = TempPath("sq20r4_nonfinite_a.stl"), pb = TempPath("sq20r4_nonfinite_b.stl");
    std::remove(pa.c_str());
    std::remove(pb.c_str());
    refused = refused && bad.SaveStl(pa) == Result::Failed && bad.SaveStlBinary(pb) == Result::Failed && !std::filesystem::exists(pa) && !std::filesystem::exists(pb);
    std::remove(pa.c_str());
    std::remove(pb.c_str());
  }
  d8test::Check(refused, "a NaN or infinite coordinate in vertex 0 is refused by both STL writers and no file appears");
}
