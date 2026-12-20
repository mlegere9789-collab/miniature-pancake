// SQ12 interop squad: COLLADA (.dae, 1.4.1) export and import of the kernel mesh (Mesh::SaveCollada, Mesh::LoadCollada).
//
// Row D8-SKETCHUP-CENSUS-0462 (DAE export: write COLLADA scenes) -> Sq12InteropColladaWriteDecoded, Sq12InteropColladaAssetUnitsAxes, Sq12InteropColladaRefusals
//
// ORACLE. The COLLADA 1.4.1 specification (Khronos, 2008), written down by hand: the root `COLLADA` (namespace http://www.collada.org/2005/11/COLLADASchema,
// attribute version) holds `asset` first, then libraries, then `scene`. `asset` has the required children `created` and `modified` (xs:dateTime) and
// the optional `unit` (name, meter: how many meters one file unit is, default 1) and `up_axis` (X_UP, Y_UP or Z_UP, default Y_UP). `library_geometries >
// geometry id > mesh` holds `source id > float_array id count + technique_common > accessor source="#float_array id" count stride > param name type`,
// `vertices id > input semantic="POSITION" source="#source id"`, and `polylist count` with `input semantic="VERTEX" source="#vertices id" offset="0"`,
// `vcount` (one corner count per polygon) and `p` (the corner indices of all polygons in order, the sum of vcount of them). A scene is
// `library_visual_scenes > visual_scene id > node > instance_geometry url="#geometry id"` and `scene > instance_visual_scene url="#visual_scene id"`.
// The writer's file is taken apart by the XML parser in sq12_interop_xml.h (it never calls Mesh::LoadCollada); every number is compared as the float it
// parses to with the float stored in the mesh; the reader is fed files assembled in this file. Hand-worked axis rules: an up axis is brought to +Z by a
// rotation, so the unit vector of the up axis ends at (0,0,1), lengths and the sign of volumes stay: Y_UP (0,1,0) -> (0,0,1) with (0,0,1) -> (0,-1,0);
// X_UP (1,0,0) -> (0,0,1) with (0,0,1) -> (-1,0,0). Unit rule: a vertex is multiplied by file meters-per-unit over target meters-per-unit (inch file
// meter="0.0254" to millimetres: 25.4).
//
// Clauses:
//  w1 the root is COLLADA with the namespace and version 1.4.1 and its first child is `asset`;
//  w2 the asset has created and modified (YYYY-MM-DDThh:mm:ssZ), unit name="millimeter" meter="0.001" and up_axis Z_UP;
//  w3 the float_array has count = 3 vertices and reads back, number by number, as the stored floats (awkward floats 1234.5678, -0.000123456, 98765.4321,
//     1e-7 included); the accessor points at its id with count = vertices and stride 3 and params X, Y, Z of type float;
//  w4 `vertices` has one POSITION input pointing at the source; `polylist` has count = faces, a VERTEX input offset 0 pointing at the vertices id;
//  w5 vcount holds 4 for a quad and 3 for a triangle, p the corners in order (quad (0,1,2,3) stays one polygon), the sum of vcount is the length of p, every index
//     is in range;
//  w6 the scene instantiates the geometry (instance_geometry url) in a node of a visual_scene and `scene` instantiates that visual_scene, every
//     `#id` reference of the file names an id of the file;
//  w7 an empty mesh writes float_array count 0 and polylist count 0 and loads back empty; an unwritable path fails; the same mesh gives the same bytes
//     twice;
//  w8 the written file reads back as the same vertices and the same faces (a quad stays a quad);
//  a1 reading with the unit-aware loader: a file with meter 0.0254 and Z_UP read in millimetres is 25.4 times larger; in inches the same numbers; in
//     meters 0.0254 times; the reported info holds the file's meter value and up axis;
//  a2 Y_UP: (0,1,0) -> (0,0,1), (0,0,1) -> (0,-1,0), (1,0,0) stays; X_UP: (1,0,0) -> (0,0,1), (0,0,1) -> (-1,0,0), (0,1,0) stays; Z_UP: unchanged; the
//     signed volume of a tetrahedron stays positive and equal in all three;
//  a3 without an asset: one meter per unit and Y_UP (the COLLADA defaults) - the info says so; an asset without unit element: meter 1; without up_axis: Y_UP;
//  a4 the plain loader leaves numbers and axis as written;
//  a5 refusals of the unit-aware loader: meter "abc", "0", "-1", "inf", up_axis W_UP, target UnitSystem::None, a scaled coordinate beyond float (3e38
//     with meter 1000 read in meters).
// Clauses of Sq12InteropColladaRefusals (the plain loader fails; each with an accepted neighbour as negative control): no float_array, a count of numbers
// not divisible by 3, a nan or inf or 1e39 coordinate, a non-numeric coordinate, a polylist index -1, equal to the vertex count or not a number, a vcount below 3, a vcount
// list longer than p, p longer than the vcounts, no polylist or triangles, a triangles element whose p is not divisible by 3, empty and missing files;
// and the accepted forms: a `triangles` element, a polylist with a pentagon (fan of three triangles).
// ============================================================================================================================================
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <set>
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
using sq12x::Node;
using sq8i::MakeMesh;
using sq8i::TempPath;

Mesh MeshD() {
  return MakeMesh({{1234.5678, -0.000123456, 98765.4321}, {4, 0, 0}, {4, 2, 1e-7}, {0, 2, 0}, {0, 0, 3}, {-7.25, 3.5, 2}}, {{0, 1, 2, 3}, {1, 4, 2}, {3, 2, 5}});
}

std::string Written(const Mesh& m, Result& r) {
  const std::string path = TempPath("sq12_dae_out.dae");
  r = m.SaveCollada(path);
  const std::string text = sq8i::ReadFileBytes(path);
  std::remove(path.c_str());
  return text;
}

Result Load(const std::string& text, Mesh& out) {
  const std::string path = TempPath("sq12_dae_in.dae");
  sq8i::WriteFileBytes(path, text);
  const Result r = Mesh::LoadCollada(path, out);
  std::remove(path.c_str());
  return r;
}

Result LoadA(const std::string& text, Mesh& out, UnitSystem target, Mesh::ColladaAssetInfo* info = nullptr) {
  const std::string path = TempPath("sq12_dae_in_a.dae");
  sq8i::WriteFileBytes(path, text);
  const Result r = Mesh::LoadCollada(path, out, target, info);
  std::remove(path.c_str());
  return r;
}

void CollectIds(const Node& n, std::set<std::string>& ids) {
  if (n.HasAttr("id")) ids.insert(n.Attr("id"));
  for (const Node& k : n.kids) CollectIds(k, ids);
}
bool RefsOk(const Node& n, const std::set<std::string>& ids) {
  for (const char* a : {"source", "url"})
    if (n.HasAttr(a)) {
      const std::string v = n.Attr(a);
      if (v.empty() || v[0] != '#' || !ids.count(v.substr(1))) return false;
    }
  for (const Node& k : n.kids)
    if (!RefsOk(k, ids)) return false;
  return true;
}

// "YYYY-MM-DDThh:mm:ssZ"
bool IsDateTime(const std::string& t) {
  if (t.size() != 20) return false;
  for (size_t i = 0; i < t.size(); ++i) {
    const char c = t[i];
    if (i == 4 || i == 7) { if (c != '-') return false; }
    else if (i == 10) { if (c != 'T') return false; }
    else if (i == 13 || i == 16) { if (c != ':') return false; }
    else if (i == 19) { if (c != 'Z') return false; }
    else if (c < '0' || c > '9') return false;
  }
  return true;
}

// A one-geometry COLLADA with the given asset text, positions and an index structure.
std::string Dae(const std::string& asset, const std::string& positions, const std::string& faces) {
  return "<?xml version=\"1.0\"?>\n<COLLADA xmlns=\"http://www.collada.org/2005/11/COLLADASchema\" version=\"1.4.1\">" + asset +
         "<library_geometries><geometry id=\"g\"><mesh><source id=\"s\"><float_array id=\"a\" count=\"0\">" + positions + "</float_array></source>"
         "<vertices id=\"v\"><input semantic=\"POSITION\" source=\"#s\"/></vertices>" + faces + "</mesh></geometry></library_geometries></COLLADA>";
}
const char* kTri = "<triangles count=\"1\"><input semantic=\"VERTEX\" source=\"#v\" offset=\"0\"/><p>0 1 2</p></triangles>";
std::string Asset(const std::string& unit, const std::string& up) {
  return "<asset><created>2026-01-01T00:00:00Z</created><modified>2026-01-01T00:00:00Z</modified>" + unit + up + "</asset>";
}

}  // namespace

D8_EXTRA_TEST(Sq12InteropColladaWriteDecoded) {
  Result r = Result::Failed;
  const Mesh d = MeshD();
  const std::string text = Written(d, r);
  d8test::Check(r == Result::Ok, "collada: the awkward mesh is written");
  Node root;
  d8test::Check(sq12x::Parse(text, root) && root.name == "COLLADA", "collada w1: the file is well formed XML with the root COLLADA");
  d8test::Check(root.Attr("xmlns") == "http://www.collada.org/2005/11/COLLADASchema" && root.Attr("version") == "1.4.1", "collada w1: namespace and version 1.4.1");
  d8test::Check(!root.kids.empty() && root.kids[0].name == "asset", "collada w1: asset is the first child");
  const Node* asset = root.Child("asset");
  if (asset) {
    const Node* cr = asset->Child("created");
    const Node* mo = asset->Child("modified");
    d8test::Check(cr && mo && IsDateTime(sq12x::Trim(cr->text)) && IsDateTime(sq12x::Trim(mo->text)), "collada w2: created and modified are YYYY-MM-DDThh:mm:ssZ");
    const Node* un = asset->Child("unit");
    d8test::Check(un && un->Attr("name") == "millimeter" && std::fabs(std::atof(un->Attr("meter").c_str()) - 0.001) < 1e-15, "collada w2: unit millimeter, meter 0.001");
    const Node* up = asset->Child("up_axis");
    d8test::Check(up && sq12x::Trim(up->text) == "Z_UP", "collada w2: up_axis Z_UP");
  } else {
    d8test::Check(false, "collada w2: an asset element");
  }
  const Node* lg = root.Child("library_geometries");
  const Node* geo = lg ? lg->Child("geometry") : nullptr;
  const Node* mesh = geo ? geo->Child("mesh") : nullptr;
  d8test::Check(mesh != nullptr, "collada w3: library_geometries > geometry > mesh");
  if (!mesh) return;
  const Node* src = mesh->Child("source");
  const Node* fa = src ? src->Child("float_array") : nullptr;
  std::vector<double> nums;
  d8test::Check(fa && sq12x::Numbers(fa->text, nums) && nums.size() == 18 && std::atoi(fa->Attr("count").c_str()) == 18, "collada w3: float_array count 18 = 3 x 6 vertices, 18 numbers");
  bool same = nums.size() == 18;
  for (int i = 0; same && i < 6; ++i) {
    const ON_3fPoint& p = d.raw().m_V[i];
    same = static_cast<float>(nums[3 * i]) == p.x && static_cast<float>(nums[3 * i + 1]) == p.y && static_cast<float>(nums[3 * i + 2]) == p.z;
  }
  // The text is read as a float (strtof), not as a double rounded to float, so that double rounding cannot hide a lossy text.
  bool exact = fa != nullptr;
  if (fa) {
    std::vector<std::string> tok;
    std::string cur;
    for (char c : fa->text + " ") {
      if (std::isspace(static_cast<unsigned char>(c))) { if (!cur.empty()) tok.push_back(cur); cur.clear(); } else cur.push_back(c);
    }
    exact = tok.size() == 18;
    for (int i = 0; exact && i < 6; ++i) {
      const ON_3fPoint& p = d.raw().m_V[i];
      exact = std::strtof(tok[3 * i].c_str(), nullptr) == p.x && std::strtof(tok[3 * i + 1].c_str(), nullptr) == p.y && std::strtof(tok[3 * i + 2].c_str(), nullptr) == p.z;
    }
  }
  d8test::Check(same && exact, "collada w3: every coordinate of the float_array reads back as exactly the stored float");
  d8test::Check(std::strtof("1234.57", nullptr) != 1234.5678f, "collada: (oracle) six significant digits would not reproduce 1234.5678");
  const Node* tc = src ? src->Child("technique_common") : nullptr;
  const Node* acc = tc ? tc->Child("accessor") : nullptr;
  d8test::Check(acc && fa && acc->Attr("source") == "#" + fa->Attr("id") && acc->Attr("count") == "6" && acc->Attr("stride") == "3" && acc->kids.size() == 3 &&
                    acc->kids[0].Attr("name") == "X" && acc->kids[1].Attr("name") == "Y" && acc->kids[2].Attr("name") == "Z" && acc->kids[0].Attr("type") == "float" &&
                    acc->kids[1].Attr("type") == "float" && acc->kids[2].Attr("type") == "float",
                "collada w3: the accessor points at the float_array, count 6, stride 3, params X Y Z float");
  const Node* vs = mesh->Child("vertices");
  const Node* in = vs ? vs->Child("input") : nullptr;
  d8test::Check(in && src && in->Attr("semantic") == "POSITION" && in->Attr("source") == "#" + src->Attr("id") && vs->kids.size() == 1, "collada w4: vertices has one POSITION input pointing at the source");
  const Node* pl = mesh->Child("polylist");
  d8test::Check(pl && pl->Attr("count") == "3", "collada w4: polylist count 3 (three faces)");
  const Node* vin = pl ? pl->Child("input") : nullptr;
  d8test::Check(vin && vs && vin->Attr("semantic") == "VERTEX" && vin->Attr("source") == "#" + vs->Attr("id") && vin->Attr("offset") == "0", "collada w4: the polylist VERTEX input has offset 0 and points at the vertices id");
  std::vector<double> vc, p;
  const Node* vcn = pl ? pl->Child("vcount") : nullptr;
  const Node* pn = pl ? pl->Child("p") : nullptr;
  d8test::Check(vcn && pn && sq12x::Numbers(vcn->text, vc) && sq12x::Numbers(pn->text, p), "collada w5: vcount and p are lists of numbers");
  d8test::Check(vc == std::vector<double>({4, 3, 3}) && p == std::vector<double>({0, 1, 2, 3, 1, 4, 2, 3, 2, 5}), "collada w5: vcount 4 3 3 and p = 0 1 2 3 | 1 4 2 | 3 2 5 (the quad stays one polygon)");
  // w6: ids.
  std::set<std::string> ids;
  CollectIds(root, ids);
  d8test::Check(RefsOk(root, ids), "collada w6: every source and url reference names an id of the file");
  const Node* lvs = root.Child("library_visual_scenes");
  const Node* vsn = lvs ? lvs->Child("visual_scene") : nullptr;
  const Node* nd = vsn ? vsn->Child("node") : nullptr;
  const Node* ig = nd ? nd->Child("instance_geometry") : nullptr;
  d8test::Check(ig && geo && ig->Attr("url") == "#" + geo->Attr("id"), "collada w6: the visual scene has a node that instantiates the geometry");
  const Node* sc = root.Child("scene");
  const Node* ivs = sc ? sc->Child("instance_visual_scene") : nullptr;
  d8test::Check(ivs && vsn && ivs->Attr("url") == "#" + vsn->Attr("id"), "collada w6: scene instantiates the visual scene");
  d8test::Check(root.kids.size() == 4 && root.kids[1].name == "library_geometries" && root.kids[3].name == "scene", "collada w1: asset, libraries, scene in the schema's order");

  // w7
  Mesh empty;
  const std::string te = Written(empty, r);
  Node er;
  const Node* efa = nullptr;
  d8test::Check(r == Result::Ok && sq12x::Parse(te, er), "collada w7: an empty mesh is written as well formed XML");
  if (er.Child("library_geometries") && er.Child("library_geometries")->Child("geometry") && er.Child("library_geometries")->Child("geometry")->Child("mesh") &&
      er.Child("library_geometries")->Child("geometry")->Child("mesh")->Child("source"))
    efa = er.Child("library_geometries")->Child("geometry")->Child("mesh")->Child("source")->Child("float_array");
  d8test::Check(efa && efa->Attr("count") == "0", "collada w7: float_array count 0");
  Mesh eb;
  d8test::Check(Load(te, eb) == Result::Ok && eb.raw().m_V.Count() == 0 && eb.raw().m_F.Count() == 0, "collada w7: it loads as an empty mesh");
  d8test::Check(d.SaveCollada((std::filesystem::temp_directory_path() / "d8_no_such_dir_sq12" / "x.dae").string()) == Result::Failed, "collada w7: an unwritable path fails");
  Result r2 = Result::Failed;
  d8test::Check(Written(d, r2) == text, "collada w7: the same mesh gives the same bytes twice");

  // w8
  Mesh rt;
  d8test::Check(Load(text, rt) == Result::Ok && rt.raw().m_V.Count() == 6 && rt.raw().m_F.Count() == 3, "collada w8: the file loads as 6 vertices and 3 faces");
  bool rsame = rt.raw().m_V.Count() == 6;
  for (int i = 0; rsame && i < 6; ++i) rsame = rt.raw().m_V[i].x == d.raw().m_V[i].x && rt.raw().m_V[i].y == d.raw().m_V[i].y && rt.raw().m_V[i].z == d.raw().m_V[i].z;
  d8test::Check(rsame, "collada w8: the vertex floats are the same after the round trip");
  bool fsame = rt.raw().m_F.Count() == 3;
  for (int i = 0; fsame && i < 3; ++i) {
    const ON_MeshFace &a = rt.raw().m_F[i], &b = d.raw().m_F[i];
    fsame = a.IsQuad() == b.IsQuad() && a.vi[0] == b.vi[0] && a.vi[1] == b.vi[1] && a.vi[2] == b.vi[2] && (!a.IsQuad() || a.vi[3] == b.vi[3]);
  }
  d8test::Check(fsame, "collada w8: the quad stays a quad and the triangles stay triangles with the same corners");
}

D8_EXTRA_TEST(Sq12InteropColladaAssetUnitsAxes) {
  // The tetrahedron with p1 (0,0,0) p2 (1,0,0) p3 (0,1,0) p4 (0,0,1) in the file's numbers; outward faces (1,3,2) (1,2,4) (1,4,3) (2,3,4) 0-based below.
  const std::string tet_positions = "0 0 0  1 0 0  0 1 0  0 0 1";
  const std::string tet_faces =
      "<triangles count=\"4\"><input semantic=\"VERTEX\" source=\"#v\" offset=\"0\"/><p>0 2 1  0 1 3  0 3 2  1 2 3</p></triangles>";
  auto volume = [](const Mesh& m) {
    double v = 0;
    for (int i = 0; i < m.raw().m_F.Count(); ++i) {
      const ON_3fPoint &a = m.raw().m_V[m.raw().m_F[i].vi[0]], &b = m.raw().m_V[m.raw().m_F[i].vi[1]], &c = m.raw().m_V[m.raw().m_F[i].vi[2]];
      v += a.x * (b.y * c.z - b.z * c.y) - a.y * (b.x * c.z - b.z * c.x) + a.z * (b.x * c.y - b.y * c.x);
    }
    return v / 6.0;
  };
  // Single precision: a value is right when it is within 1e-6 relative (the float spacing is 1.2e-7 relative) or 1e-6 absolute.
  auto close = [](double got, double want) { return std::fabs(got - want) <= 1e-6 * std::max(1.0, std::fabs(want)); };
  auto near3 = [&](const ON_3fPoint& p, double x, double y, double z) { return close(p.x, x) && close(p.y, y) && close(p.z, z); };

  // a1: units (Z up so that only the unit matters).
  const std::string inch = Asset("<unit name=\"inch\" meter=\"0.0254\"/>", "<up_axis>Z_UP</up_axis>");
  Mesh mm, in, mt;
  Mesh::ColladaAssetInfo info;
  d8test::Check(LoadA(Dae(inch, "1 2 3  4 5 6  7 8 9", kTri), mm, UnitSystem::Millimeters, &info) == Result::Ok && near3(mm.raw().m_V[1], 101.6, 127.0, 152.4),
                "collada a1: an inch file (meter 0.0254) read in millimetres is 25.4 times larger (4 in = 101.6 mm)");
  d8test::Check(std::fabs(info.meters_per_unit - 0.0254) < 1e-15 && info.up_axis == 'Z', "collada a1: the info holds meters per unit 0.0254 and the up axis Z");
  d8test::Check(LoadA(Dae(inch, "1 2 3  4 5 6  7 8 9", kTri), in, UnitSystem::Inches) == Result::Ok && near3(in.raw().m_V[1], 4, 5, 6), "collada a1: the same file read in inches keeps its numbers");
  d8test::Check(LoadA(Dae(inch, "1 2 3  4 5 6  7 8 9", kTri), mt, UnitSystem::Meters) == Result::Ok && near3(mt.raw().m_V[2], 0.1778, 0.2032, 0.2286), "collada a1: in meters the numbers are 0.0254 times (7 in = 0.1778 m)");
  Mesh ft;
  d8test::Check(LoadA(Dae(Asset("<unit name=\"meter\" meter=\"1\"/>", "<up_axis>Z_UP</up_axis>"), "1 2 3  4 5 6  7 8 9", kTri), ft, UnitSystem::Feet) == Result::Ok &&
                    near3(ft.raw().m_V[0], 1.0 / 0.3048, 2.0 / 0.3048, 3.0 / 0.3048),
                "collada a1: a meter file read in feet divides by 0.3048");

  // a2: up axes with the tetrahedron.
  Mesh y, x, z;
  Mesh::ColladaAssetInfo iy, ix, iz;
  d8test::Check(LoadA(Dae(Asset("", "<up_axis>Y_UP</up_axis>"), tet_positions, tet_faces), y, UnitSystem::Meters, &iy) == Result::Ok && iy.up_axis == 'Y', "collada a2: the Y_UP tetrahedron loads");
  d8test::Check(LoadA(Dae(Asset("", "<up_axis>X_UP</up_axis>"), tet_positions, tet_faces), x, UnitSystem::Meters, &ix) == Result::Ok && ix.up_axis == 'X', "collada a2: the X_UP tetrahedron loads");
  d8test::Check(LoadA(Dae(Asset("", "<up_axis>Z_UP</up_axis>"), tet_positions, tet_faces), z, UnitSystem::Meters, &iz) == Result::Ok && iz.up_axis == 'Z', "collada a2: the Z_UP tetrahedron loads");
  if (y.raw().m_V.Count() == 4 && x.raw().m_V.Count() == 4 && z.raw().m_V.Count() == 4) {
    d8test::Check(near3(y.raw().m_V[2], 0, 0, 1) && near3(y.raw().m_V[3], 0, -1, 0) && near3(y.raw().m_V[1], 1, 0, 0) && near3(y.raw().m_V[0], 0, 0, 0), "collada a2: Y_UP: (0,1,0) -> (0,0,1), (0,0,1) -> (0,-1,0), (1,0,0) stays");
    d8test::Check(near3(x.raw().m_V[1], 0, 0, 1) && near3(x.raw().m_V[3], -1, 0, 0) && near3(x.raw().m_V[2], 0, 1, 0) && near3(x.raw().m_V[0], 0, 0, 0), "collada a2: X_UP: (1,0,0) -> (0,0,1), (0,0,1) -> (-1,0,0), (0,1,0) stays");
    d8test::Check(near3(z.raw().m_V[1], 1, 0, 0) && near3(z.raw().m_V[2], 0, 1, 0) && near3(z.raw().m_V[3], 0, 0, 1), "collada a2: Z_UP leaves every vertex");
    d8test::Check(std::fabs(volume(y) - 1.0 / 6.0) < 1e-6 && std::fabs(volume(x) - 1.0 / 6.0) < 1e-6 && std::fabs(volume(z) - 1.0 / 6.0) < 1e-6,
                  "collada a2: the signed volume is +1/6 for all three up axes (a rotation, no mirror)");
  }
  // A scaled non-axis point under Y_UP: (1,2,3) -> (1,-3,2).
  Mesh gen;
  d8test::Check(LoadA(Dae(Asset("", "<up_axis>Y_UP</up_axis>"), "1 2 3  0 0 0  0 0 0", kTri), gen, UnitSystem::Meters) == Result::Ok && near3(gen.raw().m_V[0], 1, -3, 2), "collada a2: Y_UP maps (1,2,3) to (1,-3,2)");
  Mesh genx;
  d8test::Check(LoadA(Dae(Asset("", "<up_axis>X_UP</up_axis>"), "1 2 3  0 0 0  0 0 0", kTri), genx, UnitSystem::Meters) == Result::Ok && near3(genx.raw().m_V[0], -3, 2, 1), "collada a2: X_UP maps (1,2,3) to (-3,2,1)");

  // a3: defaults.
  Mesh none, nounit, noup;
  Mesh::ColladaAssetInfo i1, i2, i3;
  d8test::Check(LoadA(Dae("", "1 2 3  4 5 6  7 8 9", kTri), none, UnitSystem::Meters, &i1) == Result::Ok && i1.meters_per_unit == 1.0 && i1.up_axis == 'Y' && near3(none.raw().m_V[0], 1, -3, 2),
                "collada a3: no asset means one meter per unit and Y up (the vertex (1,2,3) becomes (1,-3,2))");
  d8test::Check(LoadA(Dae(Asset("", "<up_axis>Z_UP</up_axis>"), "1 2 3  4 5 6  7 8 9", kTri), nounit, UnitSystem::Millimeters, &i2) == Result::Ok && i2.meters_per_unit == 1.0 && near3(nounit.raw().m_V[0], 1000, 2000, 3000),
                "collada a3: an asset without unit means a meter (1 -> 1000 mm)");
  d8test::Check(LoadA(Dae(Asset("<unit meter=\"0.001\"/>", ""), "1 2 3  4 5 6  7 8 9", kTri), noup, UnitSystem::Millimeters, &i3) == Result::Ok && i3.up_axis == 'Y' && std::fabs(i3.meters_per_unit - 0.001) < 1e-15 &&
                    near3(noup.raw().m_V[0], 1, -3, 2),
                "collada a3: an asset without up_axis means Y up; a unit element without name is read by its meter");

  // a4: the plain loader.
  Mesh plain;
  d8test::Check(Load(Dae(inch, "1 2 3  4 5 6  7 8 9", kTri), plain) == Result::Ok && near3(plain.raw().m_V[1], 4, 5, 6), "collada a4: the plain loader keeps the file's numbers whatever the asset says");
  Mesh plainy;
  d8test::Check(Load(Dae(Asset("", "<up_axis>Y_UP</up_axis>"), "1 2 3  4 5 6  7 8 9", kTri), plainy) == Result::Ok && near3(plainy.raw().m_V[0], 1, 2, 3), "collada a4: and keeps the axes");

  // a5: refusals.
  auto bad = [&](const std::string& asset, UnitSystem t, const char* what) {
    Mesh m;
    d8test::Check(LoadA(Dae(asset, "1 2 3  4 5 6  7 8 9", kTri), m, t) == Result::Failed, what);
  };
  bad(Asset("<unit meter=\"abc\"/>", ""), UnitSystem::Meters, "collada a5: a meter value that is not a number is refused");
  bad(Asset("<unit meter=\"0\"/>", ""), UnitSystem::Meters, "collada a5: meter 0 is refused");
  bad(Asset("<unit meter=\"-1\"/>", ""), UnitSystem::Meters, "collada a5: a negative meter value is refused");
  bad(Asset("<unit meter=\"inf\"/>", ""), UnitSystem::Meters, "collada a5: an infinite meter value is refused");
  bad(Asset("", "<up_axis>W_UP</up_axis>"), UnitSystem::Meters, "collada a5: an up axis word outside X_UP Y_UP Z_UP is refused");
  bad(Asset("", "<up_axis>y_up</up_axis>"), UnitSystem::Meters, "collada a5: a lower-case up axis word is refused");
  bad(Asset("", "<up_axis>Z_UP</up_axis>"), UnitSystem::None, "collada a5: the target unit None is refused");
  { Mesh m; d8test::Check(LoadA(Dae(Asset("<unit meter=\"1000\"/>", "<up_axis>Z_UP</up_axis>"), "3e38 0 0  0 0 0  0 0 0", kTri), m, UnitSystem::Meters) == Result::Failed, "collada a5: 3e38 with meter 1000 overflows the float range and is refused"); }
  { Mesh m; d8test::Check(LoadA(Dae(Asset("<unit meter=\"1000\"/>", "<up_axis>Z_UP</up_axis>"), "3e34 0 0  0 0 0  0 0 0", kTri), m, UnitSystem::Meters) == Result::Ok, "collada a5: 3e34 with meter 1000 (3e37) fits and is accepted (negative control)"); }
  { Mesh m; d8test::Check(LoadA(Dae(Asset("<unit meter=\"1\"/>", ""), "1 2 3  4 5 6  7 8 9", kTri), m, UnitSystem::Meters) == Result::Ok, "collada a5: an asset with only a valid unit is accepted (negative control)"); }
  { Mesh m; d8test::Check(Mesh::LoadCollada((std::filesystem::temp_directory_path() / "d8_missing_sq12.dae").string(), m, UnitSystem::Meters) == Result::Failed, "collada a5: a missing file fails"); }
}

D8_EXTRA_TEST(Sq12InteropColladaRefusals) {
  auto bad = [&](const std::string& text, const char* what) {
    Mesh m;
    d8test::Check(Load(text, m) == Result::Failed, what);
  };
  const std::string asset = Asset("", "<up_axis>Z_UP</up_axis>");
  const std::string pos = "0 0 0  1 0 0  0 1 0";
  auto poly = [](const std::string& vcount, const std::string& p) {
    return "<polylist count=\"1\"><input semantic=\"VERTEX\" source=\"#v\" offset=\"0\"/><vcount>" + vcount + "</vcount><p>" + p + "</p></polylist>";
  };
  { Mesh m; d8test::Check(Load(Dae(asset, pos, kTri), m) == Result::Ok && m.raw().m_F.Count() == 1 && !m.raw().m_F[0].IsQuad(), "collada f1: a triangles element is accepted as one triangle (negative control)"); }
  { Mesh m; d8test::Check(Load(Dae(asset, pos, poly("3", "0 1 2")), m) == Result::Ok && m.raw().m_F.Count() == 1, "collada f1: a polylist triangle is accepted (negative control)"); }
  {
    Mesh m;
    d8test::Check(Load(Dae(asset, "0 0 0  1 0 0  1 1 0  0.5 1.5 0  0 1 0", poly("5", "0 1 2 3 4")), m) == Result::Ok && m.raw().m_F.Count() == 3 && m.raw().m_V.Count() == 5,
                  "collada f1: a pentagon is accepted and cut into three triangles");
    // The pentagon (0,0) (1,0) (1,1) (0.5,1.5) (0,1) has the shoelace area (0 + 1 + 1 + 0.5 + 0) / 2 = 1.25; its triangles must be counter-clockwise like
    // the polygon, use all five corners and add up to that area (the kernel cuts n-gons into triangles by ear clipping, so the split itself is not fixed).
    double area = 0;
    bool positive = true;
    std::set<int> used;
    for (int k = 0; k < m.raw().m_F.Count(); ++k) {
      const ON_MeshFace& f = m.raw().m_F[k];
      const ON_3fPoint &a = m.raw().m_V[f.vi[0]], &b = m.raw().m_V[f.vi[1]], &c = m.raw().m_V[f.vi[2]];
      const double ar = 0.5 * ((b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y));
      area += ar;
      positive = positive && ar > 0 && !f.IsQuad();
      used.insert(f.vi[0]);
      used.insert(f.vi[1]);
      used.insert(f.vi[2]);
    }
    d8test::Check(positive && std::fabs(area - 1.25) < 1e-6 && used.size() == 5, "collada f1: the three triangles of the pentagon are counter-clockwise, use all five corners and add up to the area 1.25");
  }
  { Mesh m; d8test::Check(Load(Dae(asset, "0 0 0  1 0 0  1 1 0  0 1 0", poly("4", "0 1 2 3")), m) == Result::Ok && m.raw().m_F.Count() == 1 && m.raw().m_F[0].IsQuad(), "collada f1: a polylist quad stays a quad"); }
  bad("<COLLADA><library_geometries><geometry><mesh><vertices/><triangles><p>0 1 2</p></triangles></mesh></geometry></library_geometries></COLLADA>", "collada f1: a file without float_array is refused");
  bad(Dae(asset, "0 0 0  1 0", kTri), "collada f1: 5 numbers (not divisible by 3) are refused");
  bad(Dae(asset, "0 0 0  nan 0 0  0 1 0", kTri), "collada f1: a nan coordinate is refused");
  bad(Dae(asset, "0 0 0  inf 0 0  0 1 0", kTri), "collada f1: an inf coordinate is refused");
  bad(Dae(asset, "0 0 0  1e39 0 0  0 1 0", kTri), "collada f1: a coordinate beyond the float range is refused");
  bad(Dae(asset, "0 0 0  x 0 0  0 1 0", kTri), "collada f1: a coordinate that is not a number is refused");
  bad(Dae(asset, pos, poly("3", "0 1 -1")), "collada f1: a polylist index -1 is refused");
  bad(Dae(asset, pos, poly("3", "0 1 3")), "collada f1: a polylist index equal to the vertex count is refused");
  bad(Dae(asset, pos, poly("3", "0 one 2")), "collada f1: a polylist index that is not a number is refused");
  bad(Dae(asset, pos, poly("2", "0 1")), "collada f1: a vcount of 2 is refused");
  bad(Dae(asset, pos, poly("3 3", "0 1 2")), "collada f1: vcounts that need more indices than p holds are refused");
  bad(Dae(asset, pos, poly("3", "0 1 2 0")), "collada f1: indices left over after the last vcount are refused");
  bad(Dae(asset, pos, "<triangles count=\"1\"><input semantic=\"VERTEX\" source=\"#v\" offset=\"0\"/><p>0 1 2 0</p></triangles>"), "collada f1: a triangles element whose p is not divisible by 3 is refused");
  bad(Dae(asset, pos, ""), "collada f1: a mesh without polylist or triangles is refused");
  bad("", "collada f1: an empty file is refused");
  { Mesh m; d8test::Check(Mesh::LoadCollada((std::filesystem::temp_directory_path() / "d8_missing_sq12b.dae").string(), m) == Result::Failed, "collada f1: a missing file fails"); }
}
