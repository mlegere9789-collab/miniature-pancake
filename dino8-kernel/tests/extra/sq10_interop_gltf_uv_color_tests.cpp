// SQ10 interop squad: glTF 2.0 texture coordinates (TEXCOORD_0) and vertex colours (COLOR_0), written and read by dino8::kernel::SaveGltfModel /
// LoadGltfModel.
//
// Row D8-RHINO-SPLIT-8003 (glTF: texture coordinates and vertex colours) -> Sq10InteropGltfWriteTexcoordAndColours, Sq10InteropGltfReadTexcoordAndColourForms,
//                                                                           Sq10InteropGltfTexcoordColourRoundTripAndRefusals
//
// ORACLE. The glTF 2.0 specification (Khronos): a primitive's `attributes` map semantics to accessor indices; TEXCOORD_n is VEC2 with component type
// FLOAT, or UNSIGNED_BYTE / UNSIGNED_SHORT with `normalized` true (value / 255 and value / 65535); the texture origin is the UPPER LEFT of the image, v runs
// downwards, so a bottom-left origin (OBJ, this kernel's Mesh) v corresponds to 1 - v; COLOR_n is VEC3 or VEC4 (alpha last) with the same three component types
// and holds LINEAR RGB multipliers; the sRGB transfer function of IEC 61966-2-1 relates the 8-bit display colours of a Mesh to linear values:
//   linear = c / 12.92 for c <= 0.04045, else ((c + 0.055) / 1.055)^2.4, with c = byte / 255.
// Reference linear values (computed with Python's float arithmetic, not with this code base): byte 0 -> 0, 255 -> 1, 128 -> 0.21586050011389926,
// 64 -> 0.05126945837404324, 32 -> 0.014443843596092545, 10 -> 0.003035269835488375, 200 -> 0.5775804404296506, 100 -> 0.12743768043564743,
// 188 -> 0.5028864580325687; linear 0.5 -> 187.516 -> byte 188 (also 32768/65535 -> 187.517). Writer output is decoded by the JSON parser and accessor reader
// of this file (sq8_interop_json.h, no kernel code); readers are fed documents assembled here.
//
// Clauses:
//  g1 a mesh with texture coordinates gets TEXCOORD_0: VEC2, FLOAT, one per vertex, v written as 1 - v (u as is); a mesh with vertex colours gets COLOR_0:
//     VEC3, FLOAT, linear values from the sRGB bytes; a mesh with neither writes neither (attributes are exactly POSITION and NORMAL); only the ones it has;
//     (a non-finite texture coordinate refuses the write);
//  g2 the same in `.gltf` with embedded buffer, `.gltf` with external .bin and `.glb`; the buffer views tile the buffer without gap or overlap;
//  g3 the attribute accessors are listed in the primitive's attributes after POSITION and NORMAL, the triangle indices are unaffected (quad = two triangles);
//  g4 reading TEXCOORD_0 as FLOAT, UNSIGNED_BYTE normalized, UNSIGNED_SHORT normalized (also strided and interleaved with POSITION and COLOR_0), v read back
//     as 1 - v;
//  g5 reading COLOR_0 as VEC3 or VEC4 (alpha dropped) of FLOAT, UNSIGNED_BYTE normalized, UNSIGNED_SHORT normalized, linear to sRGB bytes by the inverse
//     transfer function and rounding to nearest;
//  g6 a node transform moves the positions but leaves texture coordinates and colours as they are;
//  g7 a primitive without those attributes gives a mesh without texture coordinates and without vertex colours;
//  g8 round trip: every byte value 0..255 of every channel comes back, texture coordinates within 1e-6;
//  g9 refusals: TEXCOORD_0 or COLOR_0 with a count different from POSITION's, with a wrong accessor type (TEXCOORD_0 VEC3 or SCALAR, COLOR_0 VEC2 or SCALAR),
//     with an integer component type that is not normalized, with no type at all, or reaching outside its buffer.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

#include "dino8/kernel/gltf.h"
#include "sq8_interop_helpers.h"
#include "sq8_interop_json.h"
#include "test_registry.h"

namespace {

using dino8::kernel::GltfModel;
using dino8::kernel::GltfNormals;
using dino8::kernel::GltfPart;
using dino8::kernel::GltfReadOptions;
using dino8::kernel::GltfWriteOptions;
using dino8::kernel::Mesh;
using dino8::kernel::Result;
using dino8::kernel::SaveGltfModel;
using dino8::kernel::LoadGltfModel;
using sq8i::Json;
using sq8i::MakeMesh;
using sq8i::TempPath;

struct Doc {
  bool ok = false;
  Json root;
  std::string bin;
};

Doc LoadDoc(const std::string& path) {
  Doc d;
  const std::string bytes = sq8i::ReadFileBytes(path);
  std::string json_text;
  bool glb = false;
  if (bytes.size() >= 12 && bytes.compare(0, 4, "glTF") == 0) {
    glb = true;
    const uint32_t jlen = static_cast<uint32_t>(sq8i::GetUInt(bytes, 12, 4, false));
    if (20 + static_cast<size_t>(jlen) + 8 > bytes.size()) return d;
    json_text = bytes.substr(20, jlen);
    const size_t b0 = 20 + jlen;
    const uint32_t blen = static_cast<uint32_t>(sq8i::GetUInt(bytes, b0, 4, false));
    if (b0 + 8 + blen > bytes.size()) return d;
    d.bin = bytes.substr(b0 + 8, blen);
  } else {
    json_text = bytes;
  }
  if (!sq8i::ParseJson(json_text, d.root)) return d;
  if (!glb) {
    const Json* bufs = d.root.Get("buffers");
    if (!bufs || bufs->Size() < 1) return d;
    const std::string uri = bufs->At(0).Str("uri");
    const std::string pre = "data:application/octet-stream;base64,";
    if (uri.compare(0, pre.size(), pre) == 0) {
      if (!sq8i::Base64Decode(uri.substr(pre.size()), d.bin)) return d;
    } else if (!uri.empty()) {
      d.bin = sq8i::ReadFileBytes((std::filesystem::path(path).parent_path() / uri).string());
    } else {
      return d;
    }
  }
  d.ok = true;
  return d;
}

bool ReadAccessor(const Doc& d, int index, std::vector<double>& out, int& ncomp, int& ctype) {
  const Json* accs = d.root.Get("accessors");
  const Json* views = d.root.Get("bufferViews");
  if (!accs || !views || index < 0 || static_cast<size_t>(index) >= accs->Size()) return false;
  const Json& a = accs->At(static_cast<size_t>(index));
  const int bv = static_cast<int>(a.Num("bufferView"));
  if (bv < 0 || static_cast<size_t>(bv) >= views->Size()) return false;
  const Json& v = views->At(static_cast<size_t>(bv));
  const std::string type = a.Str("type");
  ncomp = type == "SCALAR" ? 1 : type == "VEC2" ? 2 : type == "VEC3" ? 3 : type == "VEC4" ? 4 : 0;
  ctype = static_cast<int>(a.Num("componentType"));
  const int csize = (ctype == 5126 || ctype == 5125) ? 4 : (ctype == 5123 || ctype == 5122) ? 2 : 1;
  const size_t count = static_cast<size_t>(a.Num("count"));
  const size_t base = static_cast<size_t>(std::max(0.0, v.Num("byteOffset", 0))) + static_cast<size_t>(std::max(0.0, a.Num("byteOffset", 0)));
  const size_t stride = v.Get("byteStride") ? static_cast<size_t>(v.Num("byteStride")) : static_cast<size_t>(ncomp * csize);
  out.clear();
  for (size_t i = 0; i < count; ++i)
    for (int c = 0; c < ncomp; ++c) {
      const size_t at = base + i * stride + static_cast<size_t>(c * csize);
      if (at + static_cast<size_t>(csize) > d.bin.size()) return false;
      if (ctype == 5126) out.push_back(sq8i::GetF32(d.bin, at, false));
      else out.push_back(static_cast<double>(sq8i::GetUInt(d.bin, at, csize, false)));
    }
  return true;
}

// The buffer views, sorted by offset, tile [0, byteLength of buffer 0) exactly (every view starts where the previous one ended).
bool ViewsTile(const Doc& d) {
  const Json* views = d.root.Get("bufferViews");
  const Json* bufs = d.root.Get("buffers");
  if (!views || !bufs || bufs->Size() < 1) return false;
  std::vector<std::pair<size_t, size_t>> spans;
  for (size_t i = 0; i < views->Size(); ++i) spans.emplace_back(static_cast<size_t>(views->At(i).Num("byteOffset", 0)), static_cast<size_t>(views->At(i).Num("byteLength")));
  std::sort(spans.begin(), spans.end());
  size_t at = 0;
  for (const auto& s : spans) {
    if (s.first != at) return false;
    at += s.second;
  }
  return at == static_cast<size_t>(bufs->At(0).Num("byteLength")) && at == d.bin.size();
}

// Reference transfer function, written separately from the kernel's.
double RefLinear(int byte) {
  const double c = byte / 255.0;
  return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
}

Mesh MeshQ() { return MakeMesh({{0, 0, 0}, {4, 0, 0}, {4, 2, 0}, {0, 2, 0}, {0, 0, 3}}, {{0, 1, 2, 3}, {0, 3, 4}}); }

dino8::kernel::Color C(int r, int g, int b) {
  dino8::kernel::Color c;
  c.r = static_cast<unsigned char>(r);
  c.g = static_cast<unsigned char>(g);
  c.b = static_cast<unsigned char>(b);
  return c;
}

// Attribute names of the first primitive of the first mesh, and the accessor index of each.
std::vector<std::pair<std::string, int>> Attributes(const Doc& d) {
  std::vector<std::pair<std::string, int>> out;
  const Json* meshes = d.root.Get("meshes");
  if (!meshes || meshes->Size() < 1) return out;
  const Json* prims = meshes->At(0).Get("primitives");
  if (!prims || prims->Size() < 1) return out;
  const Json* attrs = prims->At(0).Get("attributes");
  if (!attrs) return out;
  for (const auto& kv : attrs->obj) out.emplace_back(kv.first, static_cast<int>(kv.second.num));
  return out;
}

// ============================================================================================================================================
D8_EXTRA_TEST(Sq10InteropGltfWriteTexcoordAndColours) {
  // Mesh Q with uv per vertex and colours per vertex; expected file values by hand: v -> 1 - v.
  const double uv[5][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}, {0.25, 0.75}};
  const double want_uv[5][2] = {{0, 1}, {1, 1}, {1, 0}, {0, 0}, {0.25, 0.25}};
  const int col[5][3] = {{0, 0, 0}, {255, 255, 255}, {128, 64, 32}, {10, 200, 100}, {188, 1, 255}};
  const double want_col[5][3] = {{0, 0, 0},
                                 {1, 1, 1},
                                 {0.21586050011389926, 0.05126945837404324, 0.014443843596092545},
                                 {0.003035269835488375, 0.5775804404296506, 0.12743768043564743},
                                 {0.5028864580325687, 0.0003035269835488375, 1.0}};
  Mesh both = MeshQ(), only_uv = MeshQ(), only_col = MeshQ(), neither = MeshQ();
  std::vector<dino8::kernel::Point2d> uvs;
  std::vector<dino8::kernel::Color> cols;
  for (int i = 0; i < 5; ++i) {
    uvs.push_back(dino8::kernel::Point2d(uv[i][0], uv[i][1]));
    cols.push_back(C(col[i][0], col[i][1], col[i][2]));
  }
  d8test::Check(both.SetTextureCoordinates(uvs) == Result::Ok && both.SetVertexColors(cols) == Result::Ok && only_uv.SetTextureCoordinates(uvs) == Result::Ok && only_col.SetVertexColors(cols) == Result::Ok,
                "the test meshes accept five texture coordinates and five colours");

  struct Variant {
    const char* name;
    bool binary, external;
    const char* ext;
  };
  const Variant variants[] = {{"gltf embedded", false, false, ".gltf"}, {"gltf external bin", false, true, ".gltf"}, {"glb", true, false, ".glb"}};
  for (const Variant& var : variants) {
    const std::string tag = var.name;
    GltfWriteOptions opt;
    opt.binary = var.binary;
    opt.external_bin = var.external;
    opt.normals = GltfNormals::Computed;
    GltfModel model;
    GltfPart part;
    part.mesh = both;
    model.parts.push_back(part);
    const std::string path = TempPath(std::string("uvcol_both") + var.ext);
    d8test::Check(SaveGltfModel(path, model, opt) == Result::Ok, (tag + ": the mesh with texture coordinates and colours is written").c_str());
    const Doc d = LoadDoc(path);
    std::remove(path.c_str());
    if (var.external) std::remove(std::filesystem::path(path).replace_extension(".bin").string().c_str());
    d8test::Check(d.ok, (tag + ": the file decodes").c_str());
    if (!d.ok) continue;
    const auto attrs = Attributes(d);
    d8test::Check(attrs.size() == 4 && attrs[0].first == "POSITION" && attrs[1].first == "NORMAL" && attrs[2].first == "TEXCOORD_0" && attrs[3].first == "COLOR_0",
                  (tag + ": attributes are POSITION, NORMAL, TEXCOORD_0, COLOR_0 in that order (g1, g3)").c_str());
    if (attrs.size() != 4) continue;
    std::vector<double> a;
    int nc = 0, ct = 0;
    d8test::Check(ReadAccessor(d, attrs[2].second, a, nc, ct) && nc == 2 && ct == 5126 && a.size() == 10, (tag + ": TEXCOORD_0 is a FLOAT VEC2 accessor of five elements (g1)").c_str());
    bool uv_ok = a.size() == 10;
    for (int i = 0; uv_ok && i < 5; ++i) uv_ok = std::fabs(a[static_cast<size_t>(2 * i)] - want_uv[i][0]) < 1e-6 && std::fabs(a[static_cast<size_t>(2 * i + 1)] - want_uv[i][1]) < 1e-6;
    d8test::Check(uv_ok, (tag + ": the texture coordinates are (u, 1 - v) of the mesh's (g1)").c_str());
    d8test::Check(ReadAccessor(d, attrs[3].second, a, nc, ct) && nc == 3 && ct == 5126 && a.size() == 15, (tag + ": COLOR_0 is a FLOAT VEC3 accessor of five elements (g1)").c_str());
    bool col_ok = a.size() == 15;
    for (int i = 0; col_ok && i < 5; ++i)
      for (int k = 0; k < 3; ++k) col_ok = col_ok && std::fabs(a[static_cast<size_t>(3 * i + k)] - want_col[i][k]) < 1e-6;
    d8test::Check(col_ok, (tag + ": the colours are the linear values of the sRGB bytes (128 -> 0.2159, 64 -> 0.0513, 255 -> 1) (g1)").c_str());
    // g3: indices unaffected: the quad is two triangles.
    const Json* prim = d.root.Get("meshes")->At(0).Get("primitives")->At(0).Get("indices") ? &d.root.Get("meshes")->At(0).Get("primitives")->At(0) : nullptr;
    std::vector<double> idx;
    d8test::Check(prim && ReadAccessor(d, static_cast<int>(prim->Num("indices")), idx, nc, ct) && idx == std::vector<double>({0, 1, 2, 0, 2, 3, 0, 3, 4}),
                  (tag + ": the triangle indices are (0,1,2) (0,2,3) (0,3,4) (g3)").c_str());
    d8test::Check(ViewsTile(d), (tag + ": the buffer views tile the buffer without a gap or an overlap (g2)").c_str());
  }

  // A non-finite texture coordinate is refused, whichever of u and v it is (a glTF accessor cannot hold it); the same mesh with finite ones is written.
  for (int variant = 0; variant < 3; ++variant) {
    std::vector<dino8::kernel::Point2d> bad = uvs;
    if (variant == 0) bad[2] = dino8::kernel::Point2d(std::nan(""), 0.5);
    if (variant == 1) bad[2] = dino8::kernel::Point2d(0.5, HUGE_VAL);
    Mesh mm = MeshQ();
    mm.SetTextureCoordinates(bad);
    GltfModel model;
    GltfPart part;
    part.mesh = mm;
    model.parts.push_back(part);
    const std::string path = TempPath("uvcol_nan.glb");
    GltfWriteOptions opt;
    opt.binary = true;
    const bool ok = SaveGltfModel(path, model, opt) == Result::Ok;
    std::remove(path.c_str());
    d8test::Check(ok == (variant == 2), variant == 0 ? "a NaN u is refused (g1)" : variant == 1 ? "an infinite v is refused (g1)" : "the control with finite texture coordinates is written (g1)");
  }

  // g1: only the data the mesh has.
  struct One {
    const char* name;
    const Mesh* mesh;
    std::vector<std::string> want;
  };
  const One ones[] = {{"neither", &neither, {"POSITION", "NORMAL"}},
                      {"only uv", &only_uv, {"POSITION", "NORMAL", "TEXCOORD_0"}},
                      {"only colours", &only_col, {"POSITION", "NORMAL", "COLOR_0"}}};
  for (const One& o : ones) {
    GltfModel model;
    GltfPart part;
    part.mesh = *o.mesh;
    model.parts.push_back(part);
    const std::string path = TempPath("uvcol_one.glb");
    GltfWriteOptions opt;
    opt.binary = true;
    d8test::Check(SaveGltfModel(path, model, opt) == Result::Ok, (std::string(o.name) + ": written").c_str());
    const Doc d = LoadDoc(path);
    std::remove(path.c_str());
    std::vector<std::string> names;
    for (const auto& a : Attributes(d)) names.push_back(a.first);
    d8test::Check(d.ok && names == o.want && ViewsTile(d), (std::string(o.name) + ": exactly the attributes the mesh has are written, and the views tile the buffer (g1, g2)").c_str());
    if (std::string(o.name) == "neither") {
      d8test::Check(d.root.Get("accessors")->Size() == 3, "neither: three accessors only (position, normal, indices): no stray VEC2 or colour accessor (g1)");
    }
  }
}

// ============================================================================================================================================
std::string Num(double v) {
  char b[64];
  std::snprintf(b, sizeof(b), "%.9g", v);
  return b;
}
std::string F32s(const std::vector<float>& v) {
  std::string s;
  for (float f : v) sq8i::PutF32(s, f, false);
  return s;
}
std::string WriteGltf(const std::string& leaf, const std::string& body, const std::string& bin) {
  const std::string text = "{\"asset\":{\"version\":\"2.0\"}," + body + ",\"buffers\":[{\"uri\":\"data:application/octet-stream;base64," + sq8i::Base64Encode(bin) + "\",\"byteLength\":" +
                           std::to_string(bin.size()) + "}]}";
  const std::string path = TempPath(leaf);
  sq8i::WriteFileBytes(path, text);
  return path;
}

bool Read(const std::string& path, Mesh& out, const GltfReadOptions& opt = {}) {
  GltfModel m;
  const bool ok = LoadGltfModel(path, m, opt) == Result::Ok && m.parts.size() == 1;
  if (ok) out = m.parts[0].mesh;
  std::remove(path.c_str());
  return ok;
}

// A triangle with 3 vertices p0 (0,0,0) p1 (1,0,0) p2 (0,1,0); the primitive's attributes and the accessor JSON are supplied by the caller.
const char* kPrim = "\"meshes\":[{\"primitives\":[{\"attributes\":{%s}}]}]";
std::string Prim(const std::string& attrs) {
  char b[512];
  std::snprintf(b, sizeof(b), kPrim, attrs.c_str());
  return b;
}
std::string PosBin() { return F32s({0, 0, 0, 1, 0, 0, 0, 1, 0}); }
const char* kPosAccessor = "{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\",\"min\":[0,0,0],\"max\":[1,1,0]}";

bool UvIs(const Mesh& m, int i, double u, double v) {
  if (!m.HasTextureCoordinates()) return false;
  const auto t = m.TextureCoordinateAt(i);
  return std::fabs(t.x - u) < 1e-6 && std::fabs(t.y - v) < 1e-6;
}
bool ColIs(const Mesh& m, int i, int r, int g, int b) {
  if (!m.HasVertexColors()) return false;
  const auto c = m.VertexColorAt(i);
  return c.r == r && c.g == g && c.b == b;
}

D8_EXTRA_TEST(Sq10InteropGltfReadTexcoordAndColourForms) {
  // --- A. FLOAT texture coordinates and FLOAT VEC3 colours, separate buffer views.
  //   uv (0,0) (1,0) (0,1) -> mesh (0,1) (1,1) (0,0); colours linear (1,0,0) (0,1,0) (0.21586050011389926, 0, 1) -> bytes (255,0,0) (0,255,0) (128,0,255)
  {
    std::string bin = PosBin() + F32s({0, 0, 1, 0, 0, 1}) + F32s({1, 0, 0, 0, 1, 0, 0.21586050011389926f, 0, 1});
    const std::string body = "\"bufferViews\":[{\"buffer\":0,\"byteOffset\":0,\"byteLength\":36},{\"buffer\":0,\"byteOffset\":36,\"byteLength\":24},{\"buffer\":0,\"byteOffset\":60,\"byteLength\":36}],"
                             "\"accessors\":[" + std::string(kPosAccessor) + ",{\"bufferView\":1,\"componentType\":5126,\"count\":3,\"type\":\"VEC2\"},{\"bufferView\":2,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"}]," +
                             Prim("\"POSITION\":0,\"TEXCOORD_0\":1,\"COLOR_0\":2");
    Mesh m;
    d8test::Check(Read(WriteGltf("uvcol_a.gltf", body, bin), m) && m.VertexCount() == 3 && m.FaceCount() == 1, "read A: FLOAT uv and FLOAT colours load with 3 vertices and 1 triangle");
    d8test::Check(UvIs(m, 0, 0, 1) && UvIs(m, 1, 1, 1) && UvIs(m, 2, 0, 0), "read A: file (0,0) (1,0) (0,1) become mesh (0,1) (1,1) (0,0): v is 1 - v (g4)");
    d8test::Check(ColIs(m, 0, 255, 0, 0) && ColIs(m, 1, 0, 255, 0) && ColIs(m, 2, 128, 0, 255), "read A: linear (1,0,0) (0,1,0) (0.2159,0,1) become bytes (255,0,0) (0,255,0) (128,0,255) (g5)");
  }
  // --- B. UNSIGNED_BYTE normalized: uv as 2 bytes padded to stride 4; colours as VEC3 bytes padded to stride 4.
  //   uv bytes (0,0) (255,0) (0,255) -> file (0,0) (1,0) (0,1) -> mesh (0,1) (1,1) (0,0); also 51/255 = 0.2 for the third vertex's u below
  //   colour bytes (linear) (255,0,128) (0,255,0) (128,128,128): linear 128/255 = 0.50196 -> sRGB byte 188
  {
    std::string bin = PosBin();
    for (auto uv : {std::array<int, 2>{0, 0}, {255, 0}, {51, 255}}) {
      bin.push_back(static_cast<char>(uv[0]));
      bin.push_back(static_cast<char>(uv[1]));
      bin.push_back(0);
      bin.push_back(0);
    }
    for (auto c : {std::array<int, 3>{255, 0, 128}, {0, 255, 0}, {128, 128, 128}}) {
      for (int k = 0; k < 3; ++k) bin.push_back(static_cast<char>(c[static_cast<size_t>(k)]));
      bin.push_back(0);
    }
    const std::string body = "\"bufferViews\":[{\"buffer\":0,\"byteOffset\":0,\"byteLength\":36},{\"buffer\":0,\"byteOffset\":36,\"byteLength\":12,\"byteStride\":4},{\"buffer\":0,\"byteOffset\":48,\"byteLength\":12,\"byteStride\":4}],"
                             "\"accessors\":[" + std::string(kPosAccessor) + ",{\"bufferView\":1,\"componentType\":5121,\"normalized\":true,\"count\":3,\"type\":\"VEC2\"},{\"bufferView\":2,\"componentType\":5121,\"normalized\":true,\"count\":3,\"type\":\"VEC3\"}]," +
                             Prim("\"POSITION\":0,\"TEXCOORD_0\":1,\"COLOR_0\":2");
    Mesh m;
    d8test::Check(Read(WriteGltf("uvcol_b.gltf", body, bin), m), "read B: UNSIGNED_BYTE normalized uv and colours (stride 4) load");
    d8test::Check(UvIs(m, 0, 0, 1) && UvIs(m, 1, 1, 1) && UvIs(m, 2, 0.2, 0), "read B: bytes (0,0) (255,0) (51,255) give mesh uv (0,1) (1,1) (0.2,0) (g4)");
    d8test::Check(ColIs(m, 0, 255, 0, 188) && ColIs(m, 1, 0, 255, 0) && ColIs(m, 2, 188, 188, 188), "read B: linear bytes (255,0,128) become sRGB (255,0,188); (128,128,128) become (188,188,188) (g5)");
  }
  // --- C. UNSIGNED_SHORT normalized uv, VEC4 colours of UNSIGNED_SHORT normalized (the alpha is dropped).
  //   uv shorts (65535,0) (0,65535) (32768, 32768)/65535 = 0.50000763 ; colours (65535,0,0,1000) (32768,32768,32768,65535) (0,0,65535,0)
  {
    std::string bin = PosBin();
    for (auto uv : {std::array<int, 2>{65535, 0}, {0, 65535}, {32768, 32768}})
      for (int k = 0; k < 2; ++k) sq8i::PutUInt(bin, static_cast<uint64_t>(uv[static_cast<size_t>(k)]), 2, false);
    for (auto c : {std::array<int, 4>{65535, 0, 0, 1000}, {32768, 32768, 32768, 65535}, {0, 0, 65535, 0}})
      for (int k = 0; k < 4; ++k) sq8i::PutUInt(bin, static_cast<uint64_t>(c[static_cast<size_t>(k)]), 2, false);
    const std::string body = "\"bufferViews\":[{\"buffer\":0,\"byteOffset\":0,\"byteLength\":36},{\"buffer\":0,\"byteOffset\":36,\"byteLength\":12},{\"buffer\":0,\"byteOffset\":48,\"byteLength\":24}],"
                             "\"accessors\":[" + std::string(kPosAccessor) + ",{\"bufferView\":1,\"componentType\":5123,\"normalized\":true,\"count\":3,\"type\":\"VEC2\"},{\"bufferView\":2,\"componentType\":5123,\"normalized\":true,\"count\":3,\"type\":\"VEC4\"}]," +
                             Prim("\"POSITION\":0,\"TEXCOORD_0\":1,\"COLOR_0\":2");
    Mesh m;
    d8test::Check(Read(WriteGltf("uvcol_c.gltf", body, bin), m), "read C: UNSIGNED_SHORT normalized uv and VEC4 colours load");
    d8test::Check(UvIs(m, 0, 1, 1) && UvIs(m, 1, 0, 0) && UvIs(m, 2, 32768.0 / 65535.0, 1.0 - 32768.0 / 65535.0), "read C: shorts (65535,0) (0,65535) (32768,32768) give mesh uv (1,1) (0,0) (0.50001,0.49999) (g4)");
    d8test::Check(ColIs(m, 0, 255, 0, 0) && ColIs(m, 1, 188, 188, 188) && ColIs(m, 2, 0, 0, 255), "read C: VEC4 shorts give (255,0,0) (188,188,188) (0,0,255), the alpha ignored (g5)");
  }
  // --- D. interleaved: one buffer view with byteStride 32: position (12) uv (8) colour (12); accessors with byteOffset 0, 12, 20.
  {
    std::string bin;
    const float p[3][3] = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
    const float t[3][2] = {{0.5f, 0.25f}, {1, 1}, {0, 0.75f}};
    const float c[3][3] = {{0.5f, 0.5f, 0.5f}, {0, 0, 0}, {1, 1, 1}};
    for (int i = 0; i < 3; ++i) bin += F32s({p[i][0], p[i][1], p[i][2], t[i][0], t[i][1], c[i][0], c[i][1], c[i][2]});
    const std::string body = "\"bufferViews\":[{\"buffer\":0,\"byteOffset\":0,\"byteLength\":96,\"byteStride\":32}],"
                             "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\",\"min\":[0,0,0],\"max\":[1,1,0]},"
                             "{\"bufferView\":0,\"byteOffset\":12,\"componentType\":5126,\"count\":3,\"type\":\"VEC2\"},{\"bufferView\":0,\"byteOffset\":20,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"}]," +
                             Prim("\"POSITION\":0,\"TEXCOORD_0\":1,\"COLOR_0\":2");
    Mesh m;
    d8test::Check(Read(WriteGltf("uvcol_d.gltf", body, bin), m) && m.VertexCount() == 3, "read D: an interleaved vertex layout loads");
    d8test::Check(UvIs(m, 0, 0.5, 0.75) && UvIs(m, 1, 1, 0) && UvIs(m, 2, 0, 0.25), "read D: interleaved uv (0.5,0.25) (1,1) (0,0.75) give mesh (0.5,0.75) (1,0) (0,0.25) (g4)");
    d8test::Check(ColIs(m, 0, 188, 188, 188) && ColIs(m, 1, 0, 0, 0) && ColIs(m, 2, 255, 255, 255), "read D: interleaved linear 0.5 reads as sRGB 188, 0 as 0, 1 as 255 (g5)");
    d8test::Check(m.raw().m_V[1].x == 1.0f && m.raw().m_V[2].y == 1.0f, "read D: the positions are read with the same stride");
  }
  // --- E. a node transform (rotation by 90 degrees about Z, then translation by (10,0,0)) moves positions, not uv or colours.
  //   rotation quaternion about Z by 90 degrees: (0,0,sin45,cos45) = (0, 0, 0.70710678, 0.70710678); p1 (1,0,0) -> (0,1,0) + (10,0,0) = (10,1,0)
  {
    std::string bin = PosBin() + F32s({0, 0, 1, 0, 0, 1}) + F32s({1, 1, 1, 0, 0, 0, 1, 1, 1});
    const std::string body = "\"bufferViews\":[{\"buffer\":0,\"byteLength\":36},{\"buffer\":0,\"byteOffset\":36,\"byteLength\":24},{\"buffer\":0,\"byteOffset\":60,\"byteLength\":36}],"
                             "\"accessors\":[" + std::string(kPosAccessor) + ",{\"bufferView\":1,\"componentType\":5126,\"count\":3,\"type\":\"VEC2\"},{\"bufferView\":2,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"}]," +
                             Prim("\"POSITION\":0,\"TEXCOORD_0\":1,\"COLOR_0\":2") + ",\"nodes\":[{\"mesh\":0,\"translation\":[10,0,0],\"rotation\":[0,0,0.70710678,0.70710678]}],\"scenes\":[{\"nodes\":[0]}],\"scene\":0";
    Mesh m;
    d8test::Check(Read(WriteGltf("uvcol_e.gltf", body, bin), m) && m.VertexCount() == 3, "read E: a rotated and translated node loads");
    d8test::Check(std::fabs(m.raw().m_V[1].x - 10.0f) < 1e-5 && std::fabs(m.raw().m_V[1].y - 1.0f) < 1e-5 && std::fabs(m.raw().m_V[2].x - 9.0f) < 1e-5, "read E: p1 (1,0,0) is at (10,1,0) and p2 (0,1,0) at (9,0,0) after the node transform (g6)");
    d8test::Check(UvIs(m, 0, 0, 1) && UvIs(m, 1, 1, 1) && UvIs(m, 2, 0, 0) && ColIs(m, 0, 255, 255, 255) && ColIs(m, 1, 0, 0, 0) && ColIs(m, 2, 255, 255, 255), "read E: texture coordinates and colours are untouched by the node transform (g6)");
  }
  // --- F. no such attributes.
  {
    const std::string body = "\"bufferViews\":[{\"buffer\":0,\"byteLength\":36}],\"accessors\":[" + std::string(kPosAccessor) + "]," + Prim("\"POSITION\":0");
    Mesh m;
    d8test::Check(Read(WriteGltf("uvcol_f.gltf", body, PosBin()), m) && m.VertexCount() == 3 && !m.HasTextureCoordinates() && !m.HasVertexColors(),
                  "read F: a primitive without TEXCOORD_0 and COLOR_0 gives a mesh with neither (g7)");
  }
  // --- G. only one of them.
  {
    std::string bin = PosBin() + F32s({0, 0, 1, 0, 0, 1});
    const std::string body = "\"bufferViews\":[{\"buffer\":0,\"byteLength\":36},{\"buffer\":0,\"byteOffset\":36,\"byteLength\":24}],\"accessors\":[" + std::string(kPosAccessor) +
                             ",{\"bufferView\":1,\"componentType\":5126,\"count\":3,\"type\":\"VEC2\"}]," + Prim("\"POSITION\":0,\"TEXCOORD_0\":1");
    Mesh m;
    d8test::Check(Read(WriteGltf("uvcol_g.gltf", body, bin), m) && m.HasTextureCoordinates() && !m.HasVertexColors() && UvIs(m, 2, 0, 0), "read G: only TEXCOORD_0 given: uv present, colours absent (g7)");
  }
}

// ============================================================================================================================================
D8_EXTRA_TEST(Sq10InteropGltfTexcoordColourRoundTripAndRefusals) {
  // g8: 86 triangles over 258 vertices: vertex i has colour (i % 256, (i + 85) % 256, (i + 170) % 256), so every byte value occurs in every channel,
  // and uv (i / 257, (i * 7 % 257) / 257).
  std::vector<std::array<double, 3>> pts;
  std::vector<std::vector<int>> faces;
  for (int i = 0; i < 258; ++i) pts.push_back({static_cast<double>(i), static_cast<double>(i % 7), 0.0});
  for (int t = 0; t < 86; ++t) faces.push_back({3 * t, 3 * t + 1, 3 * t + 2});
  Mesh m = MakeMesh(pts, faces);
  std::vector<dino8::kernel::Point2d> uvs;
  std::vector<dino8::kernel::Color> cols;
  for (int i = 0; i < 258; ++i) {
    uvs.push_back(dino8::kernel::Point2d(i / 257.0, ((i * 7) % 257) / 257.0));
    cols.push_back(C(i % 256, (i + 85) % 256, (i + 170) % 256));
  }
  d8test::Check(m.SetTextureCoordinates(uvs) == Result::Ok && m.SetVertexColors(cols) == Result::Ok, "round trip: 258 vertices take their uv and colours");
  GltfModel model;
  GltfPart part;
  part.mesh = m;
  model.parts.push_back(part);
  GltfWriteOptions opt;
  opt.binary = true;
  const std::string path = TempPath("uvcol_rt.glb");
  GltfModel back;
  d8test::Check(SaveGltfModel(path, model, opt) == Result::Ok && LoadGltfModel(path, back) == Result::Ok && back.parts.size() == 1, "round trip: the glb is written and read back");
  std::remove(path.c_str());
  if (back.parts.size() == 1) {
    const Mesh& r = back.parts[0].mesh;
    d8test::Check(r.VertexCount() == 258 && r.HasTextureCoordinates() && r.HasVertexColors(), "round trip: 258 vertices with uv and colours (g8)");
    int bad_col = 0;
    double worst_uv = 0;
    std::vector<bool> seen_r(256), seen_g(256), seen_b(256);
    for (int i = 0; i < 258 && i < r.VertexCount(); ++i) {
      const auto c = r.VertexColorAt(i);
      bad_col += (c.r != i % 256 || c.g != (i + 85) % 256 || c.b != (i + 170) % 256) ? 1 : 0;
      seen_r[c.r] = seen_g[c.g] = seen_b[c.b] = true;
      const auto t = r.TextureCoordinateAt(i);
      worst_uv = std::max({worst_uv, std::fabs(t.x - i / 257.0), std::fabs(t.y - ((i * 7) % 257) / 257.0)});
    }
    d8test::Check(bad_col == 0, "round trip: every vertex colour comes back as the same three bytes (g8)");
    d8test::Check(std::count(seen_r.begin(), seen_r.end(), true) == 256 && std::count(seen_g.begin(), seen_g.end(), true) == 256 && std::count(seen_b.begin(), seen_b.end(), true) == 256,
                  "round trip: each channel took all 256 byte values, so the test covered the whole range (g8)");
    d8test::Check(worst_uv < 1e-6, "round trip: texture coordinates agree within 1e-6 (g8)");
  }
  // The reference transfer function agrees with the writer for every byte: write a 256-colour row, compare with RefLinear.
  {
    std::vector<std::array<double, 3>> p2;
    std::vector<std::vector<int>> f2;
    for (int i = 0; i < 258; ++i) p2.push_back({static_cast<double>(i), 0.0, 0.0});
    for (int t = 0; t < 86; ++t) f2.push_back({3 * t, 3 * t + 1, 3 * t + 2});
    Mesh r = MakeMesh(p2, f2);
    std::vector<dino8::kernel::Color> c2;
    for (int i = 0; i < 258; ++i) c2.push_back(C(i % 256, i % 256, i % 256));
    r.SetVertexColors(c2);
    GltfModel mm;
    GltfPart pp;
    pp.mesh = r;
    mm.parts.push_back(pp);
    const std::string pth = TempPath("uvcol_ramp.glb");
    GltfWriteOptions o2;
    o2.binary = true;
    SaveGltfModel(pth, mm, o2);
    const Doc d = LoadDoc(pth);
    std::remove(pth.c_str());
    std::vector<double> a;
    int nc = 0, ct = 0;
    const auto attrs = Attributes(d);
    int col_acc = -1;
    for (const auto& kv : attrs)
      if (kv.first == "COLOR_0") col_acc = kv.second;
    double worst = 1;
    if (col_acc >= 0 && ReadAccessor(d, col_acc, a, nc, ct) && a.size() == 258 * 3) {
      worst = 0;
      for (int i = 0; i < 258; ++i) worst = std::max(worst, std::fabs(a[static_cast<size_t>(3 * i)] - RefLinear(i % 256)));
    }
    d8test::Check(worst < 1e-6, "ramp: the written linear value of each of the 256 bytes is the sRGB transfer function of it within 1e-6 (g1)");
  }

  // g9: refusals. The control file is valid.
  auto file = [&](const std::string& attr_accessors, const std::string& attrs, const std::string& extra_bin, const std::string& views_extra) {
    const std::string bin = PosBin() + extra_bin;
    const std::string body = "\"bufferViews\":[{\"buffer\":0,\"byteLength\":36}" + views_extra + "],\"accessors\":[" + std::string(kPosAccessor) + attr_accessors + "]," + Prim(attrs);
    return WriteGltf("uvcol_bad.gltf", body, bin);
  };
  const std::string view_uv = ",{\"buffer\":0,\"byteOffset\":36,\"byteLength\":24}";
  const std::string uv_ok = F32s({0, 0, 1, 0, 0, 1});
  Mesh ctl;
  d8test::Check(Read(file(",{\"bufferView\":1,\"componentType\":5126,\"count\":3,\"type\":\"VEC2\"}", "\"POSITION\":0,\"TEXCOORD_0\":1", uv_ok, view_uv), ctl) && ctl.HasTextureCoordinates(), "refusals: the control file loads");
  struct Bad {
    const char* what;
    std::string accessor;
    std::string attrs;
    std::string bin;
    std::string view;
  };
  const std::string view_col = ",{\"buffer\":0,\"byteOffset\":36,\"byteLength\":36}";
  const std::string col_ok = F32s({1, 0, 0, 0, 1, 0, 0, 0, 1});
  const std::vector<Bad> bad = {
      {"TEXCOORD_0 with two elements for three vertices", ",{\"bufferView\":1,\"componentType\":5126,\"count\":2,\"type\":\"VEC2\"}", "\"POSITION\":0,\"TEXCOORD_0\":1", uv_ok, view_uv},
      {"TEXCOORD_0 as VEC3", ",{\"bufferView\":1,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"}", "\"POSITION\":0,\"TEXCOORD_0\":1", col_ok, view_col},
      {"TEXCOORD_0 as SCALAR", ",{\"bufferView\":1,\"componentType\":5126,\"count\":3,\"type\":\"SCALAR\"}", "\"POSITION\":0,\"TEXCOORD_0\":1", uv_ok, view_uv},
      {"TEXCOORD_0 of bytes that are not normalized", ",{\"bufferView\":1,\"componentType\":5121,\"count\":3,\"type\":\"VEC2\"}", "\"POSITION\":0,\"TEXCOORD_0\":1", std::string(6, '\x01'), ",{\"buffer\":0,\"byteOffset\":36,\"byteLength\":6}"},
      {"TEXCOORD_0 reaching past its buffer view", ",{\"bufferView\":1,\"componentType\":5126,\"count\":3,\"type\":\"VEC2\"}", "\"POSITION\":0,\"TEXCOORD_0\":1", uv_ok, ",{\"buffer\":0,\"byteOffset\":36,\"byteLength\":12}"},
      {"COLOR_0 with two elements for three vertices", ",{\"bufferView\":1,\"componentType\":5126,\"count\":2,\"type\":\"VEC3\"}", "\"POSITION\":0,\"COLOR_0\":1", col_ok, view_col},
      {"COLOR_0 as VEC2", ",{\"bufferView\":1,\"componentType\":5126,\"count\":3,\"type\":\"VEC2\"}", "\"POSITION\":0,\"COLOR_0\":1", uv_ok, view_uv},
      {"COLOR_0 as SCALAR", ",{\"bufferView\":1,\"componentType\":5126,\"count\":3,\"type\":\"SCALAR\"}", "\"POSITION\":0,\"COLOR_0\":1", uv_ok, view_uv},
      {"COLOR_0 of shorts that are not normalized", ",{\"bufferView\":1,\"componentType\":5123,\"count\":3,\"type\":\"VEC3\"}", "\"POSITION\":0,\"COLOR_0\":1", std::string(18, '\x01'), ",{\"buffer\":0,\"byteOffset\":36,\"byteLength\":18}"},
      {"COLOR_0 reaching past its buffer view", ",{\"bufferView\":1,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"}", "\"POSITION\":0,\"COLOR_0\":1", col_ok, ",{\"buffer\":0,\"byteOffset\":36,\"byteLength\":24}"},
      {"COLOR_0 accessor without a type", ",{\"bufferView\":1,\"componentType\":5126,\"count\":3}", "\"POSITION\":0,\"COLOR_0\":1", col_ok, view_col},
      {"TEXCOORD_0 accessor without a type", ",{\"bufferView\":1,\"componentType\":5126,\"count\":3}", "\"POSITION\":0,\"TEXCOORD_0\":1", uv_ok, view_uv},
      {"TEXCOORD_0 naming a missing accessor", ",{\"bufferView\":1,\"componentType\":5126,\"count\":3,\"type\":\"VEC2\"}", "\"POSITION\":0,\"TEXCOORD_0\":5", uv_ok, view_uv},
  };
  int refused = 0;
  for (const Bad& b : bad) {
    Mesh x;
    const bool ok = Read(file(b.accessor, b.attrs, b.bin, b.view), x);
    refused += ok ? 0 : 1;
    d8test::Check(!ok, (std::string("refusals: ") + b.what + " is refused (g9)").c_str());
  }
  d8test::Check(refused == static_cast<int>(bad.size()), "refusals: every malformed attribute is refused");
}

}  // namespace
