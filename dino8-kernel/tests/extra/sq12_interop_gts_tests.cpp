// SQ12 interop squad: GNU Triangulated Surface (GTS) ASCII export and import of the kernel mesh (Mesh::SaveGts, Mesh::LoadGts).
//
// Row D8-RHINO-CENSUS-0338 (GTS file format, GNU triangulated surface) -> Sq12InteropGtsWriteDecoded, Sq12InteropGtsReadForms, Sq12InteropGtsRefusals
//
// ORACLE. The GTS ASCII format (GNU Triangulated Surface library, gts_surface_write / gts_surface_read): line 1 `nv ne nf` (the library appends the class
// names GtsSurface GtsFace GtsEdge GtsVertex, which readers ignore); then nv lines `x y z`; then ne lines `v1 v2`, the 1-based vertex numbers of an edge;
// then nf lines `e1 e2 e3`, the 1-based edge numbers of a triangle. A triangle is the cycle of its three edges: e1 = v1v2, e2 = v2v3, e3 = v3v1 (the vertex
// that e1 and e2 share is v2, the far end of e1 is v1, the far end of e2 is v3), whatever direction each edge is stored in; every edge appears once; a
// closed orientable triangulated surface has V - E + F = 2 (sphere) and each edge in exactly two triangles. The file written by the kernel is read by a
// plain line scanner in this file (it never calls Mesh::LoadGts) and the reader is fed files written by hand below. Hand-worked tetrahedron: vertices
// p1 (0,0,0), p2 (1,0,0), p3 (0,1,0), p4 (0,0,1); outward counter-clockwise faces (1,3,2), (1,2,4), (1,4,3), (2,3,4) (cross products (0,0,-1), (0,-1,0),
// (-1,0,0), (1,1,1)); edges 1-2 2-3 3-1 1-4 4-2 3-4 are all six, V - E + F = 4 - 6 + 4 = 2. The awkward mesh of the DXF tests (quad + two triangles on 6
// vertices) has the four triangles (0,1,2) (0,2,3) (1,4,2) (3,2,5) and the nine different edges 01 12 02 23 03 14 24 25 35.
//
// Clauses:
//  w1 the first line is `nv ne nf` with nv the vertex count, nf the triangle count (a quad is the two triangles (a,b,c), (a,c,d)) and ne the number of
//     different edges (tetrahedron 4 6 4; awkward mesh 6 9 4);
//  w2 then exactly nv vertex lines, ne edge lines, nf face lines and nothing else; each coordinate text reads back as exactly the stored float;
//  w3 edge lines name two different vertices in 1..nv and no vertex pair is written twice (in either direction);
//  w4 each face line names three edges in 1..ne forming a triangle whose vertices, as the cycle defines them, are the face's corners in the face's order
//     (winding kept), for every face of both meshes;
//  w5 the tetrahedron has V - E + F = 2 and each edge in exactly two faces (the tables are consistent);
//  w6 an empty mesh is the single line `0 0 0`; it loads back as an empty mesh;
//  w7 refusals on write: a face that repeats a vertex, a vertex that is not finite, an unwritable path;
//  w8 reading the written file gives the same vertex floats and the same triangles (a quad as its two);
//  r1 the hand-written tetrahedron with edges stored in mixed directions loads as the faces (0,2,1) (0,1,3) (0,3,2) (1,2,3) (0-based) and its volume is
//     1/6 with outward normals (the winding came from the cycle, not from the stored edge directions);
//  r2 comments, blank lines, CRLF, tabs, the library's class names after the counts, extra words after the numbers of a line, exponent numbers and junk
//     after the last face line are accepted;
//  r3 `0 0 0` loads as an empty mesh;
//  f1 refusals (the load fails, each with the accepted file as negative control): empty file, only comments, a header with two counts, a negative or a
//     non-integer count, counts that the lines cannot hold, a vertex line with two numbers, a vertex that is nan, inf or beyond float, an edge vertex 0 or
//     nv + 1, an edge from a vertex to itself, a face edge 0 or ne + 1, a face with two numbers, a face whose first two edges share no vertex, a face
//     whose third edge does not close it, a face that names one edge twice, a missing file.
// ============================================================================================================================================
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "sq8_interop_helpers.h"
#include "test_registry.h"

namespace {

using dino8::kernel::Mesh;
using dino8::kernel::Result;
using sq8i::MakeMesh;
using sq8i::TempPath;

using Tri = std::array<int, 3>;

Mesh Tetra() { return MakeMesh({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {{0, 2, 1}, {0, 1, 3}, {0, 3, 2}, {1, 2, 3}}); }
Mesh MeshD() {
  return MakeMesh({{1234.5678, -0.000123456, 98765.4321}, {4, 0, 0}, {4, 2, 1e-7}, {0, 2, 0}, {0, 0, 3}, {-7.25, 3.5, 2}}, {{0, 1, 2, 3}, {1, 4, 2}, {3, 2, 5}});
}

struct Gts {
  bool ok = false;
  int nv = 0, ne = 0, nf = 0;
  std::vector<std::array<float, 3>> v;
  std::vector<std::array<int, 2>> e;  // 1-based
  std::vector<std::array<int, 3>> f;  // 1-based edge numbers
  size_t extra_lines = 0;
};

Gts Scan(const std::string& text) {
  Gts g;
  const std::vector<std::string> lines = sq8i::SplitLines(text);
  if (lines.empty()) return g;
  const std::vector<std::string> h = sq8i::Tokens(lines[0]);
  if (h.size() != 3) return g;
  g.nv = std::atoi(h[0].c_str());
  g.ne = std::atoi(h[1].c_str());
  g.nf = std::atoi(h[2].c_str());
  size_t at = 1;
  for (int i = 0; i < g.nv; ++i, ++at) {
    if (at >= lines.size()) return g;
    const std::vector<std::string> t = sq8i::Tokens(lines[at]);
    if (t.size() != 3) return g;
    g.v.push_back({std::strtof(t[0].c_str(), nullptr), std::strtof(t[1].c_str(), nullptr), std::strtof(t[2].c_str(), nullptr)});
  }
  for (int i = 0; i < g.ne; ++i, ++at) {
    if (at >= lines.size()) return g;
    const std::vector<std::string> t = sq8i::Tokens(lines[at]);
    if (t.size() != 2) return g;
    g.e.push_back({std::atoi(t[0].c_str()), std::atoi(t[1].c_str())});
  }
  for (int i = 0; i < g.nf; ++i, ++at) {
    if (at >= lines.size()) return g;
    const std::vector<std::string> t = sq8i::Tokens(lines[at]);
    if (t.size() != 3) return g;
    g.f.push_back({std::atoi(t[0].c_str()), std::atoi(t[1].c_str()), std::atoi(t[2].c_str())});
  }
  g.extra_lines = lines.size() - at;
  g.ok = true;
  return g;
}

// The corners (0-based) of face i by the cycle definition: v2 is the vertex shared by e1 and e2, v1 the far end of e1, v3 the far end of e2.
bool Corners(const Gts& g, int i, Tri& out) {
  const auto& f = g.f[i];
  const std::array<int, 2> e1 = g.e[f[0] - 1], e2 = g.e[f[1] - 1], e3 = g.e[f[2] - 1];
  int shared = -1;
  for (int a : e1)
    for (int b : e2)
      if (a == b) shared = a;
  if (shared < 0) return false;
  const int v1 = e1[0] == shared ? e1[1] : e1[0];
  const int v3 = e2[0] == shared ? e2[1] : e2[0];
  const bool closes = (e3[0] == v3 && e3[1] == v1) || (e3[0] == v1 && e3[1] == v3);
  if (!closes) return false;
  out = {v1 - 1, shared - 1, v3 - 1};
  return true;
}

std::string Written(const Mesh& m, Result& r) {
  const std::string path = TempPath("sq12_gts_out.gts");
  r = m.SaveGts(path);
  const std::string text = sq8i::ReadFileBytes(path);
  std::remove(path.c_str());
  return text;
}

Result Load(const std::string& text, Mesh& out) {
  const std::string path = TempPath("sq12_gts_in.gts");
  sq8i::WriteFileBytes(path, text);
  const Result r = Mesh::LoadGts(path, out);
  std::remove(path.c_str());
  return r;
}

// Hand-written tetrahedron, edges in mixed directions (1-2, 3-1, 2-3, 1-4, 4-2, 3-4), faces as worked out in the header comment.
const char* kTetra =
    "4 6 4\n0 0 0\n1 0 0\n0 1 0\n0 0 1\n1 2\n3 1\n2 3\n1 4\n4 2\n3 4\n2 3 1\n1 5 4\n4 6 2\n3 6 5\n";

bool SameFaces(const Mesh& m, const std::vector<Tri>& want) {
  if (m.raw().m_F.Count() != static_cast<int>(want.size())) return false;
  for (size_t i = 0; i < want.size(); ++i) {
    const ON_MeshFace& f = m.raw().m_F[static_cast<int>(i)];
    if (f.IsQuad() || f.vi[0] != want[i][0] || f.vi[1] != want[i][1] || f.vi[2] != want[i][2]) return false;
  }
  return true;
}

}  // namespace

D8_EXTRA_TEST(Sq12InteropGtsWriteDecoded) {
  Result r = Result::Failed;
  const Mesh t = Tetra();
  const std::string tt = Written(t, r);
  d8test::Check(r == Result::Ok, "gts: the tetrahedron is written");
  const Gts g = Scan(tt);
  d8test::Check(g.ok && g.extra_lines == 0, "gts w2: nv vertex lines, ne edge lines and nf face lines and nothing else");
  d8test::Check(g.nv == 4 && g.ne == 6 && g.nf == 4, "gts w1: the tetrahedron header is 4 6 4");
  bool vsame = g.v.size() == 4;
  for (int i = 0; vsame && i < 4; ++i) vsame = g.v[i][0] == t.raw().m_V[i].x && g.v[i][1] == t.raw().m_V[i].y && g.v[i][2] == t.raw().m_V[i].z;
  d8test::Check(vsame, "gts w2: the tetrahedron coordinates read back exactly");
  // w3
  std::set<std::pair<int, int>> seen;
  bool ebad = false;
  for (const auto& e : g.e) {
    ebad = ebad || e[0] < 1 || e[0] > g.nv || e[1] < 1 || e[1] > g.nv || e[0] == e[1];
    ebad = ebad || !seen.insert({std::min(e[0], e[1]), std::max(e[0], e[1])}).second;
  }
  d8test::Check(!ebad && seen.size() == 6, "gts w3: six different edges between two different vertices in 1..4, none repeated in either direction");
  // w4, w5
  const std::vector<Tri> want = {{0, 2, 1}, {0, 1, 3}, {0, 3, 2}, {1, 2, 3}};
  bool fok = g.f.size() == 4;
  for (int i = 0; fok && i < 4; ++i) {
    Tri c;
    fok = g.f[i][0] >= 1 && g.f[i][0] <= 6 && g.f[i][1] >= 1 && g.f[i][1] <= 6 && g.f[i][2] >= 1 && g.f[i][2] <= 6 && Corners(g, i, c) && c == want[i];
  }
  d8test::Check(fok, "gts w4: every face line is the cycle of its three edges and its corners are the tetrahedron's faces in order, winding kept");
  std::map<int, int> use;
  for (const auto& f : g.f)
    for (int k : f) ++use[k];
  bool two = use.size() == 6;
  for (const auto& kv : use) two = two && kv.second == 2;
  d8test::Check(g.nv - g.ne + g.nf == 2 && two, "gts w5: V - E + F = 2 and each of the six edges is used by exactly two faces");

  // The awkward mesh.
  const Mesh d = MeshD();
  const std::string td = Written(d, r);
  const Gts gd = Scan(td);
  d8test::Check(r == Result::Ok && gd.ok && gd.nv == 6 && gd.ne == 9 && gd.nf == 4 && gd.extra_lines == 0, "gts w1: the quad + two triangles mesh is 6 9 4");
  bool dsame = gd.v.size() == 6;
  for (int i = 0; dsame && i < 6; ++i) dsame = gd.v[i][0] == d.raw().m_V[i].x && gd.v[i][1] == d.raw().m_V[i].y && gd.v[i][2] == d.raw().m_V[i].z;
  d8test::Check(dsame, "gts w2: awkward floats (1234.5678, -0.000123456, 98765.4321, 1e-7) read back exactly");
  d8test::Check(std::strtof("1234.57", nullptr) != 1234.5678f, "gts: (oracle) six significant digits would not reproduce 1234.5678");
  const std::vector<Tri> wantd = {{0, 1, 2}, {0, 2, 3}, {1, 4, 2}, {3, 2, 5}};
  bool dok = gd.f.size() == 4;
  for (int i = 0; dok && i < 4; ++i) {
    Tri c;
    dok = Corners(gd, i, c) && c == wantd[i];
  }
  d8test::Check(dok, "gts w4: the quad (0,1,2,3) is the triangles (0,1,2) and (0,2,3); the other faces keep their corners");
  std::set<std::pair<int, int>> sd;
  bool dedge = true;
  for (const auto& e : gd.e) dedge = dedge && e[0] != e[1] && sd.insert({std::min(e[0], e[1]), std::max(e[0], e[1])}).second;
  const std::set<std::pair<int, int>> wanted = {{1, 2}, {2, 3}, {1, 3}, {3, 4}, {1, 4}, {2, 5}, {3, 5}, {3, 6}, {4, 6}};
  d8test::Check(dedge && sd == wanted, "gts w3: the nine edges are 01 12 02 23 03 14 24 25 35 (1-based pairs written)");

  // w6
  Mesh empty;
  const std::string te = Written(empty, r);
  d8test::Check(r == Result::Ok && (te == "0 0 0\n" || te == "0 0 0"), "gts w6: an empty mesh is the single line 0 0 0");
  Mesh eb;
  d8test::Check(Load(te, eb) == Result::Ok && eb.raw().m_V.Count() == 0 && eb.raw().m_F.Count() == 0, "gts w6: it loads as an empty mesh");

  // w7
  Mesh degenerate = MakeMesh({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}, {{0, 1, 1}});
  Written(degenerate, r);
  d8test::Check(r == Result::Failed, "gts w7: a face that repeats a vertex is refused");
  Mesh nonfinite = MakeMesh({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}, {{0, 1, 2}});
  nonfinite.raw().m_V[1].x = std::numeric_limits<float>::infinity();
  Written(nonfinite, r);
  d8test::Check(r == Result::Failed, "gts w7: a vertex that is not finite is refused");
  Mesh fine = MakeMesh({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}, {{0, 1, 2}});
  Written(fine, r);
  d8test::Check(r == Result::Ok, "gts w7: the same mesh with finite vertices is written (negative control)");
  d8test::Check(t.SaveGts((std::filesystem::temp_directory_path() / "d8_no_such_dir_sq12" / "x.gts").string()) == Result::Failed, "gts w7: an unwritable path fails");

  // w8
  Mesh rt;
  d8test::Check(Load(td, rt) == Result::Ok && rt.raw().m_V.Count() == 6 && SameFaces(rt, wantd), "gts w8: the awkward mesh reads back as its six vertices and four triangles");
  bool rsame = rt.raw().m_V.Count() == 6;
  for (int i = 0; rsame && i < 6; ++i) rsame = rt.raw().m_V[i].x == d.raw().m_V[i].x && rt.raw().m_V[i].y == d.raw().m_V[i].y && rt.raw().m_V[i].z == d.raw().m_V[i].z;
  d8test::Check(rsame, "gts w8: the vertex floats are the same after the round trip");
  Mesh rt2;
  d8test::Check(Load(tt, rt2) == Result::Ok && SameFaces(rt2, want), "gts w8: the tetrahedron reads back with its four faces");
}

D8_EXTRA_TEST(Sq12InteropGtsReadForms) {
  Mesh m;
  d8test::Check(Load(kTetra, m) == Result::Ok, "gts r1: the hand-written tetrahedron with mixed edge directions loads");
  d8test::Check(m.raw().m_V.Count() == 4 && SameFaces(m, {{0, 2, 1}, {0, 1, 3}, {0, 3, 2}, {1, 2, 3}}), "gts r1: its faces are (0,2,1) (0,1,3) (0,3,2) (1,2,3)");
  // Signed volume by the divergence theorem: sum over faces of p0 . (p1 x p2) / 6 = +1/6 for outward windings.
  double vol = 0;
  for (int i = 0; i < m.raw().m_F.Count(); ++i) {
    const ON_3fPoint &a = m.raw().m_V[m.raw().m_F[i].vi[0]], &b = m.raw().m_V[m.raw().m_F[i].vi[1]], &c = m.raw().m_V[m.raw().m_F[i].vi[2]];
    vol += a.x * (b.y * c.z - b.z * c.y) - a.y * (b.x * c.z - b.z * c.x) + a.z * (b.x * c.y - b.y * c.x);
  }
  vol /= 6.0;
  d8test::Check(std::fabs(vol - 1.0 / 6.0) < 1e-6, "gts r1: the loaded tetrahedron has the signed volume +1/6 (outward windings)");

  // r2: forms.
  const std::string forms =
      "# a comment first\r\n\r\n4\t6 4 GtsSurface GtsFace GtsEdge GtsVertex\r\n# vertices\r\n0 0 0\r\n1.0E+0\t0 0 {x}\r\n0 1e0 0 extra words\r\n\r\n0 0 1\r\n"
      "1 2\r\n3 1\r\n2 3\r\n1 4 {attr}\r\n4 2\r\n3 4\r\n# faces\r\n2 3 1\r\n1 5 4\r\n4 6 2\r\n3 6 5 {a}\r\nthis line follows the last face and is ignored\r\n";
  Mesh f;
  d8test::Check(Load(forms, f) == Result::Ok, "gts r2: comments, blank lines, CRLF, tabs, class names, extra words and trailing text are accepted");
  d8test::Check(f.raw().m_V.Count() == 4 && f.raw().m_V[1].x == 1.0f && f.raw().m_V[2].y == 1.0f && SameFaces(f, {{0, 2, 1}, {0, 1, 3}, {0, 3, 2}, {1, 2, 3}}),
                "gts r2: it has the same four vertices (1E+0 is 1) and faces as the plain file");
  Mesh e;
  d8test::Check(Load("0 0 0\n", e) == Result::Ok && e.raw().m_V.Count() == 0 && e.raw().m_F.Count() == 0, "gts r3: 0 0 0 loads as an empty mesh");
  Mesh vertices_only;
  d8test::Check(Load("2 0 0\n1 2 3\n4 5 6\n", vertices_only) == Result::Ok && vertices_only.raw().m_V.Count() == 2 && vertices_only.raw().m_F.Count() == 0, "gts r3: vertices without edges or faces load");
}

D8_EXTRA_TEST(Sq12InteropGtsRefusals) {
  auto bad = [&](const std::string& text, const char* what) {
    Mesh x;
    d8test::Check(Load(text, x) == Result::Failed, what);
  };
  auto good = [&](const std::string& text, const char* what) {
    Mesh x;
    d8test::Check(Load(text, x) == Result::Ok, what);
  };
  good(kTetra, "gts f1: the plain tetrahedron is accepted (negative control for every refusal)");
  bad("", "gts f1: an empty file is refused");
  bad("# only a comment\n# and another\n", "gts f1: only comments are refused");
  bad("4 6\n0 0 0\n1 0 0\n0 1 0\n0 0 1\n", "gts f1: a header with two counts is refused");
  bad("-4 6 4\n", "gts f1: a negative vertex count is refused");
  bad("4 -6 4\n0 0 0\n1 0 0\n0 1 0\n0 0 1\n", "gts f1: a negative edge count is refused");
  bad("4 6 -4\n0 0 0\n1 0 0\n0 1 0\n0 0 1\n1 2\n3 1\n2 3\n1 4\n4 2\n3 4\n", "gts f1: a negative face count is refused");
  bad("4.5 6 4\n0 0 0\n1 0 0\n0 1 0\n0 0 1\n", "gts f1: a count that is not an integer is refused");
  bad("1000000 0 0\n0 0 0\n", "gts f1: a vertex count that the lines cannot hold is refused");
  bad("4 6 4\n0 0 0\n1 0 0\n0 1 0\n0 0 1\n1 2\n3 1\n2 3\n1 4\n4 2\n3 4\n2 3 1\n1 5 4\n4 6 2\n", "gts f1: a file one face line short is refused");
  const std::string head = "4 6 4\n0 0 0\n1 0 0\n0 1 0\n0 0 1\n";
  const std::string edges = "1 2\n3 1\n2 3\n1 4\n4 2\n3 4\n";
  const std::string faces = "2 3 1\n1 5 4\n4 6 2\n3 6 5\n";
  bad("4 6 4\n0 0 0\n1 0\n0 1 0\n0 0 1\n" + edges + faces, "gts f1: a vertex line with two numbers is refused");
  bad("4 6 4\n0 0 0\nnan 0 0\n0 1 0\n0 0 1\n" + edges + faces, "gts f1: a nan coordinate is refused");
  bad("4 6 4\n0 0 0\ninf 0 0\n0 1 0\n0 0 1\n" + edges + faces, "gts f1: an inf coordinate is refused");
  bad("4 6 4\n0 0 0\n1e39 0 0\n0 1 0\n0 0 1\n" + edges + faces, "gts f1: a coordinate beyond the float range is refused");
  bad("4 6 4\n0 0 0\nx 0 0\n0 1 0\n0 0 1\n" + edges + faces, "gts f1: a coordinate that is not a number is refused");
  bad(head + "0 2\n3 1\n2 3\n1 4\n4 2\n3 4\n" + faces, "gts f1: an edge vertex 0 is refused");
  bad(head + "1 5\n3 1\n2 3\n1 4\n4 2\n3 4\n" + faces, "gts f1: an edge vertex nv + 1 is refused");
  bad(head + "2 2\n3 1\n2 3\n1 4\n4 2\n3 4\n" + faces, "gts f1: an edge from a vertex to itself is refused");
  bad(head + edges + "0 3 1\n1 5 4\n4 6 2\n3 6 5\n", "gts f1: a face edge 0 is refused");
  bad(head + edges + "2 3 1\n1 5 4\n4 6 2\n3 6 7\n", "gts f1: a face edge ne + 1 is refused");
  good(head + edges + "2 3 1\n1 5 4\n4 6 2\n3 6 5\n", "gts f1: face edges up to ne are accepted (negative control)");
  bad(head + edges + "2 3\n1 5 4\n4 6 2\n3 6 5\n", "gts f1: a face with two numbers is refused");
  bad(head + edges + "1 6 1\n1 5 4\n4 6 2\n3 6 5\n", "gts f1: a face whose first two edges (1-2, 3-4) share no vertex is refused");
  bad(head + edges + "2 3 4\n1 5 4\n4 6 2\n3 6 5\n", "gts f1: a face whose third edge (1-4) does not close the triangle 3-1, 2-3 is refused");
  bad(head + edges + "2 2 1\n1 5 4\n4 6 2\n3 6 5\n", "gts f1: a face that names one edge twice is refused");
  { Mesh x; d8test::Check(Mesh::LoadGts((std::filesystem::temp_directory_path() / "d8_missing_sq12.gts").string(), x) == Result::Failed, "gts f1: a missing file fails"); }
}
