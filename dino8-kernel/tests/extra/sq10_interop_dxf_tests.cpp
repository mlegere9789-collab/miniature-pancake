// SQ10 interop squad: DXF (ASCII) export and import of the kernel mesh as 3DFACE entities (Mesh::SaveDxf, Mesh::LoadDxf).
//
// Row D8-RHINO-CENSUS-0333 (DXF file format, mesh scope) -> Sq10InteropDxfWriteDecoded, Sq10InteropDxfReadForeignFiles, Sq10InteropDxfRefusals
//
// ORACLE. The public DXF file structure: the file is a flat list of (group code, value) pairs, the code an integer alone on its line (it may be
// padded with spaces) and the value alone on the next; `0 SECTION` followed by `2 <name>` opens a section and `0 ENDSEC` closes it; `0 EOF` ends the
// file and nothing after it is read; the HEADER section holds `9 $NAME` variables ($ACADVER names the release, AC1009 = R12); ENTITIES holds the
// model geometry, BLOCKS holds block definitions (their entities are not placed in the drawing), TABLES holds layers and other tables. A
// 3DFACE entity has the group codes 10/20/30, 11/21/31, 12/22/32, 13/23/33 for its four corners in order (x, y, z), 8 the layer, 62 the colour,
// 70 the edge-visibility flags; a triangle repeats the third corner as the fourth; any order of the codes within an entity is fine. The writer's
// output is decoded by the scanner in this file (it never calls Mesh::LoadDxf); the reader is fed files assembled in this file.
//
// Clauses (w = write, r = read):
//  w1 the file is the pair list HEADER($ACADVER AC1009), ENTITIES, then `0 ENDSEC`, `0 EOF`, one 3DFACE (with layer 8 = "0") per face in face order;
//  w2 each 3DFACE has the twelve coordinate codes in the order 10 20 30 11 21 31 12 22 32 13 23 33, each coordinate reading back as the very same float;
//  w3 a triangle repeats its third corner as the fourth, a quad has four distinct corners;
//  w4 an empty mesh is a file with the two sections and no entity;
//  r1 foreign files load: padded codes, CRLF, padded values, HEADER with other variables, TABLES with a layer named ENTITIES, BLOCKS with a 3DFACE of
//     its own, other entities (LINE), extra groups in the 3DFACE (5, 330, 100, 62, 70), the coordinate codes of a corner in any order, exponent form
//     numbers, junk after `0 EOF`;
//  r2 only 3DFACEs of the ENTITIES section are read (not those of BLOCKS); each 3DFACE makes its own vertices (no sharing); a repeated third corner makes
//     a triangle, four distinct corners a quad, in the corner order of the file;
//  r3 a file with an ENTITIES section without entities loads as an empty mesh;
//  r4 refusals: no ENTITIES section (also when the only `ENTITIES` is a layer name in TABLES), empty file, a 3DFACE missing any of its twelve coordinates,
//     a non-numeric coordinate, a group code line that is not an integer, a group code with no value line, a missing file.
// ============================================================================================================================================
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "sq8_interop_helpers.h"
#include "test_registry.h"

namespace {

using dino8::kernel::Mesh;
using dino8::kernel::Result;
using sq8i::MakeMesh;
using sq8i::TempPath;

using Pair = std::pair<int, std::string>;

// Splits a DXF text into (code, value) pairs; `ok` is false when a code line is not an integer or the number of lines is odd.
std::vector<Pair> Pairs(const std::string& text, bool& ok) {
  ok = true;
  std::vector<Pair> out;
  std::vector<std::string> lines = sq8i::SplitLines(text);
  if (lines.size() % 2 != 0) ok = false;
  for (size_t i = 0; i + 1 < lines.size(); i += 2) {
    char* end = nullptr;
    const long code = std::strtol(lines[i].c_str(), &end, 10);
    if (end == lines[i].c_str() || *end != '\0') ok = false;
    out.emplace_back(static_cast<int>(code), lines[i + 1]);
  }
  return out;
}

std::vector<int> Corners(const Mesh& m, int fi) {
  const ON_MeshFace& f = m.raw().m_F[fi];
  std::vector<int> c = {f.vi[0], f.vi[1], f.vi[2]};
  if (f.IsQuad()) c.push_back(f.vi[3]);
  return c;
}

bool LoadText(const std::string& text, Mesh& out) {
  const std::string path = TempPath("dxf_in.dxf");
  sq8i::WriteFileBytes(path, text);
  const bool ok = Mesh::LoadDxf(path, out) == Result::Ok;
  std::remove(path.c_str());
  return ok;
}

// Mesh D: quad [0,1,2,3] over awkward floats and two triangles.
//   p0 (1234.5678, -0.000123456, 98765.4321) p1 (4, 0, 0) p2 (4, 2, 1e-7) p3 (0, 2, 0) p4 (0, 0, 3) p5 (-7.25, 3.5, 2)
//   faces: quad [0,1,2,3]; triangle [0,3,4]; triangle [1,5,2]
const double kP[6][3] = {{1234.5678, -0.000123456, 98765.4321}, {4, 0, 0}, {4, 2, 1e-7}, {0, 2, 0}, {0, 0, 3}, {-7.25, 3.5, 2}};
Mesh MeshD() { return MakeMesh({{kP[0][0], kP[0][1], kP[0][2]}, {kP[1][0], kP[1][1], kP[1][2]}, {kP[2][0], kP[2][1], kP[2][2]}, {kP[3][0], kP[3][1], kP[3][2]}, {kP[4][0], kP[4][1], kP[4][2]}, {kP[5][0], kP[5][1], kP[5][2]}}, {{0, 1, 2, 3}, {0, 3, 4}, {1, 5, 2}}); }

D8_EXTRA_TEST(Sq10InteropDxfWriteDecoded) {
  const Mesh m = MeshD();
  const std::string path = TempPath("dxf_d.dxf");
  d8test::Check(m.SaveDxf(path) == Result::Ok, "SaveDxf of the quad+triangles mesh succeeds");
  const std::string text = sq8i::ReadFileBytes(path);
  std::remove(path.c_str());
  bool ok = false;
  const std::vector<Pair> p = Pairs(text, ok);
  d8test::Check(ok, "dxf: the file is an even number of lines and every code line is an integer (w1)");
  // 7 header/section pairs + 3 faces * (2 + 12) + ENDSEC + EOF = 7 + 42 + 2
  d8test::Check(p.size() == 51, "dxf: 51 pairs: 7 opening, 3 faces of 14 pairs, ENDSEC and EOF (w1)");
  if (p.size() != 51) return;
  const std::vector<Pair> head = {{0, "SECTION"}, {2, "HEADER"}, {9, "$ACADVER"}, {1, "AC1009"}, {0, "ENDSEC"}, {0, "SECTION"}, {2, "ENTITIES"}};
  bool h = true;
  for (size_t i = 0; i < head.size(); ++i) h = h && p[i] == head[i];
  d8test::Check(h, "dxf: the file opens with HEADER ($ACADVER AC1009) and the ENTITIES section (w1)");
  d8test::Check(p[49] == Pair(0, "ENDSEC") && p[50] == Pair(0, "EOF"), "dxf: the file closes with 0 ENDSEC and 0 EOF (w1)");
  const int codes[12] = {10, 20, 30, 11, 21, 31, 12, 22, 32, 13, 23, 33};
  const int faces[3][4] = {{0, 1, 2, 3}, {0, 3, 4, 4}, {1, 5, 2, 2}};  // a triangle repeats its third corner
  for (int f = 0; f < 3; ++f) {
    const size_t b = 7 + 14 * static_cast<size_t>(f);
    const std::string who = "face " + std::to_string(f);
    d8test::Check(p[b] == Pair(0, "3DFACE") && p[b + 1] == Pair(8, "0"), (who + ": a 3DFACE on layer 0 (w1)").c_str());
    bool codes_ok = true, values_ok = true;
    for (int k = 0; k < 12; ++k) {
      const Pair& pr = p[b + 2 + static_cast<size_t>(k)];
      codes_ok = codes_ok && pr.first == codes[k];
      const int corner = k / 3, axis = k % 3;
      values_ok = values_ok && std::strtof(pr.second.c_str(), nullptr) == static_cast<float>(kP[faces[f][corner]][axis]);
    }
    d8test::Check(codes_ok, (who + ": the twelve coordinate codes come in the order 10 20 30 11 21 31 12 22 32 13 23 33 (w2)").c_str());
    d8test::Check(values_ok, (who + ": every coordinate reads back as the float of the input corner, in the face's corner order (w2, w3)").c_str());
  }
  // w3: quad has four distinct corners, a triangle's third and fourth are the same text.
  d8test::Check(p[7 + 2 + 6].second != p[7 + 2 + 9].second || p[7 + 2 + 7].second != p[7 + 2 + 10].second, "dxf: the quad's third and fourth corners differ (w3)");
  for (int f = 1; f < 3; ++f) {
    const size_t b = 7 + 14 * static_cast<size_t>(f) + 2;
    d8test::Check(p[b + 6].second == p[b + 9].second && p[b + 7].second == p[b + 10].second && p[b + 8].second == p[b + 11].second,
                  ("dxf: triangle " + std::to_string(f) + " repeats its third corner as the fourth (w3)").c_str());
  }

  // w4: empty mesh.
  const std::string pe = TempPath("dxf_empty.dxf");
  d8test::Check(Mesh().SaveDxf(pe) == Result::Ok, "an empty mesh writes");
  bool eok = false;
  const std::vector<Pair> ep = Pairs(sq8i::ReadFileBytes(pe), eok);
  Mesh back;
  d8test::Check(eok && ep.size() == 9 && ep[6] == Pair(2, "ENTITIES") && ep[7] == Pair(0, "ENDSEC") && ep[8] == Pair(0, "EOF") && Mesh::LoadDxf(pe, back) == Result::Ok && back.FaceCount() == 0 &&
                    back.VertexCount() == 0,
                "dxf: an empty mesh is the two sections with no entity and reads back empty (w4, r3)");
  std::remove(pe.c_str());
  d8test::Check(m.SaveDxf(std::filesystem::temp_directory_path().string()) == Result::Failed, "SaveDxf to a directory path fails");

  // Round trip: unshared vertices (4 + 3 + 3), faces consecutive, positions float-exact.
  const std::string pr = TempPath("dxf_rt.dxf");
  Mesh r;
  d8test::Check(m.SaveDxf(pr) == Result::Ok && Mesh::LoadDxf(pr, r) == Result::Ok, "the written file loads again");
  std::remove(pr.c_str());
  d8test::Check(r.FaceCount() == 3 && r.VertexCount() == 10, "round trip: 3 faces and 10 vertices - one fresh set of corners per 3DFACE (r2)");
  if (r.FaceCount() == 3 && r.VertexCount() == 10) {
    d8test::Check(Corners(r, 0) == std::vector<int>({0, 1, 2, 3}) && Corners(r, 1) == std::vector<int>({4, 5, 6}) && Corners(r, 2) == std::vector<int>({7, 8, 9}), "round trip: faces are a quad and two triangles over consecutive vertices (r2)");
    bool pos = true;
    // positions: face 0 vertices 0..3 = P0..P3, face 1 vertices 4..6 = P0,P3,P4, face 2 vertices 7..9 = P1,P5,P2
    const int src[10] = {0, 1, 2, 3, 0, 3, 4, 1, 5, 2};
    for (int i = 0; i < 10; ++i)
      for (int k = 0; k < 3; ++k) pos = pos && r.raw().m_V[i][k] == static_cast<float>(kP[src[i]][k]);
    d8test::Check(pos, "round trip: every vertex comes back float-exact (w2)");
  }
}

D8_EXTRA_TEST(Sq10InteropDxfReadForeignFiles) {
  // A file in the form a CAD program writes (R2000 style), with CRLF line ends and padded codes.
  //   TABLES: a layer named ENTITIES (must not count as the ENTITIES section); BLOCKS: block B1 with a 3DFACE at (50,50,50) (must not be read);
  //   ENTITIES: a LINE (skipped), quad Q (0,0,0) (4,0,0) (4,2,0) (0,2,0) on layer WALLS with groups 5 330 100 62 70,
  //   triangle T (0,0,1) (4,0,1) (4,2,1) (13 = 12) with the codes of every corner in the order 20 10 30 and exponent notation for 4E0 and 1.0E+00,
  //   then `0 EOF` and junk that is not group code pairs.
  const std::string crlf = "\r\n";
  auto P = [&](const std::string& code, const std::string& value) { return code + crlf + value + crlf; };
  std::string f;
  f += P("  0", "SECTION") + P("  2", "HEADER") + P("  9", "$ACADVER") + P("  1", "AC1015") + P("  9", "$INSBASE") + P(" 10", "0.0") + P(" 20", "0.0") + P(" 30", "0.0") + P("  0", "ENDSEC");
  f += P("  0", "SECTION") + P("  2", "TABLES") + P("  0", "TABLE") + P("  2", "LAYER") + P(" 70", "1") + P("  0", "LAYER") + P("  2", "ENTITIES") + P(" 70", "0") + P(" 62", "7") + P("  6", "CONTINUOUS") +
       P("  0", "ENDTAB") + P("  0", "ENDSEC");
  f += P("  0", "SECTION") + P("  2", "BLOCKS") + P("  0", "BLOCK") + P("  8", "0") + P("  2", "B1") + P(" 70", "0") + P(" 10", "0.0") + P(" 20", "0.0") + P(" 30", "0.0") + P("  3", "B1") + P("  1", "") +
       P("  0", "3DFACE") + P("  8", "0") + P(" 10", "50") + P(" 20", "50") + P(" 30", "50") + P(" 11", "51") + P(" 21", "50") + P(" 31", "50") + P(" 12", "51") + P(" 22", "51") + P(" 32", "50") + P(" 13", "50") +
       P(" 23", "51") + P(" 33", "50") + P("  0", "ENDBLK") + P("  8", "0") + P("  0", "ENDSEC");
  f += P("  0", "SECTION") + P("  2", "ENTITIES");
  f += P("  0", "LINE") + P("  8", "0") + P(" 10", "0.0") + P(" 20", "0.0") + P(" 30", "0.0") + P(" 11", "9.0") + P(" 21", "9.0") + P(" 31", "9.0");
  f += P("  0", "3DFACE") + P("  5", "1A") + P("330", "1F") + P("100", "AcDbEntity") + P("  8", "WALLS") + P(" 62", "3") + P("100", "AcDbFace") + P(" 10", "0.0") + P(" 20", "0.0") + P(" 30", "0.0") +
       P(" 11", "4.0 ") + P(" 21", " 0.0") + P(" 31", "0.0") + P(" 12", "4.0") + P(" 22", "2.0") + P(" 32", "0.0") + P(" 13", "0.0") + P(" 23", "2.0") + P(" 33", "0.0") + P(" 70", "3");
  f += P("  0", "3DFACE") + P("  8", "WALLS") + P(" 20", "0.0") + P(" 10", "0.0") + P(" 30", "1.0") + P(" 21", "0.0") + P(" 11", "4E0") + P(" 31", "1.0E+00") + P(" 22", "2.0") + P(" 12", "4.0") + P(" 32", "1.0") +
       P(" 23", "2.0") + P(" 13", "4.0") + P(" 33", "1.0");
  f += P("  0", "ENDSEC") + P("  0", "EOF") + "this is not a group code pair" + crlf + "nor is this" + crlf;
  Mesh m;
  d8test::Check(LoadText(f, m), "dxf: the foreign R2000-style file loads (r1)");
  d8test::Check(m.FaceCount() == 2 && m.VertexCount() == 7, "dxf: two 3DFACEs of the ENTITIES section give 2 faces and 7 vertices (4 + 3): the BLOCKS face, the LINE and the layer named ENTITIES add nothing (r1, r2)");
  if (m.FaceCount() == 2 && m.VertexCount() == 7) {
    const float want[7][3] = {{0, 0, 0}, {4, 0, 0}, {4, 2, 0}, {0, 2, 0}, {0, 0, 1}, {4, 0, 1}, {4, 2, 1}};
    bool pos = true;
    for (int i = 0; i < 7; ++i)
      for (int k = 0; k < 3; ++k) pos = pos && m.raw().m_V[i][k] == want[i][k];
    d8test::Check(pos, "dxf: the seven corners are those of the quad and the triangle in file order, whatever the order of the codes (r1, r2)");
    d8test::Check(Corners(m, 0) == std::vector<int>({0, 1, 2, 3}) && m.raw().m_F[0].IsQuad(), "dxf: the first 3DFACE is one quad [0,1,2,3] (r2)");
    d8test::Check(Corners(m, 1) == std::vector<int>({4, 5, 6}) && !m.raw().m_F[1].IsQuad(), "dxf: the second 3DFACE (13 = 12) is one triangle [4,5,6] (r2)");
  }

  // r3: ENTITIES without entities, with a 3DFACE only in BLOCKS: loads as an empty mesh.
  std::string g;
  g += P("0", "SECTION") + P("2", "BLOCKS") + P("0", "BLOCK") + P("2", "B1") + P("0", "3DFACE") + P("10", "1") + P("20", "1") + P("30", "1") + P("11", "2") + P("21", "1") + P("31", "1") + P("12", "2") + P("22", "2") +
       P("32", "1") + P("13", "2") + P("23", "2") + P("33", "1") + P("0", "ENDBLK") + P("0", "ENDSEC");
  g += P("0", "SECTION") + P("2", "ENTITIES") + P("0", "ENDSEC") + P("0", "EOF");
  Mesh e;
  d8test::Check(LoadText(g, e) && e.FaceCount() == 0 && e.VertexCount() == 0, "dxf: an empty ENTITIES section loads as an empty mesh; the 3DFACE of BLOCKS is not geometry (r3)");

  // A 3DFACE before the first SECTION (outside every section) is not geometry either; the file still needs its ENTITIES section.
  std::string h;
  h += P("0", "3DFACE") + P("10", "1") + P("20", "1") + P("30", "1") + P("11", "2") + P("21", "1") + P("31", "1") + P("12", "2") + P("22", "2") + P("32", "1") + P("13", "2") + P("23", "2") + P("33", "1");
  h += P("0", "SECTION") + P("2", "ENTITIES") + P("0", "ENDSEC") + P("0", "EOF");
  Mesh o;
  d8test::Check(LoadText(h, o) && o.FaceCount() == 0, "dxf: a 3DFACE outside every section is not read (r2)");

  // A 3DFACE between two sections (after the ENDSEC of ENTITIES) is not geometry either.
  const std::string stray_face = P("0", "3DFACE") + P("10", "1") + P("20", "1") + P("30", "1") + P("11", "2") + P("21", "1") + P("31", "1") + P("12", "2") + P("22", "2") + P("32", "1") + P("13", "2") +
                                 P("23", "2") + P("33", "1");
  std::string after = P("0", "SECTION") + P("2", "ENTITIES") + stray_face + P("0", "ENDSEC") + stray_face + P("0", "EOF");
  Mesh am;
  d8test::Check(LoadText(after, am) && am.FaceCount() == 1 && am.VertexCount() == 3, "dxf: a 3DFACE after the ENDSEC of ENTITIES is not read, the one inside is (r2)");

  // The end-of-file marker ends the reading: a second SECTION after EOF would add a face if it were read.
  std::string z = P("0", "SECTION") + P("2", "ENTITIES") + P("0", "ENDSEC") + P("0", "EOF");
  z += P("0", "SECTION") + P("2", "ENTITIES") + P("0", "3DFACE") + P("10", "1") + P("20", "1") + P("30", "1") + P("11", "2") + P("21", "1") + P("31", "1") + P("12", "2") + P("22", "2") + P("32", "1") + P("13", "2") +
       P("23", "2") + P("33", "1");
  Mesh zm;
  d8test::Check(LoadText(z, zm) && zm.FaceCount() == 0, "dxf: nothing after the 0 EOF pair is read (r1)");

  // Quad with a distinct fourth corner stays a quad (fourth corner 0.5 away from the third).
  std::string q = P("0", "SECTION") + P("2", "ENTITIES") + P("0", "3DFACE") + P("10", "0") + P("20", "0") + P("30", "0") + P("11", "1") + P("21", "0") + P("31", "0") + P("12", "1") + P("22", "1") + P("32", "0") +
                  P("13", "1") + P("23", "1.5") + P("33", "0") + P("0", "ENDSEC") + P("0", "EOF");
  Mesh qm;
  d8test::Check(LoadText(q, qm) && qm.FaceCount() == 1 && qm.VertexCount() == 4 && qm.raw().m_F[0].IsQuad(), "dxf: a fourth corner 0.5 away from the third makes a quad (r2)");
}

D8_EXTRA_TEST(Sq10InteropDxfRefusals) {
  auto P = [](const std::string& code, const std::string& value) { return code + "\n" + value + "\n"; };
  auto face = [&](const std::string& skip_code, const std::string& bad_value_code = "", const std::string& bad_value = "") {
    std::string s = P("0", "3DFACE");
    const char* codes[12] = {"10", "20", "30", "11", "21", "31", "12", "22", "32", "13", "23", "33"};
    const char* vals[12] = {"0", "0", "0", "1", "0", "0", "1", "1", "0", "0", "1", "0"};
    for (int i = 0; i < 12; ++i) {
      if (skip_code == codes[i]) continue;
      s += P(codes[i], bad_value_code == codes[i] ? bad_value : vals[i]);
    }
    return s;
  };
  const std::string open = P("0", "SECTION") + P("2", "ENTITIES");
  const std::string close = P("0", "ENDSEC") + P("0", "EOF");
  Mesh ok;
  d8test::Check(LoadText(open + face("") + close, ok) && ok.FaceCount() == 1 && ok.VertexCount() == 4, "refusals: the control file (one complete 3DFACE) loads as one quad");

  struct Case {
    const char* name;
    std::string text;
  };
  std::vector<Case> bad = {
      {"empty file", ""},
      {"only a HEADER section", P("0", "SECTION") + P("2", "HEADER") + P("9", "$ACADVER") + P("1", "AC1009") + P("0", "ENDSEC") + P("0", "EOF")},
      {"ENTITIES only as a layer name in TABLES", P("0", "SECTION") + P("2", "TABLES") + P("0", "TABLE") + P("2", "LAYER") + P("0", "LAYER") + P("2", "ENTITIES") + P("0", "ENDTAB") + P("0", "ENDSEC") + P("0", "EOF")},
      {"a 3DFACE with a non-numeric x", open + face("", "10", "abc") + close},
      {"a 3DFACE with an empty z", open + face("", "30", "") + close},
      {"a coordinate given twice, the second not a number", open + face("") + P("10", "abc") + close},
      {"a group code that is not an integer", open + P("0", "3DFACE") + P("1x", "4") + close},
      {"a group code line left without a value", open + P("0", "3DFACE") + "8\n"},
      {"a garbage group code line inside ENTITIES", open + face("") + "not a code\nvalue\n" + close},
  };
  const char* codes[12] = {"10", "20", "30", "11", "21", "31", "12", "22", "32", "13", "23", "33"};
  for (const char* c : codes) bad.push_back({c, open + face(c) + close});
  int refused = 0;
  for (const Case& c : bad) {
    Mesh m;
    const bool loaded = LoadText(c.text, m);
    refused += loaded ? 0 : 1;
    const std::string name = c.name;
    const bool is_code = name.size() == 2 && std::isdigit(static_cast<unsigned char>(name[0]));
    d8test::Check(!loaded, (std::string("refusals: ") + (is_code ? "a 3DFACE without group code " : "") + c.name + " is refused (r4)").c_str());
  }
  d8test::Check(refused == static_cast<int>(bad.size()), "refusals: every bad file is refused");
  Mesh none;
  d8test::Check(Mesh::LoadDxf(TempPath("dxf_does_not_exist.dxf"), none) == Result::Failed, "refusals: a missing file is refused (r4)");
}

}  // namespace
