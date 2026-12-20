// SQ12 interop squad: X3D (.x3d, XML encoding) export and import of the kernel mesh (Mesh::SaveX3d, Mesh::LoadX3d).
//
// Rows: D8-BLENDER-CENSUS-2303 (X3D Extensible 3D file format), D8-BLENDER-CENSUS-0207 (import an X3D file), D8-BLENDER-CENSUS-0209 (export an X3D file)
//       -> Sq12InteropX3dWriteDecoded, Sq12InteropX3dReadForms, Sq12InteropX3dRefusals
//
// ORACLE. X3D, ISO/IEC 19775-1 (abstract) and 19776-1 (XML encoding): the document element `X3D` (attributes profile, version) holds `Scene`; a `Shape`
// holds geometry; `IndexedFaceSet` has the field coordIndex (MFInt32: the corner indices of each polygon followed by -1), colorPerVertex (default
// true) and the children `Coordinate` (field point, MFVec3f: x y z per point) and `Color` (field color, MFColor: r g b in 0..1 per point when colorPerVertex
// is true). In the XML encoding the values of a multiple-value field are separated by blanks and/or commas, and an attribute value may be written in
// double or single quotes with blanks around the =. The writer's file is taken apart by the XML parser in sq12_interop_xml.h (never by Mesh::LoadX3d); every
// number is compared as the float it parses to (strtof) with the stored float; a colour byte c is written as c / 255 and read back as round(255 x). The
// reader is fed files assembled here (one in the way Blender's exporter writes numbers: comma separated).
//
// Clauses:
//  w1 the root is X3D with profile "Interchange" and version "3.3" holding Scene > Shape > IndexedFaceSet, which holds Coordinate (and Color only with colours);
//  w2 coordIndex lists the faces in order, a quad as four indices and a triangle as three, each followed by -1 (the quad stays one polygon);
//  w3 point holds three numbers per vertex, each reading back as exactly the stored float (awkward floats 1234.5678, -0.000123456, 98765.4321, 1e-7 included);
//  w4 a mesh without vertex colours has no Color element and no colorPerVertex attribute; with colours: colorPerVertex="true" and a Color whose color has
//     three numbers in [0,1] per vertex with 255 x the number within 1e-5 of the stored byte (eight decimals: error below 1.3e-6) (bytes 0, 1, 127, 128, 254, 255 used);
//  w5 an empty mesh has an empty coordIndex and an empty point and loads back as an empty mesh; an unwritable path fails;
//  w6 reading the written file back gives the same vertex floats, faces (quad stays quad) and colour bytes;
//  r1 a file in the style of other exporters (comma separated lists, single quoted attributes, blanks around =, line breaks inside values, ccw, solid and DEF
//     attributes, an Appearance and a Transform around the shape that are not read) loads the vertices and faces it says;
//  r2 a pentagon face is cut into three counter-clockwise triangles that add up to its area; a mesh with a triangle, a quad and a pentagon has 1 + 1 + 3 faces;
//  r3 colours: 1 0 0, 0 1 0, 0 0 1, 0.5 0.5 0.5, 2 (clamped to 255), -1 (clamped to 0) give the bytes (255,0,0) (0,255,0) (0,0,255) (128,128,128) (255,..) (0,..);
//  f1 refusals (the load fails; each with the accepted file as negative control): the root is not X3D, no Coordinate, a Coordinate without point, an attribute
//     named xpoint (not point), a point count not divisible by 3, a nan or inf or 1e39 coordinate, a coordinate that is not a number, an index equal to the
//     vertex count, an index -2, a polygon of two corners, a run not closed by -1, no IndexedFaceSet, no coordIndex, a Color count different from the vertex
//     count (a per-face colour list), a Color without color attribute, an empty and a missing file.
// ============================================================================================================================================
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "sq12_interop_xml.h"
#include "sq8_interop_helpers.h"
#include "test_registry.h"

namespace {

using dino8::kernel::Color;
using dino8::kernel::Mesh;
using dino8::kernel::Result;
using sq12x::Node;
using sq8i::MakeMesh;
using sq8i::TempPath;

Mesh MeshD() {
  return MakeMesh({{1234.5678, -0.000123456, 98765.4321}, {4, 0, 0}, {4, 2, 1e-7}, {0, 2, 0}, {0, 0, 3}, {-7.25, 3.5, 2}}, {{0, 1, 2, 3}, {1, 4, 2}, {3, 2, 5}});
}

std::string Written(const Mesh& m, Result& r) {
  const std::string path = TempPath("sq12_x3d_out.x3d");
  r = m.SaveX3d(path);
  const std::string text = sq8i::ReadFileBytes(path);
  std::remove(path.c_str());
  return text;
}

Result Load(const std::string& text, Mesh& out) {
  const std::string path = TempPath("sq12_x3d_in.x3d");
  sq8i::WriteFileBytes(path, text);
  const Result r = Mesh::LoadX3d(path, out);
  std::remove(path.c_str());
  return r;
}

std::vector<std::string> Words(const std::string& s) {
  std::vector<std::string> w;
  std::string cur;
  for (char c : s + " ") {
    if (std::isspace(static_cast<unsigned char>(c))) {
      if (!cur.empty()) w.push_back(cur);
      cur.clear();
    } else {
      cur.push_back(c);
    }
  }
  return w;
}

const Node* Ifs(const Node& root) {
  const Node* sc = root.Child("Scene");
  const Node* sh = sc ? sc->Child("Shape") : nullptr;
  return sh ? sh->Child("IndexedFaceSet") : nullptr;
}

// A minimal X3D around the given IndexedFaceSet attribute text and children.
std::string X3d(const std::string& coord_index, const std::string& children, const std::string& root_attrs = " profile='Interchange' version='3.3'") {
  return "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<X3D" + root_attrs + "><Scene><Shape><IndexedFaceSet coordIndex=\"" + coord_index + "\">" + children +
         "</IndexedFaceSet></Shape></Scene></X3D>";
}
const char* kPts3 = "<Coordinate point=\"0 0 0 1 0 0 0 1 0\"/>";

}  // namespace

D8_EXTRA_TEST(Sq12InteropX3dWriteDecoded) {
  Result r = Result::Failed;
  const Mesh d = MeshD();
  const std::string text = Written(d, r);
  d8test::Check(r == Result::Ok, "x3d: the awkward mesh is written");
  Node root;
  d8test::Check(sq12x::Parse(text, root) && root.name == "X3D", "x3d w1: the file is well formed XML with the root X3D");
  d8test::Check(root.Attr("profile") == "Interchange" && root.Attr("version") == "3.3", "x3d w1: profile Interchange, version 3.3");
  const Node* ifs = Ifs(root);
  d8test::Check(ifs != nullptr && root.kids.size() == 1 && root.kids[0].name == "Scene", "x3d w1: X3D > Scene > Shape > IndexedFaceSet");
  if (!ifs) return;
  d8test::Check(ifs->kids.size() == 1 && ifs->kids[0].name == "Coordinate", "x3d w4: only a Coordinate child for a mesh without colours (no Color element)");
  d8test::Check(!ifs->HasAttr("colorPerVertex"), "x3d w4: no colorPerVertex attribute without colours");
  // w2
  const std::vector<std::string> ci = Words(ifs->Attr("coordIndex"));
  const std::vector<std::string> want = {"0", "1", "2", "3", "-1", "1", "4", "2", "-1", "3", "2", "5", "-1"};
  d8test::Check(ci == want, "x3d w2: coordIndex is 0 1 2 3 -1 1 4 2 -1 3 2 5 -1 (the quad stays one polygon)");
  // w3
  const Node* co = ifs->Child("Coordinate");
  const std::vector<std::string> pt = co ? Words(co->Attr("point")) : std::vector<std::string>();
  bool exact = pt.size() == 18;
  for (int i = 0; exact && i < 6; ++i) {
    const ON_3fPoint& p = d.raw().m_V[i];
    exact = std::strtof(pt[3 * i].c_str(), nullptr) == p.x && std::strtof(pt[3 * i + 1].c_str(), nullptr) == p.y && std::strtof(pt[3 * i + 2].c_str(), nullptr) == p.z;
  }
  d8test::Check(exact, "x3d w3: 18 numbers, each reading back as exactly the stored float");
  d8test::Check(std::strtof("1234.57", nullptr) != 1234.5678f, "x3d: (oracle) six significant digits would not reproduce 1234.5678");

  // w4: colours.
  Mesh c = MakeMesh({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {1, 1, 1}, {2, 2, 2}}, {{0, 1, 2}, {0, 1, 3}, {2, 3, 4}, {3, 4, 5}});
  const std::vector<Color> cols = {{0, 1, 127}, {128, 254, 255}, {255, 0, 128}, {1, 2, 3}, {254, 253, 252}, {127, 128, 129}};
  c.SetVertexColors(cols);
  const std::string tc = Written(c, r);
  Node croot;
  d8test::Check(r == Result::Ok && sq12x::Parse(tc, croot) && Ifs(croot) != nullptr, "x3d w4: a coloured mesh is written as well formed XML");
  const Node* cifs = Ifs(croot);
  if (cifs) {
    d8test::Check(cifs->Attr("colorPerVertex") == "true" && cifs->kids.size() == 2 && cifs->kids[0].name == "Coordinate" && cifs->kids[1].name == "Color", "x3d w4: colorPerVertex true and Coordinate then Color children");
    const std::vector<std::string> cv = Words(cifs->Child("Color") ? cifs->Child("Color")->Attr("color") : "");
    bool ok = cv.size() == 18;
    for (int i = 0; ok && i < 6; ++i) {
      const double v[3] = {std::atof(cv[3 * i].c_str()), std::atof(cv[3 * i + 1].c_str()), std::atof(cv[3 * i + 2].c_str())};
      const int want3[3] = {cols[static_cast<size_t>(i)].r, cols[static_cast<size_t>(i)].g, cols[static_cast<size_t>(i)].b};
      for (int k = 0; k < 3; ++k) ok = ok && v[k] >= 0.0 && v[k] <= 1.0 && std::fabs(v[k] * 255.0 - want3[k]) < 1e-5;
    }
    d8test::Check(ok, "x3d w4: three numbers in [0,1] per vertex, 255 x number within 1e-5 of the stored byte (0, 1, 127, 128, 254, 255 among them)");
  }
  // w6 colours round trip.
  Mesh cb;
  d8test::Check(Load(tc, cb) == Result::Ok && cb.HasVertexColors() && cb.raw().m_V.Count() == 6, "x3d w6: the coloured file loads with vertex colours");
  bool colsame = cb.HasVertexColors();
  for (int i = 0; colsame && i < 6; ++i) {
    const Color got = cb.VertexColorAt(i);
    colsame = got.r == cols[static_cast<size_t>(i)].r && got.g == cols[static_cast<size_t>(i)].g && got.b == cols[static_cast<size_t>(i)].b;
  }
  d8test::Check(colsame, "x3d w6: every colour byte survives the round trip");

  // w5: empty.
  Mesh empty;
  const std::string te = Written(empty, r);
  Node er;
  d8test::Check(r == Result::Ok && sq12x::Parse(te, er) && Ifs(er) && Ifs(er)->Attr("coordIndex").find_first_not_of(" \t\n") == std::string::npos &&
                    Ifs(er)->Child("Coordinate") && Ifs(er)->Child("Coordinate")->Attr("point").find_first_not_of(" \t\n") == std::string::npos,
                "x3d w5: an empty mesh has an empty coordIndex and an empty point");
  Mesh eb;
  d8test::Check(Load(te, eb) == Result::Ok && eb.raw().m_V.Count() == 0 && eb.raw().m_F.Count() == 0, "x3d w5: it loads back as an empty mesh");
  d8test::Check(d.SaveX3d((std::filesystem::temp_directory_path() / "d8_no_such_dir_sq12" / "x.x3d").string()) == Result::Failed, "x3d w5: an unwritable path fails");

  // w6.
  Mesh rt;
  d8test::Check(Load(text, rt) == Result::Ok && rt.raw().m_V.Count() == 6 && rt.raw().m_F.Count() == 3 && !rt.HasVertexColors(), "x3d w6: the file loads as 6 vertices, 3 faces and no colours");
  bool same = rt.raw().m_V.Count() == 6;
  for (int i = 0; same && i < 6; ++i) same = rt.raw().m_V[i].x == d.raw().m_V[i].x && rt.raw().m_V[i].y == d.raw().m_V[i].y && rt.raw().m_V[i].z == d.raw().m_V[i].z;
  for (int i = 0; same && i < 3; ++i) {
    const ON_MeshFace &a = rt.raw().m_F[i], &b = d.raw().m_F[i];
    same = a.IsQuad() == b.IsQuad() && a.vi[0] == b.vi[0] && a.vi[1] == b.vi[1] && a.vi[2] == b.vi[2] && (!a.IsQuad() || a.vi[3] == b.vi[3]);
  }
  d8test::Check(same, "x3d w6: the vertex floats are the same and the quad stays a quad, the triangles stay triangles");
}

D8_EXTRA_TEST(Sq12InteropX3dReadForms) {
  // r1: a file in the style of other exporters.
  const std::string foreign =
      "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<!DOCTYPE X3D PUBLIC \"ISO//Web3D//DTD X3D 3.3//EN\" \"http://www.web3d.org/specifications/x3d-3.3.dtd\">\n"
      "<X3D version = \"3.3\"\n     profile = 'Immersive'>\n <Scene>\n  <Transform DEF='T' translation='0 0 0'>\n   <Shape>\n    <Appearance><Material diffuseColor='0.8 0.8 0.8'/></Appearance>\n"
      "    <IndexedFaceSet DEF = \"mesh\" ccw=\"true\" solid='false' coordIndex = '0 2 1 -1, 0 1 3 -1,\n 0 3 2 -1, 1 2 3 -1'>\n"
      "     <Coordinate DEF=\"c\" point='0 0 0,\n 1 0 0, 0 1.0 0,\n 0 0 1E0'/>\n    </IndexedFaceSet>\n   </Shape>\n  </Transform>\n </Scene>\n</X3D>\n";
  Mesh m;
  d8test::Check(Load(foreign, m) == Result::Ok, "x3d r1: a comma separated, single quoted file with attributes, an Appearance and a Transform loads");
  d8test::Check(m.raw().m_V.Count() == 4 && m.raw().m_F.Count() == 4, "x3d r1: 4 vertices and 4 faces");
  if (m.raw().m_V.Count() == 4 && m.raw().m_F.Count() == 4) {
    d8test::Check(m.raw().m_V[1].x == 1.0f && m.raw().m_V[2].y == 1.0f && m.raw().m_V[3].z == 1.0f && m.raw().m_V[0].x == 0.0f, "x3d r1: the points are (0,0,0) (1,0,0) (0,1,0) (0,0,1) (1E0 is 1)");
    const int want[4][3] = {{0, 2, 1}, {0, 1, 3}, {0, 3, 2}, {1, 2, 3}};
    bool ok = true;
    for (int i = 0; i < 4; ++i) ok = ok && !m.raw().m_F[i].IsQuad() && m.raw().m_F[i].vi[0] == want[i][0] && m.raw().m_F[i].vi[1] == want[i][1] && m.raw().m_F[i].vi[2] == want[i][2];
    d8test::Check(ok, "x3d r1: the faces are (0,2,1) (0,1,3) (0,3,2) (1,2,3), commas read as blanks");
  }
  // r2: polygons.
  Mesh p;
  const std::string pent = X3d("0 1 2 -1 0 1 2 3 -1 0 1 2 3 4 -1", "<Coordinate point=\"0 0 0  1 0 0  1 1 0  0.5 1.5 0  0 1 0\"/>");
  d8test::Check(Load(pent, p) == Result::Ok && p.raw().m_F.Count() == 5 && p.raw().m_V.Count() == 5, "x3d r2: a triangle, a quad and a pentagon give 1 + 1 + 3 faces");
  if (p.raw().m_F.Count() == 5) {
    d8test::Check(!p.raw().m_F[0].IsQuad() && p.raw().m_F[1].IsQuad() && !p.raw().m_F[2].IsQuad() && !p.raw().m_F[3].IsQuad() && !p.raw().m_F[4].IsQuad(), "x3d r2: the quad stays a quad, the others are triangles");
    double area = 0;
    bool positive = true;
    for (int k = 2; k < 5; ++k) {
      const ON_MeshFace& f = p.raw().m_F[k];
      const ON_3fPoint &a = p.raw().m_V[f.vi[0]], &b = p.raw().m_V[f.vi[1]], &c = p.raw().m_V[f.vi[2]];
      const double ar = 0.5 * ((b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y));
      area += ar;
      positive = positive && ar > 0;
    }
    d8test::Check(positive && std::fabs(area - 1.25) < 1e-6, "x3d r2: the pentagon's three triangles are counter-clockwise and add up to the shoelace area 1.25");
  }
  // r3: colours.
  Mesh c;
  const std::string colored = X3d("0 1 2 -1 0 2 3 -1 0 3 4 -1 0 4 5 -1",
                                  "<Coordinate point=\"0 0 0 1 0 0 0 1 0 0 0 1 1 1 1 2 2 2\"/><Color color=\"1 0 0, 0 1 0, 0 0 1, 0.5 0.5 0.5, 2 0.25 1, -1 0 0.999\"/>");
  d8test::Check(Load(colored, c) == Result::Ok && c.HasVertexColors(), "x3d r3: a file with a Color per vertex loads with vertex colours");
  if (c.HasVertexColors()) {
    // round(255 x): 1 -> 255; 0.5 -> 127.5 -> 128; 2 -> clamped 255; 0.25 -> 63.75 -> 64; -1 -> clamped 0; 0.999 -> 254.745 -> 255.
    const unsigned char want[6][3] = {{255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {128, 128, 128}, {255, 64, 255}, {0, 0, 255}};
    bool ok = true;
    for (int i = 0; i < 6; ++i) {
      const Color g = c.VertexColorAt(i);
      ok = ok && g.r == want[i][0] && g.g == want[i][1] && g.b == want[i][2];
    }
    d8test::Check(ok, "x3d r3: the bytes are round(255 x) with x clamped to 0..1 (0.5 -> 128, 0.25 -> 64, 2 -> 255, -1 -> 0, 0.999 -> 255)");
  }
}

D8_EXTRA_TEST(Sq12InteropX3dRefusals) {
  auto bad = [&](const std::string& text, const char* what) {
    Mesh m;
    d8test::Check(Load(text, m) == Result::Failed, what);
  };
  { Mesh m; d8test::Check(Load(X3d("0 1 2 -1", kPts3), m) == Result::Ok && m.raw().m_F.Count() == 1, "x3d f1: the plain triangle file is accepted (negative control for every refusal)"); }
  bad("<Scene><Shape><IndexedFaceSet coordIndex=\"0 1 2 -1\"><Coordinate point=\"0 0 0 1 0 0 0 1 0\"/></IndexedFaceSet></Shape></Scene>", "x3d f1: a file whose root is not X3D is refused");
  bad("<X3D><Scene><Shape><IndexedFaceSet coordIndex=\"0 1 2 -1\"/></Shape></Scene></X3D>", "x3d f1: a file without Coordinate is refused");
  bad(X3d("0 1 2 -1", "<Coordinate DEF=\"c\"/>"), "x3d f1: a Coordinate without point is refused");
  bad(X3d("0 1 2 -1", "<Coordinate xpoint=\"0 0 0 1 0 0 0 1 0\"/>"), "x3d f1: an attribute named xpoint is not point");
  bad(X3d("0 1 2 -1", "<Coordinate controlPoint=\"0 0 0 1 0 0 0 1 0\"/>"), "x3d f1: an attribute named controlPoint is not point");
  bad(X3d("0 1 2 -1", "<Coordinate point=\"0 0 0 1 0 0 0 1\"/>"), "x3d f1: 8 numbers in point are refused");
  bad(X3d("0 1 2 -1", "<Coordinate point=\"0 0 0 nan 0 0 0 1 0\"/>"), "x3d f1: a nan coordinate is refused");
  bad(X3d("0 1 2 -1", "<Coordinate point=\"0 0 0 inf 0 0 0 1 0\"/>"), "x3d f1: an inf coordinate is refused");
  bad(X3d("0 1 2 -1", "<Coordinate point=\"0 0 0 1e39 0 0 0 1 0\"/>"), "x3d f1: a coordinate beyond the float range is refused");
  bad(X3d("0 1 2 -1", "<Coordinate point=\"0 0 0 x 0 0 0 1 0\"/>"), "x3d f1: a coordinate that is not a number is refused");
  bad(X3d("0 1 3 -1", kPts3), "x3d f1: an index equal to the vertex count is refused");
  bad(X3d("0 1 -2 -1", kPts3), "x3d f1: an index -2 is refused");
  bad(X3d("0 1 -1", kPts3), "x3d f1: a polygon of two corners is refused");
  bad(X3d("-1", kPts3), "x3d f1: a polygon of no corner is refused");
  bad(X3d("0 1 2", kPts3), "x3d f1: a run that is not closed by -1 is refused");
  bad("<X3D><Scene><Shape><Coordinate point=\"0 0 0 1 0 0 0 1 0\"/></Shape></Scene></X3D>", "x3d f1: a file without IndexedFaceSet is refused");
  bad("<X3D><Scene><Shape><IndexedFaceSet><Coordinate point=\"0 0 0 1 0 0 0 1 0\"/></IndexedFaceSet></Shape></Scene></X3D>", "x3d f1: an IndexedFaceSet without coordIndex is refused");
  bad(X3d("0 1 2 -1", std::string(kPts3) + "<Color color=\"1 0 0 0 1 0\"/>"), "x3d f1: a Color with fewer entries than vertices (a per-face list) is refused");
  bad(X3d("0 1 2 -1", std::string(kPts3) + "<Color/>"), "x3d f1: a Color without color attribute is refused");
  { Mesh m; d8test::Check(Load(X3d("0 1 2 -1", std::string(kPts3) + "<Color color=\"1 0 0 0 1 0 0 0 1\"/>"), m) == Result::Ok && m.HasVertexColors(), "x3d f1: a Color with one entry per vertex is accepted (negative control)"); }
  bad("", "x3d f1: an empty file is refused");
  { Mesh m; d8test::Check(Mesh::LoadX3d((std::filesystem::temp_directory_path() / "d8_missing_sq12.x3d").string(), m) == Result::Failed, "x3d f1: a missing file fails"); }
}
