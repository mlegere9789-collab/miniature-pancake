// SQ12 interop squad: AMF (ISO/ASTM 52915 additive manufacturing file format) export and import of the kernel mesh (Mesh::SaveAmf, Mesh::LoadAmf).
//
// Row D8-RHINO-CENSUS-0329 (AMF file format) -> Sq12InteropAmfWriteDecoded, Sq12InteropAmfReadForms, Sq12InteropAmfUnitsAndRefusals
//
// ORACLE. ISO/ASTM 52915:2016: an AMF file is an XML document whose root element `amf` has the attribute `unit` (inch, millimeter, feet, meter or micron;
// millimeter when absent) naming the unit of every coordinate; `object` holds a `mesh` which holds one `vertices` element (a list of `vertex`, each with a
// `coordinates` element whose `x`, `y`, `z` children are the three coordinates) followed by one or more `volume` elements; a `volume` holds `triangle`
// elements whose `v1`, `v2`, `v3` children are 0-based indices into the vertex list of the mesh, listed in counter-clockwise order seen from outside. A
// triangle is the only face (a quad is two triangles). The writer's file is taken apart by the XML element parser in sq12_interop_xml.h (it never calls
// Mesh::LoadAmf), every number is compared as the float it parses to (strtof) with the float that was stored in the mesh, and the reader is fed files
// assembled in this file. The unit factors are the definitions: 1 inch = 25.4 mm, 1 foot = 304.8 mm, 1 meter = 1000 mm, 1 micron = 0.001 mm.
//
// Clauses (w = write, r = read, u = units, f = refusals):
//  w1 the file is well formed XML with root `amf` (unit "millimeter"), exactly one `object`, one `mesh`, in it one `vertices` and one `volume`, in that order;
//  w2 `vertices` holds one `vertex` per mesh vertex, in vertex order, each `coordinates` has x, y, z in that order and each text parses to exactly the
//     float of the mesh vertex (awkward floats 1234.5678, -0.000123456, 98765.4321, 1e-7, 3.4028235e38, 1.17549435e-38 included: six digit text would not);
//  w3 a triangle face is one `triangle` (v1, v2, v3 in the face's order); a quad (a,b,c,d) is the two triangles (a,b,c) and (a,c,d), in that order;
//  w4 the triangle count is faces + quads and every index is an integer in [0, vertex count);
//  w5 an empty mesh is a `vertices` without vertex and a `volume` without triangle, and loads back as an empty mesh;
//  w6 a path that cannot be written fails;
//  w7 reading back the writer's file gives the same vertices (floats equal) and the triangulated faces;
//  r1 a foreign file with single-quoted attributes in another order, a `metadata` element, a `material`, CRLF line ends, tabs, padded numbers, exponent
//     numbers (1.5E+1), padded indices and a `materialid` on the volume loads with the values it says;
//  r2 every `volume` of the first mesh adds its triangles in file order, a second `object` is ignored (its vertices are not used for the indices);
//  r3 a self-closing `<volume/>` gives a mesh with vertices and no face;
//  u1 the unit attribute gives the factor to millimetres 25.4 (inch), 304.8 (feet), 1000 (meter), 0.001 (micron), 1 (millimeter) and 1 when absent; the
//     reported file unit is that unit; an attribute whose name only ends in unit (xunit) is not the unit;
//  u2 conversion to other targets uses the ratio of the two units (inch file to meter target 0.0254; millimeter file to micron target 1000; inch to inch 1);
//  u3 the loader without a unit leaves the numbers as written;
//  f1 refusals (the load fails): unit word outside the five (yard, Inch), target unit none, root element not `amf`, a coordinate that is nan, inf or
//     beyond float (1e39), a coordinate that is not a number, a missing x/y/z, no `vertices`, no `volume`, a triangle index -1 or equal to the vertex count
//     or not an integer (1.5), a triangle missing v3, an empty file, a missing file, a zip package; a scaled coordinate beyond float (3e38 meter to micron).
// ============================================================================================================================================
#include <algorithm>
#include <array>
#include <cfloat>
#include <filesystem>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "sq12_interop_xml.h"
#include "sq8_interop_helpers.h"
#include "test_registry.h"

namespace {

using dino8::kernel::Mesh;
using dino8::kernel::Result;
using dino8::kernel::UnitSystem;
using sq8i::MakeMesh;
using sq8i::TempPath;
using sq12x::Node;

// Mesh D: quad [0,1,2,3] over awkward floats and two triangles.
Mesh MeshD() {
  return MakeMesh({{1234.5678, -0.000123456, 98765.4321}, {4, 0, 0}, {4, 2, 1e-7}, {0, 2, 0}, {0, 0, 3}, {-7.25, 3.5, 2}}, {{0, 1, 2, 3}, {1, 4, 2}, {3, 2, 5}});
}

struct Tri {
  int a, b, c;
  bool operator==(const Tri& o) const { return a == o.a && b == o.b && c == o.c; }
};

bool DecodeAmf(const std::string& text, Node& root, std::vector<std::array<float, 3>>& v, std::vector<Tri>& t, std::string& why) {
  if (!sq12x::Parse(text, root)) { why = "not well formed"; return false; }
  if (root.name != "amf") { why = "root"; return false; }
  const Node* obj = root.Child("object");
  const Node* mesh = obj ? obj->Child("mesh") : nullptr;
  const Node* vs = mesh ? mesh->Child("vertices") : nullptr;
  if (!vs) { why = "no vertices"; return false; }
  for (const Node& k : vs->kids) {
    if (k.name != "vertex") { why = "stray in vertices"; return false; }
    const Node* c = k.Child("coordinates");
    if (!c || c->kids.size() != 3 || c->kids[0].name != "x" || c->kids[1].name != "y" || c->kids[2].name != "z") { why = "coordinates"; return false; }
    v.push_back({std::strtof(sq12x::Trim(c->kids[0].text).c_str(), nullptr), std::strtof(sq12x::Trim(c->kids[1].text).c_str(), nullptr),
                 std::strtof(sq12x::Trim(c->kids[2].text).c_str(), nullptr)});
  }
  const Node* vol = mesh->Child("volume");
  if (!vol) { why = "no volume"; return false; }
  for (const Node& k : vol->kids) {
    if (k.name != "triangle" || k.kids.size() != 3 || k.kids[0].name != "v1" || k.kids[1].name != "v2" || k.kids[2].name != "v3") { why = "triangle"; return false; }
    t.push_back({std::atoi(k.kids[0].text.c_str()), std::atoi(k.kids[1].text.c_str()), std::atoi(k.kids[2].text.c_str())});
  }
  return true;
}

std::string FileOf(const Mesh& m, bool& ok) {
  const std::string path = TempPath("sq12_amf_out.amf");
  ok = m.SaveAmf(path) == Result::Ok;
  const std::string text = sq8i::ReadFileBytes(path);
  std::remove(path.c_str());
  return text;
}

Result Load(const std::string& text, Mesh& out) {
  const std::string path = TempPath("sq12_amf_in.amf");
  sq8i::WriteFileBytes(path, text);
  const Result r = Mesh::LoadAmf(path, out);
  std::remove(path.c_str());
  return r;
}

Result LoadU(const std::string& text, Mesh& out, UnitSystem target, UnitSystem* fu = nullptr) {
  const std::string path = TempPath("sq12_amf_in_u.amf");
  sq8i::WriteFileBytes(path, text);
  const Result r = Mesh::LoadAmf(path, out, target, fu);
  std::remove(path.c_str());
  return r;
}

// A minimal AMF with one triangle at (1,2,3), (4,5,6), (7,8,9) in the given unit attribute text (empty = no attribute).
std::string OneTri(const std::string& root_attrs, const std::string& x0 = "1") {
  return "<?xml version=\"1.0\"?>\n<amf" + root_attrs + "><object id=\"0\"><mesh><vertices>"
         "<vertex><coordinates><x>" + x0 + "</x><y>2</y><z>3</z></coordinates></vertex>"
         "<vertex><coordinates><x>4</x><y>5</y><z>6</z></coordinates></vertex>"
         "<vertex><coordinates><x>7</x><y>8</y><z>9</z></coordinates></vertex>"
         "</vertices><volume><triangle><v1>0</v1><v2>1</v2><v3>2</v3></triangle></volume></mesh></object></amf>";
}

bool SameF(float a, float b) { return a == b; }

}  // namespace

D8_EXTRA_TEST(Sq12InteropAmfWriteDecoded) {
  // Self-check of the oracle: six digit text would not read back as the same float.
  d8test::Check(std::strtof("1234.57", nullptr) != 1234.5678f, "amf: (oracle) six significant digits do not reproduce the float 1234.5678");

  bool ok = false;
  const Mesh d = MeshD();
  const std::string text = FileOf(d, ok);
  d8test::Check(ok, "amf w6: the writer succeeds on a writable path");
  Node root;
  std::vector<std::array<float, 3>> v;
  std::vector<Tri> t;
  std::string why;
  const bool dec = DecodeAmf(text, root, v, t, why);
  if (!dec) std::fprintf(stderr, "amf decode: %s\n", why.c_str());
  d8test::Check(dec, "amf w1: the file is well formed XML: amf > object > mesh > vertices, volume");
  d8test::Check(root.Attr("unit") == "millimeter", "amf w1: the root unit is millimeter");
  const Node* mesh = root.Child("object") ? root.Child("object")->Child("mesh") : nullptr;
  d8test::Check(root.Count("object") == 1 && mesh && root.Child("object")->Count("mesh") == 1 && mesh->kids.size() == 2 && mesh->kids[0].name == "vertices" && mesh->kids[1].name == "volume",
                "amf w1: exactly one object, one mesh, in it vertices then volume");
  d8test::Check(v.size() == 6, "amf w2: one vertex per mesh vertex (6)");
  bool same = v.size() == 6;
  for (int i = 0; same && i < 6; ++i) {
    const ON_3fPoint& p = d.raw().m_V[i];
    same = SameF(v[i][0], p.x) && SameF(v[i][1], p.y) && SameF(v[i][2], p.z);
  }
  d8test::Check(same, "amf w2: every coordinate text reads back as exactly the float of the vertex, in vertex order");
  d8test::Check(t.size() == 4, "amf w4: four triangles for a quad and two triangles");
  const std::vector<Tri> want = {{0, 1, 2}, {0, 2, 3}, {1, 4, 2}, {3, 2, 5}};
  d8test::Check(t == want, "amf w3: the quad (0,1,2,3) is the triangles (0,1,2),(0,2,3); the triangles keep their order (1,4,2),(3,2,5)");
  bool range = true;
  for (const Tri& x : t) range = range && x.a >= 0 && x.a < 6 && x.b >= 0 && x.b < 6 && x.c >= 0 && x.c < 6;
  d8test::Check(range, "amf w4: every index is in [0, vertex count)");

  // Extremes of the float range.
  const Mesh e = MakeMesh({{3.4028235e38, -3.4028235e38, 1.17549435e-38}, {-0.0, 16777216.0, 0.1}, {1e-30, 7, 8}}, {{0, 1, 2}});
  const std::string te = FileOf(e, ok);
  Node r2;
  std::vector<std::array<float, 3>> v2;
  std::vector<Tri> t2;
  d8test::Check(DecodeAmf(te, r2, v2, t2, why) && v2.size() == 3, "amf w2: a mesh at the ends of the float range is decodable");
  bool same2 = v2.size() == 3;
  for (int i = 0; same2 && i < 3; ++i) {
    const ON_3fPoint& p = e.raw().m_V[i];
    same2 = SameF(v2[i][0], p.x) && SameF(v2[i][1], p.y) && SameF(v2[i][2], p.z);
  }
  d8test::Check(same2, "amf w2: FLT_MAX, the smallest normal float, 0.1f and 2^24 read back as the same floats");

  // w5: empty mesh.
  Mesh empty;
  const std::string tem = FileOf(empty, ok);
  Node r3;
  std::vector<std::array<float, 3>> v3;
  std::vector<Tri> t3;
  d8test::Check(ok && DecodeAmf(tem, r3, v3, t3, why) && v3.empty() && t3.empty(), "amf w5: an empty mesh is a vertices element without vertex and a volume without triangle");
  Mesh back;
  d8test::Check(Load(tem, back) == Result::Ok && back.raw().m_V.Count() == 0 && back.raw().m_F.Count() == 0, "amf w5: the empty file loads as an empty mesh");

  // w6: unwritable path.
  d8test::Check(d.SaveAmf((std::filesystem::temp_directory_path() / "d8_no_such_dir_sq12" / "x.amf").string()) == Result::Failed, "amf w6: saving into a directory that does not exist fails");

  // w7: round trip.
  Mesh rt;
  d8test::Check(Load(text, rt) == Result::Ok, "amf w7: the writer's file loads");
  bool rtsame = rt.raw().m_V.Count() == 6 && rt.raw().m_F.Count() == 4;
  for (int i = 0; rtsame && i < 6; ++i) {
    const ON_3fPoint& a = rt.raw().m_V[i];
    const ON_3fPoint& b = d.raw().m_V[i];
    rtsame = SameF(a.x, b.x) && SameF(a.y, b.y) && SameF(a.z, b.z);
  }
  for (int i = 0; rtsame && i < 4; ++i) {
    const ON_MeshFace& f = rt.raw().m_F[i];
    rtsame = !f.IsQuad() && f.vi[0] == want[i].a && f.vi[1] == want[i].b && f.vi[2] == want[i].c;
  }
  d8test::Check(rtsame, "amf w7: reading the file back gives the same vertex floats and the four triangles");
}

D8_EXTRA_TEST(Sq12InteropAmfReadForms) {
  // r1: a foreign file.
  const std::string foreign =
      "<?xml version='1.0' encoding='UTF-8'?>\r\n<amf version='1.1'\tunit = 'millimeter'>\r\n\t<metadata type=\"name\">Test part</metadata>\r\n"
      "\t<material id=\"1\"><metadata type=\"name\">Steel</metadata></material>\r\n"
      "\t<object id=\"0\">\r\n\t\t<mesh>\r\n\t\t\t<vertices>\r\n"
      "\t\t\t\t<vertex><coordinates><x> 1.5E+1 </x><y>\r\n-2.25\r\n</y><z>0.5</z></coordinates></vertex>\r\n"
      "\t\t\t\t<vertex id='7'><coordinates><x>4</x><y>5</y><z>6e0</z></coordinates></vertex>\r\n"
      "\t\t\t\t<vertex><coordinates><x>7</x><y>8</y><z>-9</z></coordinates></vertex>\r\n"
      "\t\t\t</vertices>\r\n\t\t\t<volume materialid=\"1\">\r\n"
      "\t\t\t\t<triangle><v1> 2 </v1><v2>0</v2><v3>1</v3></triangle>\r\n"
      "\t\t\t</volume>\r\n\t\t</mesh>\r\n\t</object>\r\n</amf>\r\n";
  Mesh m;
  d8test::Check(Load(foreign, m) == Result::Ok, "amf r1: a foreign file with CRLF, tabs, padding, exponents, metadata and material loads");
  if (m.raw().m_V.Count() == 3 && m.raw().m_F.Count() == 1) {
    const ON_3fPoint &a = m.raw().m_V[0], &b = m.raw().m_V[1], &c = m.raw().m_V[2];
    d8test::Check(a.x == 15.0f && a.y == -2.25f && a.z == 0.5f && b.x == 4.0f && b.y == 5.0f && b.z == 6.0f && c.x == 7.0f && c.y == 8.0f && c.z == -9.0f,
                  "amf r1: the coordinates are the numbers of the file (1.5E+1 is 15)");
    const ON_MeshFace& f = m.raw().m_F[0];
    d8test::Check(f.vi[0] == 2 && f.vi[1] == 0 && f.vi[2] == 1 && !f.IsQuad(), "amf r1: the triangle is (2,0,1) as written, not renumbered");
  } else {
    d8test::Check(false, "amf r1: 3 vertices and 1 triangle");
  }

  // r2: two volumes, two objects.
  const std::string two =
      "<amf unit=\"millimeter\"><object id=\"0\"><mesh><vertices>"
      "<vertex><coordinates><x>0</x><y>0</y><z>0</z></coordinates></vertex><vertex><coordinates><x>1</x><y>0</y><z>0</z></coordinates></vertex>"
      "<vertex><coordinates><x>0</x><y>1</y><z>0</z></coordinates></vertex><vertex><coordinates><x>0</x><y>0</y><z>1</z></coordinates></vertex>"
      "</vertices>"
      "<volume materialid=\"1\"><triangle><v1>0</v1><v2>1</v2><v3>2</v3></triangle><triangle><v1>0</v1><v2>2</v2><v3>3</v3></triangle></volume>"
      "<volume materialid=\"2\"><triangle><v1>0</v1><v2>3</v2><v3>1</v3></triangle></volume>"
      "</mesh></object>"
      "<object id=\"1\"><mesh><vertices><vertex><coordinates><x>50</x><y>50</y><z>50</z></coordinates></vertex></vertices>"
      "<volume><triangle><v1>0</v1><v2>0</v2><v3>0</v3></triangle></volume></mesh></object></amf>";
  Mesh t;
  d8test::Check(Load(two, t) == Result::Ok, "amf r2: a file with two volumes and a second object loads");
  d8test::Check(t.raw().m_V.Count() == 4 && t.raw().m_F.Count() == 3, "amf r2: 4 vertices of the first object, 3 triangles of its two volumes (second object ignored)");
  if (t.raw().m_F.Count() == 3) {
    const int want[3][3] = {{0, 1, 2}, {0, 2, 3}, {0, 3, 1}};
    bool ok = true;
    for (int i = 0; i < 3; ++i) ok = ok && t.raw().m_F[i].vi[0] == want[i][0] && t.raw().m_F[i].vi[1] == want[i][1] && t.raw().m_F[i].vi[2] == want[i][2];
    d8test::Check(ok, "amf r2: the triangles are those of volume 1 then volume 2, in file order");
  }
  // r3: self closing volume.
  const std::string sc =
      "<amf><object><mesh><vertices><vertex><coordinates><x>1</x><y>2</y><z>3</z></coordinates></vertex></vertices><volume/></mesh></object></amf>";
  Mesh s;
  d8test::Check(Load(sc, s) == Result::Ok && s.raw().m_V.Count() == 1 && s.raw().m_F.Count() == 0, "amf r3: a self-closing volume is a mesh with vertices and no face");
}

D8_EXTRA_TEST(Sq12InteropAmfUnitsAndRefusals) {
  struct U {
    const char* attrs;
    double mm;
    UnitSystem unit;
    const char* what;
  };
  const U us[] = {
      {" unit=\"millimeter\"", 1.0, UnitSystem::Millimeters, "millimeter"},
      {" unit=\"inch\"", 25.4, UnitSystem::Inches, "inch"},
      {" unit=\"feet\"", 304.8, UnitSystem::Feet, "feet"},
      {" unit=\"meter\"", 1000.0, UnitSystem::Meters, "meter"},
      {" unit=\"micron\"", 0.001, UnitSystem::Microns, "micron"},
      {"", 1.0, UnitSystem::Millimeters, "no attribute"},
      {" version=\"1.1\" unit = 'inch' ", 25.4, UnitSystem::Inches, "single quotes, spaces, other attribute first"},
      {" xunit=\"inch\"", 1.0, UnitSystem::Millimeters, "xunit is not the unit attribute"},
      {" unit \"inch\"", 1.0, UnitSystem::Millimeters, "a unit word without the = is no unit attribute"},
      {" unit inch", 1.0, UnitSystem::Millimeters, "an unquoted unit word is no unit attribute"},
      {" unit:\"inch\"", 1.0, UnitSystem::Millimeters, "a colon in place of the = is no unit attribute"},
  };
  for (const U& u : us) {
    Mesh m;
    UnitSystem fu = UnitSystem::None;
    const Result r = LoadU(OneTri(u.attrs, "1"), m, UnitSystem::Millimeters, &fu);
    bool ok = r == Result::Ok && m.raw().m_V.Count() == 3 && fu == u.unit;
    if (ok) {
      const double tol = 1e-6;
      ok = std::fabs(m.raw().m_V[0].x - 1.0 * u.mm) <= tol * std::max(1.0, u.mm) && std::fabs(m.raw().m_V[1].y - 5.0 * u.mm) <= tol * std::max(1.0, 5.0 * u.mm) &&
           std::fabs(m.raw().m_V[2].z - 9.0 * u.mm) <= tol * std::max(1.0, 9.0 * u.mm);
    }
    d8test::Check(ok, (std::string("amf u1: ") + u.what + " gives the factor to millimetres and the file unit").c_str());
  }
  // u2: other targets.
  Mesh a, b, c;
  UnitSystem fu = UnitSystem::None;
  d8test::Check(LoadU(OneTri(" unit=\"inch\""), a, UnitSystem::Meters, &fu) == Result::Ok && std::fabs(a.raw().m_V[1].x - 4.0 * 0.0254) < 1e-6 && fu == UnitSystem::Inches,
                "amf u2: an inch file read in meters is 0.0254 per number (4 in = 0.1016 m)");
  d8test::Check(LoadU(OneTri(" unit=\"millimeter\""), b, UnitSystem::Microns) == Result::Ok && std::fabs(b.raw().m_V[2].x - 7000.0) < 1e-3, "amf u2: a millimeter file read in microns is 1000 per number");
  d8test::Check(LoadU(OneTri(" unit=\"inch\""), c, UnitSystem::Inches) == Result::Ok && c.raw().m_V[1].x == 4.0f && c.raw().m_V[2].z == 9.0f, "amf u2: inch to inch leaves the numbers as they are");
  Mesh mm;
  d8test::Check(LoadU(OneTri(" unit=\"meter\""), mm, UnitSystem::Centimeters) == Result::Ok && std::fabs(mm.raw().m_V[1].x - 400.0) < 1e-3, "amf u2: a meter file read in centimeters is 100 per number");
  // u3: the loader without unit.
  Mesh raw;
  d8test::Check(Load(OneTri(" unit=\"inch\""), raw) == Result::Ok && raw.raw().m_V[1].x == 4.0f, "amf u3: the loader without a target leaves the numbers as written");

  // f1: refusals.
  auto bad = [&](const std::string& text, const char* what) {
    Mesh x;
    d8test::Check(Load(text, x) == Result::Failed, what);
  };
  auto badu = [&](const std::string& text, UnitSystem tg, const char* what) {
    Mesh x;
    d8test::Check(LoadU(text, x, tg) == Result::Failed, what);
  };
  badu(OneTri(" unit=\"yard\""), UnitSystem::Millimeters, "amf f1: unit word yard is refused");
  badu(OneTri(" unit=\"Inch\""), UnitSystem::Millimeters, "amf f1: unit word Inch (capital) is refused");
  badu(OneTri(""), UnitSystem::None, "amf f1: target unit None is refused");
  badu("<scene><object><mesh><vertices></vertices><volume/></mesh></object></scene>", UnitSystem::Millimeters, "amf f1: a root that is not amf is refused by the unit-aware loader");
  bad(OneTri("", "nan"), "amf f1: a nan coordinate is refused");
  bad(OneTri("", "inf"), "amf f1: an inf coordinate is refused");
  bad(OneTri("", "1e39"), "amf f1: a coordinate beyond the float range is refused");
  bad(OneTri("", "-1e39"), "amf f1: a negative coordinate beyond the float range is refused");
  bad(OneTri("", "abc"), "amf f1: a coordinate that is not a number is refused");
  bad(OneTri("", ""), "amf f1: an empty coordinate is refused");
  { Mesh ok; d8test::Check(Load(OneTri("", "3.4028234e38"), ok) == Result::Ok, "amf f1: the largest float coordinate is accepted (negative control)"); }
  bad("<amf><object><mesh><vertices><vertex><coordinates><x>1</x><y>2</y></coordinates></vertex></vertices><volume/></mesh></object></amf>", "amf f1: a vertex without z is refused");
  bad("<amf><object><mesh><vertices><vertex><coordinates><y>1</y><z>2</z></coordinates></vertex></vertices><volume/></mesh></object></amf>", "amf f1: a vertex without x is refused");
  bad("<amf><object><mesh><vertices><vertex></vertex></vertices><volume/></mesh></object></amf>", "amf f1: a vertex without coordinates is refused");
  bad("<amf><object><mesh><volume/></mesh></object></amf>", "amf f1: a mesh without vertices is refused");
  bad("<amf><object><mesh><vertices><vertex><coordinates><x>1</x><y>2</y><z>3</z></coordinates></vertex></vertices></mesh></object></amf>", "amf f1: a mesh without volume is refused");
  const std::string head = "<amf><object><mesh><vertices><vertex><coordinates><x>1</x><y>2</y><z>3</z></coordinates></vertex></vertices><volume>";
  const std::string tail = "</volume></mesh></object></amf>";
  { Mesh ok; d8test::Check(Load(head + "<triangle><v1>0</v1><v2>0</v2><v3>0</v3></triangle>" + tail, ok) == Result::Ok && ok.raw().m_F.Count() == 1, "amf f1: index 0 of 1 vertex is accepted (negative control)"); }
  bad(head + "<triangle><v1>-1</v1><v2>0</v2><v3>0</v3></triangle>" + tail, "amf f1: a triangle index -1 is refused");
  bad(head + "<triangle><v1>0</v1><v2>1</v2><v3>0</v3></triangle>" + tail, "amf f1: a triangle index equal to the vertex count is refused");
  bad(head + "<triangle><v1>0</v1><v2>0</v2><v3>1</v3></triangle>" + tail, "amf f1: the same for the third corner");
  bad(head + "<triangle><v1>1.5</v1><v2>0</v2><v3>0</v3></triangle>" + tail, "amf f1: a triangle index that is not an integer is refused");
  bad(head + "<triangle><v1>0</v1><v2>0</v2></triangle>" + tail, "amf f1: a triangle without v3 is refused");
  bad(head + "<triangle><v2>0</v2><v3>0</v3></triangle>" + tail, "amf f1: a triangle without v1 is refused");
  bad("", "amf f1: an empty file is refused");
  bad(std::string("PK\x03\x04", 4) + std::string(40, '\0'), "amf f1: a zip package (compressed AMF) is refused");
  { Mesh x; d8test::Check(Mesh::LoadAmf((std::filesystem::temp_directory_path() / "d8_missing_sq12.amf").string(), x) == Result::Failed, "amf f1: a missing file fails"); }
  badu(OneTri(" unit=\"meter\"", "3e38"), UnitSystem::Microns, "amf f1: a coordinate that overflows the float range after scaling (3e38 m in microns) is refused");
  { Mesh ok; d8test::Check(LoadU(OneTri(" unit=\"meter\"", "3e30"), ok, UnitSystem::Microns) == Result::Ok, "amf f1: 3e30 m in microns (3e36) fits and is accepted (negative control)"); }
}
