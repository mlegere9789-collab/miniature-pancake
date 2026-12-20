// SQ10 interop squad: USD text (.usda) export and import of the kernel mesh (Mesh::SaveUsda, Mesh::LoadUsda).
//
// Row D8-RHINO-CENSUS-0364 (USD file format) -> Sq10InteropUsdWriteDecoded, Sq10InteropUsdReadFileForms, Sq10InteropUsdRefusals
//
// ORACLE. The USD text file format (OpenUSD "usda"): the file starts with the line `#usda 1.0`; `#` starts a comment that runs to the end of the line;
// a prim is `def <Type> "<name>" { ... }` and prims nest; a mesh prim holds the attributes `point3f[] points = [(x, y, z), ...]`,
// `int[] faceVertexCounts = [...]` and `int[] faceVertexIndices = [...]`: face i uses faceVertexCounts[i] consecutive entries of the flat 0-based
// faceVertexIndices list, in order; list syntax allows any white space (including line ends) between elements and a trailing comma; attribute
// names are whole identifiers (a name containing a namespace colon, such as primvars:points, is another attribute); string literals and
// comments may contain any text. Writer output is decoded by the scanner in this file (it never calls Mesh::LoadUsda); the reader is fed files
// assembled in this file. Expected numbers are worked out in the comments.
//
// Clauses (w = write, r = read):
//  w1 the first line is exactly `#usda 1.0`; exactly one `def Mesh` prim with the three attributes, typed point3f[] / int[] / int[];
//  w2 `points` holds one `(x, y, z)` tuple per vertex and each coordinate reads back as the very same float (9 significant digits);
//  w3 faceVertexCounts is 4 for a quad face and 3 for a triangle; faceVertexIndices lists the corners of every face in order, 0-based, its length is
//     the sum of the counts and every index is below the vertex count;
//  w4 an empty mesh is written as a prim with three empty arrays and reads back empty;
//  w5 the file written to an unwritable path is refused;
//  r1 files in the form other tools write are read (also after a UTF-8 byte order mark): layer metadata block, nested prims with metadata, comments, tabs, CRLF line ends, arrays over several
//     lines with trailing commas, other attributes (normals with their own `[...]` and metadata, primvars, strings) before or after the three;
//  r2 a quad face is kept as one quad, a pentagon becomes 3 triangles whose areas add up to the pentagon's area (shoelace 21), no vertex added;
//  r3 an attribute name only counts as a whole identifier: `primvars:points` and the word `points` inside a comment or a string are not the points;
//  r4 numbers may be written in exponent form;
//  r5 refusals (each leaves nothing partially trusted): empty file, no `#usda` line first, `#usdx`, a comment before the header, a missing attribute
//     (each of the three), an attribute without `=`, points whose tuple has 2 or 4 numbers, a non-number, counts that add to more or less than the index list, a count below 3, a
//     negative index, an index equal to the vertex count, an unterminated `[`, an attribute that exists only inside a comment, a missing file.
// ============================================================================================================================================
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <cstdlib>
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

// Face corners of mesh face fi as vertex indices.
std::vector<int> Corners(const Mesh& m, int fi) {
  const ON_MeshFace& f = m.raw().m_F[fi];
  std::vector<int> c = {f.vi[0], f.vi[1], f.vi[2]};
  if (f.IsQuad()) c.push_back(f.vi[3]);
  return c;
}

// --- the independent usda scanner for the writer's output ---
struct Usd {
  bool header = false;
  int mesh_defs = 0;
  std::string points_type, counts_type, indices_type;  // "point3f[]", "int[]"
  std::vector<std::string> point_tokens;               // every number token inside the tuples, in order
  int tuples = 0;                                      // number of (...) groups
  bool tuples_have_three = true;
  std::vector<int> counts, indices;
  bool ok = false;
};

// The text of the `[...]` of the line that declares `<type> <name> = [`; empty if absent.
bool ArrayOf(const std::string& text, const std::string& decl, std::string& type_out, std::string& content) {
  const size_t p = text.find(decl);
  if (p == std::string::npos) return false;
  size_t t = p;
  while (t > 0 && text[t - 1] == ' ') --t;
  size_t b = t;
  while (b > 0 && text[b - 1] != ' ' && text[b - 1] != '\n') --b;
  type_out = text.substr(b, t - b);
  const size_t open = text.find('[', p + decl.size());
  const size_t close = text.find(']', open);
  if (open == std::string::npos || close == std::string::npos) return false;
  content = text.substr(open + 1, close - open - 1);
  return true;
}

Usd ScanUsd(const std::string& text) {
  Usd u;
  u.header = text.compare(0, 9, "#usda 1.0") == 0 && text.size() > 9 && text[9] == '\n';
  for (size_t p = text.find("def Mesh"); p != std::string::npos; p = text.find("def Mesh", p + 1)) ++u.mesh_defs;
  std::string pts, cnt, idx;
  const bool a = ArrayOf(text, "points =", u.points_type, pts);
  const bool b = ArrayOf(text, "faceVertexCounts =", u.counts_type, cnt);
  const bool c = ArrayOf(text, "faceVertexIndices =", u.indices_type, idx);
  if (!a || !b || !c) return u;
  // tuples
  for (size_t p = 0; (p = pts.find('(', p)) != std::string::npos;) {
    const size_t q = pts.find(')', p);
    if (q == std::string::npos) return u;
    std::string inner = pts.substr(p + 1, q - p - 1);
    std::vector<std::string> toks;
    std::string cur;
    for (char ch : inner) {
      if (ch == ',' || ch == ' ') {
        if (!cur.empty()) toks.push_back(cur);
        cur.clear();
      } else {
        cur.push_back(ch);
      }
    }
    if (!cur.empty()) toks.push_back(cur);
    if (toks.size() != 3) u.tuples_have_three = false;
    for (const std::string& t : toks) u.point_tokens.push_back(t);
    ++u.tuples;
    p = q + 1;
  }
  auto ints = [](const std::string& s, std::vector<int>& out) {
    std::string cur;
    for (char ch : s + ",") {
      if (ch == ',' || ch == ' ') {
        if (!cur.empty()) out.push_back(std::atoi(cur.c_str()));
        cur.clear();
      } else {
        cur.push_back(ch);
      }
    }
  };
  ints(cnt, u.counts);
  ints(idx, u.indices);
  u.ok = true;
  return u;
}

std::string Write(const std::string& leaf, const std::string& text) {
  const std::string path = TempPath(leaf);
  sq8i::WriteFileBytes(path, text);
  return path;
}

bool LoadFrom(const std::string& text, Mesh& out) {
  const std::string path = Write("usd_in.usda", text);
  const bool ok = Mesh::LoadUsda(path, out) == Result::Ok;
  std::remove(path.c_str());
  return ok;
}

// ============================================================================================================================================
// Mesh U: awkward float coordinates, a quad and two triangles.
//   p0 (1234.5678, -0.000123456, 98765.4321)  p1 (4, 0, 0)  p2 (4, 2, 1e-7)  p3 (0, 2, 0)  p4 (0, 0, 3)  p5 (-7.25, 3.5, 2)
//   faces: quad [0,1,2,3], triangle [0,3,4], triangle [1,5,2]  => counts 4,3,3 ; indices 0 1 2 3 0 3 4 1 5 2 (10 entries = 4+3+3)
// ============================================================================================================================================
Mesh MeshU() {
  return MakeMesh({{1234.5678, -0.000123456, 98765.4321}, {4, 0, 0}, {4, 2, 1e-7}, {0, 2, 0}, {0, 0, 3}, {-7.25, 3.5, 2}}, {{0, 1, 2, 3}, {0, 3, 4}, {1, 5, 2}});
}

D8_EXTRA_TEST(Sq10InteropUsdWriteDecoded) {
  const Mesh m = MeshU();
  const std::string path = TempPath("usd_u.usda");
  d8test::Check(m.SaveUsda(path) == Result::Ok, "SaveUsda of the quad+triangles mesh succeeds");
  const std::string text = sq8i::ReadFileBytes(path);
  std::remove(path.c_str());
  const Usd u = ScanUsd(text);
  d8test::Check(u.ok, "usda: the three attribute lines are all found");
  d8test::Check(u.header, "usda: the first line is exactly '#usda 1.0' (w1)");
  d8test::Check(u.mesh_defs == 1, "usda: exactly one 'def Mesh' prim (w1)");
  d8test::Check(u.points_type == "point3f[]" && u.counts_type == "int[]" && u.indices_type == "int[]", "usda: points is point3f[], faceVertexCounts and faceVertexIndices are int[] (w1)");
  d8test::Check(u.tuples == 6 && u.tuples_have_three && u.point_tokens.size() == 18, "usda: six (x, y, z) tuples of three numbers each, one per vertex (w2)");
  const double want[6][3] = {{1234.5678, -0.000123456, 98765.4321}, {4, 0, 0}, {4, 2, 1e-7}, {0, 2, 0}, {0, 0, 3}, {-7.25, 3.5, 2}};
  bool same = u.point_tokens.size() == 18;
  for (size_t i = 0; same && i < 18; ++i) same = std::strtof(u.point_tokens[i].c_str(), nullptr) == static_cast<float>(want[i / 3][i % 3]);
  d8test::Check(same, "usda: every written coordinate reads back as exactly the float of the input, including 1234.5678 and 98765.4321 (w2)");
  d8test::Check(u.counts == std::vector<int>({4, 3, 3}), "usda: faceVertexCounts is 4, 3, 3 - the quad stays a quad (w3)");
  d8test::Check(u.indices == std::vector<int>({0, 1, 2, 3, 0, 3, 4, 1, 5, 2}), "usda: faceVertexIndices lists the corners face by face, 0-based (w3)");
  int sum = 0, maxi = -1;
  for (int c : u.counts) sum += c;
  for (int i : u.indices) maxi = std::max(maxi, i);
  d8test::Check(sum == static_cast<int>(u.indices.size()) && maxi < u.tuples, "usda: counts add up to the number of indices and every index is below the vertex count (w3)");

  // w4: empty mesh.
  const std::string pe = TempPath("usd_empty.usda");
  d8test::Check(Mesh().SaveUsda(pe) == Result::Ok, "an empty mesh writes");
  const Usd e = ScanUsd(sq8i::ReadFileBytes(pe));
  Mesh back;
  d8test::Check(e.ok && e.header && e.mesh_defs == 1 && e.tuples == 0 && e.counts.empty() && e.indices.empty() && Mesh::LoadUsda(pe, back) == Result::Ok && back.VertexCount() == 0 && back.FaceCount() == 0,
                "usda: an empty mesh is a prim with three empty arrays and reads back empty (w4)");
  std::remove(pe.c_str());
  // w5: unwritable path (a directory).
  d8test::Check(m.SaveUsda(std::filesystem::temp_directory_path().string()) == Result::Failed, "SaveUsda to a directory path fails (w5)");

  // Round trip: positions per face are those of the input (float-exact).
  const std::string pr = TempPath("usd_rt.usda");
  Mesh r;
  d8test::Check(m.SaveUsda(pr) == Result::Ok && Mesh::LoadUsda(pr, r) == Result::Ok, "the written file loads again");
  std::remove(pr.c_str());
  d8test::Check(r.VertexCount() == 6 && r.FaceCount() == 3, "round trip: 6 vertices and 3 faces (w2, w3)");
  bool pos = r.VertexCount() == 6;
  for (int i = 0; pos && i < 6; ++i)
    for (int k = 0; k < 3; ++k) pos = pos && r.raw().m_V[i][k] == static_cast<float>(want[i][k]);
  d8test::Check(pos, "round trip: every vertex comes back float-exact (w2)");
  d8test::Check(r.FaceCount() == 3 && Corners(r, 0) == std::vector<int>({0, 1, 2, 3}) && Corners(r, 1) == std::vector<int>({0, 3, 4}) && Corners(r, 2) == std::vector<int>({1, 5, 2}),
                "round trip: faces are [0,1,2,3] (a quad), [0,3,4], [1,5,2] (w3)");
}

// ============================================================================================================================================
// Reading files in the form other tools write (r1..r4).
// Cube: v0 (-1,-1,-1) v1 (1,-1,-1) v2 (1,1,-1) v3 (-1,1,-1) v4 (-1,-1,1) v5 (1,-1,1) v6 (1,1,1) v7 (-1,1,1);
// faces (outward, written by hand): bottom [0,3,2,1], top [4,5,6,7], front [0,1,5,4], right [1,2,6,5], back [2,3,7,6], left [3,0,4,7].
// ============================================================================================================================================
D8_EXTRA_TEST(Sq10InteropUsdReadFileForms) {
  const std::string cube =
      "#usda 1.0\r\n"
      "(\r\n"
      "    defaultPrim = \"Cube\"\r\n"
      "    metersPerUnit = 0.01\r\n"
      "    upAxis = \"Y\"\r\n"
      ")\r\n"
      "\r\n"
      "# a comment with brackets [ ] and the word points = [ 9, 9 ]\r\n"
      "def Xform \"Cube\" (\r\n"
      "    kind = \"component\"\r\n"
      ")\r\n"
      "{\r\n"
      "    string doc = \"points = [(7, 7, 7)] and faceVertexCounts = [99]\"\r\n"
      "    def Mesh \"Mesh\"\r\n"
      "    {\r\n"
      "\tnormal3f[] normals = [(0, 0, -1), (0, 0, 1), (0, -1, 0), (1, 0, 0), (0, 1, 0), (-1, 0, 0)] (\r\n"
      "            interpolation = \"uniform\"\r\n"
      "        )\r\n"
      "        float[] primvars:points = [1, 2, 3]\r\n"
      "        int[] faceVertexCounts = [4, 4, 4, 4, 4, 4]\r\n"
      "        int[] faceVertexIndices = [\r\n"
      "            0, 3, 2, 1,   # bottom\r\n"
      "            4, 5, 6, 7,   # top\r\n"
      "            0, 1, 5, 4,\r\n"
      "            1, 2, 6, 5,\r\n"
      "            2, 3, 7, 6,\r\n"
      "            3, 0, 4, 7,\r\n"
      "        ]\r\n"
      "        point3f[] points = [(-1, -1, -1), (1, -1, -1), (1, 1, -1), (-1, 1, -1),\r\n"
      "                            (-1, -1, 1), (1, -1, 1), (1, 1, 1), (-1, 1, 1),]\r\n"
      "        float2[] primvars:st = [(0, 0), (1, 0), (1, 1), (0, 1)] (\r\n"
      "            interpolation = \"vertex\"\r\n"
      "        )\r\n"
      "        uniform token subdivisionScheme = \"none\"\r\n"
      "    }\r\n"
      "}\r\n";
  Mesh c;
  d8test::Check(LoadFrom(cube, c), "usda: the cube file (metadata block, nesting, CRLF, tabs, comments, multi-line arrays, trailing commas, other attributes) loads (r1)");
  d8test::Check(c.VertexCount() == 8 && c.FaceCount() == 6, "usda: the cube has 8 vertices and 6 faces - the decoys in comments, strings and primvars:points are not used (r1, r3)");
  if (c.VertexCount() == 8 && c.FaceCount() == 6) {
    const float vx[8][3] = {{-1, -1, -1}, {1, -1, -1}, {1, 1, -1}, {-1, 1, -1}, {-1, -1, 1}, {1, -1, 1}, {1, 1, 1}, {-1, 1, 1}};
    bool v = true;
    for (int i = 0; i < 8; ++i)
      for (int k = 0; k < 3; ++k) v = v && c.raw().m_V[i][k] == vx[i][k];
    d8test::Check(v, "usda: the eight cube corners are the points in the file, in order (r1)");
    const std::vector<std::vector<int>> faces = {{0, 3, 2, 1}, {4, 5, 6, 7}, {0, 1, 5, 4}, {1, 2, 6, 5}, {2, 3, 7, 6}, {3, 0, 4, 7}};
    bool f = true, quads = true;
    for (int i = 0; i < 6; ++i) {
      f = f && Corners(c, i) == faces[static_cast<size_t>(i)];
      quads = quads && c.raw().m_F[i].IsQuad();
    }
    d8test::Check(f, "usda: the six faces are the quads of the file with the corner order of the file (r1, r2)");
    d8test::Check(quads, "usda: every face is kept as one quad (r2)");
  }

  // Pentagon, exponent notation, tabs only: points (0,0) (4,0) (5,3) (2,5) (-1,3) at z = 0.001 * 1e3 written as 1e-3 / 2.5E2 forms.
  // Shoelace: sum(x_i*y_{i+1} - x_{i+1}*y_i) = 0 + 12 + 19 + 11 + 0 = 42 -> area 21; a pentagon is 3 triangles.
  const std::string pent =
      "#usda 1.0\n"
      "def Mesh \"p\"\n{\n"
      "\tpoint3f[] points = [(0, 0, 1e-3), (4e0, 0, 1e-3), (5, 3.0, 1e-3), (2, 5, 1e-3), (-1, 3, 1e-3)]\n"
      "\tint[] faceVertexCounts = [5]\n"
      "\tint[] faceVertexIndices = [0, 1, 2, 3, 4]\n"
      "}\n";
  Mesh p;
  d8test::Check(LoadFrom(pent, p) && p.VertexCount() == 5 && p.FaceCount() == 3, "usda: a pentagon with exponent-form numbers loads as 5 vertices and 3 triangles (r2, r4)");
  if (p.VertexCount() == 5 && p.FaceCount() == 3) {
    double area = 0;
    bool tri = true;
    for (int i = 0; i < 3; ++i) {
      const ON_MeshFace& f = p.raw().m_F[i];
      tri = tri && !f.IsQuad();
      const ON_3dVector a(p.raw().m_V[f.vi[1]] - p.raw().m_V[f.vi[0]]), b(p.raw().m_V[f.vi[2]] - p.raw().m_V[f.vi[0]]);
      area += 0.5 * ON_3dVector::CrossProduct(a, b).Length();
    }
    d8test::Check(tri && std::fabs(area - 21.0) < 1e-4, "usda: the three triangles are triangles and their areas add up to the pentagon's 21 (r2)");
    d8test::Check(std::fabs(p.raw().m_V[1].x - 4.0) < 1e-6 && std::fabs(p.raw().m_V[0].z - 0.001) < 1e-7 && std::fabs(p.raw().m_V[2].y - 3.0) < 1e-6, "usda: 4e0 reads as 4, 1e-3 as 0.001, 3.0 as 3 (r4)");
  }

  // A UTF-8 byte order mark before the header line is allowed (text editors add it).
  Mesh bom;
  d8test::Check(LoadFrom(std::string("\xEF\xBB\xBF") + pent, bom) && bom.VertexCount() == 5 && bom.FaceCount() == 3, "usda: a UTF-8 byte order mark before '#usda 1.0' is accepted (r1)");

  // r3: the real attribute is found after look-alikes (a comment line, a longer name, the word inside a string).
  const std::string decoy =
      "#usda 1.0\n"
      "# points = [(8, 8, 8)]  faceVertexCounts = [4]  faceVertexIndices = [0, 1, 2, 3]\n"
      "def Mesh \"m\" {\n"
      "    string note = \"int[] faceVertexCounts = [3, 3]\"\n"
      "    int[] faceVertexCounts = [3]\n"
      "    int[] faceVertexIndices = [0, 1, 2]\n"
      "    float3[] primvars:points = [(5, 5, 5)]\n"
      "    point3f[] points = [(0, 0, 0), (2, 0, 0), (0, 2, 0)]\n"
      "}\n";
  Mesh d;
  d8test::Check(LoadFrom(decoy, d) && d.VertexCount() == 3 && d.FaceCount() == 1 && d.raw().m_V[1].x == 2.0f && d.raw().m_V[2].y == 2.0f && Corners(d, 0) == std::vector<int>({0, 1, 2}),
                "usda: whole-identifier lookup skips the comment, the string and primvars:points and finds the 3 real points and the real triangle (r3)");

  // Two Mesh prims: the first one found wins.
  const std::string two =
      "#usda 1.0\n"
      "def Mesh \"a\" {\n int[] faceVertexCounts = [3]\n int[] faceVertexIndices = [0, 1, 2]\n point3f[] points = [(0,0,0),(1,0,0),(0,1,0)]\n}\n"
      "def Mesh \"b\" {\n int[] faceVertexCounts = [3, 3]\n int[] faceVertexIndices = [0, 1, 2, 0, 2, 3]\n point3f[] points = [(0,0,0),(1,0,0),(0,1,0),(5,5,5)]\n}\n";
  Mesh t;
  d8test::Check(LoadFrom(two, t) && t.VertexCount() == 3 && t.FaceCount() == 1, "usda: with two Mesh prims the first one is read (documented single-mesh scope)");
}

D8_EXTRA_TEST(Sq10InteropUsdRefusals) {
  const std::string tri_attrs =
      "def Mesh \"m\" {\n    point3f[] points = [(0,0,0),(1,0,0),(0,1,0)]\n    int[] faceVertexCounts = [3]\n    int[] faceVertexIndices = [0, 1, 2]\n}\n";
  // Control: the same body with a proper header loads.
  Mesh ok;
  d8test::Check(LoadFrom("#usda 1.0\n" + tri_attrs, ok) && ok.VertexCount() == 3 && ok.FaceCount() == 1, "refusals: the control file (header + three attributes) loads");

  struct Case {
    const char* name;
    std::string text;
  };
  const std::string hdr = "#usda 1.0\n";
  const std::vector<Case> bad = {
      {"empty file", ""},
      {"no header", tri_attrs},
      {"header is #usdx", "#usdx 1.0\n" + tri_attrs},
      {"header glued to text", "#usda1.0\n" + tri_attrs},
      {"a comment before the header", "# hello\n" + hdr + tri_attrs},
      {"blank line before the header", "\n" + hdr + tri_attrs},
      {"missing points", hdr + "def Mesh \"m\" {\n int[] faceVertexCounts = [3]\n int[] faceVertexIndices = [0, 1, 2]\n}\n"},
      {"missing faceVertexCounts", hdr + "def Mesh \"m\" {\n point3f[] points = [(0,0,0),(1,0,0),(0,1,0)]\n int[] faceVertexIndices = [0, 1, 2]\n}\n"},
      {"missing faceVertexIndices", hdr + "def Mesh \"m\" {\n point3f[] points = [(0,0,0),(1,0,0),(0,1,0)]\n int[] faceVertexCounts = [3]\n}\n"},
      {"a point with 2 numbers", hdr + "def Mesh \"m\" {\n point3f[] points = [(0,0,0),(1,0),(0,1,0)]\n int[] faceVertexCounts = [3]\n int[] faceVertexIndices = [0, 1, 2]\n}\n"},
      {"a point with 4 numbers", hdr + "def Mesh \"m\" {\n point3f[] points = [(0,0,0),(1,0,0,0),(0,1,0)]\n int[] faceVertexCounts = [3]\n int[] faceVertexIndices = [0, 1, 2]\n}\n"},
      {"tuples of 2 and 4 numbers that add up to whole points", hdr + "def Mesh \"m\" {\n point3f[] points = [(0,0,0),(1,0),(0,1,0,0)]\n int[] faceVertexCounts = [3]\n int[] faceVertexIndices = [0, 1, 2]\n}\n"},
      {"a non-number coordinate", hdr + "def Mesh \"m\" {\n point3f[] points = [(0,0,0),(1,zero,0),(0,1,0)]\n int[] faceVertexCounts = [3]\n int[] faceVertexIndices = [0, 1, 2]\n}\n"},
      {"a non-number index", hdr + "def Mesh \"m\" {\n point3f[] points = [(0,0,0),(1,0,0),(0,1,0)]\n int[] faceVertexCounts = [3]\n int[] faceVertexIndices = [0, 1, x]\n}\n"},
      {"a non-number after valid indices", hdr + "def Mesh \"m\" {\n point3f[] points = [(0,0,0),(1,0,0),(0,1,0)]\n int[] faceVertexCounts = [3]\n int[] faceVertexIndices = [0, 1, 2, x]\n}\n"},
      {"a non-number after valid counts", hdr + "def Mesh \"m\" {\n point3f[] points = [(0,0,0),(1,0,0),(0,1,0)]\n int[] faceVertexCounts = [3, y]\n int[] faceVertexIndices = [0, 1, 2]\n}\n"},
      {"counts claim more indices", hdr + "def Mesh \"m\" {\n point3f[] points = [(0,0,0),(1,0,0),(0,1,0)]\n int[] faceVertexCounts = [3, 3]\n int[] faceVertexIndices = [0, 1, 2]\n}\n"},
      {"counts claim fewer indices", hdr + "def Mesh \"m\" {\n point3f[] points = [(0,0,0),(1,0,0),(0,1,0)]\n int[] faceVertexCounts = [3]\n int[] faceVertexIndices = [0, 1, 2, 0, 1, 2]\n}\n"},
      {"a count of 2", hdr + "def Mesh \"m\" {\n point3f[] points = [(0,0,0),(1,0,0),(0,1,0)]\n int[] faceVertexCounts = [2]\n int[] faceVertexIndices = [0, 1]\n}\n"},
      {"a negative index", hdr + "def Mesh \"m\" {\n point3f[] points = [(0,0,0),(1,0,0),(0,1,0)]\n int[] faceVertexCounts = [3]\n int[] faceVertexIndices = [0, 1, -1]\n}\n"},
      {"an index equal to the vertex count", hdr + "def Mesh \"m\" {\n point3f[] points = [(0,0,0),(1,0,0),(0,1,0)]\n int[] faceVertexCounts = [3]\n int[] faceVertexIndices = [0, 1, 3]\n}\n"},
      {"points without an equals sign", hdr + "def Mesh \"m\" {\n point3f[] points [(0,0,0),(1,0,0),(0,1,0)]\n int[] faceVertexCounts = [3]\n int[] faceVertexIndices = [0, 1, 2]\n}\n"},
      {"points with a colon instead of an equals sign", hdr + "def Mesh \"m\" {\n point3f[] points : [(0,0,0),(1,0,0),(0,1,0)]\n int[] faceVertexCounts = [3]\n int[] faceVertexIndices = [0, 1, 2]\n}\n"},
      {"an unterminated array", hdr + "def Mesh \"m\" {\n point3f[] points = [(0,0,0),(1,0,0),(0,1,0)\n int[] faceVertexCounts = [3\n}\n"},
      {"points only in a comment", hdr + "# point3f[] points = [(0,0,0),(1,0,0),(0,1,0)]\ndef Mesh \"m\" {\n int[] faceVertexCounts = [3]\n int[] faceVertexIndices = [0, 1, 2]\n}\n"},
      {"points only inside a string", hdr + "def Mesh \"m\" {\n string s = \"points = [(0,0,0),(1,0,0),(0,1,0)]\"\n int[] faceVertexCounts = [3]\n int[] faceVertexIndices = [0, 1, 2]\n}\n"},
      {"only a namespaced points attribute", hdr + "def Mesh \"m\" {\n float3[] primvars:points = [(0,0,0),(1,0,0),(0,1,0)]\n int[] faceVertexCounts = [3]\n int[] faceVertexIndices = [0, 1, 2]\n}\n"},
  };
  int refused = 0;
  for (const Case& c : bad) {
    Mesh m;
    const bool ok2 = LoadFrom(c.text, m);
    refused += ok2 ? 0 : 1;
    d8test::Check(!ok2, (std::string("refusals: ") + c.name + " is refused (r5)").c_str());
  }
  d8test::Check(refused == static_cast<int>(bad.size()), "refusals: every bad file is refused");
  Mesh none;
  d8test::Check(Mesh::LoadUsda(TempPath("usd_does_not_exist.usda"), none) == Result::Failed, "refusals: a missing file is refused (r5)");
}

}  // namespace
