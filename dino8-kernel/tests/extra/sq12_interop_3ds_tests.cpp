// SQ12 interop squad: 3D Studio (.3ds) export and import of the kernel mesh (Mesh::Save3ds, Mesh::Load3ds).
//
// Rows: D8-RHINO-CENSUS-0327 (3DS file format), D8-SKETCHUP-CENSUS-0461 (3DS export: write 3D Studio meshes)
//       -> Sq12Interop3dsWriteDecoded, Sq12Interop3dsReadForms, Sq12Interop3dsRefusals
//
// ORACLE. The 3D Studio file format as publicly documented (chunk-based binary): every chunk is a 16-bit id and a 32-bit length (little endian; the length
// counts the 6 header bytes), followed by the payload; chunks nest. MAIN 0x4D4D holds VERSION 0x0002 (a 32-bit integer) and EDITOR 0x3D3D; EDITOR holds
// MESH_VERSION 0x3D3E (32-bit integer) and OBJECT chunks 0x4000 (a NUL terminated name, then sub-chunks); an object with a mesh holds TRI_OBJECT 0x4100,
// which holds VERTICES 0x4110 (16-bit count n, then n times three 32-bit IEEE floats) and FACES 0x4120 (16-bit count m, then m times four 16-bit values:
// the three vertex numbers and a flags word). Counts are 16 bit, so a mesh has at most 65535 vertices and 65535 faces. Chunks the reader does not know
// are skipped by their length. The writer's bytes are taken apart by the chunk walker in this file (it never calls Mesh::Load3ds), and the length of each
// chunk must equal 6 + the sum of what it holds, so that the file is exactly tiled; the reader is fed byte strings built here.
//
// Clauses:
//  w1 the file is MAIN whose length is the file size, holding VERSION (length 10, value 3) then EDITOR; EDITOR holds MESH_VERSION (length 10, value 3)
//     then one OBJECT named "mesh0" (name and NUL), which holds one TRI_OBJECT holding VERTICES then FACES; every chunk length is the exact sum of its parts;
//  w2 VERTICES: count n = vertex count, length 6 + 2 + 12 n, the floats equal the stored floats bit for bit (awkward floats, FLT_MAX, the smallest
//     normal float, 0.1f);
//  w3 FACES: count m = triangles (a quad (a,b,c,d) gives (a,b,c) then (a,c,d)), length 6 + 2 + 8 m, each record the three vertex numbers and the flags 0x0007;
//  w4 an empty mesh is VERTICES and FACES with count 0 and loads back empty;
//  w5 limits: 65535 triangles are written, 65536 are refused; 65535 vertices are written, 65536 are refused; a vertex that is not finite is refused;
//     an unwritable path fails;
//  w6 the written file reads back as the same vertex floats and the same triangles (a quad as two);
//  r1 a foreign file with unknown chunks (MASTER_SCALE 0x0100, a material block 0xAFFF, a smoothing group chunk 0x4150, a KFDATA 0xB000) before and after the
//     path, a first object without mesh (a light, 0x4600), the FACES chunk before VERTICES, and a second mesh object, loads the FIRST object that has a
//     mesh: its vertices and faces only, and the flags word does not matter (0, 0x7, 0xFFFF);
//  r2 a face referring to the last vertex (n - 1) is accepted;
//  r3 refusals (each with its accepted neighbour as negative control): empty file, first chunk not 0x4D4D, MAIN length beyond the file, MAIN length below 6,
//     a chunk length below 6, a child that runs past its parent, an object name without NUL, a VERTICES length that does not fit its count (both ways), a
//     vertex that is nan or inf, a FACES chunk shorter than its count, a face number equal to the vertex count, no EDITOR, no object with a mesh, a mesh
//     without FACES, a mesh without VERTICES, a truncated file, a missing file.
// ============================================================================================================================================
#include <array>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <limits>
#include <string>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "sq8_interop_helpers.h"
#include "test_registry.h"

namespace {

using dino8::kernel::Mesh;
using dino8::kernel::Result;
using sq8i::MakeMesh;
using sq8i::TempPath;

std::string U16(unsigned v) { return std::string{static_cast<char>(v & 0xFF), static_cast<char>((v >> 8) & 0xFF)}; }
std::string U32(uint32_t v) { return std::string{static_cast<char>(v & 0xFF), static_cast<char>((v >> 8) & 0xFF), static_cast<char>((v >> 16) & 0xFF), static_cast<char>((v >> 24) & 0xFF)}; }
std::string F32(float f) {
  uint32_t u;
  std::memcpy(&u, &f, 4);
  return U32(u);
}
std::string Chunk(unsigned id, const std::string& payload) { return U16(id) + U32(static_cast<uint32_t>(6 + payload.size())) + payload; }
std::string Verts(const std::vector<std::array<float, 3>>& v) {
  std::string p = U16(static_cast<unsigned>(v.size()));
  for (const auto& c : v) p += F32(c[0]) + F32(c[1]) + F32(c[2]);
  return Chunk(0x4110, p);
}
std::string Faces(const std::vector<std::array<unsigned, 3>>& f, unsigned flags = 7) {
  std::string p = U16(static_cast<unsigned>(f.size()));
  for (const auto& t : f) p += U16(t[0]) + U16(t[1]) + U16(t[2]) + U16(flags);
  return Chunk(0x4120, p);
}
std::string Object(const std::string& name, const std::string& tri_payload) { return Chunk(0x4000, name + std::string(1, '\0') + Chunk(0x4100, tri_payload)); }
std::string File(const std::string& editor_payload, const std::string& main_extra = "") { return Chunk(0x4D4D, Chunk(0x0002, U32(3)) + Chunk(0x3D3D, editor_payload) + main_extra); }

uint32_t Rd32(const std::string& s, size_t at) { uint32_t v = 0; for (int k = 0; k < 4; ++k) v |= static_cast<uint32_t>(static_cast<unsigned char>(s[at + k])) << (8 * k); return v; }
unsigned Rd16(const std::string& s, size_t at) { return static_cast<unsigned char>(s[at]) | (static_cast<unsigned>(static_cast<unsigned char>(s[at + 1])) << 8); }

// A chunk as found by the walker: id, [begin, end) of the whole chunk, payload start.
struct Ck {
  unsigned id;
  size_t begin, payload, end;
};
// The chunks directly inside [at, end); `ok` is false when one does not fit exactly (the children must tile the parent).
std::vector<Ck> Kids(const std::string& s, size_t at, size_t end, bool& ok) {
  std::vector<Ck> v;
  while (at < end) {
    if (at + 6 > end) { ok = false; return v; }
    const uint32_t len = Rd32(s, at + 2);
    if (len < 6 || at + len > end) { ok = false; return v; }
    v.push_back({Rd16(s, at), at, at + 6, at + len});
    at += len;
  }
  return v;
}

std::string Written(const Mesh& m, Result& r) {
  const std::string path = TempPath("sq12_3ds_out.3ds");
  r = m.Save3ds(path);
  const std::string text = sq8i::ReadFileBytes(path);
  std::remove(path.c_str());
  return text;
}

Result Load(const std::string& bytes, Mesh& out) {
  const std::string path = TempPath("sq12_3ds_in.3ds");
  sq8i::WriteFileBytes(path, bytes);
  const Result r = Mesh::Load3ds(path, out);
  std::remove(path.c_str());
  return r;
}

Mesh MeshD() {
  return MakeMesh({{1234.5678, -0.000123456, 98765.4321}, {4, 0, 0}, {4, 2, 1e-7}, {0, 2, 0}, {0, 0, 3}, {-7.25, 3.5, 2}}, {{0, 1, 2, 3}, {1, 4, 2}, {3, 2, 5}});
}

}  // namespace

D8_EXTRA_TEST(Sq12Interop3dsWriteDecoded) {
  Result r = Result::Failed;
  const Mesh d = MeshD();
  const std::string s = Written(d, r);
  d8test::Check(r == Result::Ok && s.size() > 40, "3ds: the awkward mesh is written");
  bool ok = true;
  d8test::Check(s.size() >= 6 && Rd16(s, 0) == 0x4D4D && Rd32(s, 2) == s.size(), "3ds w1: the first chunk is MAIN 0x4D4D and its length is the file size");
  const std::vector<Ck> top = Kids(s, 6, s.size(), ok);
  d8test::Check(ok && top.size() == 2 && top[0].id == 0x0002 && top[1].id == 0x3D3D, "3ds w1: MAIN holds VERSION then EDITOR and nothing else, tiled exactly");
  if (!ok || top.size() != 2) return;
  d8test::Check(top[0].end - top[0].begin == 10 && Rd32(s, top[0].payload) == 3, "3ds w1: VERSION has length 10 and the value 3");
  const std::vector<Ck> ed = Kids(s, top[1].payload, top[1].end, ok);
  d8test::Check(ok && ed.size() == 2 && ed[0].id == 0x3D3E && ed[1].id == 0x4000, "3ds w1: EDITOR holds MESH_VERSION then one OBJECT");
  if (!ok || ed.size() != 2) return;
  d8test::Check(ed[0].end - ed[0].begin == 10 && Rd32(s, ed[0].payload) == 3, "3ds w1: MESH_VERSION has length 10 and the value 3");
  d8test::Check(s.compare(ed[1].payload, 6, std::string("mesh0\0", 6)) == 0, "3ds w1: the object name is mesh0 with its NUL");
  const std::vector<Ck> tri = Kids(s, ed[1].payload + 6, ed[1].end, ok);
  d8test::Check(ok && tri.size() == 1 && tri[0].id == 0x4100, "3ds w1: the object holds exactly one TRI_OBJECT");
  if (!ok || tri.size() != 1) return;
  const std::vector<Ck> parts = Kids(s, tri[0].payload, tri[0].end, ok);
  d8test::Check(ok && parts.size() == 2 && parts[0].id == 0x4110 && parts[1].id == 0x4120, "3ds w1: TRI_OBJECT holds VERTICES then FACES, tiled exactly");
  if (!ok || parts.size() != 2) return;
  // w2
  const unsigned n = Rd16(s, parts[0].payload);
  d8test::Check(n == 6 && parts[0].end - parts[0].begin == 6 + 2 + 12 * 6, "3ds w2: six vertices, chunk length 6 + 2 + 72");
  bool vsame = n == 6;
  for (unsigned i = 0; vsame && i < 6; ++i) {
    const ON_3fPoint& p = d.raw().m_V[static_cast<int>(i)];
    uint32_t bx = Rd32(s, parts[0].payload + 2 + i * 12), by = Rd32(s, parts[0].payload + 6 + i * 12), bz = Rd32(s, parts[0].payload + 10 + i * 12);
    float fx, fy, fz;
    std::memcpy(&fx, &bx, 4);
    std::memcpy(&fy, &by, 4);
    std::memcpy(&fz, &bz, 4);
    vsame = fx == p.x && fy == p.y && fz == p.z;
  }
  d8test::Check(vsame, "3ds w2: every vertex float is the stored float, bit for bit");
  // w3
  const unsigned m = Rd16(s, parts[1].payload);
  d8test::Check(m == 4 && parts[1].end - parts[1].begin == 6 + 2 + 8 * 4, "3ds w3: four triangles (a quad and two triangles), chunk length 6 + 2 + 32");
  const unsigned want[4][3] = {{0, 1, 2}, {0, 2, 3}, {1, 4, 2}, {3, 2, 5}};
  bool fsame = m == 4;
  for (unsigned i = 0; fsame && i < 4; ++i)
    fsame = Rd16(s, parts[1].payload + 2 + i * 8) == want[i][0] && Rd16(s, parts[1].payload + 4 + i * 8) == want[i][1] && Rd16(s, parts[1].payload + 6 + i * 8) == want[i][2] &&
            Rd16(s, parts[1].payload + 8 + i * 8) == 7;
  d8test::Check(fsame, "3ds w3: the records are (0,1,2) (0,2,3) (1,4,2) (3,2,5) with the flags 7 (the quad is two triangles)");

  // Extremes of the float range.
  const Mesh e = MakeMesh({{3.4028235e38, -3.4028235e38, 1.17549435e-38}, {0.1, 16777216.0, -0.0}, {1, 2, 3}}, {{0, 1, 2}});
  Result r2 = Result::Failed;
  const std::string se = Written(e, r2);
  Mesh back;
  d8test::Check(r2 == Result::Ok && Load(se, back) == Result::Ok && back.raw().m_V.Count() == 3 && back.raw().m_V[0].x == FLT_MAX && back.raw().m_V[0].y == -FLT_MAX &&
                    back.raw().m_V[0].z == FLT_MIN && back.raw().m_V[1].x == 0.1f && back.raw().m_V[1].y == 16777216.0f,
                "3ds w2: FLT_MAX, the smallest normal float, 0.1f and 2^24 survive");

  // w4
  Mesh empty;
  const std::string te = Written(empty, r);
  bool ok2 = true;
  Mesh eb;
  d8test::Check(r == Result::Ok && Load(te, eb) == Result::Ok && eb.raw().m_V.Count() == 0 && eb.raw().m_F.Count() == 0, "3ds w4: an empty mesh writes and loads back empty");
  (void)ok2;

  // w5: limits.
  Mesh tri65535 = MakeMesh({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}, std::vector<std::vector<int>>(65535, std::vector<int>{0, 1, 2}));
  Written(tri65535, r);
  d8test::Check(r == Result::Ok, "3ds w5: 65535 triangles are written");
  Mesh tri65536 = MakeMesh({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}, std::vector<std::vector<int>>(65536, std::vector<int>{0, 1, 2}));
  Written(tri65536, r);
  d8test::Check(r == Result::Failed, "3ds w5: 65536 triangles are refused (16 bit count)");
  Mesh quads = MakeMesh({{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}}, std::vector<std::vector<int>>(32768, std::vector<int>{0, 1, 2, 3}));
  Written(quads, r);
  d8test::Check(r == Result::Failed, "3ds w5: 32768 quads are 65536 triangles and are refused");
  Mesh quads2 = MakeMesh({{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}}, std::vector<std::vector<int>>(32767, std::vector<int>{0, 1, 2, 3}));
  Written(quads2, r);
  d8test::Check(r == Result::Ok, "3ds w5: 32767 quads are 65534 triangles and are written");
  std::vector<std::array<double, 3>> many(65535, std::array<double, 3>{1, 2, 3});
  Mesh v65535 = MakeMesh(many, {{0, 1, 2}});
  Written(v65535, r);
  d8test::Check(r == Result::Ok, "3ds w5: 65535 vertices are written");
  many.push_back({1, 2, 3});
  Mesh v65536 = MakeMesh(many, {{0, 1, 2}});
  Written(v65536, r);
  d8test::Check(r == Result::Failed, "3ds w5: 65536 vertices are refused");
  Mesh nonfinite = MakeMesh({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}, {{0, 1, 2}});
  nonfinite.raw().m_V[2].z = std::numeric_limits<float>::quiet_NaN();
  Written(nonfinite, r);
  d8test::Check(r == Result::Failed, "3ds w5: a vertex that is not finite is refused");
  d8test::Check(d.Save3ds((std::filesystem::temp_directory_path() / "d8_no_such_dir_sq12" / "x.3ds").string()) == Result::Failed, "3ds w5: an unwritable path fails");

  // w6
  Mesh rt;
  d8test::Check(Load(s, rt) == Result::Ok && rt.raw().m_V.Count() == 6 && rt.raw().m_F.Count() == 4, "3ds w6: the written file loads as 6 vertices and 4 triangles");
  bool same = rt.raw().m_V.Count() == 6;
  for (int i = 0; same && i < 6; ++i) same = rt.raw().m_V[i].x == d.raw().m_V[i].x && rt.raw().m_V[i].y == d.raw().m_V[i].y && rt.raw().m_V[i].z == d.raw().m_V[i].z;
  for (int i = 0; same && i < 4; ++i) {
    const ON_MeshFace& f = rt.raw().m_F[i];
    same = !f.IsQuad() && f.vi[0] == static_cast<int>(want[i][0]) && f.vi[1] == static_cast<int>(want[i][1]) && f.vi[2] == static_cast<int>(want[i][2]);
  }
  d8test::Check(same, "3ds w6: the vertex floats and the four triangles are the same after the round trip");
}

D8_EXTRA_TEST(Sq12Interop3dsReadForms) {
  const std::vector<std::array<float, 3>> v = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
  const std::vector<std::array<unsigned, 3>> f = {{0, 2, 1}, {0, 1, 3}, {0, 3, 2}, {1, 2, 3}};
  // r1: unknown chunks, a light first, faces before vertices, a second mesh.
  const std::vector<std::array<float, 3>> v2 = {{9, 9, 9}, {8, 8, 8}, {7, 7, 7}};
  const std::vector<std::array<unsigned, 3>> f2 = {{0, 1, 2}};
  const std::string light = Chunk(0x4000, std::string("lamp") + std::string(1, '\0') + Chunk(0x4600, std::string(12, '\x01')));
  const std::string mesh1 = Chunk(0x4000, std::string("first") + std::string(1, '\0') + Chunk(0x4100, Faces(f, 0xFFFF) + Chunk(0x4150, std::string(8, '\x02')) + Verts(v) + Chunk(0x4160, std::string(48, '\x03'))));
  const std::string mesh2 = Object("second", Verts(v2) + Faces(f2, 0));
  const std::string foreign = File(Chunk(0x3D3E, U32(3)) + Chunk(0x0100, F32(1.0f)) + Chunk(0xAFFF, std::string(20, '\x04')) + light + mesh1 + mesh2, Chunk(0xB000, std::string(30, '\x05')));
  Mesh m;
  d8test::Check(Load(foreign, m) == Result::Ok, "3ds r1: a foreign file with unknown chunks, a light first, FACES before VERTICES and a second mesh loads");
  d8test::Check(m.raw().m_V.Count() == 4 && m.raw().m_F.Count() == 4, "3ds r1: it has the 4 vertices and 4 faces of the first mesh object only");
  bool same = m.raw().m_V.Count() == 4 && m.raw().m_F.Count() == 4;
  for (int i = 0; same && i < 4; ++i) same = m.raw().m_V[i].x == v[static_cast<size_t>(i)][0] && m.raw().m_V[i].y == v[static_cast<size_t>(i)][1] && m.raw().m_V[i].z == v[static_cast<size_t>(i)][2];
  for (int i = 0; same && i < 4; ++i) same = !m.raw().m_F[i].IsQuad() && m.raw().m_F[i].vi[0] == static_cast<int>(f[static_cast<size_t>(i)][0]) && m.raw().m_F[i].vi[1] == static_cast<int>(f[static_cast<size_t>(i)][1]) && m.raw().m_F[i].vi[2] == static_cast<int>(f[static_cast<size_t>(i)][2]);
  d8test::Check(same, "3ds r1: the values are those of the first mesh (flags word 0xFFFF does not matter)");
  // flags 0 and 7 give the same faces.
  Mesh m0, m7;
  d8test::Check(Load(File(Chunk(0x3D3E, U32(3)) + Object("a", Verts(v) + Faces(f, 0))), m0) == Result::Ok && Load(File(Object("a", Verts(v) + Faces(f, 7))), m7) == Result::Ok && m0.raw().m_F.Count() == 4 &&
                    m7.raw().m_F.Count() == 4 && m0.raw().m_F[3].vi[0] == 1 && m7.raw().m_F[3].vi[2] == 3,
                "3ds r1: flags 0 and flags 7 give the same faces; no MESH_VERSION chunk is needed");
  // r1b: a TRI_OBJECT that holds its VERTICES and its FACES twice uses the first of each (the repeated chunks are skipped, not appended).
  Mesh dup;
  d8test::Check(Load(File(Object("a", Verts(v) + Verts(v2) + Faces(f) + Faces(f2))), dup) == Result::Ok && dup.raw().m_V.Count() == 4 && dup.raw().m_F.Count() == 4 &&
                    dup.raw().m_V[3].z == 1.0f && dup.raw().m_F[3].vi[0] == 1,
                "3ds r1: a repeated VERTICES or FACES chunk inside one TRI_OBJECT is skipped, the first of each is used");
  // r2: the last vertex.
  Mesh last;
  d8test::Check(Load(File(Object("a", Verts(v) + Faces({{3, 3, 3}, {0, 1, 3}}))), last) == Result::Ok && last.raw().m_F.Count() == 2 && last.raw().m_F[0].vi[0] == 3, "3ds r2: a face that names the last vertex (n - 1) is accepted");
  // r2b: the VERTICES chunk is the very last thing in the file (FACES first): its last float ends at the end of the file and is still read.
  Mesh tail;
  d8test::Check(Load(File(Object("a", Faces(f) + Verts(v))), tail) == Result::Ok && tail.raw().m_V.Count() == 4 && tail.raw().m_V[3].z == 1.0f && tail.raw().m_V[3].x == 0.0f && tail.raw().m_V[1].x == 1.0f && tail.raw().m_F.Count() == 4,
                "3ds r2: a file that ends with the last float of the VERTICES chunk loads with all its numbers");
}

D8_EXTRA_TEST(Sq12Interop3dsRefusals) {
  const std::vector<std::array<float, 3>> v = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
  const std::vector<std::array<unsigned, 3>> f = {{0, 2, 1}, {0, 1, 3}};
  const std::string good = File(Object("a", Verts(v) + Faces(f)));
  auto bad = [&](const std::string& bytes, const char* what) {
    Mesh m;
    d8test::Check(Load(bytes, m) == Result::Failed, what);
  };
  { Mesh m; d8test::Check(Load(good, m) == Result::Ok && m.raw().m_F.Count() == 2, "3ds r3: the plain file is accepted (negative control for every refusal)"); }
  bad("", "3ds r3: an empty file is refused");
  bad(std::string("\x4E\x4D", 2) + good.substr(2), "3ds r3: a first chunk that is not 0x4D4D is refused");
  { std::string b = good; b.replace(2, 4, U32(static_cast<uint32_t>(good.size() + 1))); bad(b, "3ds r3: a MAIN length one beyond the file is refused"); }
  { std::string b = good; b.replace(2, 4, U32(5)); bad(b, "3ds r3: a MAIN length below 6 is refused"); }
  bad(good.substr(0, good.size() - 1), "3ds r3: a file truncated by one byte is refused (MAIN runs past the end)");
  bad(good.substr(0, 20), "3ds r3: a file cut after 20 bytes is refused");
  bad(File("", ""), "3ds r3: a file without EDITOR content (no object with a mesh) is refused");
  bad(Chunk(0x4D4D, Chunk(0x0002, U32(3))), "3ds r3: a MAIN without EDITOR is refused");
  bad(File(Chunk(0x3D3E, U32(3)) + Chunk(0x4000, std::string("a") + std::string(1, '\0') + Chunk(0x4600, std::string(12, '\0')))), "3ds r3: an object that is a light only is refused");
  bad(File(Chunk(0x4000, std::string("abc"))), "3ds r3: an object name without its NUL is refused");
  // A child running past its parent: the object claims 5 more bytes than it has.
  { std::string obj = Object("a", Verts(v) + Faces(f)); obj.replace(2, 4, U32(Rd32(obj, 2) + 5)); bad(File(obj), "3ds r3: an object chunk longer than the editor chunk holding it is refused"); }
  { std::string tri = Verts(v) + Faces(f); std::string o = Chunk(0x4000, std::string("a") + std::string(1, '\0') + Chunk(0x4100, tri)); std::string b = File(o); const size_t at = b.find(std::string("\x00\x41", 2)); std::string c = b; c.replace(at + 2, 4, U32(Rd32(b, at + 2) + 1)); bad(c, "3ds r3: a TRI_OBJECT one byte longer than its object is refused"); }
  bad(File(Chunk(0x4000, std::string("a") + std::string(1, '\0') + Chunk(0x4100, Verts(v) + Faces(f)).replace(2, 4, U32(5)))), "3ds r3: a chunk length below 6 inside the path is refused");
  // Vertex chunk: count 4 but only 3 triples, and 4 triples with count 3.
  bad(File(Object("a", Chunk(0x4110, U16(4) + std::string(36, '\0')) + Faces(f))), "3ds r3: a VERTICES count of 4 with 3 triples is refused");
  bad(File(Object("a", Chunk(0x4110, U16(3) + std::string(48, '\0')) + Faces(f))), "3ds r3: a VERTICES count of 3 with 4 triples is refused");
  bad(File(Object("a", Chunk(0x4110, U16(1)) + Faces({{0, 0, 0}}))), "3ds r3: a VERTICES chunk with a count and no data is refused");
  { auto vv = v; vv[1][0] = std::numeric_limits<float>::quiet_NaN(); bad(File(Object("a", Verts(vv) + Faces(f))), "3ds r3: a nan vertex is refused"); }
  { auto vv = v; vv[2][1] = std::numeric_limits<float>::infinity(); bad(File(Object("a", Verts(vv) + Faces(f))), "3ds r3: an infinite vertex is refused"); }
  bad(File(Object("a", Verts(v) + Chunk(0x4120, U16(3) + std::string(16, '\0')))), "3ds r3: a FACES chunk with room for 2 of its 3 records is refused");
  bad(File(Object("a", Verts(v) + Faces({{0, 1, 4}}))), "3ds r3: a face that names vertex 4 of 4 is refused");
  bad(File(Object("a", Verts(v) + Faces({{4, 1, 2}}))), "3ds r3: a face whose first number is 4 of 4 is refused");
  bad(File(Object("a", Verts(v) + Faces({{0, 4, 2}}))), "3ds r3: a face whose second number is 4 of 4 is refused");
  bad(File(Object("a", Verts(v))), "3ds r3: a mesh without FACES is refused");
  bad(File(Object("a", Faces(f))), "3ds r3: a mesh without VERTICES is refused");
  { Mesh m; d8test::Check(Mesh::Load3ds((std::filesystem::temp_directory_path() / "d8_missing_sq12.3ds").string(), m) == Result::Failed, "3ds r3: a missing file fails"); }
  // A FACES count of zero is a mesh with vertices and no face (accepted).
  { Mesh m; d8test::Check(Load(File(Object("a", Verts(v) + Faces({}))), m) == Result::Ok && m.raw().m_V.Count() == 4 && m.raw().m_F.Count() == 0, "3ds r3: a FACES chunk with count 0 is accepted"); }
}
