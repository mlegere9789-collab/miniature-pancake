// SQ25 repair squad r3: glTF reading and writing details the Sq8 tests reach only with axis-aligned or trivial data.
//
// Rows: D8-SKETCHUP-CENSUS-0471 (glTF import), D8-SKETCHUP-CENSUS-0472 (glTF export), D8-RHINO-CENSUS-0337 (glTF format, all containers).
//
// ORACLES (none of it kernel code).
//  * Base64 (RFC 4648): the alphabet is A-Z a-z 0-9 + / in this order, three bytes make four symbols of six bits (b0>>2, b0&3 then b1>>4, b1&15
//    then b2>>6, b2&63), one or two missing bytes at the end are padded with = signs. A buffer of 48 bytes built from the sextets 0..63 in order
//    is therefore written as exactly the alphabet; the test builds those bytes by shifting and then reads positions that sit after them.
//  * Node transforms (glTF 2.0 specification): a node's matrix is column-major, or T * R * S from translation, a unit quaternion (x, y, z, w) and
//    scale; a position goes to A p + t, a normal to the inverse transpose of A applied to it, normalised. The inverse transpose is applied here by
//    solving A^T x = n with Cramer's rule (independent of the cross-product form the reader uses); the rotation of the T * R * S node is
//    Rodrigues' formula for an axis and an angle, with S^-1 applied to the normal before the rotation (for A = R S the inverse transpose is R S^-1).
//    A negative determinant reverses the triangle's winding.
//  * File access: a buffer uri has to stay inside the folder of the .gltf; a path that climbs out with ".." segments is refused even when the
//    target exists, as is an absolute path.
//  * JSON text (RFC 8259): a string holds valid UTF-8, a quote, a backslash and the control characters are escaped; a byte sequence that is not
//    UTF-8 is replaced (U+FFFD) and never written raw.
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <limits>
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
using dino8::kernel::GltfPart;
using dino8::kernel::LoadGltfModel;
using dino8::kernel::Mesh;
using dino8::kernel::Result;
using dino8::kernel::SaveGltfModel;
using sq8i::TempPath;

bool NearF(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

std::string F32s(const std::vector<float>& v) {
  std::string s;
  for (float f : v) sq8i::PutF32(s, f, false);
  return s;
}

std::string Num(double v) {
  char b[64];
  std::snprintf(b, sizeof(b), "%.17g", v);
  return b;
}

// A .gltf with an embedded buffer 0 = `bin`; `body` holds the other top-level members (no braces, no buffers).
std::string WriteGltf(const std::string& leaf, const std::string& body, const std::string& bin) {
  const std::string text = "{\"asset\":{\"version\":\"2.0\"}," + body + ",\"buffers\":[{\"uri\":\"data:application/octet-stream;base64," + sq8i::Base64Encode(bin) +
                           "\",\"byteLength\":" + std::to_string(bin.size()) + "}]}";
  const std::string path = TempPath(leaf);
  sq8i::WriteFileBytes(path, text);
  return path;
}

bool VertexNear(const Mesh& m, int vi, double x, double y, double z, double tol = 1e-5) {
  if (vi < 0 || vi >= m.VertexCount()) return false;
  const ON_3fPoint& p = m.raw().m_V[vi];
  return NearF(p.x, x, tol) && NearF(p.y, y, tol) && NearF(p.z, z, tol);
}

std::vector<int> Corners(const Mesh& m, int fi) {
  const ON_MeshFace& f = m.raw().m_F[fi];
  std::vector<int> c = {f.vi[0], f.vi[1], f.vi[2]};
  if (f.IsQuad()) c.push_back(f.vi[3]);
  return c;
}

// Three vertices (1,0,0) (0,1,0) (0,0,0) with the normals n0 n1 n2 stored after them; one triangle, no indices.
const char* kTriNormalBody =
    "\"bufferViews\":[{\"buffer\":0,\"byteOffset\":0,\"byteLength\":36},{\"buffer\":0,\"byteOffset\":36,\"byteLength\":36}],"
    "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\",\"min\":[0,0,0],\"max\":[1,1,0]},"
    "{\"bufferView\":1,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"}],"
    "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"NORMAL\":1}}]}]";
const char* kTriBody =
    "\"bufferViews\":[{\"buffer\":0,\"byteOffset\":48,\"byteLength\":36}],"
    "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\",\"min\":[0,0,0],\"max\":[1,1,0]}],"
    "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0}}]}],\"nodes\":[{\"mesh\":0}],\"scenes\":[{\"nodes\":[0]}],\"scene\":0";

// ---- 3x3 helpers for the oracle ----
struct V3 {
  double x, y, z;
};
double Det3(const double a[3][3]) {
  return a[0][0] * (a[1][1] * a[2][2] - a[1][2] * a[2][1]) - a[0][1] * (a[1][0] * a[2][2] - a[1][2] * a[2][0]) + a[0][2] * (a[1][0] * a[2][1] - a[1][1] * a[2][0]);
}
V3 MulA(const double a[3][3], V3 v) { return {a[0][0] * v.x + a[0][1] * v.y + a[0][2] * v.z, a[1][0] * v.x + a[1][1] * v.y + a[1][2] * v.z, a[2][0] * v.x + a[2][1] * v.y + a[2][2] * v.z}; }
// Solves A^T x = n by Cramer's rule: x = A^-T n.
V3 InverseTransposeApply(const double a[3][3], V3 n) {
  double at[3][3];
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) at[i][j] = a[j][i];
  const double d = Det3(at);
  const double rhs[3] = {n.x, n.y, n.z};
  double out[3];
  for (int c = 0; c < 3; ++c) {
    double m[3][3];
    for (int i = 0; i < 3; ++i)
      for (int j = 0; j < 3; ++j) m[i][j] = (j == c) ? rhs[i] : at[i][j];
    out[c] = Det3(m) / d;
  }
  return {out[0], out[1], out[2]};
}
V3 Unit(V3 v) {
  const double l = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
  return {v.x / l, v.y / l, v.z / l};
}

// Loads `path` and checks the single part against positions p[3] and normals n[3] (tolerance 1e-5, float data).
bool CheckPart(const std::string& path, const V3 p[3], const V3 n[3], bool reversed, std::string& why) {
  GltfModel m;
  if (LoadGltfModel(path, m) != Result::Ok || m.parts.size() != 1) {
    why = "does not load as one part";
    return false;
  }
  const Mesh& mesh = m.parts[0].mesh;
  if (mesh.VertexCount() != 3 || mesh.FaceCount() != 1 || mesh.raw().m_N.Count() != 3) {
    why = "wrong counts";
    return false;
  }
  for (int i = 0; i < 3; ++i) {
    if (!VertexNear(mesh, i, p[i].x, p[i].y, p[i].z)) {
      why = "position " + std::to_string(i);
      return false;
    }
    const ON_3fVector& nn = mesh.raw().m_N[i];
    if (!(NearF(nn.x, n[i].x, 1e-5) && NearF(nn.y, n[i].y, 1e-5) && NearF(nn.z, n[i].z, 1e-5))) {
      why = "normal " + std::to_string(i);
      return false;
    }
  }
  const std::vector<int> want = reversed ? std::vector<int>({0, 2, 1}) : std::vector<int>({0, 1, 2});
  if (Corners(mesh, 0) != want) {
    why = "winding";
    return false;
  }
  return true;
}

}  // namespace

D8_EXTRA_TEST(Sq25R3GltfBase64BufferReadsEverySymbolAndEveryPadding) {
  // 16 groups of three bytes whose 64 sextets are 0, 1, 2 ... 63: their base64 text is the alphabet.
  std::string prefix;
  for (int k = 0; k < 16; ++k) {
    const int s0 = 4 * k, s1 = 4 * k + 1, s2 = 4 * k + 2, s3 = 4 * k + 3;
    prefix.push_back(static_cast<char>((s0 << 2) | (s1 >> 4)));
    prefix.push_back(static_cast<char>(((s1 & 15) << 4) | (s2 >> 2)));
    prefix.push_back(static_cast<char>(((s2 & 3) << 6) | s3));
  }
  d8test::Check(prefix.size() == 48 && sq8i::Base64Encode(prefix) == "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/",
                "the 48 prefix bytes are written as the base64 alphabet in order (oracle check)");
  for (int extra = 0; extra < 3; ++extra) {
    // 48 + 36 + extra bytes: the text ends with a full group, one = or two =
    const std::string bin = prefix + F32s({1, 0, 0, 0, 1, 0, 0, 0, 0}) + std::string(static_cast<size_t>(extra), '\x5a');
    const std::string path = WriteGltf("sq25_b64_" + std::to_string(extra) + ".gltf", kTriBody, bin);
    GltfModel m;
    const bool loaded = LoadGltfModel(path, m) == Result::Ok && m.parts.size() == 1 && m.parts[0].mesh.VertexCount() == 3;
    d8test::Check(loaded, ("a buffer of " + std::to_string(bin.size()) + " bytes (" + std::to_string(extra) + " beyond a multiple of three) in base64 loads").c_str());
    if (loaded) {
      const Mesh& mesh = m.parts[0].mesh;
      d8test::Check(VertexNear(mesh, 0, 1, 0, 0) && VertexNear(mesh, 1, 0, 1, 0) && VertexNear(mesh, 2, 0, 0, 0),
                    ("positions after the 48 alphabet bytes decode exactly, " + std::to_string(extra) + " trailing byte(s)").c_str());
    }
    std::remove(path.c_str());
  }
  // The alphabet text itself decodes to the bytes: a one-byte buffer for every symbol position is covered by the prefix; a single wrong
  // character is refused.
  {
    std::string text = "{\"asset\":{\"version\":\"2.0\"}," + std::string(kTriBody) + ",\"buffers\":[{\"uri\":\"data:application/octet-stream;base64,";
    std::string b64 = sq8i::Base64Encode(prefix + F32s({1, 0, 0, 0, 1, 0, 0, 0, 0}));
    b64[5] = '*';
    text += b64 + "\",\"byteLength\":84}]}";
    const std::string p = TempPath("sq25_b64_bad.gltf");
    sq8i::WriteFileBytes(p, text);
    GltfModel m;
    d8test::Check(LoadGltfModel(p, m) == Result::Failed, "a base64 text with a character outside the alphabet is refused");
    std::remove(p.c_str());
  }
}

D8_EXTRA_TEST(Sq25R3GltfNodeTransformsMovePositionsAndTheirNormals) {
  const float tri[9] = {1, 0, 0, 0, 1, 0, 0, 0, 0};
  const V3 base_p[3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 0}};
  const V3 base_n[3] = {{0, 0, 1}, {1, 0, 0}, {0.6, 0, 0.8}};
  const std::string bin = F32s({tri[0], tri[1], tri[2], tri[3], tri[4], tri[5], tri[6], tri[7], tri[8], 0, 0, 1, 1, 0, 0, 0.6f, 0, 0.8f});

  // (1) a general matrix, column-major.   A = [[2,1,0],[0,1,3],[1,0,1]] (det 5), t = (1,-2,3)
  {
    const double A[3][3] = {{2, 1, 0}, {0, 1, 3}, {1, 0, 1}};
    const V3 t = {1, -2, 3};
    std::string mat = "[";
    for (int col = 0; col < 4; ++col)
      for (int row = 0; row < 4; ++row) {
        double v = 0;
        if (col < 3 && row < 3) v = A[row][col];
        if (col == 3) v = row == 0 ? t.x : (row == 1 ? t.y : (row == 2 ? t.z : 1));
        mat += Num(v) + ((col == 3 && row == 3) ? "" : ",");
      }
    mat += "]";
    V3 p[3], n[3];
    for (int i = 0; i < 3; ++i) {
      const V3 q = MulA(A, base_p[i]);
      p[i] = {q.x + t.x, q.y + t.y, q.z + t.z};
      n[i] = Unit(InverseTransposeApply(A, base_n[i]));
    }
    const std::string path = WriteGltf("sq25_node_mat.gltf", std::string(kTriNormalBody) + ",\"nodes\":[{\"mesh\":0,\"matrix\":" + mat + "}],\"scenes\":[{\"nodes\":[0]}],\"scene\":0", bin);
    std::string why;
    d8test::Check(CheckPart(path, p, n, false, why), ("a node matrix with det 5 moves positions by A p + t and normals by the inverse transpose, normalised: " + why).c_str());
    std::remove(path.c_str());
  }
  // (2) a mirroring matrix (det -1) with all three axes involved: A = [[0,-1,0],[2,0,1],[1,3,0]]
  {
    const double A[3][3] = {{0, -1, 0}, {2, 0, 1}, {1, 3, 0}};
    d8test::Check(NearF(Det3(A), -1, 1e-12), "oracle check: the second matrix has determinant -1");
    const V3 t = {0.5, 0.25, -4};
    std::string mat = "[";
    for (int col = 0; col < 4; ++col)
      for (int row = 0; row < 4; ++row) {
        double v = 0;
        if (col < 3 && row < 3) v = A[row][col];
        if (col == 3) v = row == 0 ? t.x : (row == 1 ? t.y : (row == 2 ? t.z : 1));
        mat += Num(v) + ((col == 3 && row == 3) ? "" : ",");
      }
    mat += "]";
    V3 p[3], n[3];
    for (int i = 0; i < 3; ++i) {
      const V3 q = MulA(A, base_p[i]);
      p[i] = {q.x + t.x, q.y + t.y, q.z + t.z};
      n[i] = Unit(InverseTransposeApply(A, base_n[i]));
    }
    const std::string path = WriteGltf("sq25_node_mir.gltf", std::string(kTriNormalBody) + ",\"nodes\":[{\"mesh\":0,\"matrix\":" + mat + "}],\"scenes\":[{\"nodes\":[0]}],\"scene\":0", bin);
    std::string why;
    d8test::Check(CheckPart(path, p, n, true, why), ("a mirroring node matrix (det -1): positions, inverse-transpose normals and a reversed winding: " + why).c_str());
    std::remove(path.c_str());
  }
  // (3) translation, rotation and scale: axis (1,2,2)/3, angle 70 degrees, scale (2,3,0.5), translation (-1,4,2).
  {
    const double kPi = 3.14159265358979323846;
    const double ang = 70.0 * kPi / 180.0;
    const V3 ax = {1.0 / 3, 2.0 / 3, 2.0 / 3};
    const double c = std::cos(ang), s = std::sin(ang);
    // Rodrigues: R v = v c + (ax x v) s + ax (ax . v) (1 - c)
    auto rot = [&](V3 v) {
      const V3 cr = {ax.y * v.z - ax.z * v.y, ax.z * v.x - ax.x * v.z, ax.x * v.y - ax.y * v.x};
      const double d = ax.x * v.x + ax.y * v.y + ax.z * v.z;
      return V3{v.x * c + cr.x * s + ax.x * d * (1 - c), v.y * c + cr.y * s + ax.y * d * (1 - c), v.z * c + cr.z * s + ax.z * d * (1 - c)};
    };
    const V3 sc = {2, 3, 0.5}, t = {-1, 4, 2};
    V3 p[3], n[3];
    for (int i = 0; i < 3; ++i) {
      const V3 q = rot({base_p[i].x * sc.x, base_p[i].y * sc.y, base_p[i].z * sc.z});
      p[i] = {q.x + t.x, q.y + t.y, q.z + t.z};
      n[i] = Unit(rot({base_n[i].x / sc.x, base_n[i].y / sc.y, base_n[i].z / sc.z}));
    }
    const double sh = std::sin(ang / 2), ch = std::cos(ang / 2);
    const std::string quat = "[" + Num(ax.x * sh) + "," + Num(ax.y * sh) + "," + Num(ax.z * sh) + "," + Num(ch) + "]";
    const std::string path = WriteGltf("sq25_node_trs.gltf",
                                       std::string(kTriNormalBody) + ",\"nodes\":[{\"mesh\":0,\"translation\":[-1,4,2],\"rotation\":" + quat + ",\"scale\":[2,3,0.5]}],\"scenes\":[{\"nodes\":[0]}],\"scene\":0", bin);
    std::string why;
    d8test::Check(CheckPart(path, p, n, false, why), ("a node with translation, rotation and non-uniform scale: positions T R S p, normals R S^-1 n, normalised: " + why).c_str());
    std::remove(path.c_str());
  }
  // (4) a quaternion that is not unit length is normalised: (0, 0, 2, 2) is a 90 degree rotation about z; (x, y) -> (-y, x)
  {
    const std::string path = WriteGltf("sq25_node_q.gltf", std::string(kTriNormalBody) + ",\"nodes\":[{\"mesh\":0,\"rotation\":[0,0,2,2]}],\"scenes\":[{\"nodes\":[0]}],\"scene\":0", bin);
    const V3 p[3] = {{0, 1, 0}, {-1, 0, 0}, {0, 0, 0}};
    const V3 n[3] = {{0, 0, 1}, {0, 1, 0}, {0, 0.6, 0.8}};
    std::string why;
    d8test::Check(CheckPart(path, p, n, false, why), ("a quaternion (0,0,2,2) is normalised: a quarter turn about z: " + why).c_str());
    std::remove(path.c_str());
  }
  // (5) a transform array of the wrong length, a zero quaternion, and a scale that is not three numbers refuse the file
  {
    const std::string wrong[][2] = {{"matrix of 15", "\"matrix\":[1,0,0,0,0,1,0,0,0,0,1,0,0,0,0]"},
                                    {"translation of 2", "\"translation\":[1,2]"},
                                    {"rotation of 3", "\"rotation\":[0,0,0]"},
                                    {"scale of 4", "\"scale\":[1,1,1,1]"},
                                    {"zero quaternion", "\"rotation\":[0,0,0,0]"},
                                    {"text in translation", "\"translation\":[1,2,\"3\"]"}};
    for (const auto& w : wrong) {
      const std::string path = WriteGltf("sq25_node_bad.gltf", std::string(kTriNormalBody) + ",\"nodes\":[{\"mesh\":0," + w[1] + "}],\"scenes\":[{\"nodes\":[0]}],\"scene\":0", bin);
      GltfModel m;
      d8test::Check(LoadGltfModel(path, m) == Result::Failed, (std::string("refused: a node with a ") + w[0]).c_str());
      std::remove(path.c_str());
    }
    const std::string ok = WriteGltf("sq25_node_ok.gltf", std::string(kTriNormalBody) + ",\"nodes\":[{\"mesh\":0,\"translation\":[1,2,3],\"rotation\":[0,0,0,1],\"scale\":[1,1,1]}],\"scenes\":[{\"nodes\":[0]}],\"scene\":0", bin);
    GltfModel m;
    d8test::Check(LoadGltfModel(ok, m) == Result::Ok && m.parts.size() == 1 && VertexNear(m.parts[0].mesh, 0, 2, 2, 3), "negative control: a well-formed node loads and is translated by (1,2,3)");
    std::remove(ok.c_str());
  }
}

D8_EXTRA_TEST(Sq25R3GltfExternalBufferUriMustStayInsideTheFilesFolder) {
  namespace fs = std::filesystem;
  const fs::path root = fs::temp_directory_path() / "d8_sq25_gltf_uri_root";
  const fs::path dir = root / "inner";
  fs::remove_all(root);
  fs::create_directories(dir / "sub");
  const std::string bin = F32s({1, 0, 0, 0, 1, 0, 0, 0, 0});
  sq8i::WriteFileBytes((root / "outside.bin").string(), bin);
  sq8i::WriteFileBytes((dir / "inside.bin").string(), bin);
  sq8i::WriteFileBytes((dir / "sub" / "deep.bin").string(), bin);
  sq8i::WriteFileBytes((dir / "triA").string(), bin);
  sq8i::WriteFileBytes((dir / "a b+c.bin").string(), bin);
  const std::string tail =
      "\"bufferViews\":[{\"buffer\":0,\"byteLength\":36}],"
      "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\",\"min\":[0,0,0],\"max\":[1,1,0]}],"
      "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0}}]}],\"nodes\":[{\"mesh\":0}],\"scenes\":[{\"nodes\":[0]}],\"scene\":0";
  auto with_uri = [&](const std::string& uri) {
    const std::string p = (dir / "model.gltf").string();
    sq8i::WriteFileBytes(p, "{\"asset\":{\"version\":\"2.0\"}," + tail + ",\"buffers\":[{\"uri\":\"" + uri + "\",\"byteLength\":36}]}");
    return p;
  };
  struct Case {
    const char* uri;
    bool loads;
    const char* what;
  };
  const Case cases[] = {
      {"inside.bin", true, "a plain relative file name"},
      {"sub/deep.bin", true, "a file in a sub folder"},
      {"./inside.bin", true, "a current-folder segment"},
      {"tri%41", true, "a percent escape at the very end of the uri names triA"},
      {"a%20b%2Bc.bin", true, "percent escapes in the middle (space and plus) name the file 'a b+c.bin'"},
      {"inside%2ebin", true, "a lower-case hex escape"},
      {"../outside.bin", false, "one folder up (the target exists)"},
      {"sub/../../outside.bin", false, "climbing out after a sub folder (the target exists)"},
      {"sub/sub/../../../outside.bin", false, "climbing out after two sub folders (the target exists)"},
      {"..\\\\outside.bin", false, "a backslash separator before .."},
      {"sub\\\\..\\\\..\\\\outside.bin", false, "backslash separators climbing out"},
      {"file:inside.bin", false, "a uri with a scheme"},
      {"/inside.bin", false, "an absolute path"},
  };
  for (const Case& c : cases) {
    const std::string p = with_uri(c.uri);
    GltfModel m;
    const bool ok = LoadGltfModel(p, m) == Result::Ok && m.parts.size() == 1 && VertexNear(m.parts[0].mesh, 0, 1, 0, 0);
    d8test::Check(ok == c.loads, (std::string(c.loads ? "loads: " : "refused: ") + c.what).c_str());
  }
  {
    const std::string p = with_uri((dir / "inside.bin").generic_string());
    GltfModel m;
    d8test::Check(LoadGltfModel(p, m) == Result::Failed, "refused: the full path of an existing file");
  }
  fs::remove_all(root);
}

D8_EXTRA_TEST(Sq25R3GltfWriterRefusesNonFiniteMaterialsAndEscapesPartNames) {
  using sq8i::Json;
  const std::vector<std::array<double, 3>> pts = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
  auto model_with = [&](const GltfMaterial& mat, const std::string& name) {
    GltfModel m;
    GltfPart part;
    part.name = name;
    part.mesh = sq8i::MakeMesh(pts, {{0, 1, 2}});
    part.material = mat;
    m.parts.push_back(part);
    return m;
  };
  const std::string path = TempPath("sq25_mat.gltf");
  const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
  d8test::Check(SaveGltfModel(path, model_with(GltfMaterial(), "ok")) == Result::Ok, "negative control: the default material writes");
  struct Bad {
    const char* what;
    GltfMaterial m;
  };
  std::vector<Bad> bad;
  auto add = [&](const char* what, void (*f)(GltfMaterial&, float), float v) {
    GltfMaterial m;
    f(m, v);
    bad.push_back({what, m});
  };
  add("base colour red NaN", [](GltfMaterial& m, float v) { m.base_color[0] = v; }, nan);
  add("base colour green NaN", [](GltfMaterial& m, float v) { m.base_color[1] = v; }, nan);
  add("base colour blue NaN", [](GltfMaterial& m, float v) { m.base_color[2] = v; }, nan);
  add("base colour alpha NaN", [](GltfMaterial& m, float v) { m.base_color[3] = v; }, nan);
  add("metallic NaN", [](GltfMaterial& m, float v) { m.metallic = v; }, nan);
  add("roughness NaN", [](GltfMaterial& m, float v) { m.roughness = v; }, nan);
  add("emissive red NaN", [](GltfMaterial& m, float v) { m.emissive[0] = v; }, nan);
  add("emissive green NaN", [](GltfMaterial& m, float v) { m.emissive[1] = v; }, nan);
  add("emissive blue NaN", [](GltfMaterial& m, float v) { m.emissive[2] = v; }, nan);
  add("alpha cutoff NaN", [](GltfMaterial& m, float v) { m.alpha_cutoff = v; }, nan);
  add("metallic infinite", [](GltfMaterial& m, float v) { m.metallic = v; }, inf);
  add("roughness infinite", [](GltfMaterial& m, float v) { m.roughness = v; }, -inf);
  add("emissive blue infinite", [](GltfMaterial& m, float v) { m.emissive[2] = v; }, inf);
  add("alpha cutoff infinite", [](GltfMaterial& m, float v) { m.alpha_cutoff = v; }, inf);
  for (const Bad& b : bad) d8test::Check(SaveGltfModel(path, model_with(b.m, "x")) == Result::Failed, (std::string("refused: a material with ") + b.what).c_str());

  // Part names: the node name read back through a JSON parser is the name, with invalid bytes replaced.
  struct N {
    const char* what;
    std::string in, out;
    bool exact = true;  // false: only "valid, replaced, ASCII around it kept" is claimed (how many U+FFFD an invalid run becomes is not)
  };
  const std::string fffd = "\xEF\xBF\xBD";
  const N names[] = {
      {"quote and backslash", "a\"b\\c", "a\"b\\c"},
      {"control characters", std::string("t\tn\nr\rx\x01y\x1f", 10), std::string("t\tn\nr\rx\x01y\x1f", 10)},
      {"delete character", "a\x7f" "b", "a\x7f" "b"},
      {"two-byte character", "\xC3\xBC", "\xC3\xBC"},
      {"smallest two-byte character U+0080", "\xC2\x80", "\xC2\x80"},
      {"three-byte character", "\xE2\x82\xAC", "\xE2\x82\xAC"},
      {"smallest three-byte character U+0800", "\xE0\xA0\x80", "\xE0\xA0\x80"},
      {"four-byte character", "\xF0\x9F\x98\x80", "\xF0\x9F\x98\x80"},
      {"largest code point U+10FFFF", "\xF4\x8F\xBF\xBF", "\xF4\x8F\xBF\xBF"},
      {"text around a character", "a\xC3\xBC" "b", "a\xC3\xBC" "b"},
      {"a lone continuation byte", "a\x80" "b", "a" + fffd + "b"},
      {"a lead byte then ASCII", "a\xC3" "b", "a" + fffd + "b"},
      {"a truncated three-byte sequence at the end", "a\xE2\x82", "a" + fffd, false},
      {"a truncated two-byte sequence at the end", "a\xC3", "a" + fffd, false},
      {"an overlong two-byte form", "\xC0\x80", fffd, false},
      {"a surrogate (U+D800)", "\xED\xA0\x80", fffd, false},
      {"past U+10FFFF", "\xF4\x90\x80\x80", fffd, false},
      {"0xFF", "\xFF", fffd},
  };
  for (const N& n : names) {
    const std::string p = TempPath("sq25_name.gltf");
    const Result r = SaveGltfModel(p, model_with(GltfMaterial(), n.in));
    Json root;
    const bool parsed = r == Result::Ok && sq8i::ParseJson(sq8i::ReadFileBytes(p), root);
    std::string got = "?";
    if (parsed) {
      const Json* nodes = root.Get("nodes");
      if (nodes && nodes->Size() > 0) got = nodes->At(0).Str("name");
    }
    bool good = parsed;
    if (good && n.exact) good = got == n.out;
    if (good && !n.exact) good = got.find(fffd) != std::string::npos && got.find(n.in) == std::string::npos && (n.in[0] != 'a' || got[0] == 'a');
    d8test::Check(good, (std::string("the part name survives as valid JSON text: ") + n.what).c_str());
    std::remove(p.c_str());
  }
  std::remove(path.c_str());
}

namespace {

std::string TriBin() { return F32s({1, 0, 0, 0, 1, 0, 0, 0, 0}); }

// The single-triangle document with the mesh name given as raw JSON text (including its quotes).
std::string NamedTriBody(const std::string& name_json) {
  return "\"bufferViews\":[{\"buffer\":0,\"byteLength\":36}],"
         "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\",\"min\":[0,0,0],\"max\":[1,1,0]}],"
         "\"meshes\":[{\"name\":" + name_json + ",\"primitives\":[{\"attributes\":{\"POSITION\":0}}]}],\"nodes\":[{\"mesh\":0}],\"scenes\":[{\"nodes\":[0]}],\"scene\":0";
}

std::string Utf8Of(unsigned cp) {  // the UTF-8 form of a code point, from the definition of the encoding
  std::string s;
  if (cp < 0x80) {
    s.push_back(static_cast<char>(cp));
  } else if (cp < 0x800) {
    s.push_back(static_cast<char>(0xC0 | (cp >> 6)));
    s.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  } else if (cp < 0x10000) {
    s.push_back(static_cast<char>(0xE0 | (cp >> 12)));
    s.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
    s.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  } else {
    s.push_back(static_cast<char>(0xF0 | (cp >> 18)));
    s.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
    s.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
    s.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  }
  return s;
}

}  // namespace

D8_EXTRA_TEST(Sq25R3GltfReaderDecodesJsonEscapesAndLimitsNesting) {
  // RFC 8259: \" \\ \/ \b \f \n \r \t and \uXXXX (four hex digits of either case; a code point above U+FFFF is a high surrogate D800-DBFF followed by
  // a \u low surrogate DC00-DFFF); a raw control character inside a string, an unknown escape and an unpaired surrogate are errors.
  struct Ok {
    const char* what;
    std::string json;
    std::string want;
  };
  const Ok good[] = {
      {"quote, backslash, solidus", "\"a\\\"b\\\\c\\/d\"", "a\"b\\c/d"},
      {"b f n r t", "\"\\b\\f\\n\\r\\t\"", "\b\f\n\r\t"},
      {"U+0041", "\"\\u0041\"", "A"},
      {"U+007F", "\"\\u007F\"", Utf8Of(0x7F)},
      {"U+0080", "\"\\u0080\"", Utf8Of(0x80)},
      {"U+07FF", "\"\\u07ff\"", Utf8Of(0x7FF)},
      {"U+0800", "\"\\u0800\"", Utf8Of(0x800)},
      {"U+09AF (digits 0 9 a F)", "\"\\u09aF\"", Utf8Of(0x9AF)},
      {"U+0AF9 (digits A F 9)", "\"\\u0AF9\"", Utf8Of(0xAF9)},
      {"U+D7FF (just below the surrogates)", "\"\\ud7ff\"", Utf8Of(0xD7FF)},
      {"U+E000 (just above the surrogates)", "\"\\ue000\"", Utf8Of(0xE000)},
      {"U+FFFF", "\"\\uFFFF\"", Utf8Of(0xFFFF)},
      {"U+10000 (D800 DC00)", "\"\\uD800\\uDC00\"", Utf8Of(0x10000)},
      {"U+1F600 (D83D DE00)", "\"\\uD83D\\uDE00\"", Utf8Of(0x1F600)},
      {"U+10FFFF (DBFF DFFF)", "\"\\uDBFF\\uDFFF\"", Utf8Of(0x10FFFF)},
      {"text around escapes", "\"x\\u00e9y\\n\"", "x" + Utf8Of(0xE9) + "y\n"},
      {"an escaped quote at the end", "\"end\\\"\"", "end\""},
  };
  for (const Ok& g : good) {
    const std::string p = WriteGltf("sq25_esc.gltf", NamedTriBody(g.json), TriBin());
    GltfModel m;
    const bool loaded = LoadGltfModel(p, m) == Result::Ok && m.parts.size() == 1;
    d8test::Check(loaded && m.parts[0].name == g.want, (std::string("a mesh name with ") + g.what + " reads as the exact bytes").c_str());
    std::remove(p.c_str());
  }
  const std::string bad[][2] = {{"an unknown escape \\x", "\"a\\xb\""},
                                {"an unknown escape \\a", "\"\\a\""},
                                {"\\u with 3 digits then the end of the string", "\"\\u123\""},
                                {"\\u with a g", "\"\\u00g0\""},
                                {"\\u with a G", "\"\\u00G0\""},
                                {"\\u with a colon (after 9)", "\"\\u00:0\""},
                                {"\\u with an at sign (before A)", "\"\\u00@0\""},
                                {"\\u with a backquote (before a)", "\"\\u00`0\""},
                                {"\\u with a solidus (before 0)", "\"\\u00/0\""},
                                {"a lone high surrogate", "\"\\uD800\""},
                                {"a high surrogate then text", "\"\\uD800x\""},
                                {"a high surrogate then a non-surrogate escape", "\"\\uD800\\u0041\""},
                                {"a high surrogate then a high surrogate", "\"\\uD800\\uD800\""},
                                {"a high surrogate then DBFF (below the low range)", "\"\\uD800\\uDBFF\""},
                                {"a high surrogate then E000 (above the low range)", "\"\\uD800\\uE000\""},
                                {"a lone low surrogate DC00", "\"\\uDC00\""},
                                {"a lone low surrogate DFFF", "\"\\uDFFF\""},
                                {"a raw tab inside a string", std::string("\"a\tb\"")},
                                {"a raw newline inside a string", std::string("\"a\nb\"")},
                                {"a raw 0x1f inside a string", std::string("\"a\x1f" "b\"")},
                                {"an unterminated string", "\"abc"}};
  for (const auto& b : bad) {
    const std::string p = WriteGltf("sq25_esc_bad.gltf", NamedTriBody(b[1]), TriBin());
    GltfModel m;
    d8test::Check(LoadGltfModel(p, m) == Result::Failed, (std::string("refused: ") + b[0]).c_str());
    std::remove(p.c_str());
  }
  {
    // a backslash as the very last character of the file
    const std::string p = TempPath("sq25_esc_end.gltf");
    sq8i::WriteFileBytes(p, "{\"asset\":{\"version\":\"2.0\"},\"extras\":\"abc\\");
    GltfModel m;
    d8test::Check(LoadGltfModel(p, m) == Result::Failed, "refused: a file that ends right after a backslash");
    std::remove(p.c_str());
  }
  // Nesting: the root object and 64 arrays inside it load, 65 arrays refuse (the limit is 65 levels with the root counted).
  for (int arrays : {1, 20, 64, 65, 66, 200}) {
    std::string extras = "[";
    for (int i = 1; i < arrays; ++i) extras += "[";
    for (int i = 0; i < arrays; ++i) extras += "]";
    const std::string p = WriteGltf("sq25_depth.gltf", NamedTriBody("\"t\"") + ",\"extras\":" + extras, TriBin());
    GltfModel m;
    const bool loads = LoadGltfModel(p, m) == Result::Ok && m.parts.size() == 1;
    d8test::Check(loads == (arrays <= 64), (std::string(arrays <= 64 ? "loads: " : "refused: ") + "the root object holding " + std::to_string(arrays) + " nested arrays").c_str());
    std::remove(p.c_str());
  }
}

D8_EXTRA_TEST(Sq25R3GltfReaderChecksBase64PaddingAndIntegerFields) {
  // Base64 padding: a text whose last group is padded with one or two = loads; a third =, or data after an =, is refused.
  for (size_t extra : {size_t(1), size_t(2)}) {
    const std::string bin = TriBin() + std::string(extra, '\x11');  // 36 + 1 or 2 bytes: the text ends in "==" or "="
    const std::string b64 = sq8i::Base64Encode(bin);
    const std::string head = "{\"asset\":{\"version\":\"2.0\"}," + NamedTriBody("\"t\"") + ",\"buffers\":[{\"byteLength\":" + std::to_string(bin.size()) + ",\"uri\":\"data:application/octet-stream;base64,";
    struct V {
      std::string text;
      bool loads;
      const char* what;
    };
    const V variants[] = {{b64, true, "correct padding"},
                          {b64 + (extra == 1 ? "=" : "=="), false, "three = in a row"},
                          {b64 + "===", false, "more than two = in a row"},
                          {b64.substr(0, b64.size() - 4) + "=" + b64.substr(b64.size() - 4), false, "an = before the last group"},
                          {b64 + "A", false, "data after the padding"}};
    for (const V& v : variants) {
      const std::string p = TempPath("sq25_pad.gltf");
      sq8i::WriteFileBytes(p, head + v.text + "\"}]}");
      GltfModel m;
      const bool loads = LoadGltfModel(p, m) == Result::Ok && m.parts.size() == 1;
      d8test::Check(loads == v.loads, (std::string(v.loads ? "loads: " : "refused: ") + v.what + " (" + std::to_string(bin.size()) + " bytes)").c_str());
      std::remove(p.c_str());
    }
  }
  // Integer-valued fields have to be whole numbers: a string, a fraction or a number past 9e15 is an error.
  const std::string good_doc = "{\"asset\":{\"version\":\"2.0\"}," + NamedTriBody("\"t\"") + ",\"buffers\":[{\"byteLength\":36,\"uri\":\"data:application/octet-stream;base64," + sq8i::Base64Encode(TriBin()) + "\"}]}";
  {
    const std::string p = TempPath("sq25_int_ok.gltf");
    sq8i::WriteFileBytes(p, good_doc);
    GltfModel m;
    d8test::Check(LoadGltfModel(p, m) == Result::Ok && m.parts.size() == 1, "negative control: the document with whole-number fields loads");
    std::remove(p.c_str());
  }
  struct Swap {
    const char* what;
    const char* from;
    const char* to;
  };
  const Swap swaps[] = {{"the accessor's bufferView as a string", "{\"bufferView\":0,\"componentType\"", "{\"bufferView\":\"0\",\"componentType\""},
                        {"the accessor's bufferView as 0.5", "{\"bufferView\":0,\"componentType\"", "{\"bufferView\":0.5,\"componentType\""},
                        {"the accessor's count as a string", "\"count\":3", "\"count\":\"3\""},
                        {"the accessor's count as 3.5", "\"count\":3", "\"count\":3.5"},
                        {"the component type as a string", "\"componentType\":5126", "\"componentType\":\"5126\""},
                        {"the component type as 5126.5", "\"componentType\":5126", "\"componentType\":5126.5"},
                        {"the view's buffer as a string", "{\"buffer\":0,\"byteLength\":36}", "{\"buffer\":\"0\",\"byteLength\":36}"},
                        {"the view's byteLength as a string", "{\"buffer\":0,\"byteLength\":36}", "{\"buffer\":0,\"byteLength\":\"36\"}"},
                        {"the view's byteLength as 36.5", "{\"buffer\":0,\"byteLength\":36}", "{\"buffer\":0,\"byteLength\":36.5}"},
                        {"the buffer's byteLength as a string", "\"byteLength\":36,\"uri\"", "\"byteLength\":\"36\",\"uri\""},
                        {"the buffer's byteLength as 1e16", "\"byteLength\":36,\"uri\"", "\"byteLength\":1e16,\"uri\""},
                        {"the primitive's POSITION as a string", "\"POSITION\":0", "\"POSITION\":\"0\""},
                        {"the node's mesh as a string", "{\"mesh\":0}", "{\"mesh\":\"0\"}"},
                        {"the node's mesh as 0.25", "{\"mesh\":0}", "{\"mesh\":0.25}"}};
  for (const Swap& s : swaps) {
    std::string doc = good_doc;
    const size_t at = doc.find(s.from);
    d8test::Check(at != std::string::npos, (std::string("the test document has the text to change for ") + s.what).c_str());
    if (at == std::string::npos) continue;
    doc.replace(at, std::strlen(s.from), s.to);
    const std::string p = TempPath("sq25_int_bad.gltf");
    sq8i::WriteFileBytes(p, doc);
    GltfModel m;
    d8test::Check(LoadGltfModel(p, m) == Result::Failed, (std::string("refused: ") + s.what).c_str());
    std::remove(p.c_str());
  }
}

namespace {

// Reads accessor `index` of a written document as floats (component-major) from the decoded buffer `bin`.
std::vector<double> ReadFloatAccessor(const sq8i::Json& root, const std::string& bin, int index, int comps) {
  std::vector<double> out;
  const sq8i::Json* accs = root.Get("accessors");
  const sq8i::Json* views = root.Get("bufferViews");
  if (!accs || !views || static_cast<size_t>(index) >= accs->Size()) return out;
  const sq8i::Json& a = accs->At(static_cast<size_t>(index));
  const sq8i::Json& v = views->At(static_cast<size_t>(a.Num("bufferView", 0)));
  const size_t offset = static_cast<size_t>(v.Num("byteOffset", 0) + a.Num("byteOffset", 0));
  const size_t count = static_cast<size_t>(a.Num("count", 0));
  for (size_t i = 0; i < count * static_cast<size_t>(comps); ++i) {
    if (offset + 4 * (i + 1) > bin.size()) return std::vector<double>();
    out.push_back(sq8i::GetF32(bin, offset + 4 * i, false));
  }
  return out;
}

}  // namespace

D8_EXTRA_TEST(Sq25R3GltfWriterEmbedsBuffersOfEveryLengthResidueAsBase64) {
  // The embedded buffer is base64 text. Its byte length is 32 n + 12 t for n vertices with texture coordinates and t triangles (positions 12 n,
  // normals 12 n, uvs 8 n, indices 12 t): n = 3 gives a multiple of 3 bytes, n = 4 leaves two, n = 5 leaves one, so all three endings of the
  // encoding occur. The file is decoded by the independent decoder of sq8_interop_json.h and the uv values are read at their accessor.
  for (int n : {3, 4, 5, 6}) {
    std::vector<std::array<double, 3>> pts;
    std::vector<dino8::kernel::Point2d> uvs;
    for (int i = 0; i < n; ++i) {
      pts.push_back({static_cast<double>(i), static_cast<double>(i * i % 5), 0.0});
      uvs.push_back(dino8::kernel::Point2d(i / 8.0, 0.25 + i / 16.0));
    }
    std::vector<std::vector<int>> faces;
    for (int i = 1; i + 1 < n; ++i) faces.push_back({0, i, i + 1});
    GltfModel model;
    GltfPart part;
    part.name = "p";
    part.mesh = sq8i::MakeMesh(pts, faces);
    d8test::Check(part.mesh.SetTextureCoordinates(uvs) == Result::Ok, "the test mesh takes its texture coordinates");
    model.parts.push_back(part);
    const std::string path = TempPath("sq25_resid.gltf");
    d8test::Check(SaveGltfModel(path, model) == Result::Ok, ("a part of " + std::to_string(n) + " vertices with texture coordinates is written").c_str());
    sq8i::Json root;
    const std::string text = sq8i::ReadFileBytes(path);
    const bool parsed = sq8i::ParseJson(text, root);
    std::string bin;
    bool decoded = false;
    size_t byte_length = 0;
    if (parsed && root.Get("buffers") && root.Get("buffers")->Size() == 1) {
      const std::string uri = root.Get("buffers")->At(0).Str("uri");
      const std::string pre = "data:application/octet-stream;base64,";
      byte_length = static_cast<size_t>(root.Get("buffers")->At(0).Num("byteLength", 0));
      decoded = uri.compare(0, pre.size(), pre) == 0 && sq8i::Base64Decode(uri.substr(pre.size()), bin);
      d8test::Check(decoded && bin.size() == byte_length && byte_length == static_cast<size_t>(32 * n + 12 * static_cast<int>(faces.size())),
                    ("the decoded buffer of " + std::to_string(n) + " vertices is 32 n + 12 t = " + std::to_string(32 * n + 12 * static_cast<int>(faces.size())) + " bytes").c_str());
      // base64 text length: 4 characters per started group of three bytes, '=' padding only to a full group
      const std::string b64 = uri.substr(pre.size());
      d8test::Check(b64.size() == (byte_length + 2) / 3 * 4 && (byte_length % 3 == 0 || b64.back() == '='), "the text has the length and the padding the byte count requires");
    } else {
      d8test::Check(false, "the written file is JSON with one buffer");
    }
    if (decoded) {
      // TEXCOORD_0 is the last attribute accessor of the primitive
      const sq8i::Json* meshes = root.Get("meshes");
      const sq8i::Json* prim = meshes && meshes->Size() == 1 ? root.Get("meshes")->At(0).Get("primitives") : nullptr;
      const sq8i::Json* attrs = prim && prim->Size() == 1 ? prim->At(0).Get("attributes") : nullptr;
      const int uv_acc = attrs ? static_cast<int>(attrs->Num("TEXCOORD_0", -1)) : -1;
      const std::vector<double> got = uv_acc >= 0 ? ReadFloatAccessor(root, bin, uv_acc, 2) : std::vector<double>();
      bool same = got.size() == static_cast<size_t>(2 * n);
      for (int i = 0; same && i < n; ++i) same = got[static_cast<size_t>(2 * i)] == i / 8.0 && got[static_cast<size_t>(2 * i + 1)] == 1.0 - (0.25 + i / 16.0);
      d8test::Check(same, ("the " + std::to_string(n) + " texture coordinates sit in the decoded buffer as (u, 1 - v)").c_str());
    }
    GltfModel back;
    d8test::Check(LoadGltfModel(path, back) == Result::Ok && back.parts.size() == 1 && back.parts[0].mesh.VertexCount() == n, "and the kernel reads the file back");
    std::remove(path.c_str());
  }
}
