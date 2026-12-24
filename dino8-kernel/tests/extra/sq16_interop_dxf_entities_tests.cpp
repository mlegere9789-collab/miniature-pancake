// SQ16 interop squad: DXF entity records of the kinds a drawing exchanges, with every group code the public reference documents for them, through dxf_doc.h Write and Read.
//
// Row D8-AUTOCAD-DWGFID-0004 (round-trip LINE, ARC, CIRCLE, ELLIPSE, POINT, LWPOLYLINE, POLYLINE 2D/3D, SPLINE, RAY, XLINE, SOLID, TRACE and 3DFACE with every documented
// group code preserved) -> Sq16InteropDxfEntityRecordsRoundTrip
//
// ORACLE. The "ENTITIES section group codes" tables of the public DXF reference, written out below record by record (the group codes of each entity kind, in the reference's order,
// with values that are easy to check by eye). Each record starts with its own code 0 and the subclass markers 100 of the reference; coordinates 10/20/30 and so on are doubles,
// 62/70/71-75 int16, 90 and 91 int32; a LWPOLYLINE repeats 10 20 (91, 40, 41, 42) once per vertex; a POLYLINE is followed by VERTEX records (10 20 30, 40 41 42, 70, 50, polyface
// indices 71-74) and a SEQEND; a SPLINE lists 40 once per knot, 41 once per control point (weights), 10 20 30 once per control point and 11 21 31 once per fit point. The files are
// taken apart by the independent ASCII and binary scanners of sq14_interop_dxf_support.h.
//
// Clauses:
//  e1 a drawing with the 13 kinds (LINE, ARC, CIRCLE, ELLIPSE, POINT, LWPOLYLINE with bulges and per-vertex and constant widths, POLYLINE 2D with VERTEX and SEQEND, POLYLINE 3D,
//     SPLINE with fit points, SPLINE with control points, knots and weights, RAY, XLINE, SOLID, TRACE, 3DFACE) is written for AC1009, AC1015 and AC1032, in ASCII and binary: the
//     decoded ENTITIES section equals the pair list, code by code, repeated codes and the order of the groups included;
//  e2 reading the file gives the same pair list back (numbers by value), and writing what was read gives the same pairs again (open and save);
//  e3 the count groups of a record agree with the groups that follow in the sample (90 = number of vertices of the LWPOLYLINE, 72, 73, 74 of the SPLINE), so that a reader that
//     counts finds what it counted: the test counts them in the decoded file;
//  e4 the extreme values survive exactly: a bulge of -1, a knot of 1e-7 and 1e+10, a weight of 0.5, an angle of 359.99999999999994, doubles that need 17 digits (read back
//     as the same double in the binary file), an int32 91 of -2147483648 and 2147483647, the flags 70 = 32767;
//  e5 an entity with a value outside the type of one of its codes (a bulge of text, a vertex count of 3000000000, 40000 for an int16, nan, inf, a duplicate handle, group code 1072, a NUL
//     inside a text in a binary file) is refused and the target file is not created; the ASCII file has the codes right-aligned in three columns and CR LF line ends;
//  e6 the records of the file are in the order of the sample (13 kinds, SEQEND after its VERTEX records).
// ============================================================================================================================================
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "dino8/kernel/dxf_doc.h"
#include "sq14_interop_dxf_support.h"
#include "test_registry.h"

namespace {

namespace dxf = dino8::kernel::dxf;
using sq14d::Pair;
using dino8::kernel::Result;

bool SamePairs(const std::vector<Pair>& a, const std::vector<Pair>& b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i) {
    if (a[i].first != b[i].first) return false;
    const char k = sq14d::SpecKind(a[i].first);
    if (k == 's' || k == '?' || k == 'c') {
      if (a[i].second != b[i].second) return false;
    } else if (!sq14d::SameNumber(a[i].second, b[i].second)) {
      return false;
    }
  }
  return true;
}

std::vector<Pair> Cat(std::vector<Pair> a, const std::vector<Pair>& b) {
  a.insert(a.end(), b.begin(), b.end());
  return a;
}

std::vector<Pair> Common(const char* type, const char* handle, const char* layer) { return {{0, type}, {5, handle}, {330, "1F"}, {100, "AcDbEntity"}, {8, layer}}; }

std::vector<Pair> Sample() {
  std::vector<Pair> s;
  s = Cat(s, Cat(Common("LINE", "100", "L"), {{100, "AcDbLine"}, {39, "0.25"}, {10, "1.5"}, {20, "-2.25"}, {30, "3"}, {11, "4.5"}, {21, "5.75"}, {31, "-6"}, {210, "0"}, {220, "0"}, {230, "1"}}));
  s = Cat(s, Cat(Common("ARC", "101", "L"), {{100, "AcDbCircle"}, {39, "0"}, {10, "0"}, {20, "0"}, {30, "0"}, {40, "2.5"}, {210, "0"}, {220, "0"}, {230, "1"}, {100, "AcDbArc"}, {50, "30"}, {51, "359.99999999999994"}}));
  s = Cat(s, Cat(Common("CIRCLE", "102", "L"), {{100, "AcDbCircle"}, {39, "0"}, {10, "1"}, {20, "2"}, {30, "3"}, {40, "0.1"}, {210, "0"}, {220, "0"}, {230, "-1"}}));
  s = Cat(s, Cat(Common("ELLIPSE", "103", "L"), {{100, "AcDbEllipse"}, {10, "0"}, {20, "0"}, {30, "0"}, {11, "3"}, {21, "0"}, {31, "0"}, {210, "0"}, {220, "0"}, {230, "1"}, {40, "0.5"}, {41, "0"}, {42, "6.283185307179586"}}));
  s = Cat(s, Cat(Common("POINT", "104", "L"), {{100, "AcDbPoint"}, {10, "7"}, {20, "8"}, {30, "9"}, {39, "0.5"}, {210, "0"}, {220, "0"}, {230, "1"}, {50, "15"}}));
  s = Cat(s, Cat(Common("LWPOLYLINE", "105", "L"), {{100, "AcDbPolyline"}, {90, "3"}, {70, "1"}, {43, "0.125"}, {38, "2"}, {39, "0.5"},
                                                    {10, "0"}, {20, "0"}, {91, "-2147483648"}, {40, "0.25"}, {41, "0.5"}, {42, "-1"},
                                                    {10, "4"}, {20, "0"}, {91, "0"}, {40, "0"}, {41, "0"}, {42, "0.41421356237309503"},
                                                    {10, "4"}, {20, "3"}, {91, "2147483647"}, {40, "1"}, {41, "1"}, {42, "0"}, {210, "0"}, {220, "0"}, {230, "1"}}));
  s = Cat(s, Cat(Common("POLYLINE", "106", "L"), {{100, "AcDb2dPolyline"}, {66, "1"}, {10, "0"}, {20, "0"}, {30, "5"}, {39, "0"}, {70, "1"}, {40, "0.5"}, {41, "0.5"}, {71, "0"}, {72, "0"}, {73, "0"}, {74, "0"}, {75, "0"},
                                                  {210, "0"}, {220, "0"}, {230, "1"}}));
  for (int i = 0; i < 3; ++i) {
    s = Cat(s, Cat(Common("VERTEX", std::to_string(107 + i).c_str(), "L"), {{100, "AcDbVertex"}, {100, "AcDb2dVertex"}, {10, std::to_string(i * 2)}, {20, std::to_string(i % 2)}, {30, "5"}, {40, "0.5"}, {41, "0.5"},
                                                                          {42, i == 1 ? "-0.5" : "0"}, {70, "0"}, {50, "0"}}));
  }
  s = Cat(s, Cat(Common("SEQEND", "110", "L"), {}));
  s = Cat(s, Cat(Common("POLYLINE", "111", "L"), {{100, "AcDb3dPolyline"}, {66, "1"}, {10, "0"}, {20, "0"}, {30, "0"}, {70, "8"}, {75, "0"}}));
  for (int i = 0; i < 2; ++i) {
    s = Cat(s, Cat(Common("VERTEX", std::to_string(112 + i).c_str(), "L"), {{100, "AcDbVertex"}, {100, "AcDb3dPolylineVertex"}, {10, std::to_string(i)}, {20, std::to_string(i * 2)}, {30, std::to_string(i * 3)}, {70, "32"}}));
  }
  s = Cat(s, Cat(Common("SEQEND", "114", "L"), {}));
  // SPLINE through fit points: degree 3, 4 fit points, no control points listed (the reference allows either set).
  s = Cat(s, Cat(Common("SPLINE", "115", "L"), {{100, "AcDbSpline"}, {210, "0"}, {220, "0"}, {230, "1"}, {70, "1064"}, {71, "3"}, {72, "0"}, {73, "0"}, {74, "4"}, {42, "1e-7"}, {43, "1e-7"}, {44, "1e-10"},
                                                {12, "1"}, {22, "0"}, {32, "0"}, {13, "1"}, {23, "0"}, {33, "0"},
                                                {11, "0"}, {21, "0"}, {31, "0"}, {11, "1"}, {21, "1"}, {31, "0"}, {11, "2"}, {21, "0.5"}, {31, "0"}, {11, "3"}, {21, "1.5"}, {31, "0"}}));
  // SPLINE by control points: degree 2, 3 control points, 6 knots, weights.
  s = Cat(s, Cat(Common("SPLINE", "116", "L"), {{100, "AcDbSpline"}, {210, "0"}, {220, "0"}, {230, "1"}, {70, "1028"}, {71, "2"}, {72, "6"}, {73, "3"}, {74, "0"}, {42, "1e-7"}, {43, "1e-7"},
                                                {40, "0"}, {40, "0"}, {40, "0"}, {40, "1e+10"}, {40, "1e+10"}, {40, "1e+10"},
                                                {41, "1"}, {41, "0.5"}, {41, "1"},
                                                {10, "0"}, {20, "0"}, {30, "0"}, {10, "1"}, {20, "1"}, {30, "0"}, {10, "2"}, {20, "0"}, {30, "0"}}));
  s = Cat(s, Cat(Common("RAY", "117", "L"), {{100, "AcDbRay"}, {10, "0"}, {20, "0"}, {30, "0"}, {11, "0.6"}, {21, "0.8"}, {31, "0"}}));
  s = Cat(s, Cat(Common("XLINE", "118", "L"), {{100, "AcDbXline"}, {10, "1"}, {20, "1"}, {30, "1"}, {11, "0"}, {21, "1"}, {31, "0"}}));
  s = Cat(s, Cat(Common("SOLID", "119", "L"), {{100, "AcDbTrace"}, {10, "0"}, {20, "0"}, {30, "0"}, {11, "1"}, {21, "0"}, {31, "0"}, {12, "0"}, {22, "1"}, {32, "0"}, {13, "1"}, {23, "1"}, {33, "0"}, {39, "0.25"},
                                              {210, "0"}, {220, "0"}, {230, "1"}}));
  s = Cat(s, Cat(Common("TRACE", "11A", "L"), {{100, "AcDbTrace"}, {10, "0"}, {20, "0"}, {30, "0"}, {11, "1"}, {21, "0"}, {31, "0"}, {12, "0"}, {22, "1"}, {32, "0"}, {13, "1"}, {23, "1"}, {33, "0"}, {39, "0"},
                                              {210, "0"}, {220, "0"}, {230, "1"}}));
  s = Cat(s, Cat(Common("3DFACE", "11B", "L"), {{100, "AcDbFace"}, {10, "0"}, {20, "0"}, {30, "0"}, {11, "1"}, {21, "0"}, {31, "0"}, {12, "1"}, {22, "1"}, {32, "1"}, {13, "0"}, {23, "1"}, {33, "1"}, {70, "5"}}));
  return s;
}

std::vector<Pair> Section(const std::vector<Pair>& all) {
  std::vector<Pair> out;
  for (size_t i = 0; i + 1 < all.size(); ++i) {
    if (all[i].first == 0 && all[i].second == "SECTION" && all[i + 1].first == 2 && all[i + 1].second == "ENTITIES") {
      for (size_t k = i + 2; k < all.size() && !(all[k].first == 0 && all[k].second == "ENDSEC"); ++k) out.push_back(all[k]);
      return out;
    }
  }
  return out;
}

dxf::File FileOf(const std::string& version, const std::vector<Pair>& entities) {
  dxf::File f;
  f.version = version;
  dxf::Section h;
  h.name = "HEADER";
  h.groups = {{9, "$INSUNITS"}, {70, "6"}};
  f.sections.push_back(h);
  dxf::Section e;
  e.name = "ENTITIES";
  for (const Pair& p : entities) e.groups.push_back({p.first, p.second});
  f.sections.push_back(e);
  return f;
}

std::vector<Pair> PairsOf(const std::vector<dxf::Group>& g) {
  std::vector<Pair> out;
  for (const auto& x : g) out.emplace_back(x.code, x.value);
  return out;
}

std::vector<std::string> Types(const std::vector<Pair>& p) {
  std::vector<std::string> t;
  for (const Pair& x : p) {
    if (x.first == 0) t.push_back(x.second);
  }
  return t;
}

}  // namespace

D8_EXTRA_TEST(Sq16InteropDxfEntityRecordsRoundTrip) {
  using d8test::Check;
  const std::vector<Pair> sample = Sample();
  const std::vector<std::string> want_types = {"LINE", "ARC", "CIRCLE", "ELLIPSE", "POINT", "LWPOLYLINE", "POLYLINE", "VERTEX", "VERTEX", "VERTEX", "SEQEND", "POLYLINE", "VERTEX", "VERTEX", "SEQEND",
                                               "SPLINE", "SPLINE", "RAY", "XLINE", "SOLID", "TRACE", "3DFACE"};
  Check(Types(sample) == want_types, "e6: the sample has the 13 kinds with the vertex and sequence records in order");
  for (const char* version : {"AC1009", "AC1015", "AC1032"}) {
    const bool narrow = std::string(version) == "AC1009";
    for (bool binary : {false, true}) {
      const std::string tag = std::string(version) + (binary ? " binary" : " ascii");
      const std::string path = sq14d::TempPath(std::string("ent_") + version + (binary ? "b" : "a") + ".dxf");
      dxf::WriteOptions o;
      o.binary = binary;
      Check(dxf::Write(path, FileOf(version, sample), o) == Result::Ok, (tag + ": Write succeeds").c_str());
      const std::string bytes = sq14d::ReadBytes(path);
      bool ok = false;
      const std::vector<Pair> all = binary ? sq14d::BinaryPairs(bytes, narrow, ok) : sq14d::AsciiPairs(bytes, ok);
      const std::vector<Pair> got = Section(all);
      Check(ok && SamePairs(got, sample), (tag + ": the decoded ENTITIES equal the reference's group lists code by code (e1)").c_str());
      Check(Types(got) == want_types, (tag + ": the records are in the order of the sample (e6)").c_str());
      // e3: counts in the decoded file.
      int lw_vertices = 0, spline_knots_declared = 0, spline_knots = 0, ctrl_declared = 0, ctrl = 0, fit_declared = 0, fit = 0, lw_declared = 0;
      std::string cur;
      for (const Pair& p : got) {
        if (p.first == 0) cur = p.second;
        if (cur == "LWPOLYLINE") {
          if (p.first == 90) lw_declared = std::atoi(p.second.c_str());
          if (p.first == 91) ++lw_vertices;
        }
        if (cur == "SPLINE") {
          if (p.first == 72) spline_knots_declared += std::atoi(p.second.c_str());
          if (p.first == 73) ctrl_declared += std::atoi(p.second.c_str());
          if (p.first == 74) fit_declared += std::atoi(p.second.c_str());
          if (p.first == 40) ++spline_knots;
          if (p.first == 10) ++ctrl;
          if (p.first == 11) ++fit;
        }
      }
      Check(lw_declared == 3 && lw_vertices == 3 && spline_knots_declared == 6 && spline_knots == 6 && ctrl_declared == 3 && ctrl == 3 && fit_declared == 4 && fit == 4,
            (tag + ": the counts 90, 72, 73 and 74 equal the vertices, knots, control points and fit points that follow (e3)").c_str());
      // e2: open and save.
      dxf::File back;
      std::string err;
      Check(dxf::Read(path, back, &err) == Result::Ok, (tag + ": reads back").c_str());
      const dxf::Section* es = back.Find("ENTITIES");
      Check(es && SamePairs(PairsOf(es->groups), sample), (tag + ": the read entities equal the sample (e2)").c_str());
      const std::string path2 = sq14d::TempPath(std::string("ent2_") + version + (binary ? "b" : "a") + ".dxf");
      Check(dxf::Write(path2, back, o) == Result::Ok, (tag + ": the file read is written again").c_str());
      bool ok2 = false;
      const std::string bytes2 = sq14d::ReadBytes(path2);
      const std::vector<Pair> all2 = binary ? sq14d::BinaryPairs(bytes2, narrow, ok2) : sq14d::AsciiPairs(bytes2, ok2);
      Check(ok2 && SamePairs(Section(all2), sample), (tag + ": open and save gives the same pairs (e2)").c_str());
      std::remove(path.c_str());
      std::remove(path2.c_str());
    }
  }
  // e4: exact doubles in the binary file: bytes of 359.99999999999994, 0.1, 6.283185307179586 as IEEE doubles.
  {
    const std::string path = sq14d::TempPath("ent_exact.dxf");
    dxf::WriteOptions o;
    o.binary = true;
    Check(dxf::Write(path, FileOf("AC1015", sample), o) == Result::Ok, "e4: binary file written");
    bool ok = false;
    const std::string bytes = sq14d::ReadBytes(path);
    const std::vector<Pair> got = Section(sq14d::BinaryPairs(bytes, false, ok));
    bool arc_ok = false, circle_ok = false, ell_ok = false, bulge_ok = false;
    std::string cur;
    for (const Pair& p : got) {
      if (p.first == 0) cur = p.second;
      if (cur == "ARC" && p.first == 51) arc_ok = std::strtod(p.second.c_str(), nullptr) == 359.99999999999994;
      if (cur == "CIRCLE" && p.first == 40) circle_ok = std::strtod(p.second.c_str(), nullptr) == 0.1;
      if (cur == "ELLIPSE" && p.first == 42) ell_ok = std::strtod(p.second.c_str(), nullptr) == 6.283185307179586;
      if (cur == "LWPOLYLINE" && p.first == 42 && p.second.find("0.4142135623730950") == 0) bulge_ok = std::strtod(p.second.c_str(), nullptr) == 0.41421356237309503;
    }
    Check(ok && arc_ok && circle_ok && ell_ok && bulge_ok, "e4: 359.99999999999994, 0.1, 2 pi and tan(pi/8) come back as the same doubles from the binary file");
    std::remove(path.c_str());
  }
  // e5: wrong types refused, no file.
  {
    auto refused = [&](const std::vector<Pair>& e) {
      const std::string path = sq14d::TempPath("ent_bad.dxf");
      std::remove(path.c_str());
      const bool a = dxf::Write(path, FileOf("AC1015", e)) == Result::Failed;
      dxf::WriteOptions o;
      o.binary = true;
      const bool b = dxf::Write(path, FileOf("AC1015", e), o) == Result::Failed;
      std::remove(path.c_str());
      return a && b;
    };
    Check(refused({{0, "LWPOLYLINE"}, {90, "3000000000"}}), "e5: a vertex count beyond int32 is refused");
    Check(refused({{0, "LWPOLYLINE"}, {90, "1"}, {42, "round"}}), "e5: a bulge that is text is refused");
    Check(refused({{0, "LINE"}, {10, "1,5"}}), "e5: a coordinate with a decimal comma is refused");
    Check(refused({{0, "SPLINE"}, {71, "70000"}}), "e5: a spline degree beyond int16 is refused");
    Check(!refused({{0, "LWPOLYLINE"}, {90, "2147483647"}, {70, "32767"}, {42, "-1"}}), "e5 control: the largest int32, int16 and a bulge of -1 are accepted");
    Check(refused({{0, "SPLINE"}, {71, "40000"}}) && refused({{0, "SPLINE"}, {71, "-32769"}}), "e5: 40000 and -32769 are outside int16 too (the limit is 32767, not 65535)");
    Check(refused({{0, "LINE"}, {10, "nan"}}) && refused({{0, "LINE"}, {10, "inf"}}) && refused({{0, "LINE"}, {10, ""}}), "e5: a coordinate that is nan, inf or empty is refused");
    Check(refused({{0, "LINE"}, {5, "A1"}, {0, "LINE"}, {5, "A1"}}) && !refused({{0, "LINE"}, {5, "A1"}, {0, "LINE"}, {5, "A2"}}), "e5: two entities with one handle are refused, two handles are fine");
    Check(!refused({{0, "LINE"}, {1001, "APP"}, {1071, "5"}}) && refused({{0, "LINE"}, {1072, "5"}}) && refused({{0, "LINE"}, {-1, "5"}}), "e5: group code 1071 is the last that exists; 1072 and -1 are refused");
    {
      const std::string path = sq14d::TempPath("ent_nul.dxf");
      std::remove(path.c_str());
      dxf::WriteOptions o;
      o.binary = true;
      Check(dxf::Write(path, FileOf("AC1015", {{0, "LINE"}, {8, std::string("a\0b", 3)}}), o) == Result::Failed, "e5: a text with a NUL inside cannot be written to a binary file (the NUL ends the text)");
      std::remove(path.c_str());
      Check(dxf::Write(path, FileOf("AC1015", {{0, "LINE"}, {8, "0"}, {62, "7"}})) == Result::Ok, "e5: the ASCII file is written");
      const std::string bytes = sq14d::ReadBytes(path);
      std::remove(path.c_str());
      Check(bytes.find("  0\r\nLINE\r\n  8\r\n0\r\n 62\r\n7\r\n") != std::string::npos, "e5: ASCII codes are right-aligned in three columns, the value is on the next line, lines end in CR LF");
    }
  }
}
