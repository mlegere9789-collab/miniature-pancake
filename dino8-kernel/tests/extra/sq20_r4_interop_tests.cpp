// SQ20 r4 test repair, interop rows. Expected values are derived by hand in the comments from the public file-format descriptions and from vector algebra; none comes from an
// output of the code under test.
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
