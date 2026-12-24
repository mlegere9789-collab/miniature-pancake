// SQ8 interop squad: 3MF (ISO/IEC 25422) export and import (dino8::kernel::SaveThreeMf / LoadThreeMf).
//
// Row: D8-RHINO-CENSUS-0328 (3MF) -> Sq8InteropThreeMfWriteDecodedByZipScan, Sq8InteropThreeMfReadBuiltPackages
//
// ORACLE. The 3MF core specification and the Open Packaging Conventions: a ZIP package (PKZIP local file headers 0x04034b50, central
// directory 0x02014b50, end record 0x06054b50, CRC-32 of the uncompressed data) holding [Content_Types].xml, _rels/.rels and the model part
// 3D/3dmodel.model; the model is XML with <model unit=...>, <resources><object id type name><mesh><vertices><vertex x y z/>... and
// <triangles><triangle v1 v2 v3/>..., <build><item objectid transform/>; a transform is 12 numbers m00 m01 m02 m10 m11 m12 m20 m21 m22
// m30 m31 m32 applied to a row vector [x y z 1] (translation in the last three), and a component's transform is applied before the transform
// of the item or object that contains it. The writer's output is taken apart by the ZIP scanner and the XML attribute scanner written in
// this file (stored entries, own CRC-32 table); the reader is fed packages assembled here with stored entries and with a raw DEFLATE stream.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/threemf.h"
#include "sq8_interop_helpers.h"
#include "test_registry.h"

namespace {

using dino8::kernel::LoadThreeMf;
using dino8::kernel::Mesh;
using dino8::kernel::Result;
using dino8::kernel::SaveThreeMf;
using dino8::kernel::ThreeMfModel;
using dino8::kernel::ThreeMfPart;
using dino8::kernel::ThreeMfReadOptions;
using dino8::kernel::ThreeMfWriteOptions;
using sq8i::MakeMesh;
using sq8i::TempPath;

bool NearF(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

std::vector<int> Corners(const Mesh& m, int fi) {
  const ON_MeshFace& f = m.raw().m_F[fi];
  std::vector<int> c = {f.vi[0], f.vi[1], f.vi[2]};
  if (f.IsQuad()) c.push_back(f.vi[3]);
  return c;
}
bool VertexNear(const Mesh& m, int vi, double x, double y, double z, double tol = 1e-4) {
  if (vi < 0 || vi >= m.VertexCount()) return false;
  const ON_3fPoint& p = m.raw().m_V[vi];
  return NearF(p.x, x, tol) && NearF(p.y, y, tol) && NearF(p.z, z, tol);
}

// CRC-32 (IEEE 802.3, reflected polynomial 0xEDB88320), the checksum the ZIP format stores.
uint32_t Crc32(const std::string& s) {
  static uint32_t table[256];
  static bool init = false;
  if (!init) {
    for (uint32_t i = 0; i < 256; ++i) {
      uint32_t c = i;
      for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
      table[i] = c;
    }
    init = true;
  }
  uint32_t c = 0xFFFFFFFFu;
  for (unsigned char b : s) c = table[(c ^ b) & 0xFF] ^ (c >> 8);
  return c ^ 0xFFFFFFFFu;
}

struct ZipEntry {
  std::string name, data;
  int method = -1;
  uint32_t crc = 0, csize = 0, usize = 0;
  bool crc_ok = false;
};
// Parses a ZIP file through its central directory; entries must be stored (method 0) for `data` to be filled.
bool ReadZip(const std::string& z, std::vector<ZipEntry>& out) {
  out.clear();
  if (z.size() < 22) return false;
  size_t eocd = std::string::npos;
  for (size_t i = z.size() - 22 + 1; i-- > 0;) {
    if (sq8i::GetUInt(z, i, 4, false) == 0x06054b50u) { eocd = i; break; }
  }
  if (eocd == std::string::npos) return false;
  const size_t count = sq8i::GetUInt(z, eocd + 10, 2, false);
  size_t cd = sq8i::GetUInt(z, eocd + 16, 4, false);
  for (size_t k = 0; k < count; ++k) {
    if (cd + 46 > z.size() || sq8i::GetUInt(z, cd, 4, false) != 0x02014b50u) return false;
    ZipEntry e;
    e.method = static_cast<int>(sq8i::GetUInt(z, cd + 10, 2, false));
    e.crc = static_cast<uint32_t>(sq8i::GetUInt(z, cd + 16, 4, false));
    e.csize = static_cast<uint32_t>(sq8i::GetUInt(z, cd + 20, 4, false));
    e.usize = static_cast<uint32_t>(sq8i::GetUInt(z, cd + 24, 4, false));
    const size_t nlen = sq8i::GetUInt(z, cd + 28, 2, false), xlen = sq8i::GetUInt(z, cd + 30, 2, false), clen = sq8i::GetUInt(z, cd + 32, 2, false);
    const size_t local = sq8i::GetUInt(z, cd + 42, 4, false);
    e.name = z.substr(cd + 46, nlen);
    if (local + 30 > z.size() || sq8i::GetUInt(z, local, 4, false) != 0x04034b50u) return false;
    const size_t lname = sq8i::GetUInt(z, local + 26, 2, false), lextra = sq8i::GetUInt(z, local + 28, 2, false);
    const size_t data_at = local + 30 + lname + lextra;
    if (data_at + e.csize > z.size()) return false;
    if (e.method == 0) {
      e.data = z.substr(data_at, e.csize);
      e.crc_ok = Crc32(e.data) == e.crc && e.data.size() == e.usize;
    }
    out.push_back(e);
    cd += 46 + nlen + xlen + clen;
  }
  return true;
}

// Builds a ZIP with each entry stored, or (deflate = true) as a raw DEFLATE stream made of one stored block (BFINAL = 1, BTYPE = 00, LEN, NLEN, data),
// which is a legal method-8 entry that needs no compressor.
std::string MakeZip(const std::vector<std::pair<std::string, std::string>>& files, bool deflate, bool corrupt_last_crc = false) {
  std::string out, cd;
  for (size_t i = 0; i < files.size(); ++i) {
    const std::string& name = files[i].first;
    const std::string& data = files[i].second;
    std::string body = data;
    if (deflate) {
      body.clear();
      body.push_back('\x01');
      sq8i::PutUInt(body, data.size(), 2, false);
      sq8i::PutUInt(body, (~data.size()) & 0xFFFF, 2, false);
      body += data;
    }
    uint32_t crc = Crc32(data);
    if (corrupt_last_crc && i + 1 == files.size()) crc ^= 1;
    const uint32_t local = static_cast<uint32_t>(out.size());
    sq8i::PutUInt(out, 0x04034b50u, 4, false);
    sq8i::PutUInt(out, 20, 2, false);
    sq8i::PutUInt(out, 0, 2, false);
    sq8i::PutUInt(out, deflate ? 8 : 0, 2, false);
    sq8i::PutUInt(out, 0, 4, false);
    sq8i::PutUInt(out, crc, 4, false);
    sq8i::PutUInt(out, body.size(), 4, false);
    sq8i::PutUInt(out, data.size(), 4, false);
    sq8i::PutUInt(out, name.size(), 2, false);
    sq8i::PutUInt(out, 0, 2, false);
    out += name;
    out += body;
    sq8i::PutUInt(cd, 0x02014b50u, 4, false);
    sq8i::PutUInt(cd, 20, 2, false);
    sq8i::PutUInt(cd, 20, 2, false);
    sq8i::PutUInt(cd, 0, 2, false);
    sq8i::PutUInt(cd, deflate ? 8 : 0, 2, false);
    sq8i::PutUInt(cd, 0, 4, false);
    sq8i::PutUInt(cd, crc, 4, false);
    sq8i::PutUInt(cd, body.size(), 4, false);
    sq8i::PutUInt(cd, data.size(), 4, false);
    sq8i::PutUInt(cd, name.size(), 2, false);
    sq8i::PutUInt(cd, 0, 2, false);
    sq8i::PutUInt(cd, 0, 2, false);
    sq8i::PutUInt(cd, 0, 2, false);
    sq8i::PutUInt(cd, 0, 2, false);
    sq8i::PutUInt(cd, 0, 4, false);
    sq8i::PutUInt(cd, local, 4, false);
    cd += name;
  }
  const uint32_t cd_at = static_cast<uint32_t>(out.size());
  out += cd;
  sq8i::PutUInt(out, 0x06054b50u, 4, false);
  sq8i::PutUInt(out, 0, 2, false);
  sq8i::PutUInt(out, 0, 2, false);
  sq8i::PutUInt(out, files.size(), 2, false);
  sq8i::PutUInt(out, files.size(), 2, false);
  sq8i::PutUInt(out, cd.size(), 4, false);
  sq8i::PutUInt(out, cd_at, 4, false);
  sq8i::PutUInt(out, 0, 2, false);
  return out;
}

// Attribute `name` of the tag text `tag` (the text between < and >), "" when absent.
std::string AttrOf(const std::string& tag, const std::string& name) {
  const std::string key = " " + name + "=\"";
  const size_t at = tag.find(key);
  if (at == std::string::npos) return std::string();
  const size_t b = at + key.size();
  return tag.substr(b, tag.find('"', b) - b);
}
// All start tags `<elem ...>` (or `<elem .../>`) of the document, in order, as the text after the element name.
std::vector<std::string> Tags(const std::string& xml, const std::string& elem) {
  std::vector<std::string> out;
  const std::string open = "<" + elem;
  for (size_t at = xml.find(open); at != std::string::npos; at = xml.find(open, at + 1)) {
    const char next = xml[at + open.size()];
    if (next != ' ' && next != '>' && next != '/') continue;
    out.push_back(xml.substr(at + open.size(), xml.find('>', at) - at - open.size()));
  }
  return out;
}

const char* kContentTypes =
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
    "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
    "<Default Extension=\"model\" ContentType=\"application/vnd.ms-package.3dmanufacturing-3dmodel+xml\"/></Types>";
const char* kRels =
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
    "<Relationship Target=\"/3D/3dmodel.model\" Id=\"rel0\" Type=\"http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel\"/></Relationships>";

std::string Package(const std::string& model_xml, bool deflate = false, bool corrupt = false) {
  return MakeZip({{"[Content_Types].xml", kContentTypes}, {"_rels/.rels", kRels}, {"3D/3dmodel.model", model_xml}}, deflate, corrupt);
}
std::string Model(const std::string& unit, std::string body) {
  // `body` is the objects followed by the build list; the 3MF core specification puts the objects inside <resources>
  const size_t b = body.find("<build>");
  body = "<resources>" + body.substr(0, b) + "</resources>" + (b == std::string::npos ? std::string() : body.substr(b));
  return "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<model unit=\"" + unit + "\" xml:lang=\"en-US\" xmlns=\"http://schemas.microsoft.com/3dmanufacturing/core/2015/02\">" + body + "</model>";
}
const char* kTriObject =
    "<object id=\"1\" type=\"model\"><mesh><vertices><vertex x=\"0\" y=\"0\" z=\"0\"/><vertex x=\"1\" y=\"0\" z=\"0\"/><vertex x=\"0\" y=\"1\" z=\"0\"/></vertices>"
    "<triangles><triangle v1=\"0\" v2=\"1\" v3=\"2\"/></triangles></mesh></object>";
std::string WritePackage(const std::string& leaf, const std::string& bytes) {
  const std::string p = TempPath(leaf);
  sq8i::WriteFileBytes(p, bytes);
  return p;
}

D8_EXTRA_TEST(Sq8InteropThreeMfWriteDecodedByZipScan) {
  // Two parts: a quad + triangle part named with XML-special characters, and a single triangle; unit millimeter.
  ThreeMfModel model;
  model.unit = "millimeter";
  ThreeMfPart a, b;
  a.name = "wall <A> & \"B\"";
  a.mesh = MakeMesh({{0, 0, 0}, {4.5, 0, 0}, {4.5, 2, 0}, {0, 2, 0}, {0, 0, 3.25}}, {{0, 1, 2, 3}, {0, 3, 4}});
  b.name = "plain";
  b.mesh = MakeMesh({{12345.678, -0.00012345, 7.123456}, {98765.4321, 1e-5, -3.14159265}, {1, 2, 3}}, {{0, 1, 2}});
  model.parts = {a, b};
  ThreeMfWriteOptions stored;
  stored.compress_entries = false;
  const std::string path = TempPath("w.3mf");
  d8test::Check(SaveThreeMf(path, model, stored) == Result::Ok, "SaveThreeMf of two parts succeeds");
  const std::string zip = sq8i::ReadFileBytes(path);
  std::vector<ZipEntry> entries;
  d8test::Check(ReadZip(zip, entries), "the file is a ZIP package: end record, central directory and local headers agree");
  d8test::Check(entries.size() == 3 && entries[0].name == "[Content_Types].xml" && entries[1].name == "_rels/.rels" && entries[2].name == "3D/3dmodel.model",
                "three parts: [Content_Types].xml, _rels/.rels and 3D/3dmodel.model");
  if (entries.size() != 3) return;
  bool crc = true;
  for (const ZipEntry& e : entries) crc = crc && e.method == 0 && e.crc_ok;
  d8test::Check(crc, "every stored entry's CRC-32 and size match its data (computed here)");
  d8test::Check(entries[0].data.find("application/vnd.ms-package.3dmanufacturing-3dmodel+xml") != std::string::npos &&
                    entries[0].data.find("Extension=\"model\"") != std::string::npos && entries[0].data.find("application/vnd.openxmlformats-package.relationships+xml") != std::string::npos,
                "[Content_Types].xml declares the rels and model content types");
  d8test::Check(entries[1].data.find("Target=\"/3D/3dmodel.model\"") != std::string::npos && entries[1].data.find("http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel") != std::string::npos,
                "_rels/.rels points at /3D/3dmodel.model with the 3dmodel relationship type");
  const std::string& xml = entries[2].data;
  const std::vector<std::string> model_tag = Tags(xml, "model");
  d8test::Check(model_tag.size() == 1 && AttrOf(model_tag[0], "unit") == "millimeter" && model_tag[0].find("xmlns=\"http://schemas.microsoft.com/3dmanufacturing/core/2015/02\"") != std::string::npos,
                "the model element has unit millimeter and the core namespace");
  const std::vector<std::string> objects = Tags(xml, "object");
  d8test::Check(objects.size() == 2 && AttrOf(objects[0], "id") == "1" && AttrOf(objects[1], "id") == "2" && AttrOf(objects[0], "type") == "model", "two objects with ids 1 and 2 of type model");
  d8test::Check(objects.size() == 2 && AttrOf(objects[0], "name") == "wall &lt;A&gt; &amp; &quot;B&quot;" && AttrOf(objects[1], "name") == "plain",
                "names are XML-escaped (&lt; &gt; &amp; &quot;)");
  const std::vector<std::string> verts = Tags(xml, "vertex");
  const double want_v[8][3] = {{0, 0, 0}, {4.5, 0, 0}, {4.5, 2, 0}, {0, 2, 0}, {0, 0, 3.25}, {12345.678, -0.00012345, 7.123456}, {98765.4321, 1e-5, -3.14159265}, {1, 2, 3}};
  d8test::Check(verts.size() == 8, "5 + 3 vertices are written");
  bool vok = verts.size() == 8;
  for (size_t i = 0; vok && i < 8; ++i) {
    vok = sq8i::AsFloat(AttrOf(verts[i], "x")) == static_cast<float>(want_v[i][0]) && sq8i::AsFloat(AttrOf(verts[i], "y")) == static_cast<float>(want_v[i][1]) &&
          sq8i::AsFloat(AttrOf(verts[i], "z")) == static_cast<float>(want_v[i][2]);
  }
  d8test::Check(vok, "vertex coordinates read back as exactly the stored floats (12345.678 and 98765.4321 included)");
  const std::vector<std::string> tris = Tags(xml, "triangle");
  const int want_t[4][3] = {{0, 1, 2}, {0, 2, 3}, {0, 3, 4}, {0, 1, 2}};
  d8test::Check(tris.size() == 4, "the quad is two triangles: 2 + 1 + 1 = 4 triangles");
  bool tok = tris.size() == 4;
  for (size_t i = 0; tok && i < 4; ++i) tok = std::atoi(AttrOf(tris[i], "v1").c_str()) == want_t[i][0] && std::atoi(AttrOf(tris[i], "v2").c_str()) == want_t[i][1] && std::atoi(AttrOf(tris[i], "v3").c_str()) == want_t[i][2];
  d8test::Check(tok, "triangles are (0,1,2) (0,2,3) (0,3,4) of part 1 and (0,1,2) of part 2, indices local to each object");
  const std::vector<std::string> items = Tags(xml, "item");
  d8test::Check(items.size() == 2 && AttrOf(items[0], "objectid") == "1" && AttrOf(items[1], "objectid") == "2", "the build lists one item per part in order: objectid 1, then 2");

  // the units: each of the six core names is written as given; anything else is refused
  const char* units[6] = {"micron", "millimeter", "centimeter", "inch", "foot", "meter"};
  for (const char* u : units) {
    ThreeMfModel m = model;
    m.unit = u;
    const std::string p = TempPath("unit.3mf");
    std::vector<ZipEntry> es;
    const bool wrote = SaveThreeMf(p, m, stored) == Result::Ok && ReadZip(sq8i::ReadFileBytes(p), es) && es.size() == 3;
    const std::vector<std::string> mt = wrote ? Tags(es[2].data, "model") : std::vector<std::string>();
    d8test::Check(mt.size() == 1 && AttrOf(mt[0], "unit") == u, (std::string("unit ") + u + " is written as the model's unit attribute").c_str());
    std::remove(p.c_str());
  }
  // the default (compressing) writer: a valid package whose entries are stored or deflated, and it reads back
  {
    const std::string p = TempPath("w_default.3mf");
    d8test::Check(SaveThreeMf(p, model) == Result::Ok, "SaveThreeMf with the default options succeeds");
    std::vector<ZipEntry> es;
    const bool zip_ok = ReadZip(sq8i::ReadFileBytes(p), es) && es.size() == 3;
    bool methods = zip_ok;
    for (const ZipEntry& e : es) methods = methods && (e.method == 0 || e.method == 8) && e.usize > 0;
    d8test::Check(methods, "the default package has 3 entries, each stored or deflated, with a declared size");
    ThreeMfModel back;
    d8test::Check(LoadThreeMf(p, back) == Result::Ok && back.parts.size() == 2 && back.unit == "millimeter", "and it reads back as 2 parts in millimeters");
    if (back.parts.size() == 2) {
      d8test::Check(back.parts[0].name == "wall <A> & \"B\"" && back.parts[1].name == "plain", "part names come back unescaped");
      d8test::Check(back.parts[0].mesh.VertexCount() == 5 && back.parts[0].mesh.FaceCount() == 3 && VertexNear(back.parts[1].mesh, 0, 12345.678, -0.00012345, 7.123456, 1e-2),
                    "5 vertices and 3 triangles for part 1; part 2's first vertex is (12345.678, -0.00012345, 7.123456)");
    }
    std::remove(p.c_str());
  }
  std::remove(path.c_str());
  // refusals
  {
    const std::string pr = TempPath("refuse.3mf");
    std::remove(pr.c_str());
    ThreeMfModel bad = model;
    bad.unit = "furlong";
    d8test::Check(SaveThreeMf(pr, bad) == Result::Failed, "an unknown unit fails");
    d8test::Check(SaveThreeMf(pr, ThreeMfModel()) == Result::Failed, "a model with no parts fails");
    ThreeMfModel nanm = model;
    nanm.parts[1].mesh.raw().m_V[1].y = std::nanf("");
    d8test::Check(SaveThreeMf(pr, nanm) == Result::Failed, "a nan coordinate fails");
    ThreeMfModel noface = model;
    noface.parts[1].mesh = Mesh();
    d8test::Check(SaveThreeMf(pr, noface) == Result::Failed, "a part with no vertices fails");
    d8test::Check(SaveThreeMf((std::filesystem::temp_directory_path() / "d8_sq8i_no_such_dir_xyz" / "x.3mf").string(), model) == Result::Failed, "an unwritable path fails");
    d8test::Check(!std::filesystem::exists(pr), "no file is left behind by the refused calls");
  }
}

D8_EXTRA_TEST(Sq8InteropThreeMfReadBuiltPackages) {
  // 1. an inch model: one triangle, read as it is and converted to millimetres (x 25.4)
  for (int deflate = 0; deflate < 2; ++deflate) {
    const std::string p = WritePackage("r_inch.3mf", Package(Model("inch", std::string(kTriObject) + "<build><item objectid=\"1\"/></build>"), deflate == 1));
    ThreeMfModel m;
    const std::string tag = deflate ? "deflated entries" : "stored entries";
    d8test::Check(LoadThreeMf(p, m) == Result::Ok && m.parts.size() == 1 && m.unit == "inch", (tag + ": an inch model loads with unit inch").c_str());
    if (m.parts.size() == 1) d8test::Check(VertexNear(m.parts[0].mesh, 1, 1, 0, 0) && m.parts[0].mesh.FaceCount() == 1 && Corners(m.parts[0].mesh, 0) == std::vector<int>({0, 1, 2}), (tag + ": coordinates unchanged, triangle [0,1,2]").c_str());
    ThreeMfReadOptions mm;
    mm.convert_to_millimeters = true;
    ThreeMfModel c;
    d8test::Check(LoadThreeMf(p, c, mm) == Result::Ok && c.unit == "millimeter" && c.parts.size() == 1 && VertexNear(c.parts[0].mesh, 1, 25.4, 0, 0, 1e-4) && VertexNear(c.parts[0].mesh, 2, 0, 25.4, 0, 1e-4),
                  (tag + ": convert_to_millimeters scales by 25.4 and reports millimeter").c_str());
    std::remove(p.c_str());
  }
  // 2. assembly with component transforms, a transformed build item and a mirrored one (derivation below)
  //   object 1: triangle (0,0,0) (1,0,0) (0,1,0). object 2: components of object 1:
  //     A: transform "1 0 0 0 1 0 0 0 1 10 0 0"  (translate x + 10)
  //     B: transform "0 1 0 -1 0 0 0 0 1 0 5 0"  (rows (0,1,0) (-1,0,0) (0,0,1), translation (0,5,0); [x y z 1] * M, i.e. (x,y,z) -> (-y,x,z) then + (0,5,0))
  //   build item 1: object 2 with transform "0 1 0 -1 0 0 0 0 1 0 0 100": rotate 90 degrees about z, then z + 100: (x,y,z) -> (-y, x, z + 100)
  //     (the item's transform comes AFTER the component's, and a rotation does not commute with the component translations)
  //     A: (0,0,0) -> (10,0,0) -> (0,10,100);  (1,0,0) -> (11,0,0) -> (0,11,100);  (0,1,0) -> (10,1,0) -> (-1,10,100)
  //     B: (0,0,0) -> (0,5,0) -> (-5,0,100);   (1,0,0) -> (0,6,0) -> (-6,0,100);   (0,1,0) -> (-1,5,0) -> (-5,-1,100)
  //   (applying the item's transform first would give (10,0,100) for A's first vertex instead)
  //   build item 2: object 1 with transform "-1 0 0 0 1 0 0 0 1 0 0 0" (mirror x): (0,0,0) (-1,0,0) (0,1,0), determinant -1: winding reversed -> [0,2,1]
  {
    const std::string body = std::string(kTriObject) +
        "<object id=\"2\" type=\"model\"><components><component objectid=\"1\" transform=\"1 0 0 0 1 0 0 0 1 10 0 0\"/>"
        "<component objectid=\"1\" transform=\"0 1 0 -1 0 0 0 0 1 0 5 0\"/></components></object>"
        "<build><item objectid=\"2\" transform=\"0 1 0 -1 0 0 0 0 1 0 0 100\"/><item objectid=\"1\" transform=\"-1 0 0 0 1 0 0 0 1 0 0 0\"/></build>";
    const std::string p = WritePackage("r_assembly.3mf", Package(Model("millimeter", body)));
    ThreeMfModel m;
    d8test::Check(LoadThreeMf(p, m) == Result::Ok && m.parts.size() == 2, "an assembly and a mirrored item give two parts (one per build item)");
    std::remove(p.c_str());
    if (m.parts.size() == 2) {
      const Mesh& asm_mesh = m.parts[0].mesh;
      const double w[6][3] = {{0, 10, 100}, {0, 11, 100}, {-1, 10, 100}, {-5, 0, 100}, {-6, 0, 100}, {-5, -1, 100}};
      bool ok = asm_mesh.VertexCount() == 6;
      for (int i = 0; ok && i < 6; ++i) ok = VertexNear(asm_mesh, i, w[i][0], w[i][1], w[i][2]);
      d8test::Check(ok, "assembly vertices: component transform first, then the item's rotation and z + 100: (0,10,100) ... (-5,-1,100)");
      d8test::Check(asm_mesh.FaceCount() == 2 && Corners(asm_mesh, 0) == std::vector<int>({0, 1, 2}) && Corners(asm_mesh, 1) == std::vector<int>({3, 4, 5}), "rotations keep the winding: faces [0,1,2] and [3,4,5]");
      const Mesh& mir = m.parts[1].mesh;
      d8test::Check(VertexNear(mir, 0, 0, 0, 0) && VertexNear(mir, 1, -1, 0, 0) && VertexNear(mir, 2, 0, 1, 0), "the mirrored item is (0,0,0) (-1,0,0) (0,1,0)");
      d8test::Check(mir.FaceCount() == 1 && Corners(mir, 0) == std::vector<int>({0, 2, 1}), "a negative determinant reverses the winding: [0,2,1]");
    }
  }
  // 3. no <build>: every object that no other object uses as a component is built (object 2, not object 1)
  {
    const std::string body = std::string(kTriObject) + "<object id=\"2\" type=\"model\"><components><component objectid=\"1\"/></components></object>";
    const std::string p = WritePackage("r_nobuild.3mf", Package(Model("millimeter", body)));
    ThreeMfModel m;
    d8test::Check(LoadThreeMf(p, m) == Result::Ok && m.parts.size() == 1, "without a build list only the object that is not a component is built");
    std::remove(p.c_str());
  }
  // 4. refusals; the undamaged twin loads
  {
    const std::string good = Model("millimeter", std::string(kTriObject) + "<build><item objectid=\"1\"/></build>");
    ThreeMfModel m;
    const std::string ok = WritePackage("r_ok.3mf", Package(good));
    d8test::Check(LoadThreeMf(ok, m) == Result::Ok && m.parts.size() == 1, "negative control: the undamaged package loads");
    std::remove(ok.c_str());
    struct Case { const char* name; std::string bytes; };
    std::vector<Case> cases;
    cases.push_back({"bad CRC-32 of the model part", Package(good, false, true)});
    cases.push_back({"unknown unit", Package(Model("furlong", std::string(kTriObject) + "<build><item objectid=\"1\"/></build>"))});
    cases.push_back({"triangle index outside the vertex list", Package(Model("millimeter", "<object id=\"1\" type=\"model\"><mesh><vertices><vertex x=\"0\" y=\"0\" z=\"0\"/><vertex x=\"1\" y=\"0\" z=\"0\"/>"
                                                                          "<vertex x=\"0\" y=\"1\" z=\"0\"/></vertices><triangles><triangle v1=\"0\" v2=\"1\" v3=\"3\"/></triangles></mesh></object><build><item objectid=\"1\"/></build>"))});
    cases.push_back({"build item naming a missing object", Package(Model("millimeter", std::string(kTriObject) + "<build><item objectid=\"7\"/></build>"))});
    cases.push_back({"component cycle", Package(Model("millimeter", "<object id=\"1\" type=\"model\"><components><component objectid=\"2\"/></components></object>"
                                                                   "<object id=\"2\" type=\"model\"><components><component objectid=\"1\"/></components></object><build><item objectid=\"1\"/></build>"))});
    cases.push_back({"vertex without a number", Package(Model("millimeter", "<object id=\"1\" type=\"model\"><mesh><vertices><vertex x=\"0\" y=\"abc\" z=\"0\"/><vertex x=\"1\" y=\"0\" z=\"0\"/>"
                                                                          "<vertex x=\"0\" y=\"1\" z=\"0\"/></vertices><triangles><triangle v1=\"0\" v2=\"1\" v3=\"2\"/></triangles></mesh></object><build><item objectid=\"1\"/></build>"))});
    cases.push_back({"transform with 11 numbers", Package(Model("millimeter", std::string(kTriObject) + "<build><item objectid=\"1\" transform=\"1 0 0 0 1 0 0 0 1 0 0\"/></build>"))});
    cases.push_back({"malformed XML", Package("<model unit=\"millimeter\"><resources><object id=\"1\"></resources></model>")});
    cases.push_back({"not a ZIP file", std::string("this is not a zip package at all, only text")});
    cases.push_back({"no triangles at all", Package(Model("millimeter", "<object id=\"1\" type=\"model\"><mesh><vertices/><triangles/></mesh></object><build><item objectid=\"1\"/></build>"))});
    for (const Case& c : cases) {
      const std::string p = WritePackage("r_bad.3mf", c.bytes);
      d8test::Check(LoadThreeMf(p, m) == Result::Failed, (std::string("refused: ") + c.name).c_str());
      std::remove(p.c_str());
    }
    d8test::Check(LoadThreeMf(TempPath("no_such_file.3mf"), m) == Result::Failed, "refused: a missing file");
    ThreeMfModel keep;
    keep.parts.resize(3);
    const std::string p = WritePackage("r_keep.3mf", Package(good, false, true));
    d8test::Check(LoadThreeMf(p, keep) == Result::Failed && keep.parts.size() == 3, "a refused load leaves the caller's model unchanged");
    std::remove(p.c_str());
  }
}

}  // namespace
