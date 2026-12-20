// SQ12 interop squad: VRML97 (.wrl) export and import of the kernel mesh (Mesh::SaveVrml, Mesh::LoadVrml).
//
// Rows: D8-RHINO-CENSUS-0359 (VRML file format), D8-SKETCHUP-CENSUS-0470 (WRL export: write VRML scenes), D8-ARCHICAD-CENSUS-0308 (Save as VRML)
//       -> Sq12InteropVrmlWriteDecoded, Sq12InteropVrmlReadForms, Sq12InteropVrmlRefusals
//
// ORACLE. VRML97, ISO/IEC 14772-1:1997: the first line of a file is "#VRML V2.0 utf8"; the rest is nodes and fields; `#` starts a comment that runs to the end of the line;
// commas are white space; a field of several values is written between [ and ]; `Shape { geometry IndexedFaceSet { ... } }` draws a polygon mesh whose field `coord` holds a
// `Coordinate { point [ x y z, ... ] }` and whose field `coordIndex [ ... ]` lists the vertex numbers of each polygon followed by -1 (counter-clockwise seen from outside, the
// default ccw TRUE); `color Color { color [ r g b, ... ] }` gives one RGB colour in 0..1 per vertex when `colorPerVertex` is TRUE (the default). The writer's file is cut into
// tokens by a scanner in this file (it never calls Mesh::LoadVrml) and every number is compared as the float it parses to (strtof) with the stored float; a colour byte c is
// written as c / 255 and read back as round(255 x); the reader is fed files assembled in this file.
//
// Clauses:
//  w1 the first line is "#VRML V2.0 utf8" and the tokens that follow are Shape { geometry IndexedFaceSet { coord Coordinate { point [ ... ] } coordIndex [ ... ] } } in that order;
//  w2 point holds three numbers per vertex, each reading back as exactly the stored float (awkward floats 1234.5678, -0.000123456, 98765.4321, 1e-7 included);
//  w3 coordIndex lists the faces in order, a quad as four indices and a triangle as three, each followed by -1;
//  w4 a mesh without vertex colours has no Color node and no colorPerVertex; with colours: a Color node with three numbers in 0..1 per vertex (255 x number within 1e-5 of the stored
//     byte, bytes 0, 1, 127, 128, 254, 255 used) and colorPerVertex TRUE;
//  w5 an empty mesh is `point [ ]` and `coordIndex [ ]` and loads back empty; an unwritable path fails; the file loads back with the same vertex floats, faces and colour bytes;
//  r1 a foreign file with CRLF, comments (also after values and inside lists), no commas or commas without blanks, `point[` without a blank, exponent numbers, DEF and Transform nodes
//     around the shape and a Material that are not read, loads the vertices and faces it says;
//  r2 (in a file whose second line is a comment ended by a bare line feed) a pentagon is cut into three counter-clockwise triangles of the same area, a quad stays a quad;
//  r3 colours 1 0 0, 0 1 0, 0 0 1, 0.5 0.5 0.5, 2 (255) and -1 (0) give the bytes (255,0,0) (0,255,0) (0,0,255) (128,128,128) (255, 64, 255) and (0, 0, 255) by round(255 x) with clamping;
//  f1 refusals (each with the accepted file as negative control): a first line that does not start with #VRML, no point, `point` without [, an unterminated point list, a point
//     count not divisible by 3, a coordinate that is nan, inf, not a number or beyond float, no coordIndex, an unterminated coordIndex, a polygon of two corners, an index equal to the
//     vertex count or -2, a run not closed by -1, a Color list with another count than the vertices, a Color without color [, an empty and a missing file.
// ============================================================================================================================================
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "sq8_interop_helpers.h"
#include "test_registry.h"

namespace {

using dino8::kernel::Color;
using dino8::kernel::Mesh;
using dino8::kernel::Result;
using sq8i::MakeMesh;
using sq8i::TempPath;

Mesh MeshD() {
  return MakeMesh({{1234.5678, -0.000123456, 98765.4321}, {4, 0, 0}, {4, 2, 1e-7}, {0, 2, 0}, {0, 0, 3}, {-7.25, 3.5, 2}}, {{0, 1, 2, 3}, {1, 4, 2}, {3, 2, 5}});
}

// VRML tokens: { } [ ] and words; commas are white space, # comments end at the line end.
std::vector<std::string> Tokens(const std::string& text) {
  std::vector<std::string> t;
  std::string cur;
  auto flush = [&]() { if (!cur.empty()) t.push_back(cur); cur.clear(); };
  bool comment = false;
  for (char c : text) {
    if (comment) { if (c == '\n') comment = false; continue; }
    if (c == '#') { flush(); comment = true; continue; }
    if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == ',') { flush(); continue; }
    if (c == '{' || c == '}' || c == '[' || c == ']') { flush(); t.push_back(std::string(1, c)); continue; }
    cur.push_back(c);
  }
  flush();
  return t;
}

std::string Written(const Mesh& m, Result& r) {
  const std::string path = TempPath("sq12_vrml_out.wrl");
  r = m.SaveVrml(path);
  const std::string text = sq8i::ReadFileBytes(path);
  std::remove(path.c_str());
  return text;
}

Result Load(const std::string& text, Mesh& out) {
  const std::string path = TempPath("sq12_vrml_in.wrl");
  sq8i::WriteFileBytes(path, text);
  const Result r = Mesh::LoadVrml(path, out);
  std::remove(path.c_str());
  return r;
}

// A minimal file around the given point list text and coordIndex text and optional extra text after coordIndex.
std::string Vrml(const std::string& points, const std::string& index, const std::string& extra = "", const std::string& header = "#VRML V2.0 utf8\n") {
  return header + "Shape { geometry IndexedFaceSet { coord Coordinate { point [ " + points + " ] } coordIndex [ " + index + " ] " + extra + " } }\n";
}
const char* kPts3 = "0 0 0, 1 0 0, 0 1 0";

}  // namespace

D8_EXTRA_TEST(Sq12InteropVrmlWriteDecoded) {
  Result r = Result::Failed;
  const Mesh d = MeshD();
  const std::string text = Written(d, r);
  d8test::Check(r == Result::Ok, "vrml: the awkward mesh is written");
  d8test::Check(text.compare(0, 16, "#VRML V2.0 utf8\n") == 0, "vrml w1: the first line is #VRML V2.0 utf8");
  const std::vector<std::string> t = Tokens(text);
  // Shape { geometry IndexedFaceSet { coord Coordinate { point [ ... ] } coordIndex [ ... ] } }
  size_t i = 0;
  auto expect = [&](const char* w) { return i < t.size() && t[i++] == w; };
  bool head = expect("Shape") && expect("{") && expect("geometry") && expect("IndexedFaceSet") && expect("{") && expect("coord") && expect("Coordinate") && expect("{") && expect("point") && expect("[");
  std::vector<std::string> nums;
  while (i < t.size() && t[i] != "]") nums.push_back(t[i++]);
  bool mid = expect("]") && expect("}") && expect("coordIndex") && expect("[");
  std::vector<std::string> idx;
  while (i < t.size() && t[i] != "]") idx.push_back(t[i++]);
  bool tail = expect("]") && expect("}") && expect("}") && i == t.size();
  d8test::Check(head && mid && tail, "vrml w1: the tokens are Shape { geometry IndexedFaceSet { coord Coordinate { point [ ... ] } coordIndex [ ... ] } } and nothing else");
  bool exact = nums.size() == 18;
  for (int k = 0; exact && k < 6; ++k) {
    const ON_3fPoint& p = d.raw().m_V[k];
    exact = std::strtof(nums[3 * k].c_str(), nullptr) == p.x && std::strtof(nums[3 * k + 1].c_str(), nullptr) == p.y && std::strtof(nums[3 * k + 2].c_str(), nullptr) == p.z;
  }
  d8test::Check(exact, "vrml w2: 18 numbers in point, each reading back as exactly the stored float");
  d8test::Check(std::strtof("1234.57", nullptr) != 1234.5678f && std::strtof("-0.00012346", nullptr) != -0.000123456f, "vrml: (oracle) six significant digits and eight decimals do not reproduce the awkward floats");
  d8test::Check(idx == std::vector<std::string>({"0", "1", "2", "3", "-1", "1", "4", "2", "-1", "3", "2", "5", "-1"}), "vrml w3: coordIndex is 0 1 2 3 -1 1 4 2 -1 3 2 5 -1 (the quad stays one polygon)");

  // w4 colours
  Mesh c = MakeMesh({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {1, 1, 1}, {2, 2, 2}}, {{0, 1, 2}, {0, 1, 3}, {2, 3, 4}, {3, 4, 5}});
  const std::vector<Color> cols = {{0, 1, 127}, {128, 254, 255}, {255, 0, 128}, {1, 2, 3}, {254, 253, 252}, {127, 128, 129}};
  c.SetVertexColors(cols);
  const std::string tc = Written(c, r);
  const std::vector<std::string> ct = Tokens(tc);
  size_t ci = 0;
  while (ci < ct.size() && ct[ci] != "Color") ++ci;
  d8test::Check(r == Result::Ok && ci + 4 < ct.size() && ct[ci + 1] == "{" && ct[ci + 2] == "color" && ct[ci + 3] == "[", "vrml w4: a coloured mesh has a Color { color [ node");
  std::vector<std::string> cn;
  size_t cj = ci + 4;
  while (cj < ct.size() && ct[cj] != "]") cn.push_back(ct[cj++]);
  bool ok = cn.size() == 18;
  for (int k = 0; ok && k < 6; ++k) {
    const double v[3] = {std::atof(cn[3 * k].c_str()), std::atof(cn[3 * k + 1].c_str()), std::atof(cn[3 * k + 2].c_str())};
    const int want[3] = {cols[static_cast<size_t>(k)].r, cols[static_cast<size_t>(k)].g, cols[static_cast<size_t>(k)].b};
    for (int q = 0; q < 3; ++q) ok = ok && v[q] >= 0.0 && v[q] <= 1.0 && std::fabs(v[q] * 255.0 - want[q]) < 1e-5;
  }
  d8test::Check(ok, "vrml w4: three numbers in 0..1 per vertex, 255 x number within 1e-5 of the stored byte (0, 1, 127, 128, 254, 255 among them)");
  bool cpv = false;
  for (size_t k = 0; k + 1 < ct.size(); ++k) cpv = cpv || (ct[k] == "colorPerVertex" && ct[k + 1] == "TRUE");
  d8test::Check(cpv, "vrml w4: colorPerVertex TRUE");
  bool nocolor = true;
  for (const std::string& w : t) nocolor = nocolor && w != "Color" && w != "colorPerVertex";
  d8test::Check(nocolor, "vrml w4: a mesh without colours has no Color node and no colorPerVertex (negative control)");
  Mesh cb;
  d8test::Check(Load(tc, cb) == Result::Ok && cb.HasVertexColors() && cb.raw().m_V.Count() == 6, "vrml w5: the coloured file loads with vertex colours");
  bool colsame = cb.HasVertexColors();
  for (int k = 0; colsame && k < 6; ++k) {
    const Color g = cb.VertexColorAt(k);
    colsame = g.r == cols[static_cast<size_t>(k)].r && g.g == cols[static_cast<size_t>(k)].g && g.b == cols[static_cast<size_t>(k)].b;
  }
  d8test::Check(colsame, "vrml w5: every colour byte survives the round trip");

  // w5
  Mesh empty;
  const std::string te = Written(empty, r);
  const std::vector<std::string> et = Tokens(te);
  bool empty_ok = r == Result::Ok;
  size_t pi = 0;
  while (pi < et.size() && et[pi] != "point") ++pi;
  empty_ok = empty_ok && pi + 2 < et.size() && et[pi + 1] == "[" && et[pi + 2] == "]";
  size_t qi = 0;
  while (qi < et.size() && et[qi] != "coordIndex") ++qi;
  empty_ok = empty_ok && qi + 2 < et.size() && et[qi + 1] == "[" && et[qi + 2] == "]";
  d8test::Check(empty_ok, "vrml w5: an empty mesh is point [ ] and coordIndex [ ]");
  Mesh eb;
  d8test::Check(Load(te, eb) == Result::Ok && eb.raw().m_V.Count() == 0 && eb.raw().m_F.Count() == 0, "vrml w5: it loads back as an empty mesh");
  d8test::Check(d.SaveVrml((std::filesystem::temp_directory_path() / "d8_no_such_dir_sq12" / "x.wrl").string()) == Result::Failed, "vrml w5: an unwritable path fails");
  Mesh rt;
  d8test::Check(Load(text, rt) == Result::Ok && rt.raw().m_V.Count() == 6 && rt.raw().m_F.Count() == 3 && !rt.HasVertexColors(), "vrml w5: the file loads as 6 vertices, 3 faces and no colours");
  bool same = rt.raw().m_V.Count() == 6;
  for (int k = 0; same && k < 6; ++k) same = rt.raw().m_V[k].x == d.raw().m_V[k].x && rt.raw().m_V[k].y == d.raw().m_V[k].y && rt.raw().m_V[k].z == d.raw().m_V[k].z;
  for (int k = 0; same && k < 3; ++k) {
    const ON_MeshFace &a = rt.raw().m_F[k], &b = d.raw().m_F[k];
    same = a.IsQuad() == b.IsQuad() && a.vi[0] == b.vi[0] && a.vi[1] == b.vi[1] && a.vi[2] == b.vi[2] && (!a.IsQuad() || a.vi[3] == b.vi[3]);
  }
  d8test::Check(same, "vrml w5: the vertex floats are the same, the quad stays a quad and the triangles stay triangles");
}

D8_EXTRA_TEST(Sq12InteropVrmlReadForms) {
  // r1
  const std::string foreign =
      "#VRML V2.0 utf8\r\n# a comment line\r\nDEF Root Transform {\r\n translation 5 5 5 # not applied\r\n children [\r\n Shape {\r\n  appearance Appearance { material Material { diffuseColor 0.8 0.8 0.8 } }\r\n"
      "  geometry IndexedFaceSet {\r\n   ccw TRUE solid FALSE\r\n   coord DEF C Coordinate {\r\n    point[ 0 0 0 # origin\r\n 1.0E0 0 0,0 1 0 0 0 1e0 ]\r\n   }\r\n"
      "   coordIndex [ 0 2 1 -1, 0 1 3 -1 # two\r\n 0 3 2 -1,1 2 3 -1 ]\r\n  }\r\n }\r\n ]\r\n}\r\n";
  Mesh m;
  d8test::Check(Load(foreign, m) == Result::Ok, "vrml r1: a foreign file with CRLF, comments, DEF and Transform nodes, point[ without a blank and odd comma placement loads");
  d8test::Check(m.raw().m_V.Count() == 4 && m.raw().m_F.Count() == 4, "vrml r1: 4 vertices and 4 faces");
  if (m.raw().m_V.Count() == 4 && m.raw().m_F.Count() == 4) {
    d8test::Check(m.raw().m_V[0].x == 0.0f && m.raw().m_V[1].x == 1.0f && m.raw().m_V[2].y == 1.0f && m.raw().m_V[3].z == 1.0f, "vrml r1: the points are (0,0,0) (1,0,0) (0,1,0) (0,0,1) (the Transform translation is not applied, 1.0E0 and 1e0 are 1)");
    const int want[4][3] = {{0, 2, 1}, {0, 1, 3}, {0, 3, 2}, {1, 2, 3}};
    bool ok = true;
    for (int i = 0; i < 4; ++i) ok = ok && !m.raw().m_F[i].IsQuad() && m.raw().m_F[i].vi[0] == want[i][0] && m.raw().m_F[i].vi[1] == want[i][1] && m.raw().m_F[i].vi[2] == want[i][2];
    d8test::Check(ok, "vrml r1: the faces are (0,2,1) (0,1,3) (0,3,2) (1,2,3)");
  }
  // r2
  Mesh p;
  d8test::Check(Load(Vrml("0 0 0, 1 0 0, 1 1 0, 0.5 1.5 0, 0 1 0", "0 1 2 -1, 0 1 2 3 -1, 0 1 2 3 4 -1", "", "#VRML V2.0 utf8\n# made by the test\n"), p) == Result::Ok && p.raw().m_F.Count() == 5, "vrml r2: a triangle, a quad and a pentagon give 1 + 1 + 3 faces");
  if (p.raw().m_F.Count() == 5) {
    d8test::Check(!p.raw().m_F[0].IsQuad() && p.raw().m_F[1].IsQuad() && !p.raw().m_F[2].IsQuad() && !p.raw().m_F[3].IsQuad() && !p.raw().m_F[4].IsQuad(), "vrml r2: the quad stays a quad, the others are triangles");
    double area = 0;
    bool positive = true;
    for (int k = 2; k < 5; ++k) {
      const ON_MeshFace& f = p.raw().m_F[k];
      const ON_3fPoint &a = p.raw().m_V[f.vi[0]], &b = p.raw().m_V[f.vi[1]], &c = p.raw().m_V[f.vi[2]];
      const double ar = 0.5 * ((b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y));
      area += ar;
      positive = positive && ar > 0;
    }
    d8test::Check(positive && std::fabs(area - 1.25) < 1e-6, "vrml r2: the pentagon's three triangles are counter-clockwise and add up to the shoelace area 1.25");
  }
  // r3
  Mesh c;
  d8test::Check(Load(Vrml("0 0 0, 1 0 0, 0 1 0, 0 0 1, 1 1 1, 2 2 2", "0 1 2 -1, 0 2 3 -1, 0 3 4 -1, 0 4 5 -1", "color Color { color [ 1 0 0, 0 1 0, 0 0 1, 0.5 0.5 0.5, 2 0.25 1, -1 0 0.999 ] } colorPerVertex TRUE"), c) == Result::Ok && c.HasVertexColors(),
                "vrml r3: a file with a Color per vertex loads with vertex colours");
  if (c.HasVertexColors()) {
    const unsigned char want[6][3] = {{255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {128, 128, 128}, {255, 64, 255}, {0, 0, 255}};
    bool ok = true;
    for (int i = 0; i < 6; ++i) {
      const Color g = c.VertexColorAt(i);
      ok = ok && g.r == want[i][0] && g.g == want[i][1] && g.b == want[i][2];
    }
    d8test::Check(ok, "vrml r3: the bytes are round(255 x) with x clamped to 0..1 (0.5 -> 128, 0.25 -> 64, 2 -> 255, -1 -> 0, 0.999 -> 255)");
  }
}

D8_EXTRA_TEST(Sq12InteropVrmlRefusals) {
  auto bad = [&](const std::string& text, const char* what) {
    Mesh m;
    d8test::Check(Load(text, m) == Result::Failed, what);
  };
  { Mesh m; d8test::Check(Load(Vrml(kPts3, "0 1 2 -1"), m) == Result::Ok && m.raw().m_F.Count() == 1, "vrml f1: the plain triangle file is accepted (negative control for every refusal)"); }
  bad(Vrml(kPts3, "0 1 2 -1", "", "#X3D V3.0\n"), "vrml f1: a first line that is not #VRML is refused");
  bad(Vrml(kPts3, "0 1 2 -1", "", "VRML V2.0 utf8\n"), "vrml f1: a first line without the # is refused");
  bad("#VRML V2.0 utf8\nShape { geometry IndexedFaceSet { coordIndex [ 0 1 2 -1 ] } }\n", "vrml f1: a file without point is refused");
  bad("#VRML V2.0 utf8\nShape { geometry IndexedFaceSet { coord Coordinate { point 0 0 0 } coordIndex [ 0 1 2 -1 ] } }\n", "vrml f1: point without [ is refused");
  bad("#VRML V2.0 utf8\nShape { geometry IndexedFaceSet { coord Coordinate { point [ 0 0 0 1 0 0 0 1 0 } coordIndex [ 0 1 2 -1 ] } }\n", "vrml f1: an unterminated point list is refused");
  bad(Vrml("0 0 0, 1 0 0, 0 1", "0 1 0 -1"), "vrml f1: 8 numbers in point are refused");
  bad(Vrml("0 0 0, 1 0 0, 0 1 0, 5", "0 1 2 -1"), "vrml f1: 10 numbers in point (one too many) are refused");
  bad(Vrml("0 0 0, 1 0 0, 0 1 0, 5 5", "0 1 2 -1"), "vrml f1: 11 numbers in point (two too many) are refused");
  bad(Vrml("0 0 0, nan 0 0, 0 1 0", "0 1 2 -1"), "vrml f1: a nan coordinate is refused");
  bad(Vrml("0 0 0, inf 0 0, 0 1 0", "0 1 2 -1"), "vrml f1: an inf coordinate is refused");
  bad(Vrml("0 0 0, 1e39 0 0, 0 1 0", "0 1 2 -1"), "vrml f1: a coordinate beyond the float range is refused");
  bad(Vrml("0 0 0, x 0 0, 0 1 0", "0 1 2 -1"), "vrml f1: a coordinate that is not a number is refused");
  bad("#VRML V2.0 utf8\nShape { geometry IndexedFaceSet { coord Coordinate { point [ 0 0 0 1 0 0 0 1 0 ] } } }\n", "vrml f1: a file without coordIndex is refused");
  bad("#VRML V2.0 utf8\nShape { geometry IndexedFaceSet { coord Coordinate { point [ 0 0 0 1 0 0 0 1 0 ] } coordIndex [ 0 1 2 -1 } }\n", "vrml f1: an unterminated coordIndex is refused");
  bad(Vrml(kPts3, "0 1 -1"), "vrml f1: a polygon of two corners is refused");
  bad(Vrml(kPts3, "-1"), "vrml f1: a polygon of no corner is refused");
  bad(Vrml(kPts3, "0 1 3 -1"), "vrml f1: an index equal to the vertex count is refused");
  bad(Vrml(kPts3, "0 1 -2 -1"), "vrml f1: an index -2 is refused");
  bad(Vrml(kPts3, "0 1 2"), "vrml f1: a run that is not closed by -1 is refused");
  bad(Vrml(kPts3, "0 1 2 -1", "color Color { color [ 1 0 0 0 1 0 ] }"), "vrml f1: a Color list with fewer entries than vertices (a per-face list) is refused");
  bad(Vrml(kPts3, "0 1 2 -1", "color Color { }"), "vrml f1: a Color node without color [ is refused");
  bad(std::string("#VRML V2.0 utf8\nShape { geometry IndexedFaceSet { coord Coordinate { point [ 0 0 0, 1 0 0, 0 1 0 ] } coordIndex [ 0 1 2 -1 ] color Color { color [ 1 0 0, 0 1 0, 0 0 1"),
      "vrml f1: a file that ends inside the color list (never closed by ]) is refused");
  bad(Vrml(kPts3, "0 1 2 -1", "color Color { color [ 1 0 0, 0 1 0, 0 0 1, 5 ] }"), "vrml f1: a Color list with 10 numbers for 3 vertices is refused");
  { Mesh m; d8test::Check(Load(Vrml(kPts3, "0 1 2 -1", "color Color { color [ 1 0 0, 0 1 0, 0 0 1 ] }"), m) == Result::Ok && m.HasVertexColors(), "vrml f1: a Color list with one entry per vertex is accepted (negative control)"); }
  bad("", "vrml f1: an empty file is refused");
  { Mesh m; d8test::Check(Mesh::LoadVrml((std::filesystem::temp_directory_path() / "d8_missing_sq12.wrl").string(), m) == Result::Failed, "vrml f1: a missing file fails"); }
}
