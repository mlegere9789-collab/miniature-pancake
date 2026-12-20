// SQ8 interop squad: glTF 2.0 export, import and round trip (dino8::kernel::SaveGltfModel / LoadGltfModel).
//
// Rows: D8-SKETCHUP-CENSUS-0472 (glTF export)  -> Sq8InteropGltfExportContainers, Sq8InteropGltfExportUnitsAxesMaterials
//       D8-SKETCHUP-CENSUS-0471 (glTF import)  -> Sq8InteropGltfImportAccessorsPrimitivesAndNodes, Sq8InteropGltfImportOptionsContainersAndRefusals
//       D8-RHINO-CENSUS-0337    (glTF format)  -> Sq8InteropGltfRoundTripUnitsAndAxes
//
// ORACLE. The public glTF 2.0 specification (Khronos): the JSON document (asset.version "2.0", scenes / nodes / meshes / accessors /
// bufferViews / buffers / materials), accessor component types (5120..5126), buffer URIs (a base64 `data:` URI or a relative file), the
// GLB container (12-byte header `glTF`, version 2, total length; chunks of length / type / data, JSON then BIN, 4-byte aligned),
// triangle strip / fan index expansion, node transforms T * R * S composed parent first, and the rule that a negative determinant
// reverses the winding. The writer's bytes are decoded by sq8i::ParseJson / Base64Decode (sq8_interop_json.h) and the accessors below,
// none of it kernel code. The reader is fed documents and buffers assembled in this file. Expected numbers are worked out in comments.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

#include "dino8/kernel/gltf.h"
#include "dino8/kernel/mesh.h"
#include "sq8_interop_helpers.h"
#include "sq8_interop_json.h"
#include "test_registry.h"

namespace {

using dino8::kernel::GltfMaterial;
using dino8::kernel::GltfModel;
using dino8::kernel::GltfNormals;
using dino8::kernel::GltfPart;
using dino8::kernel::GltfReadOptions;
using dino8::kernel::GltfWriteOptions;
using dino8::kernel::LoadGltfModel;
using dino8::kernel::Mesh;
using dino8::kernel::Result;
using dino8::kernel::SaveGltfModel;
using sq8i::Json;
using sq8i::MakeMesh;
using sq8i::TempPath;

bool NearF(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

std::vector<int> Corners(const Mesh& m, int fi) {
  const ON_MeshFace& f = m.raw().m_F[fi];
  std::vector<int> c = {f.vi[0], f.vi[1], f.vi[2]};
  if (f.IsQuad()) c.push_back(f.vi[3]);
  return c;
}

bool VertexNear(const Mesh& m, int vi, double x, double y, double z, double tol = 1e-5) {
  if (vi < 0 || vi >= m.VertexCount()) return false;
  const ON_3fPoint& p = m.raw().m_V[vi];
  return NearF(p.x, x, tol) && NearF(p.y, y, tol) && NearF(p.z, z, tol);
}

// ---------------------------------------------------------------------------------------------------------------------------
// Decoding a glTF / GLB file the writer made.
struct Doc {
  bool ok = false;           // container and JSON are well formed
  std::string error;
  Json root;
  std::string bin;           // the resolved buffer 0
  bool glb = false;
  uint32_t glb_total = 0, json_len = 0, bin_len = 0, json_type = 0, bin_type = 0;
  std::string json_text;
  std::string uri;           // buffers[0].uri as written ("" for GLB)
};

Doc Load(const std::string& path) {
  Doc d;
  const std::string bytes = sq8i::ReadFileBytes(path);
  if (bytes.size() >= 12 && bytes.compare(0, 4, "glTF") == 0) {
    d.glb = true;
    if (sq8i::GetUInt(bytes, 4, 4, false) != 2) { d.error = "GLB version is not 2"; return d; }
    d.glb_total = static_cast<uint32_t>(sq8i::GetUInt(bytes, 8, 4, false));
    if (d.glb_total != bytes.size()) { d.error = "GLB length field differs from the file size"; return d; }
    d.json_len = static_cast<uint32_t>(sq8i::GetUInt(bytes, 12, 4, false));
    d.json_type = static_cast<uint32_t>(sq8i::GetUInt(bytes, 16, 4, false));
    if (20 + static_cast<size_t>(d.json_len) + 8 > bytes.size()) { d.error = "JSON chunk overruns the file"; return d; }
    d.json_text = bytes.substr(20, d.json_len);
    const size_t b0 = 20 + d.json_len;
    d.bin_len = static_cast<uint32_t>(sq8i::GetUInt(bytes, b0, 4, false));
    d.bin_type = static_cast<uint32_t>(sq8i::GetUInt(bytes, b0 + 4, 4, false));
    if (b0 + 8 + d.bin_len != bytes.size()) { d.error = "BIN chunk does not end at the end of the file"; return d; }
    d.bin = bytes.substr(b0 + 8, d.bin_len);
  } else {
    d.json_text = bytes;
  }
  if (!sq8i::ParseJson(d.json_text, d.root)) { d.error = "JSON does not parse"; return d; }
  const Json* bufs = d.root.Get("buffers");
  if (!bufs || bufs->Size() < 1) { d.error = "no buffers"; return d; }
  d.uri = bufs->At(0).Str("uri");
  if (!d.glb) {
    const std::string pre = "data:application/octet-stream;base64,";
    if (d.uri.compare(0, pre.size(), pre) == 0) {
      if (!sq8i::Base64Decode(d.uri.substr(pre.size()), d.bin)) { d.error = "base64 buffer does not decode"; return d; }
    } else if (!d.uri.empty()) {
      d.bin = sq8i::ReadFileBytes((std::filesystem::path(path).parent_path() / d.uri).string());
    } else {
      d.error = "a .gltf buffer without a uri";
      return d;
    }
  }
  d.ok = true;
  return d;
}

// Reads accessor `index` into `out` (component-major per element). Returns false when anything is out of range.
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
  for (size_t i = 0; i < count; ++i) {
    for (int c = 0; c < ncomp; ++c) {
      const size_t at = base + i * stride + static_cast<size_t>(c * csize);
      if (at + static_cast<size_t>(csize) > d.bin.size()) return false;
      if (ctype == 5126) out.push_back(sq8i::GetF32(d.bin, at, false));
      else out.push_back(static_cast<double>(sq8i::GetUInt(d.bin, at, csize, false)));
    }
  }
  return true;
}

// Mesh Q (quad [0,1,2,3] + triangle [0,3,4], 5 vertices) and its hand-derived values (see sq8_interop_obj_tests.cpp for the derivation):
//   area-weighted unit vertex normals v0 (6,0,16)/sqrt(292), v1 (0,0,1), v2 (0,0,1), v3 (0.6,0,0.8), v4 (1,0,0)
//   triangles: the quad splits into (0,1,2) and (0,2,3), then the triangle (0,3,4)
Mesh MeshQ() { return MakeMesh({{0, 0, 0}, {4, 0, 0}, {4, 2, 0}, {0, 2, 0}, {0, 0, 3}}, {{0, 1, 2, 3}, {0, 3, 4}}); }
const double kQPts[5][3] = {{0, 0, 0}, {4, 0, 0}, {4, 2, 0}, {0, 2, 0}, {0, 0, 3}};
const double kQNormals[5][3] = {{6 / std::sqrt(292.0), 0, 16 / std::sqrt(292.0)}, {0, 0, 1}, {0, 0, 1}, {0.6, 0, 0.8}, {1, 0, 0}};
const int kQIdx[9] = {0, 1, 2, 0, 2, 3, 0, 3, 4};

Mesh MeshT() { return MakeMesh({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}, {{0, 1, 2}}); }

GltfMaterial PaintMaterial() {
  GltfMaterial m;
  m.name = "paint";
  m.base_color = {0.8f, 0.25f, 0.125f, 0.5f};
  m.metallic = 0.25f;
  m.roughness = 0.5f;
  m.emissive = {0.5f, 0.0f, 0.25f};
  m.alpha_mode = GltfMaterial::AlphaMode::Mask;
  m.alpha_cutoff = 0.375f;
  m.double_sided = true;
  return m;
}

// Walks scene 0 and returns, for each mesh node in scene order, the primitive 0 accessors; a sanity check of the node -> mesh -> accessor chain.
struct PrimInfo {
  int pos = -1, nrm = -1, idx = -1, material = -1, mode = -1;
  std::string name;
};
std::vector<PrimInfo> Primitives(const Doc& d) {
  std::vector<PrimInfo> out;
  const Json* scenes = d.root.Get("scenes");
  const Json* nodes = d.root.Get("nodes");
  const Json* meshes = d.root.Get("meshes");
  if (!scenes || !nodes || !meshes || scenes->Size() < 1) return out;
  const Json* list = scenes->At(0).Get("nodes");
  if (!list) return out;
  for (size_t i = 0; i < list->Size(); ++i) {
    const Json& node = nodes->At(static_cast<size_t>(list->At(i).num));
    const Json* mi = node.Get("mesh");
    if (!mi) continue;
    const Json& mesh = meshes->At(static_cast<size_t>(mi->num));
    const Json* prims = mesh.Get("primitives");
    if (!prims || prims->Size() < 1) continue;
    const Json& p = prims->At(0);
    PrimInfo pi;
    pi.name = node.Str("name");
    if (const Json* at = p.Get("attributes")) {
      pi.pos = static_cast<int>(at->Num("POSITION"));
      pi.nrm = static_cast<int>(at->Num("NORMAL"));
    }
    pi.idx = static_cast<int>(p.Num("indices"));
    pi.material = static_cast<int>(p.Num("material"));
    pi.mode = static_cast<int>(p.Num("mode", 4));
    out.push_back(pi);
  }
  return out;
}

void CheckQDecoded(const Doc& d, const std::string& tag, double sx = 1, bool yup = false) {
  const std::vector<PrimInfo> prims = Primitives(d);
  d8test::Check(prims.size() >= 1 && prims[0].pos >= 0 && prims[0].idx >= 0, (tag + ": scene 0 -> node -> mesh -> primitive with POSITION and indices").c_str());
  if (prims.empty() || prims[0].pos < 0 || prims[0].idx < 0) return;
  const Json* accs = d.root.Get("accessors");
  const Json& pa = accs->At(static_cast<size_t>(prims[0].pos));
  d8test::Check(pa.Str("type") == "VEC3" && pa.Num("componentType") == 5126 && pa.Num("count") == 5, (tag + ": POSITION is VEC3 float with count 5").c_str());
  std::vector<double> v;
  int nc = 0, ct = 0;
  const bool ok = ReadAccessor(d, prims[0].pos, v, nc, ct);
  d8test::Check(ok && v.size() == 15, (tag + ": POSITION decodes to 5 x 3 floats inside the buffer").c_str());
  if (ok && v.size() == 15) {
    bool pos = true;
    double lo[3] = {1e30, 1e30, 1e30}, hi[3] = {-1e30, -1e30, -1e30};
    for (size_t i = 0; i < 5; ++i) {
      double q[3] = {kQPts[i][0] * sx, kQPts[i][1] * sx, kQPts[i][2] * sx};
      if (yup) { const double y = q[1], z = q[2]; q[1] = z; q[2] = -y; }  // (x,y,z) -> (x,z,-y)
      for (size_t c = 0; c < 3; ++c) {
        pos = pos && NearF(v[i * 3 + c], q[c], 1e-6 * std::max(1.0, std::fabs(q[c])) * 0.1 + 1e-9);
        lo[c] = std::min(lo[c], static_cast<double>(static_cast<float>(q[c])));
        hi[c] = std::max(hi[c], static_cast<double>(static_cast<float>(q[c])));
      }
    }
    d8test::Check(pos, (tag + ": the decoded positions are the vertices (times the scale, rotated when asked)").c_str());
    // spec: the POSITION accessor must carry min and max, equal to the per-component extremes
    const Json* mn = pa.Get("min");
    const Json* mx = pa.Get("max");
    bool mm = mn && mx && mn->Size() == 3 && mx->Size() == 3;
    for (size_t c = 0; mm && c < 3; ++c) mm = NearF(mn->At(c).num, lo[c], 1e-7 + 1e-6 * std::fabs(lo[c])) && NearF(mx->At(c).num, hi[c], 1e-7 + 1e-6 * std::fabs(hi[c]));
    d8test::Check(mm, (tag + ": POSITION min / max equal the extremes of the data").c_str());
  }
  std::vector<double> idx;
  const bool iok = ReadAccessor(d, prims[0].idx, idx, nc, ct);
  const Json& ia = accs->At(static_cast<size_t>(prims[0].idx));
  d8test::Check(iok && ia.Str("type") == "SCALAR" && ct == 5125 && idx.size() == 9, (tag + ": indices are SCALAR unsigned int, 9 of them (the quad is two triangles)").c_str());
  if (iok && idx.size() == 9) {
    bool same = true;
    for (size_t i = 0; i < 9; ++i) same = same && idx[i] == kQIdx[i];
    d8test::Check(same, (tag + ": indices are 0 1 2, 0 2 3, 0 3 4").c_str());
  }
  d8test::Check(prims[0].mode == 4, (tag + ": the primitive mode is 4 (TRIANGLES)").c_str());
  if (prims[0].nrm >= 0) {
    std::vector<double> n;
    const bool nok = ReadAccessor(d, prims[0].nrm, n, nc, ct);
    bool nn = nok && n.size() == 15;
    for (size_t i = 0; nn && i < 5; ++i) {
      double q[3] = {kQNormals[i][0], kQNormals[i][1], kQNormals[i][2]};
      if (yup) { const double y = q[1], z = q[2]; q[1] = z; q[2] = -y; }
      for (size_t c = 0; c < 3; ++c) nn = nn && NearF(n[i * 3 + c], q[c], 1e-6);
    }
    d8test::Check(nn, (tag + ": NORMAL values are the hand-derived unit vertex normals (rotated like the positions when asked)").c_str());
  }
}

D8_EXTRA_TEST(Sq8InteropGltfExportContainers) {
  GltfModel model;
  GltfPart part;
  part.name = "wall";
  part.mesh = MeshQ();
  model.parts.push_back(part);

  // (1) .gltf with the buffer embedded as a base64 data URI
  {
    const std::string path = TempPath("export_embedded.gltf");
    d8test::Check(SaveGltfModel(path, model) == Result::Ok, "SaveGltfModel writes a .gltf with an embedded buffer");
    const Doc d = Load(path);
    std::remove(path.c_str());
    d8test::Check(d.ok, ("embedded .gltf: the JSON parses and the base64 buffer decodes strictly " + d.error).c_str());
    if (d.ok) {
      d8test::Check(d.root.Get("asset") && d.root.Get("asset")->Str("version") == "2.0", "asset.version is \"2.0\"");
      d8test::Check(d.uri.compare(0, 37, "data:application/octet-stream;base64,") == 0, "the buffer is a data:application/octet-stream;base64 URI");
      d8test::Check(d.root.Get("buffers")->At(0).Num("byteLength") == static_cast<double>(d.bin.size()), "buffers[0].byteLength equals the decoded length");
      d8test::Check(d.root.Get("scene") && d.root.Num("scene") == 0 && d.root.Get("scenes") && d.root.Get("scenes")->Size() == 1, "a single scene, selected by `scene`: 0");
      CheckQDecoded(d, "embedded .gltf");
    }
  }
  // (2) .gltf with an external .bin named by a relative URI
  {
    GltfWriteOptions opt;
    opt.external_bin = true;
    const std::string path = TempPath("export_external.gltf");
    const std::string binpath = TempPath("export_external.bin");
    std::remove(binpath.c_str());
    d8test::Check(SaveGltfModel(path, model, opt) == Result::Ok, "SaveGltfModel writes a .gltf plus a .bin");
    const Doc d = Load(path);
    d8test::Check(d.ok, ("external .gltf parses " + d.error).c_str());
    if (d.ok) {
      d8test::Check(d.uri == "d8_sq8i_export_external.bin", "the buffer uri is the relative file name of the .bin next to the .gltf");
      d8test::Check(std::filesystem::exists(binpath) && d.root.Get("buffers")->At(0).Num("byteLength") == static_cast<double>(d.bin.size()), "the .bin exists and its size is buffers[0].byteLength");
      CheckQDecoded(d, "external .gltf");
    }
    std::remove(path.c_str());
    std::remove(binpath.c_str());
  }
  // (3) .glb
  {
    GltfWriteOptions opt;
    opt.binary = true;
    const std::string path = TempPath("export.glb");
    d8test::Check(SaveGltfModel(path, model, opt) == Result::Ok, "SaveGltfModel writes a .glb");
    const Doc d = Load(path);
    std::remove(path.c_str());
    d8test::Check(d.ok && d.glb, ("GLB: magic `glTF`, version 2, total length equals the file size, chunks parse " + d.error).c_str());
    if (d.ok && d.glb) {
      d8test::Check(d.json_type == 0x4E4F534Au && d.bin_type == 0x004E4942u, "chunk 0 is JSON (0x4E4F534A) and chunk 1 is BIN (0x004E4942)");
      d8test::Check(d.json_len % 4 == 0 && d.bin_len % 4 == 0, "both chunk lengths are multiples of 4");
      d8test::Check(d.uri.empty(), "the GLB buffer has no uri (it is the BIN chunk)");
      const double bl = d.root.Get("buffers")->At(0).Num("byteLength");
      d8test::Check(bl <= d.bin_len && d.bin_len - bl < 4, "buffers[0].byteLength fits the BIN chunk with less than 4 bytes of padding");
      CheckQDecoded(d, "GLB");
    }
  }
}

D8_EXTRA_TEST(Sq8InteropGltfExportUnitsAxesMaterials) {
  // scale 0.001 and the Z-up -> Y-up rotation (x,y,z) -> (x,z,-y): positions AND normals
  {
    GltfModel model;
    GltfPart part;
    part.mesh = MeshQ();
    model.parts.push_back(part);
    GltfWriteOptions opt;
    opt.scale = 0.001;
    opt.z_up_to_y_up = true;
    const std::string path = TempPath("export_scaled.gltf");
    d8test::Check(SaveGltfModel(path, model, opt) == Result::Ok, "SaveGltfModel with scale 0.001 and z_up_to_y_up succeeds");
    const Doc d = Load(path);
    std::remove(path.c_str());
    d8test::Check(d.ok, "the scaled file parses");
    if (d.ok) CheckQDecoded(d, "scale 0.001, Z-up to Y-up", 0.001, true);
  }
  // the rotation turns a +y normal into -z: the triangle (0,0,0) (0,0,1) (1,0,0) has the right-hand normal (0,0,1) x (1,0,0) = (0,1,0); (x,y,z) -> (x,z,-y)
  // sends it to (0,0,-1) (a rotation with the wrong sign on z would give (0,0,+1)); positions (0,0,1) -> (0,1,0) and (1,0,0) stay.
  {
    GltfModel model;
    GltfPart part;
    part.mesh = MakeMesh({{0, 0, 0}, {0, 0, 1}, {1, 0, 0}}, {{0, 1, 2}});
    model.parts.push_back(part);
    GltfWriteOptions plain, rot;
    rot.z_up_to_y_up = true;
    const std::string p1 = TempPath("export_ny.gltf"), p2 = TempPath("export_ny_rot.gltf");
    d8test::Check(SaveGltfModel(p1, model, plain) == Result::Ok && SaveGltfModel(p2, model, rot) == Result::Ok, "SaveGltfModel of a +y-normal triangle with and without the rotation succeeds");
    const Doc a = Load(p1), b = Load(p2);
    std::remove(p1.c_str());
    std::remove(p2.c_str());
    const std::vector<PrimInfo> pa = a.ok ? Primitives(a) : std::vector<PrimInfo>(), pb = b.ok ? Primitives(b) : std::vector<PrimInfo>();
    std::vector<double> na, nb, vb;
    int nc = 0, ct = 0;
    const bool ok = pa.size() == 1 && pb.size() == 1 && ReadAccessor(a, pa[0].nrm, na, nc, ct) && ReadAccessor(b, pb[0].nrm, nb, nc, ct) && ReadAccessor(b, pb[0].pos, vb, nc, ct) && na.size() == 9 && nb.size() == 9 && vb.size() == 9;
    d8test::Check(ok, "both files decode");
    if (ok) {
      bool plain_ok = true, rot_ok = true;
      for (size_t i = 0; i < 3; ++i) {
        plain_ok = plain_ok && NearF(na[i * 3], 0, 1e-6) && NearF(na[i * 3 + 1], 1, 1e-6) && NearF(na[i * 3 + 2], 0, 1e-6);
        rot_ok = rot_ok && NearF(nb[i * 3], 0, 1e-6) && NearF(nb[i * 3 + 1], 0, 1e-6) && NearF(nb[i * 3 + 2], -1, 1e-6);
      }
      d8test::Check(plain_ok, "without the rotation every normal is (0,1,0)");
      d8test::Check(rot_ok, "with Z-up to Y-up every normal is (0,0,-1): (x,y,z) -> (x,z,-y) applies to normals too, with the sign on z");
      d8test::Check(NearF(vb[3], 0, 1e-6) && NearF(vb[4], 1, 1e-6) && NearF(vb[5], 0, 1e-6) && NearF(vb[6], 1, 1e-6) && NearF(vb[7], 0, 1e-6) && NearF(vb[8], 0, 1e-6), "positions (0,0,1) and (1,0,0) become (0,1,0) and (1,0,0)");
    }
  }
  // normals None: no NORMAL attribute
  {
    GltfModel model;
    GltfPart part;
    part.mesh = MeshQ();
    model.parts.push_back(part);
    GltfWriteOptions opt;
    opt.normals = GltfNormals::None;
    const std::string path = TempPath("export_nonormals.gltf");
    d8test::Check(SaveGltfModel(path, model, opt) == Result::Ok, "SaveGltfModel with normals None succeeds");
    const Doc d = Load(path);
    std::remove(path.c_str());
    const std::vector<PrimInfo> p = d.ok ? Primitives(d) : std::vector<PrimInfo>();
    d8test::Check(d.ok && p.size() == 1 && p[0].nrm < 0 && p[0].pos >= 0, "normals None: the primitive has POSITION and no NORMAL");
  }
  // materials and names: three parts, two share one material (written once), one has none; names with JSON-special characters round-trip
  {
    GltfModel model;
    GltfPart a, b, c;
    a.name = "wall";
    a.mesh = MeshQ();
    a.material = PaintMaterial();
    b.name = "He said \"hi\" \\ and\ttabbed\nnewline";
    b.mesh = MeshT();
    b.material = PaintMaterial();
    c.name = "plain";
    c.mesh = MeshT();
    model.parts = {a, b, c};
    const std::string path = TempPath("export_materials.gltf");
    d8test::Check(SaveGltfModel(path, model) == Result::Ok, "SaveGltfModel with materials and awkward names succeeds");
    const Doc d = Load(path);
    std::remove(path.c_str());
    d8test::Check(d.ok, ("the materials file parses (names are escaped) " + d.error).c_str());
    if (d.ok) {
      const Json* mats = d.root.Get("materials");
      d8test::Check(mats && mats->Size() == 1, "two parts sharing an equal material write ONE material");
      if (mats && mats->Size() == 1) {
        const Json& m = mats->At(0);
        d8test::Check(m.Str("name") == "paint", "the material name is kept");
        const Json* pbr = m.Get("pbrMetallicRoughness");
        const Json* bc = pbr ? pbr->Get("baseColorFactor") : nullptr;
        d8test::Check(bc && bc->Size() == 4 && NearF(bc->At(0).num, 0.8, 1e-6) && NearF(bc->At(1).num, 0.25, 1e-9) && NearF(bc->At(2).num, 0.125, 1e-9) && NearF(bc->At(3).num, 0.5, 1e-9),
                      "baseColorFactor is (0.8, 0.25, 0.125, 0.5)");
        d8test::Check(pbr && NearF(pbr->Num("metallicFactor"), 0.25, 1e-9) && NearF(pbr->Num("roughnessFactor"), 0.5, 1e-9), "metallicFactor 0.25 and roughnessFactor 0.5");
        const Json* em = m.Get("emissiveFactor");
        d8test::Check(em && em->Size() == 3 && NearF(em->At(0).num, 0.5, 1e-9) && em->At(1).num == 0 && NearF(em->At(2).num, 0.25, 1e-9), "emissiveFactor is (0.5, 0, 0.25)");
        d8test::Check(m.Str("alphaMode") == "MASK" && NearF(m.Num("alphaCutoff"), 0.375, 1e-9), "alphaMode MASK with alphaCutoff 0.375");
        d8test::Check(m.Get("doubleSided") && m.Get("doubleSided")->type == Json::Bool && m.Get("doubleSided")->b, "doubleSided is true");
      }
      const std::vector<PrimInfo> p = Primitives(d);
      d8test::Check(p.size() == 3, "3 parts are 3 mesh nodes");
      if (p.size() == 3) {
        d8test::Check(p[0].material == 0 && p[1].material == 0 && p[2].material < 0, "parts 0 and 1 use material 0; part 2 names no material");
        d8test::Check(p[0].name == "wall" && p[1].name == "He said \"hi\" \\ and\ttabbed\nnewline" && p[2].name == "plain", "node names are the part names, quotes / backslash / tab / newline escaped correctly");
      }
    }
    // alpha modes: BLEND is written as "BLEND", the default OPAQUE writes no alphaMode or "OPAQUE"; factors are clamped to 0..1
    GltfModel m2;
    GltfPart e;
    e.mesh = MeshT();
    GltfMaterial blend;
    blend.alpha_mode = GltfMaterial::AlphaMode::Blend;
    blend.base_color = {1.5f, -0.25f, 0.5f, 2.0f};
    e.material = blend;
    m2.parts.push_back(e);
    GltfPart f2;
    f2.mesh = MeshT();
    f2.material = GltfMaterial();
    f2.material->name = "opaque";
    m2.parts.push_back(f2);
    const std::string p2 = TempPath("export_blend.gltf");
    d8test::Check(SaveGltfModel(p2, m2) == Result::Ok, "SaveGltfModel with a BLEND material succeeds");
    const Doc d2 = Load(p2);
    std::remove(p2.c_str());
    const Json* mats2 = d2.ok ? d2.root.Get("materials") : nullptr;
    d8test::Check(mats2 && mats2->Size() == 2, "the BLEND and the default material are two materials");
    if (mats2 && mats2->Size() == 2) {
      d8test::Check(mats2->At(0).Str("alphaMode") == "BLEND", "BLEND is written as alphaMode \"BLEND\"");
      const std::string am = mats2->At(1).Str("alphaMode");
      d8test::Check(am.empty() || am == "OPAQUE", "an opaque material writes no alphaMode (the default) or \"OPAQUE\"");
      const Json* bc = mats2->At(0).Get("pbrMetallicRoughness") ? mats2->At(0).Get("pbrMetallicRoughness")->Get("baseColorFactor") : nullptr;
      d8test::Check(bc && bc->Size() == 4 && bc->At(0).num == 1 && bc->At(1).num == 0 && bc->At(2).num == 0.5 && bc->At(3).num == 1, "baseColorFactor (1.5, -0.25, 0.5, 2) is clamped to (1, 0, 0.5, 1)");
    }
  }
  // refusals
  {
    GltfModel empty;
    const std::string path = TempPath("export_refuse.gltf");
    std::remove(path.c_str());
    d8test::Check(SaveGltfModel(path, empty) == Result::Failed, "a model with no parts fails");
    GltfModel good;
    GltfPart g;
    g.mesh = MeshT();
    good.parts.push_back(g);
    GltfWriteOptions z;
    z.scale = 0.0;
    d8test::Check(SaveGltfModel(path, good, z) == Result::Failed, "scale 0 fails");
    z.scale = -1.0;
    d8test::Check(SaveGltfModel(path, good, z) == Result::Failed, "a negative scale fails");
    z.scale = std::nan("");
    d8test::Check(SaveGltfModel(path, good, z) == Result::Failed, "a NaN scale fails");
    GltfModel nanm = good;
    nanm.parts[0].mesh.raw().m_V[1].x = std::nanf("");
    d8test::Check(SaveGltfModel(path, nanm) == Result::Failed, "a NaN coordinate fails");
    GltfModel noface;
    GltfPart nf;
    nf.mesh.raw().m_V.Append(ON_3fPoint(0, 0, 0));
    noface.parts.push_back(nf);
    d8test::Check(SaveGltfModel(path, noface) == Result::Failed, "a part with a vertex but no triangle fails");
    const std::string bad = (std::filesystem::temp_directory_path() / "d8_sq8i_no_such_dir_xyz" / "x.gltf").string();
    d8test::Check(SaveGltfModel(bad, good) == Result::Failed, "an unwritable path fails");
    d8test::Check(!std::filesystem::exists(path), "no file is left behind by the refused calls");
    // negative control: the same good model writes
    d8test::Check(SaveGltfModel(path, good) == Result::Ok, "the unmodified one-triangle model writes");
    std::remove(path.c_str());
  }
}

// ===========================================================================================================================
// IMPORT: documents assembled here
std::string Num(double v) {
  char b[64];
  std::snprintf(b, sizeof(b), "%.9g", v);
  return b;
}

// A .gltf file whose buffer 0 is `bin`, embedded; `body` holds the other top-level members (no braces, no buffers).
std::string WriteGltf(const std::string& leaf, const std::string& body, const std::string& bin, const std::string& version = "2.0") {
  const std::string text = "{\"asset\":{\"version\":\"" + version + "\"}," + body + ",\"buffers\":[{\"uri\":\"data:application/octet-stream;base64," +
                           sq8i::Base64Encode(bin) + "\",\"byteLength\":" + std::to_string(bin.size()) + "}]}";
  const std::string path = TempPath(leaf);
  sq8i::WriteFileBytes(path, text);
  return path;
}

std::string F32s(const std::vector<float>& v) {
  std::string s;
  for (float f : v) sq8i::PutF32(s, f, false);
  return s;
}

// Triangle used by several fixtures: v0 (1,0,0) v1 (0,1,0) v2 (0,0,0), no indices.
const char* kTriBody =
    "\"bufferViews\":[{\"buffer\":0,\"byteLength\":36}],"
    "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\",\"min\":[0,0,0],\"max\":[1,1,0]}],"
    "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0}}]}]";
std::string TriBin() { return F32s({1, 0, 0, 0, 1, 0, 0, 0, 0}); }

D8_EXTRA_TEST(Sq8InteropGltfImportAccessorsPrimitivesAndNodes) {
  // --- A. interleaved accessors with a byteOffset and a byteStride, unsigned-short indices
  //   buffer: 8 junk bytes, then 4 vertices of (px py pz nx ny nz) = 24 bytes each, then 6 ushort indices
  {
    std::string bin(8, '\x7f');
    const float p[4][3] = {{0, 0, 0}, {2, 0, 0}, {2, 3, 0}, {0, 3, 0}};
    for (const auto& v : p) {
      bin += F32s({v[0], v[1], v[2], 0, 0, 1});
    }
    for (int i : {0, 1, 2, 0, 2, 3}) sq8i::PutUInt(bin, static_cast<uint64_t>(i), 2, false);
    const std::string body =
        "\"bufferViews\":[{\"buffer\":0,\"byteOffset\":8,\"byteLength\":96,\"byteStride\":24},{\"buffer\":0,\"byteOffset\":104,\"byteLength\":12}],"
        "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":4,\"type\":\"VEC3\",\"min\":[0,0,0],\"max\":[2,3,0]},"
        "{\"bufferView\":0,\"byteOffset\":12,\"componentType\":5126,\"count\":4,\"type\":\"VEC3\"},"
        "{\"bufferView\":1,\"componentType\":5123,\"count\":6,\"type\":\"SCALAR\"}],"
        "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"NORMAL\":1},\"indices\":2}]}],"
        "\"nodes\":[{\"mesh\":0}],\"scenes\":[{\"nodes\":[0]}],\"scene\":0";
    const std::string path = WriteGltf("imp_strided.gltf", body, bin);
    GltfModel m;
    d8test::Check(LoadGltfModel(path, m) == Result::Ok, "a glTF with interleaved accessors, a byteOffset and ushort indices loads");
    std::remove(path.c_str());
    d8test::Check(m.parts.size() == 1, "one mesh node is one part");
    if (m.parts.size() == 1) {
      const Mesh& mesh = m.parts[0].mesh;
      d8test::Check(mesh.VertexCount() == 4 && mesh.FaceCount() == 2, "4 vertices and 2 triangles (nothing welded or split)");
      bool ok = mesh.VertexCount() == 4;
      for (int i = 0; ok && i < 4; ++i) ok = VertexNear(mesh, i, p[i][0], p[i][1], p[i][2]);
      d8test::Check(ok, "positions read through offset 8 and stride 24 are (0,0,0) (2,0,0) (2,3,0) (0,3,0)");
      d8test::Check(mesh.FaceCount() == 2 && Corners(mesh, 0) == std::vector<int>({0, 1, 2}) && Corners(mesh, 1) == std::vector<int>({0, 2, 3}), "ushort indices give the triangles [0,1,2] and [0,2,3]");
      d8test::Check(mesh.raw().m_N.Count() == 4 && NearF(mesh.raw().m_N[2].z, 1, 1e-6) && NearF(mesh.raw().m_N[2].x, 0, 1e-6), "NORMAL read at byteOffset 12 of the stride is (0,0,1)");
    }
  }
  // --- B. strip, fan and a line primitive without indices over the same 5 vertices
  //   vertices (0,0,0) (1,0,0) (0,1,0) (1,1,0) (2,0,0); strip: (0,1,2) (2,1,3) (2,3,4) (odd triangles swap two corners to keep the winding);
  //   fan: (0,1,2) (0,2,3) (0,3,4); the lines primitive is skipped
  {
    const std::string bin = F32s({0, 0, 0, 1, 0, 0, 0, 1, 0, 1, 1, 0, 2, 0, 0});
    const std::string body =
        "\"bufferViews\":[{\"buffer\":0,\"byteLength\":60}],"
        "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":5,\"type\":\"VEC3\",\"min\":[0,0,0],\"max\":[2,1,0]}],"
        "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"mode\":5},{\"attributes\":{\"POSITION\":0},\"mode\":6},{\"attributes\":{\"POSITION\":0},\"mode\":1}]}],"
        "\"nodes\":[{\"mesh\":0}],\"scenes\":[{\"nodes\":[0]}],\"scene\":0";
    const std::string path = WriteGltf("imp_modes.gltf", body, bin);
    GltfModel m;
    d8test::Check(LoadGltfModel(path, m) == Result::Ok, "a glTF with strip, fan and line primitives loads");
    std::remove(path.c_str());
    d8test::Check(m.parts.size() == 2, "the strip and the fan are parts; the line primitive is skipped");
    if (m.parts.size() == 2) {
      const Mesh &s = m.parts[0].mesh, &f = m.parts[1].mesh;
      d8test::Check(s.FaceCount() == 3 && Corners(s, 0) == std::vector<int>({0, 1, 2}) && Corners(s, 1) == std::vector<int>({2, 1, 3}) && Corners(s, 2) == std::vector<int>({2, 3, 4}),
                    "TRIANGLE_STRIP of 5 vertices: (0,1,2) (2,1,3) (2,3,4)");
      d8test::Check(f.FaceCount() == 3 && Corners(f, 0) == std::vector<int>({0, 1, 2}) && Corners(f, 1) == std::vector<int>({0, 2, 3}) && Corners(f, 2) == std::vector<int>({0, 3, 4}),
                    "TRIANGLE_FAN of 5 vertices: (0,1,2) (0,2,3) (0,3,4)");
    }
  }
  // --- C. node hierarchy: world = T_parent * R * S * T_child * v (parent first); a mirror reverses the winding; a matrix; the scene choice
  //   triangle v0 (1,0,0) v1 (0,1,0) v2 (0,0,0)
  //   node 0: translation (10,0,0), rotation 90 deg about z (0,0,s,s) with s = sqrt(1/2), scale 2, child node 1: translation (1,0,0), mesh 0
  //   v0: +(1,0,0) = (2,0,0) -> x2 = (4,0,0) -> rot90 (x,y)->(-y,x) = (0,4,0) -> +(10,0,0) = (10,4,0)
  //   v1: (1,1,0) -> (2,2,0) -> (-2,2,0) -> (8,2,0);   v2: (1,0,0) -> (2,0,0) -> (0,2,0) -> (10,2,0)
  //   node 2: scale (-1,1,1), mesh 0: world (-1,0,0) (0,1,0) (0,0,0), determinant -1 -> winding reversed: faces [0,2,1]
  //   node 3: matrix (column-major) translation (5,6,7), mesh 0: world (6,6,7) (5,7,7) (5,6,7)
  for (int scene = 0; scene < 2; ++scene) {
    const std::string body = std::string(kTriBody) +
        ",\"nodes\":[{\"translation\":[10,0,0],\"rotation\":[0,0,0.70710678,0.70710678],\"scale\":[2,2,2],\"children\":[1]},{\"translation\":[1,0,0],\"mesh\":0},"
        "{\"scale\":[-1,1,1],\"mesh\":0},{\"matrix\":[1,0,0,0,0,1,0,0,0,0,1,0,5,6,7,1],\"mesh\":0},"
        "{\"rotation\":[0,0,0.70710678,0.70710678],\"scale\":[2,1,1],\"mesh\":0}],"
        "\"scenes\":[{\"nodes\":[0]},{\"nodes\":[2,3,4]}],\"scene\":" + std::to_string(scene);
    const std::string path = WriteGltf("imp_nodes.gltf", body, TriBin());
    GltfModel m;
    const std::string tag = scene == 0 ? "scene 0" : "scene 1";
    d8test::Check(LoadGltfModel(path, m) == Result::Ok, (tag + ": the node-hierarchy file loads").c_str());
    std::remove(path.c_str());
    if (scene == 0) {
      d8test::Check(m.parts.size() == 1, "scene 0 holds one mesh node (reached through its parent): one part");
      if (m.parts.size() == 1) {
        const Mesh& mesh = m.parts[0].mesh;
        d8test::Check(VertexNear(mesh, 0, 10, 4, 0, 1e-4) && VertexNear(mesh, 1, 8, 2, 0, 1e-4) && VertexNear(mesh, 2, 10, 2, 0, 1e-4),
                      "world positions (10,4,0) (8,2,0) (10,2,0): translation * rotation * scale applied parent first");
        d8test::Check(mesh.FaceCount() == 1 && Corners(mesh, 0) == std::vector<int>({0, 1, 2}), "a rotation + uniform scale keeps the winding [0,1,2]");
      }
    } else {
      d8test::Check(m.parts.size() == 3, "scene 1 holds three mesh nodes: three parts (and nothing of scene 0)");
      if (m.parts.size() == 3) {
        const Mesh &mir = m.parts[0].mesh, &mat = m.parts[1].mesh, &nus = m.parts[2].mesh;
        // node 4: rotation 90 deg about z, scale (2,1,1): world = R * S * v, scale first. v0 (1,0,0) -> (2,0,0) -> (0,2,0); v1 (0,1,0) -> (0,1,0) -> (-1,0,0);
        // v2 (0,0,0) stays. (Rotating first and scaling x afterwards would give (0,1,0) for v0.) Determinant +2: winding kept.
        d8test::Check(VertexNear(nus, 0, 0, 2, 0) && VertexNear(nus, 1, -1, 0, 0) && VertexNear(nus, 2, 0, 0, 0) && nus.FaceCount() == 1 && Corners(nus, 0) == std::vector<int>({0, 1, 2}),
                      "non-uniform scale (2,1,1) with a 90 degree rotation: scale applies before the rotation, (0,2,0) (-1,0,0) (0,0,0)");
        d8test::Check(VertexNear(mir, 0, -1, 0, 0) && VertexNear(mir, 1, 0, 1, 0) && VertexNear(mir, 2, 0, 0, 0), "mirror node: world (-1,0,0) (0,1,0) (0,0,0)");
        d8test::Check(mir.FaceCount() == 1 && Corners(mir, 0) == std::vector<int>({0, 2, 1}), "a negative determinant reverses the winding: [0,2,1]");
        d8test::Check(VertexNear(mat, 0, 6, 6, 7) && VertexNear(mat, 1, 5, 7, 7) && VertexNear(mat, 2, 5, 6, 7), "matrix node (column-major translation 5,6,7): (6,6,7) (5,7,7) (5,6,7)");
        d8test::Check(mat.FaceCount() == 1 && Corners(mat, 0) == std::vector<int>({0, 1, 2}), "a positive determinant keeps the winding [0,1,2]");
      }
    }
  }
  // --- D. materials: given, defaults, none
  {
    const std::string body =
        "\"bufferViews\":[{\"buffer\":0,\"byteLength\":36}],"
        "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\",\"min\":[0,0,0],\"max\":[1,1,0]}],"
        "\"materials\":[{\"name\":\"given\",\"pbrMetallicRoughness\":{\"baseColorFactor\":[0.1,0.2,0.3,0.4],\"metallicFactor\":0.75,\"roughnessFactor\":0.125},"
        "\"emissiveFactor\":[0.5,0.25,0.125],\"alphaMode\":\"MASK\",\"alphaCutoff\":0.3,\"doubleSided\":true},{}],"
        "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"material\":0},{\"attributes\":{\"POSITION\":0},\"material\":1},{\"attributes\":{\"POSITION\":0}}]}],"
        "\"nodes\":[{\"mesh\":0}],\"scenes\":[{\"nodes\":[0]}],\"scene\":0";
    const std::string path = WriteGltf("imp_materials.gltf", body, TriBin());
    GltfModel m;
    d8test::Check(LoadGltfModel(path, m) == Result::Ok && m.parts.size() == 3, "a mesh with three primitives (two materials, one none) is three parts");
    std::remove(path.c_str());
    if (m.parts.size() == 3) {
      d8test::Check(m.parts[0].material.has_value() && m.parts[1].material.has_value() && !m.parts[2].material.has_value(), "parts 0 and 1 have a material, part 2 has none");
      if (m.parts[0].material && m.parts[1].material) {
        const GltfMaterial &g = *m.parts[0].material, &d = *m.parts[1].material;
        d8test::Check(g.name == "given" && NearF(g.base_color[0], 0.1, 1e-6) && NearF(g.base_color[1], 0.2, 1e-6) && NearF(g.base_color[2], 0.3, 1e-6) && NearF(g.base_color[3], 0.4, 1e-6),
                      "given material: name and baseColorFactor (0.1, 0.2, 0.3, 0.4)");
        d8test::Check(NearF(g.metallic, 0.75, 1e-6) && NearF(g.roughness, 0.125, 1e-6) && NearF(g.emissive[0], 0.5, 1e-6) && NearF(g.emissive[1], 0.25, 1e-6) && NearF(g.emissive[2], 0.125, 1e-6),
                      "given material: metallic 0.75, roughness 0.125, emissive (0.5, 0.25, 0.125)");
        d8test::Check(g.alpha_mode == GltfMaterial::AlphaMode::Mask && NearF(g.alpha_cutoff, 0.3, 1e-6) && g.double_sided, "given material: MASK, cutoff 0.3, doubleSided");
        // the specification's defaults for an empty material object
        d8test::Check(d.base_color[0] == 1 && d.base_color[1] == 1 && d.base_color[2] == 1 && d.base_color[3] == 1 && d.metallic == 1 && d.roughness == 1,
                      "empty material: baseColorFactor (1,1,1,1), metallic 1, roughness 1 (the specification's defaults)");
        d8test::Check(d.emissive[0] == 0 && d.emissive[1] == 0 && d.emissive[2] == 0 && d.alpha_mode == GltfMaterial::AlphaMode::Opaque && d.alpha_cutoff == 0.5f && !d.double_sided,
                      "empty material: emissive 0, OPAQUE, alphaCutoff 0.5, not doubleSided");
      }
    }
  }
}

D8_EXTRA_TEST(Sq8InteropGltfImportOptionsContainersAndRefusals) {
  // --- E. read options: scale 1000 and y_up_to_z_up (x,y,z) -> (x,-z,y); one triangle (1,2,3) (4,5,6) (7,8,10)
  {
    const std::string bin = F32s({1, 2, 3, 4, 5, 6, 7, 8, 10});
    const std::string body =
        "\"bufferViews\":[{\"buffer\":0,\"byteLength\":36}],"
        "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\",\"min\":[1,2,3],\"max\":[7,8,10]}],"
        "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0}}]}],\"nodes\":[{\"mesh\":0}],\"scenes\":[{\"nodes\":[0]}],\"scene\":0";
    const std::string path = WriteGltf("imp_options.gltf", body, bin);
    GltfModel m;
    GltfReadOptions o;
    o.scale = 1000;
    o.y_up_to_z_up = true;
    d8test::Check(LoadGltfModel(path, m, o) == Result::Ok && m.parts.size() == 1, "reading with scale 1000 and y_up_to_z_up succeeds");
    if (m.parts.size() == 1) {
      const Mesh& mesh = m.parts[0].mesh;
      d8test::Check(VertexNear(mesh, 0, 1000, -3000, 2000, 1e-2) && VertexNear(mesh, 1, 4000, -6000, 5000, 1e-2) && VertexNear(mesh, 2, 7000, -10000, 8000, 1e-2),
                    "(x,y,z) becomes (1000x, -1000z, 1000y): (1000,-3000,2000) (4000,-6000,5000) (7000,-10000,8000)");
    }
    GltfModel plain;
    d8test::Check(LoadGltfModel(path, plain) == Result::Ok && plain.parts.size() == 1 && VertexNear(plain.parts[0].mesh, 2, 7, 8, 10), "negative control: the default options leave (7,8,10) as it is");
    std::remove(path.c_str());
  }
  // --- F. the three containers, same triangle: embedded, external .bin with a space in its name (percent-encoded in the uri), GLB
  {
    const std::string dir = (std::filesystem::temp_directory_path() / "d8_sq8i_gltfdir").string();
    std::filesystem::create_directories(dir);
    const std::string bin = TriBin();
    const std::string tail = std::string(kTriBody) + ",\"nodes\":[{\"mesh\":0}],\"scenes\":[{\"nodes\":[0]}],\"scene\":0";
    // external, name with a space
    sq8i::WriteFileBytes(dir + "/my model.bin", bin);
    sq8i::WriteFileBytes(dir + "/ext.gltf", "{\"asset\":{\"version\":\"2.0\"}," + tail + ",\"buffers\":[{\"uri\":\"my%20model.bin\",\"byteLength\":36}]}");
    GltfModel e;
    d8test::Check(LoadGltfModel(dir + "/ext.gltf", e) == Result::Ok && e.parts.size() == 1 && VertexNear(e.parts[0].mesh, 0, 1, 0, 0), "an external .bin named by a percent-encoded relative uri loads");
    // GLB: JSON chunk padded with spaces, BIN chunk padded with zeros
    std::string json = "{\"asset\":{\"version\":\"2.0\"}," + tail + ",\"buffers\":[{\"byteLength\":36}]}";
    while (json.size() % 4) json.push_back(' ');
    std::string glb;
    sq8i::PutUInt(glb, 0x46546C67u, 4, false);
    sq8i::PutUInt(glb, 2, 4, false);
    sq8i::PutUInt(glb, 12 + 8 + json.size() + 8 + bin.size(), 4, false);
    sq8i::PutUInt(glb, json.size(), 4, false);
    sq8i::PutUInt(glb, 0x4E4F534Au, 4, false);
    glb += json;
    sq8i::PutUInt(glb, bin.size(), 4, false);
    sq8i::PutUInt(glb, 0x004E4942u, 4, false);
    glb += bin;
    sq8i::WriteFileBytes(dir + "/t.glb", glb);
    GltfModel g;
    d8test::Check(LoadGltfModel(dir + "/t.glb", g) == Result::Ok && g.parts.size() == 1 && VertexNear(g.parts[0].mesh, 1, 0, 1, 0), "a GLB with a JSON chunk and a BIN chunk loads");
    // GLB damage: wrong total length, wrong magic -> refused
    std::string bad_len = glb;
    bad_len[8] = static_cast<char>(bad_len[8] + 4);
    sq8i::WriteFileBytes(dir + "/badlen.glb", bad_len);
    GltfModel x;
    d8test::Check(LoadGltfModel(dir + "/badlen.glb", x) == Result::Failed, "refused: a GLB whose length field is wrong");
    std::string bad_magic = glb;
    bad_magic[0] = 'X';
    sq8i::WriteFileBytes(dir + "/badmagic.glb", bad_magic);
    d8test::Check(LoadGltfModel(dir + "/badmagic.glb", x) == Result::Failed, "refused: a file with a broken GLB magic (and not JSON either)");
    // unsafe / missing buffers
    sq8i::WriteFileBytes(dir + "/up.gltf", "{\"asset\":{\"version\":\"2.0\"}," + tail + ",\"buffers\":[{\"uri\":\"../my model.bin\",\"byteLength\":36}]}");
    d8test::Check(LoadGltfModel(dir + "/up.gltf", x) == Result::Failed, "refused: a buffer uri that leaves the file's directory");
    sq8i::WriteFileBytes(dir + "/missing.gltf", "{\"asset\":{\"version\":\"2.0\"}," + tail + ",\"buffers\":[{\"uri\":\"nothing.bin\",\"byteLength\":36}]}");
    d8test::Check(LoadGltfModel(dir + "/missing.gltf", x) == Result::Failed, "refused: an external buffer file that does not exist");
    std::filesystem::remove_all(dir);
  }
  // --- G. refusals, each against the same triangle document with ONE thing wrong
  {
    const std::string tail = std::string(kTriBody) + ",\"nodes\":[{\"mesh\":0}],\"scenes\":[{\"nodes\":[0]}],\"scene\":0";
    GltfModel x;
    {
      const std::string p = WriteGltf("imp_ok.gltf", tail, TriBin());
      d8test::Check(LoadGltfModel(p, x) == Result::Ok && x.parts.size() == 1, "negative control: the undamaged triangle document loads");
      std::remove(p.c_str());
    }
    struct Case { const char* name; std::string path; };
    std::vector<Case> cases;
    cases.push_back({"version 1.0", WriteGltf("imp_v1.gltf", tail, TriBin(), "1.0")});
    cases.push_back({"extensionsRequired", WriteGltf("imp_ext.gltf", tail + ",\"extensionsRequired\":[\"KHR_draco_mesh_compression\"]", TriBin())});
    {
      // buffer shorter than the declared byteLength: 36 declared, 24 present
      const std::string text = "{\"asset\":{\"version\":\"2.0\"}," + tail + ",\"buffers\":[{\"uri\":\"data:application/octet-stream;base64," + sq8i::Base64Encode(TriBin().substr(0, 24)) + "\",\"byteLength\":36}]}";
      const std::string p = TempPath("imp_short.gltf");
      sq8i::WriteFileBytes(p, text);
      cases.push_back({"buffer shorter than byteLength", p});
    }
    {
      const std::string text = "{\"asset\":{\"version\":\"2.0\"}," + tail + ",\"buffers\":[{\"uri\":\"data:application/octet-stream;base64,@@@@\",\"byteLength\":36}]}";
      const std::string p = TempPath("imp_b64.gltf");
      sq8i::WriteFileBytes(p, text);
      cases.push_back({"invalid base64", p});
    }
    {
      std::string t = tail;
      t.replace(t.find("\"count\":3"), 9, "\"count\":4");  // accessor reads 48 bytes from a 36-byte view
      cases.push_back({"accessor outside its bufferView", WriteGltf("imp_acc.gltf", t, TriBin())});
    }
    {
      std::string t = tail;
      t.replace(t.find("\"type\":\"VEC3\""), 14, "\"type\":\"VEC3\",\"sparse\":{\"count\":1,\"indices\":{\"bufferView\":0,\"componentType\":5123},\"values\":{\"bufferView\":0}}");
      cases.push_back({"sparse accessor", WriteGltf("imp_sparse.gltf", t, TriBin())});
    }
    {
      // an index equal to the vertex count (3) in a uint16 index accessor
      std::string bin = TriBin();
      for (int i : {0, 1, 3}) sq8i::PutUInt(bin, static_cast<uint64_t>(i), 2, false);
      bin.resize(44, '\0');
      const std::string t =
          "\"bufferViews\":[{\"buffer\":0,\"byteLength\":36},{\"buffer\":0,\"byteOffset\":36,\"byteLength\":6}],"
          "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\",\"min\":[0,0,0],\"max\":[1,1,0]},{\"bufferView\":1,\"componentType\":5123,\"count\":3,\"type\":\"SCALAR\"}],"
          "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1}]}],\"nodes\":[{\"mesh\":0}],\"scenes\":[{\"nodes\":[0]}],\"scene\":0";
      cases.push_back({"index beyond the vertex list", WriteGltf("imp_idx.gltf", t, bin)});
      // the same file with the index fixed (2 instead of 3) loads
      std::string good = TriBin();
      for (int i : {0, 1, 2}) sq8i::PutUInt(good, static_cast<uint64_t>(i), 2, false);
      good.resize(44, '\0');
      const std::string pg = WriteGltf("imp_idx_ok.gltf", t, good);
      d8test::Check(LoadGltfModel(pg, x) == Result::Ok && x.parts.size() == 1 && x.parts[0].mesh.FaceCount() == 1, "negative control: the same indexed document with index 2 loads");
      std::remove(pg.c_str());
    }
    {
      // only a line primitive: no triangles at all
      std::string t = tail;
      t.replace(t.find("\"attributes\":{\"POSITION\":0}"), 27, "\"attributes\":{\"POSITION\":0},\"mode\":1");
      cases.push_back({"no triangle primitive", WriteGltf("imp_lines.gltf", t, TriBin())});
    }
    {
      const std::string p = TempPath("imp_json.gltf");
      sq8i::WriteFileBytes(p, "{\"asset\":{\"version\":\"2.0\"},");
      cases.push_back({"malformed JSON", p});
    }
    for (const Case& c : cases) {
      d8test::Check(LoadGltfModel(c.path, x) == Result::Failed, (std::string("refused: ") + c.name).c_str());
      std::remove(c.path.c_str());
    }
    d8test::Check(LoadGltfModel(TempPath("no_such_file.gltf"), x) == Result::Failed, "refused: a missing file");
    // a failed load leaves the output model unchanged
    GltfModel keep;
    keep.parts.resize(2);
    const std::string pbad = WriteGltf("imp_keep.gltf", tail, TriBin(), "1.0");
    d8test::Check(LoadGltfModel(pbad, keep) == Result::Failed && keep.parts.size() == 2, "a refused load leaves the caller's model unchanged");
    std::remove(pbad.c_str());
  }
}

// ===========================================================================================================================
// FORMAT SUPPORT, BOTH DIRECTIONS

D8_EXTRA_TEST(Sq8InteropGltfRoundTripUnitsAndAxes) {
  // A millimetre Z-up model written to every container with scale 0.001 and the Z-up -> Y-up rotation, read back with scale 1000 and the
  // inverse rotation, comes back as the same vertices, triangles and materials. The in-between file is checked independently too:
  // a vertex at (4000, 2000, 3000) mm is at (4, 3, -2) m in the glTF file (x, z, -y).
  for (int container = 0; container < 3; ++container) {
    GltfModel model;
    GltfPart part;
    part.name = "block";
    part.mesh = MakeMesh({{0, 0, 0}, {4000, 0, 0}, {4000, 2000, 0}, {0, 2000, 0}, {0, 0, 3000}}, {{0, 1, 2, 3}, {0, 3, 4}});
    part.material = PaintMaterial();
    model.parts.push_back(part);
    GltfPart wing;  // a triangle in the x-z plane: right-hand normal +y (see the export test), which the rotation sends to -z in the file
    wing.name = "wing";
    wing.mesh = MakeMesh({{0, 0, 0}, {0, 0, 1000}, {1000, 0, 0}}, {{0, 1, 2}});
    model.parts.push_back(wing);
    GltfWriteOptions w;
    w.scale = 0.001;
    w.z_up_to_y_up = true;
    w.binary = container == 2;
    w.external_bin = container == 1;
    const std::string tag = container == 0 ? "embedded .gltf" : container == 1 ? "external .gltf" : ".glb";
    const std::string path = TempPath(container == 2 ? "rt.glb" : "rt.gltf");
    d8test::Check(SaveGltfModel(path, model, w) == Result::Ok, (tag + ": written in metres, Y-up").c_str());
    const Doc d = Load(path);
    bool seen = false;
    if (d.ok) {
      const std::vector<PrimInfo> p = Primitives(d);
      std::vector<double> v;
      int nc = 0, ct = 0;
      if (p.size() == 2 && ReadAccessor(d, p[0].pos, v, nc, ct) && v.size() == 15) {
        // vertex 2 is (4000, 2000, 0) mm -> (4, 0, -2) m;  vertex 4 is (0, 0, 3000) mm -> (0, 3, 0) m
        seen = NearF(v[6], 4, 1e-6) && NearF(v[7], 0, 1e-6) && NearF(v[8], -2, 1e-6) && NearF(v[12], 0, 1e-6) && NearF(v[13], 3, 1e-6) && NearF(v[14], 0, 1e-6);
      }
    }
    d8test::Check(seen, (tag + ": the file holds metres in Y-up: (4000,2000,0) mm is (4,0,-2) and (0,0,3000) mm is (0,3,0)").c_str());
    bool wing_file = false;
    if (d.ok) {
      const Json* nodes = d.root.Get("nodes");
      const Json* meshes = d.root.Get("meshes");
      // the second part's NORMAL accessor: every normal is (0,0,-1) in the file
      if (nodes && meshes && nodes->Size() == 2) {
        const Json* at = meshes->At(1).Get("primitives") ? meshes->At(1).Get("primitives")->At(0).Get("attributes") : nullptr;
        std::vector<double> n;
        int nc2 = 0, ct2 = 0;
        if (at && at->Get("NORMAL") && ReadAccessor(d, static_cast<int>(at->Num("NORMAL")), n, nc2, ct2) && n.size() == 9) {
          wing_file = true;
          for (size_t i = 0; i < 3; ++i) wing_file = wing_file && NearF(n[i * 3], 0, 1e-6) && NearF(n[i * 3 + 1], 0, 1e-6) && NearF(n[i * 3 + 2], -1, 1e-6);
        }
      }
    }
    d8test::Check(wing_file, (tag + ": the +y normals of the wing part are (0,0,-1) in the file").c_str());
    GltfModel back;
    GltfReadOptions r;
    r.scale = 1000;
    r.y_up_to_z_up = true;
    d8test::Check(LoadGltfModel(path, back, r) == Result::Ok && back.parts.size() == 2, (tag + ": read back with scale 1000 and Y-up to Z-up").c_str());
    if (back.parts.size() == 2) {
      const ON_Mesh& wm = back.parts[1].mesh.raw();
      d8test::Check(wm.m_N.Count() == 3 && NearF(wm.m_N[0].x, 0, 1e-6) && NearF(wm.m_N[0].y, 1, 1e-6) && NearF(wm.m_N[0].z, 0, 1e-6) && NearF(wm.m_N[2].y, 1, 1e-6) &&
                        VertexNear(back.parts[1].mesh, 1, 0, 0, 1000, 1e-2) && VertexNear(back.parts[1].mesh, 2, 1000, 0, 0, 1e-2),
                    (tag + ": the wing's normals are +y again and its vertices (0,0,1000) and (1000,0,0) come back").c_str());
    }
    if (back.parts.size() == 2) {
      const Mesh& mesh = back.parts[0].mesh;
      d8test::Check(mesh.VertexCount() == 5 && mesh.FaceCount() == 3, (tag + ": 5 vertices and 3 triangles (the quad became two)").c_str());
      bool ok = mesh.VertexCount() == 5;
      const double want[5][3] = {{0, 0, 0}, {4000, 0, 0}, {4000, 2000, 0}, {0, 2000, 0}, {0, 0, 3000}};
      for (int i = 0; ok && i < 5; ++i) ok = VertexNear(mesh, i, want[i][0], want[i][1], want[i][2], 1e-2);
      d8test::Check(ok, (tag + ": the vertices are the original millimetre coordinates").c_str());
      d8test::Check(mesh.FaceCount() == 3 && Corners(mesh, 0) == std::vector<int>({0, 1, 2}) && Corners(mesh, 1) == std::vector<int>({0, 2, 3}) && Corners(mesh, 2) == std::vector<int>({0, 3, 4}),
                    (tag + ": the triangles are (0,1,2) (0,2,3) (0,3,4)").c_str());
      d8test::Check(back.parts[0].material.has_value() && *back.parts[0].material == PaintMaterial(), (tag + ": the material comes back equal field for field").c_str());
      d8test::Check(back.parts[0].name == "block", (tag + ": the part name comes back").c_str());
      // normals follow the same rotation back: v0's normal (6,0,16)/sqrt(292) in the Z-up model
      const ON_Mesh& raw = mesh.raw();
      d8test::Check(raw.m_N.Count() == 5 && NearF(raw.m_N[0].x, 6 / std::sqrt(292.0), 1e-6) && NearF(raw.m_N[0].y, 0, 1e-6) && NearF(raw.m_N[0].z, 16 / std::sqrt(292.0), 1e-6),
                    (tag + ": the vertex normal of vertex 0 is back in the model's Z-up frame").c_str());
    }
    std::remove(path.c_str());
    std::remove(TempPath("rt.bin").c_str());
  }
  // negative control: reading the Y-up file WITHOUT the inverse rotation does not return the original (the rotation is not a no-op)
  {
    GltfModel model;
    GltfPart part;
    part.mesh = MakeMesh({{1, 2, 3}, {4, 5, 6}, {7, 8, 10}}, {{0, 1, 2}});
    model.parts.push_back(part);
    GltfWriteOptions w;
    w.z_up_to_y_up = true;
    const std::string path = TempPath("rt_rot.gltf");
    GltfModel back;
    d8test::Check(SaveGltfModel(path, model, w) == Result::Ok && LoadGltfModel(path, back) == Result::Ok && back.parts.size() == 1, "a rotated file loads without options");
    if (back.parts.size() == 1) d8test::Check(VertexNear(back.parts[0].mesh, 0, 1, 3, -2), "without y_up_to_z_up vertex (1,2,3) reads back as (1,3,-2): the rotation is really in the file");
    std::remove(path.c_str());
  }
}

}  // namespace
